import Foundation
import Combine

struct WatchActivity: Identifiable, Equatable {
    let id: UInt64
    let name: String
}

struct WatchOrder: Equatable {
    var fixed: Bool
    var hasSavedOrder: Bool
    var activities: [WatchActivity]

    init(fixed: Bool, hasSavedOrder: Bool, activities: [WatchActivity]) {
        self.fixed = fixed
        self.hasSavedOrder = hasSavedOrder
        self.activities = activities
    }

    init?(response: [UInt8]) {
        guard (14...2414).contains(response.count), (response.count - 14) % 24 == 0,
              response.prefix(4).elementsEqual([65,79,49,0]), response[12] <= 1, response[13] <= 1 else { return nil }
        fixed = response[12] == 1
        hasSavedOrder = response[13] == 1
        activities = []
        var ids = Set<UInt64>()
        for i in stride(from: 14, to: response.count, by: 24) {
            let id = response[i..<i+8].reversed().reduce(UInt64(0)) { ($0 << 8) | UInt64($1) }
            let bytes = response[i+8..<i+24].prefix { $0 != 0 }
            guard id != 0, ids.insert(id).inserted, !bytes.isEmpty,
                  let name = String(bytes: bytes, encoding: .utf8) else { return nil }
            activities.append(WatchActivity(id: id, name: name))
        }
    }
}

@MainActor final class ActivityOrderClient: ObservableObject {
    @Published private(set) var order: WatchOrder?
    @Published private(set) var busy = false
    @Published private(set) var issue: String?
    @Published private(set) var confirmed = false
    @Published private(set) var conflict = false
    // Restore a draft only after a fresh read of the same watch and base.
    var watchID: UUID?
    private var loadedWatch: UUID?
    private var drafts: [UUID: (base: WatchOrder, value: WatchOrder, reordered: Bool)] = [:]

    func remember(_ value: WatchOrder, reordered: Bool = false) {
        guard let loadedWatch, let order else { return }
        drafts[loadedWatch] = value == order ? nil : (order, value, reordered)
    }

    var restoredDraft: WatchOrder? {
        guard let loadedWatch, let draft = drafts[loadedWatch], draft.base == order else { return nil }
        return draft.value
    }

    // A drag back to the usage order is still an explicit custom order.
    // Only a mode switch should restore the watch's previous custom list.
    func sendsRows(_ value: WatchOrder) -> Bool {
        guard value.fixed, let order else { return false }
        if value.activities != order.activities { return true }
        guard let loadedWatch, restoredDraft == value else { return false }
        return drafts[loadedWatch]?.reordered == true
    }

    func forget(_ id: UUID?) {
        if let id { drafts[id] = nil }
    }

    var transmit: ((Data) -> Void)?
    var available: (() -> Bool)?
    var maximumWrite = 0
    private enum Phase { case capability, write, reply }
    private var phase = Phase.capability
    private var nonce = Data()
    private var request = Data()
    private var buffer = [UInt8]()
    private var total: Int?
    private var sent = 0
    private var attempts = 0
    private var desired: WatchOrder?
    private var verifying: WatchOrder?
    private var retry: Task<Void, Never>?
    private let unavailable = "Connect your UNA Watch and wait for sync to finish, then try again."
    private let unsupported = "This watch needs firmware with activity ordering over Bluetooth."
    private let invalid = "The watch returned an incomplete activity list. Reload and try again."

    func disconnected() {
        order = nil
        nonce.removeAll()
        if busy { stop("Connection lost. Reload to check the order on your watch.") }
        else { issue = unavailable }
    }

    func load() {
        guard !busy else { return }
        guard available?() == true else { issue = unavailable; return }
        loadedWatch = watchID
        order = nil
        confirmed = false
        issue = nil
        desired = nil
        verifying = nil
        conflict = false
        busy = true
        phase = .capability
        read("/Apps/order.cap")
    }

    func save(_ value: WatchOrder) {
        guard !busy, !conflict, let order, value != order else { return }
        guard available?() == true, watchID == loadedWatch, nonce.count == 8 else { issue = unavailable; return }
        desired = value
        confirmed = false
        verifying = nil
        issue = nil
        busy = true
        begin(op: value.fixed ? 2 : 1,
              ids: sendsRows(value) ? value.activities.map(\.id) : [])
    }

    func stop(_ message: String) {
        retry?.cancel()
        issue = message
        if desired != nil { conflict = true }
        busy = false
    }

    private func begin(op: UInt8, ids: [UInt64] = []) {
        let base = nonce
        nonce = Data()
        nonce.put(UInt64.random(in: 1...UInt64.max))
        request = Data([65,79,49,op]) + nonce
        if op != 0 { request.append(base) }
        for id in ids { request.put(id) }
        let path = "/Apps/order.req"
        var packet = Data([0x20,0])
        packet.put(UInt16(path.utf8.count))
        packet.put(UInt32(0))
        packet.put(UInt64(Date().timeIntervalSince1970 * 1e9))
        packet.put(UInt32(request.count))
        packet.append(contentsOf: path.utf8)
        phase = .write
        sent = 0
        attempts = 0
        transmit?(packet)
    }

    private func read(_ path: String) {
        buffer = []
        total = nil
        var packet = Data([0x10,0])
        packet.put(UInt16(path.utf8.count))
        packet.put(UInt32(0))
        packet.put(UInt32(max(1, min(180, maximumWrite - 16))))
        packet.append(contentsOf: path.utf8)
        transmit?(packet)
    }

    private func poll() {
        guard attempts < 12 else { stop("No confirmation from the watch. Reload to check the current order."); return }
        attempts += 1
        phase = .reply
        retry?.cancel()
        retry = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(180))
            guard !Task.isCancelled, let self, self.busy else { return }
            self.read("/Apps/order.rsp")
        }
    }

    func receive(_ b: [UInt8]) {
        guard busy, b.count >= 2 else { stop(invalid); return }
        if b[1] != 1 {
            if phase == .reply && b[1] == 3 { poll(); return }
            stop(phase == .capability && b[1] == 3 ? unsupported : "The watch declined the transfer. Try again.")
            return
        }
        guard b[0] == (phase == .write ? 0x21 : 0x11) else { stop(invalid); return }
        if phase == .write {
            guard b.count >= 20, b.word(16) == request.count - sent else { stop(invalid); return }
            if sent == request.count { poll(); return }
            let size = min(180, maximumWrite - 12, request.count - sent)
            guard size > 0 else { stop(invalid); return }
            var packet = Data([0x22,1,0,0])
            packet.put(UInt32(sent))
            packet.put(UInt32(size))
            packet.append(request[sent..<sent+size])
            sent += size
            transmit?(packet)
            return
        }
        guard b.count >= 16, b.word(4) == buffer.count, b.word(8) <= 2414,
              total == nil || total == b.word(8), b.word(12) == b.count - 16,
              b.count > 16, buffer.count + b.count - 16 <= b.word(8) else { stop(invalid); return }
        total = b.word(8)
        buffer.append(contentsOf: b.dropFirst(16))
        if buffer.count != total {
            var packet = Data([0x12,1,0,0])
            packet.put(UInt32(buffer.count))
            packet.put(UInt32(max(1, min(180, maximumWrite - 16))))
            transmit?(packet)
            return
        }
        if phase == .capability {
            guard buffer == [65,79,49] else { stop(unsupported); return }
            begin(op: 0)
            return
        }
        guard buffer.count >= 12, buffer.prefix(3).elementsEqual([65,79,49]),
              buffer[4..<12].elementsEqual(nonce) else { poll(); return }
        switch buffer[3] {
        case 0: break
        case 1: stop("The list changed on your watch. Reload before editing again."); return
        case 3: stop("The watch couldn’t save the order. Reload and try again."); return
        case 4: stop("Finish editing on the watch first, then reload."); return
        default: stop(invalid); return
        }
        guard let result = WatchOrder(response: buffer) else { stop(invalid); return }
        if let desired, verifying == nil {
            guard result.fixed == desired.fixed,
                  request.count <= 20 || result.activities == desired.activities else { stop(invalid); return }
            verifying = result
            begin(op: 0)
            return
        }
        if let verifying, result != verifying {
            stop("The watch order changed during verification. Reload to review it.")
            return
        }
        if let loadedWatch, let draft = drafts[loadedWatch] {
            if verifying != nil || draft.base != result {
                drafts[loadedWatch] = nil
                if verifying == nil && (draft.value.fixed != result.fixed || draft.value.activities != result.activities) {
                    issue = "The watch changed. Review the new list before making another edit."
                }
            }
        }
        order = result
        confirmed = verifying != nil
        desired = nil
        verifying = nil
        busy = false
    }
}

private extension Data {
    mutating func put<T: FixedWidthInteger>(_ x: T) {
        var value = x.littleEndian
        Swift.withUnsafeBytes(of: &value) { append(contentsOf: $0) }
    }
}

private extension Array where Element == UInt8 {
    func word(_ i: Int) -> Int {
        self[i..<i+4].reversed().reduce(0) { ($0 << 8) | Int($1) }
    }
}
