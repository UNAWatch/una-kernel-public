package com.gobikecamping.mobile.archive

import java.nio.ByteBuffer
import java.nio.ByteOrder
import java.util.UUID

data class WatchActivity(val id: Long, val name: String)
data class WatchOrder(val fixed: Boolean, val saved: Boolean, val rows: List<WatchActivity>)

internal object OrderWire {
    fun request(base: Long = 0, fixed: Boolean? = null, ids: List<Long> = emptyList()): ByteArray {
        val op = when (fixed) { null -> 0; false -> 1; true -> 2 }
        val buffer = ByteBuffer.allocate((if (fixed == null) 12 else 20) + 8 * ids.size)
            .order(ByteOrder.LITTLE_ENDIAN)
        buffer.put("AO1".toByteArray()).put(op.toByte()).putLong(UUID.randomUUID().mostSignificantBits)
        if (fixed != null) buffer.putLong(base)
        ids.forEach { buffer.putLong(it) }
        return buffer.array()
    }

    fun nonce(data: ByteArray) = ByteBuffer.wrap(data).order(ByteOrder.LITTLE_ENDIAN).getLong(4)

    fun decode(bytes: ByteArray): WatchOrder? {
        if (bytes.size !in 14..2414 || (bytes.size - 14) % 24 != 0 ||
            bytes.copyOfRange(0, 4).decodeToString() != "AO1\u0000" ||
            bytes[12].toInt() !in 0..1 || bytes[13].toInt() !in 0..1) return null
        val data = ByteBuffer.wrap(bytes).order(ByteOrder.LITTLE_ENDIAN)
        data.position(14)
        val rows = mutableListOf<WatchActivity>()
        while (data.hasRemaining()) {
            val id = data.long
            val name = ByteArray(16).also { data.get(it) }.decodeToString().substringBefore('\u0000')
            if (id == 0L || name.isBlank() || rows.any { it.id == id }) return null
            rows.add(WatchActivity(id, name))
        }
        return WatchOrder(bytes[12].toInt() == 1, bytes[13].toInt() == 1, rows)
    }
}
