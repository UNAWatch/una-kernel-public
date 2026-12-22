import SwiftUI

struct ActivityOrderView: View {
    @ObservedObject var client: ActivityOrderClient
    @State private var draft: WatchOrder?

    private var changed: Bool { draft != nil && draft != client.order }

    var body: some View {
        List {
            if let issue = client.issue {
                Section {
                    Text(issue).foregroundStyle(.secondary)
                    Button("Reload from watch") { client.load() }
                }
            }
            if let value = draft ?? client.order {
                Section {
                    Picker("Order", selection: Binding(get: { value.fixed }, set: { fixed in
                        guard fixed != value.fixed else { return }
                        var next = client.order ?? value
                        next.fixed = fixed
                        client.remember(next)
                        draft = next
                    })) {
                        Text("Most used").tag(false)
                        Text("Custom").tag(true)
                    }
                    .pickerStyle(.segmented)
                    .listRowBackground(Color.clear)
                    .listRowInsets(EdgeInsets())
                } footer: {
                    Text(explanation(value))
                }
                Section {
                    ForEach(value.activities) { activity in
                        HStack(spacing: 14) {
                            Image(systemName: icon(activity.name))
                                .font(.title3.weight(.medium))
                                .foregroundStyle(Color(red: 0.86, green: 0.27, blue: 0.10))
                                .frame(width: 26)
                                .accessibilityHidden(true)
                            Text(activity.name)
                        }
                        .frame(minHeight: 36)
                        .accessibilityElement(children: .combine)
                        .accessibilityAdjustableAction { direction in
                            guard let i = value.activities.firstIndex(of: activity) else { return }
                            if direction == .increment && i > 0 { move([i], i-1) }
                            if direction == .decrement && i+1 < value.activities.count { move([i], i+2) }
                        }
                    }
                    .onMove(perform: move)
                } header: {
                    Text("Watch activities")
                } footer: {
                    if client.busy {
                        HStack { ProgressView(); Text("Checking watch order…") }
                    } else if client.confirmed && !changed && client.issue == nil {
                        Label("Saved on your watch", systemImage: "checkmark.circle.fill").foregroundStyle(.green)
                    } else {
                        Text("Drag a row to set a custom order. Changes appear the next time you open Activities from the watch face.")
                    }
                }
                if changed {
                    Section {
                        Button("Discard changes") {
                            if let order = client.order { client.remember(order) }
                            draft = client.order
                        }
                    }
                }
            } else if client.busy {
                ProgressView("Reading activities…")
            }
        }
        .environment(\.editMode, .constant(.active))
        .disabled(client.busy)
        .navigationTitle("Activity order")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar {
            ToolbarItem(placement: .confirmationAction) {
                Button("Save") { if let draft { client.save(draft) } }
                    .disabled(!changed || client.busy || client.conflict || client.order == nil)
            }
        }
        .onAppear { client.load() }
        .onChange(of: client.busy) { _, busy in
            if !busy && client.order != nil { draft = client.restoredDraft ?? client.order }
        }
        .onChange(of: client.order == nil) { _, empty in if empty { draft = nil } }
    }

    private func move(_ from: IndexSet, _ to: Int) {
        guard var next = draft ?? client.order else { return }
        let previous = next.activities
        next.activities.move(fromOffsets: from, toOffset: to)
        guard previous != next.activities else { return }
        next.fixed = true
        client.remember(next, reordered: true)
        draft = next
    }

    private func explanation(_ value: WatchOrder) -> String {
        if !value.fixed { return "Your watch puts the activities you use most at the top." }
        if value.hasSavedOrder && client.order?.fixed == false && !client.sendsRows(value) {
            return "Save to restore your previous custom order on the watch."
        }
        return "Activities stay in the order you choose, even when you use others more often."
    }

    private func icon(_ name: String) -> String {
        switch name.lowercased() {
        case "run", "running": "figure.run"
        case "track run", "trackrun": "stopwatch"
        case "bike", "cycling": "bicycle"
        case "walk", "walking": "figure.walk"
        case "hike", "hiking": "figure.hiking"
        case "treadmill": "figure.run.treadmill"
        default: "figure.mixed.cardio"
        }
    }
}
