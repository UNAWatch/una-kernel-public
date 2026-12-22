package com.gobikecamping.mobile.archive

import java.nio.ByteBuffer
import java.nio.ByteOrder
import org.junit.Assert.*
import org.junit.Test

class ActivityOrderTest {
    @Test fun requestsUseExplicitModesAndFullWidthIds() {
        val read = OrderWire.request()
        assertEquals(12, read.size)
        val save = OrderWire.request(OrderWire.nonce(read), true, listOf(-1L, 2L))
        val data = ByteBuffer.wrap(save).order(ByteOrder.LITTLE_ENDIAN)
        assertEquals(36, data.capacity())
        assertEquals(2, data.get(3).toInt())
        assertEquals(OrderWire.nonce(read), data.getLong(12))
        assertEquals(-1L, data.getLong(20))
        assertEquals(2L, data.getLong(28))
        assertEquals(1, OrderWire.request(123, false)[3].toInt())
    }
    @Test fun readsBoundedNamesAndRejectsMalformedLists() {
        val reply = ByteBuffer.allocate(62).order(ByteOrder.LITTLE_ENDIAN)
        reply.put(OrderWire.request()).put(1).put(1).putLong(-1L).put("Bike".toByteArray())
        reply.position(38)
        reply.putLong(1L).put("Walk".toByteArray())
        assertEquals(WatchOrder(true, true, listOf(WatchActivity(-1L,"Bike"), WatchActivity(1L,"Walk"))),
            OrderWire.decode(reply.array()))
        assertNull(OrderWire.decode(reply.array().copyOf(60)))
        reply.putLong(38, -1L)
        assertNull(OrderWire.decode(reply.array()))
    }
}
