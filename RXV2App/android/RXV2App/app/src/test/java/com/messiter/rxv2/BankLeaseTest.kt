// BankLease (23 Dec 2026): the flight controller's banks have one holder at a time. ./gradlew testDebugUnitTest
package com.messiter.rxv2

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Before
import org.junit.Test
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger
import kotlin.concurrent.thread

class BankLeaseTest {
    private var now = 1_000_000L
    @Before fun fresh() { BankLease.giveBack(); BankLease.connected(); now += 1_000_000 }

    @Test fun aPageGoesStraightThroughWhileTheBanksAreFree() {
        var ran = false
        assertFalse(BankLease.pageWaits(now, false) { ran = true })
        assertFalse(ran); assertFalse(BankLease.wanted)   // (its caller sends it)
    }
    @Test fun aPageWaitsWhileTheyAreAwayAndGoesOnInItsOrder() {
        assertTrue(BankLease.take())
        val order = ArrayList<Int>()
        for (i in 1..3) assertTrue(BankLease.pageWaits(now, false) { order.add(i) })
        assertTrue(BankLease.wanted); assertTrue(order.isEmpty())
        BankLease.giveBack()
        assertEquals(listOf(1, 2, 3), order); assertFalse(BankLease.wanted); assertFalse(BankLease.isTaken)
    }
    @Test fun theBackupWaitsForTenQuietSeconds() {
        BankLease.pageWaits(now, false) {}
        assertFalse(BankLease.takeIfQuiet(now + 9_999, true)); assertFalse(BankLease.takeIfQuiet(now + 10_000, true))
        assertTrue(BankLease.takeIfQuiet(now + 10_001, true)); assertFalse(BankLease.takeIfQuiet(now + 60_000, true))
        BankLease.giveBack()
    }
    @Test fun noAutomaticCopyBehindAChange() {
        BankLease.pageWaits(now, true) {}
        assertTrue(BankLease.pageWrote)
        assertFalse(BankLease.takeIfQuiet(now + 60_000, false))
        assertTrue(BankLease.takeIfQuiet(now + 60_000, true)); BankLease.giveBack()
        BankLease.connected(); assertFalse(BankLease.pageWrote)
        assertTrue(BankLease.takeIfQuiet(now + 60_000, false)); BankLease.giveBack()
    }
    @Test fun aRestoreInTheQueueTakesThemAndTheRestWaitOn() {
        assertTrue(BankLease.take())
        val order = ArrayList<String>()
        BankLease.pageWaits(now, false) { order.add("page 1") }
        BankLease.takeWhenFree { order.add("restore") }
        BankLease.pageWaits(now, false) { order.add("page 2") }
        BankLease.giveBack()
        assertEquals(listOf("page 1", "restore"), order); assertTrue(BankLease.isTaken); assertTrue(BankLease.wanted)
        BankLease.giveBack()
        assertEquals(listOf("page 1", "restore", "page 2"), order); assertFalse(BankLease.isTaken)
    }
    @Test fun whoComesWhileTheyAreHandedOnIsNotLostAndDoesNotJumpTheQueue() {
        assertTrue(BankLease.take())
        val order = ArrayList<String>()
        BankLease.pageWaits(now, false) { order.add("first"); assertTrue(BankLease.pageWaits(now, false) { order.add("third") }); assertFalse(BankLease.take()) }
        BankLease.pageWaits(now, false) { order.add("second") }
        BankLease.giveBack()
        assertEquals(listOf("first", "second", "third"), order); assertFalse(BankLease.isTaken); assertFalse(BankLease.wanted)
        assertTrue(BankLease.take()); BankLease.giveBack()
    }
    /** Threads as in the app: a page on its own, a backup, a restore. Never two holders; nothing sent while the banks are away; nothing lost. */
    @Test fun atRandomWithThreads() {
        val holders = AtomicInteger(); val bad = AtomicInteger(); val sent = AtomicInteger(); val asked = AtomicInteger(); val walks = AtomicInteger()
        val end = System.nanoTime() + 3_000_000_000L
        val clock = java.util.concurrent.atomic.AtomicLong(now)
        val send = { if (holders.get() != 0) bad.incrementAndGet(); sent.incrementAndGet(); Unit }
        val page = thread { val r = java.util.Random(1); while (System.nanoTime() < end) { asked.incrementAndGet(); if (!BankLease.pageWaits(clock.get(), r.nextInt(9) == 0, send)) sent.incrementAndGet(); clock.addAndGet((r.nextInt(3) * 6000).toLong()); if (r.nextInt(4) == 0) Thread.sleep(0, 200_000) } }
        val backup = thread { while (System.nanoTime() < end) { if (BankLease.takeIfQuiet(clock.get() + 10_001, true)) { if (holders.incrementAndGet() != 1) bad.incrementAndGet(); walks.incrementAndGet(); val t = System.nanoTime(); while (!BankLease.wanted && System.nanoTime() - t < 300_000) Thread.yield(); if (holders.decrementAndGet() != 0) bad.incrementAndGet(); BankLease.giveBack() } } }
        val restore = thread { while (System.nanoTime() < end) { val l = CountDownLatch(1); BankLease.takeWhenFree { l.countDown() }; assertTrue(l.await(2, TimeUnit.SECONDS)); if (holders.incrementAndGet() != 1) bad.incrementAndGet(); Thread.sleep(0, 100_000); if (holders.decrementAndGet() != 0) bad.incrementAndGet(); BankLease.giveBack(); Thread.sleep(1) } }
        listOf(page, backup, restore).forEach { it.join(6000); assertFalse("a thread hangs", it.isAlive) }
        assertEquals("two holders, or a page's request sent while the banks were away", 0, bad.get())
        assertEquals("a page's request was lost", asked.get(), sent.get())
        assertTrue("walks: ${walks.get()}", walks.get() > 100)
    }
}
