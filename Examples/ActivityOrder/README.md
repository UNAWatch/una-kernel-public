# Activity order

On the watch, open **Settings → Activity order**. Usage sorting is on by default. Choose **Reorder**, highlight an activity and press R1. Move it with L1/L2. R1 saves a changed order and R2 cancels the move. A saved move switches to custom order. Turning usage sorting back on preserves the custom sequence. Turning it off again restores that sequence, or freezes the displayed order if no custom sequence exists.

The picker keeps its rows through activity launches and Back. Usage scores still change. Home applies the latest list before the next visit. A phone edit also waits for Home if the normal picker is already open. The watch editor has priority while it is open.

## Companion example

The screenshots show the GBC Una SwiftUI screen in the iOS simulator with sample FTS responses. They illustrate two saved states. Dragging a row selects Custom. Selecting Most used and saving resumes automatic ranking.

<img src="most-used.png" width="300" alt="GBC Una in Most used mode, with Run first"> <img src="custom.png" width="300" alt="GBC Una in Custom mode, with Bike first">

## AO1 over the existing File Transfer Service

Use the bonded, encrypted [UNA FTS connection](https://www.developers.unawatch.com/latest/BLE-File-Transfer-Service.html). Serialize with other transfers. No new GATT characteristic is needed. Always write a fresh file from offset zero. The protocol uses bounded binary records to keep allocation and parsing small.

1. Read `/Apps/order.cap`. Require the three ASCII bytes `AO1`. A missing marker on older firmware disables the editor. The marker alone is only a hint because files can survive firmware rollback.
2. Write a read request to `/Apps/order.req`. Read `/Apps/order.rsp` after the final FTS acknowledgement. Poll with a bounded timeout on a missing file or a different nonce. Require a fresh, successful read before enabling writes.
3. Submit a change using the last successful response nonce as its base. Require a matching success reply, then read back with another fresh nonce. Compare the mode and list. A transfer acknowledgement only confirms file delivery.
4. After a disconnect, lost acknowledgement or conflict, read again before editing. A successful change consumes its base. Never blindly toggle, replay a stale edit, or transfer a draft to another device. A new read supersedes a previous editor's base. Only a completed BLE write triggers processing. Stored requests are ignored at boot.

### Byte layout

All integers use little-endian encoding. The common header contains `AO1` at offsets 0–2, one code byte at 3 and a fresh opaque 8-byte request nonce at 4–11. The response echoes this nonce.

| Request code | Bytes after header |
| --- | --- |
| 0 read | None |
| 1 most used | 8-byte base nonce |
| 2 custom | 8-byte base nonce, optionally followed by one uint64 app ID per activity in desired order |

Custom without IDs restores the last saved order, or freezes the current order on first use. A supplied list must be an exact permutation. At most 100 entries fit the watch wheel. The backend derives names from installed apps, preserves counters and rejects ambiguous names or IDs.

A successful response has code 0, one byte each for custom mode and saved-order availability (0 or 1), then 24-byte rows until EOF. Each row contains an 8-byte app ID and a 16-byte UTF-8 watch name padded with zeros. A full list is at most 2,414 bytes. Error responses contain only the header and a status of 1 (stale), 2 (invalid), 3 (save failed) or 4 (watch editor busy). Malformed headers, a full queue or I/O failures can time out. Refresh before retrying.

### Integration and tests

The Swift example includes the editor and a stop-and-wait transport client. Set watchID to the paired peripheral identifier before each operation. Drafts stay in memory and are only restored on a matching watch and snapshot. Provide the paired peripheral's maximum write length, an availability check and a transmit closure. Route raw FTS notifications to `receive` while busy. Call `stop` on transport timeout and `disconnected` on disconnect or watch change. The Kotlin codec uses Long for the exact 64-bit ID bit pattern. The examples are independent of the firmware build.

On macOS run `swiftc ActivityOrderClient.swift ActivityOrderSmoke.swift -o /tmp/order-smoke && /tmp/order-smoke` from the example directory. The firmware tests are in `Tests/Host/kernel/ActivityOrder_test.cpp`.

On hardware verify both directions, a reboot, an interrupted save, a concurrent watch edit, multiple launches within one visit and reopening from Home. Check unsupported firmware and confirm normal FIT transfers still work.
