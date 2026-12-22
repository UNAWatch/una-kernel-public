import Foundation

// Compile with ActivityOrderClient.swift. Drive real FTS packets with a small
// write limit so even a two-row edit crosses a packet boundary.
@main struct ActivityOrderSmoke {
    @MainActor static func main() async throws {
        let client = ActivityOrderClient()
        client.available = { true }
        client.maximumWrite = 36
        var sent = Data()
        var buffer = Data()
        var length = 0
        var lastWrite = Data()
        var version = 0
        var fixed = false
        var rows = [WatchActivity(id: 1, name: "Walk"), WatchActivity(id: UInt64.max, name: "Run")]
        var polls = 0
        var reject = false
        var legacy = false
        func read(_ bytes: Data, _ offset: Int) -> [UInt8] {
            let end = min(offset + 32, bytes.count)
            return [17,1,0,0,UInt8(offset),0,0,0,UInt8(bytes.count),0,0,0,UInt8(end-offset),0,0,0] + Array(bytes[offset..<end])
        }
        client.transmit = { packet in
            var ack = [UInt8](repeating: 0, count: 20)
            ack[0] = 33
            ack[1] = 1
            switch packet[0] {
            case 16:
                if packet.suffix(3) == Data("cap".utf8) {
                    ack = legacy ? [16,3] : read(Data("AO1".utf8), 0)
                } else {
                    polls += 1
                    if polls == 1 { client.receive([16,3]); return }
                    var reply = buffer
                    if polls == 2 { reply[4] ^= 1 }
                    ack = read(reply, 0)
                }
            case 18:
                ack = read(buffer, Int(packet[4]))
            case 32:
                sent = Data()
                length = Int(packet[16])
                ack[16] = UInt8(length)
            case 34:
                precondition(packet.count <= 36 && packet[4] == sent.count)
                sent.append(packet.dropFirst(12))
                ack[16] = UInt8(length-sent.count)
                if sent.count == length {
                    if sent[3] != 0 {
                        lastWrite = sent
                        precondition(sent[12..<20].elementsEqual(buffer[4..<12]))
                        if !reject {
                            fixed = sent[3] == 2
                            if sent.count > 20 {
                                precondition(sent.count == 36)
                                let first = sent[20] == 255 ? UInt64.max : 1
                                if rows.first?.id != first { rows.reverse() }
                            }
                        }
                    }
                    version += 1
                    buffer = sent.prefix(12)
                    buffer[3] = reject ? 1 : 0
                    buffer.append(contentsOf: [fixed ? 1 : 0, 1])
                    for row in rows {
                        buffer.append(contentsOf: [UInt8](repeating: row.id == 1 ? 0 : 255, count: 8))
                        if row.id == 1 { buffer[buffer.count-8] = 1 }
                        buffer.append(contentsOf: row.name.utf8)
                        buffer.append(Data(repeating: 0, count: 16-row.name.utf8.count))
                    }
                }
            default: fatalError("Unexpected packet")
            }
            client.receive(ack)
        }
        func wait() async throws {
            for _ in 0..<150 where client.busy { try await Task.sleep(for: .milliseconds(20)) }
            precondition(!client.busy)
        }
        let watch = UUID()
        client.watchID = watch
        client.load()
        try await wait()
        precondition(client.order?.activities == rows && polls == 3)
        var edit = client.order!
        edit.fixed = true
        edit.activities.reverse()
        client.remember(edit)
        client.disconnected()
        client.watchID = UUID()
        client.load()
        try await wait()
        precondition(client.restoredDraft == nil)
        client.watchID = watch
        client.load()
        try await wait()
        precondition(client.restoredDraft == edit)
        client.save(edit)
        try await wait()
        precondition(client.restoredDraft == nil)
        precondition(client.confirmed && client.order?.activities == edit.activities && version == 5)
        // Switch to usage, then restore custom without dragging any rows.
        edit.fixed = false
        client.save(edit)
        try await wait()
        edit.fixed = true
        client.remember(edit)
        client.save(edit)
        try await wait()
        precondition(client.confirmed && lastWrite.count == 20)

        edit.fixed = false
        client.save(edit)
        try await wait()
        // Move away and back, then reconnect before saving.
        edit.fixed = true
        edit.activities.reverse()
        client.remember(edit, reordered: true)
        edit.activities.reverse()
        client.remember(edit, reordered: true)
        client.disconnected()
        client.load()
        try await wait()
        precondition(client.restoredDraft == edit)
        client.save(edit)
        try await wait()
        precondition(client.confirmed && lastWrite.count == 36)
        precondition(lastWrite[20..<28].allSatisfy { $0 == 255 })
        precondition(lastWrite[28] == 1 && lastWrite[29...].allSatisfy { $0 == 0 })
        reject = true
        edit.fixed = false
        client.save(edit)
        try await wait()
        precondition(client.conflict && !client.confirmed)
        client.disconnected()
        legacy = true
        client.load()
        precondition(!client.busy && client.issue != nil && client.order == nil)
        print("Activity order smoke passed")
    }
}
