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
        assertTrue(BankLease.take("backup"))
        val order = ArrayList<Int>()
        for (i in 1..3) assertTrue(BankLease.pageWaits(now, false) { order.add(i) })
        assertTrue(BankLease.wanted); assertTrue(order.isEmpty())
        BankLease.giveBack()
        assertEquals(listOf(1, 2, 3), order); assertFalse(BankLease.wanted); assertFalse(BankLease.isTaken)
    }
    @Test fun theBackupWaitsForTenQuietSeconds() {
        BankLease.pageWaits(now, false) {}
        assertFalse(BankLease.takeIfQuiet(now + 9_999, "backup")); assertFalse(BankLease.takeIfQuiet(now + 10_000, "backup"))
        assertTrue(BankLease.takeIfQuiet(now + 10_001, "backup")); assertEquals("backup", BankLease.holder); assertFalse(BankLease.takeIfQuiet(now + 60_000, "restore")); assertEquals("backup", BankLease.holder)
        BankLease.giveBack(); assertEquals("", BankLease.holder)
    }
    @Test fun whatWasChangedIsCountedUntilTheNextConnection() {
        assertEquals(0, BankLease.writes); BankLease.pageWaits(now, true) {}; BankLease.pageWaits(now, false) {}; BankLease.appWrites()
        assertEquals(2, BankLease.writes); BankLease.connected(); assertEquals(0, BankLease.writes)
    }
    @Test fun whichRequestsConcernTheBanks() {
        for ((p, m) in listOf("/api/msp" to "GET", "/api/banks.json" to "GET", "/api/cli" to "GET", "/api/cli/leave" to "POST", "/api/fc/telemetry/speed" to "POST", "/api/firmware/install" to "POST", "/api/name" to "post", "/api/blackbox/check" to "POST")) assertTrue(p, BankLease.concerns(p, m))
        for ((p, m) in listOf("/api/state.json" to "GET", "/api/time" to "POST", "/api/flights.json" to "GET", "/api/blackbox/status" to "GET", "/" to "GET")) assertFalse(p, BankLease.concerns(p, m))
        val indexed = setOf(174, 154)
        assertTrue(BankLease.changes("/api/msp", 202, true, indexed)); assertTrue(BankLease.changes("/api/cli", -1, false, indexed)); assertTrue(BankLease.changes("/api/fc/telemetry/speed", -1, false, indexed))
        assertFalse(BankLease.changes("/api/msp", 210, true, indexed)); assertFalse(BankLease.changes("/api/msp", 174, true, indexed)); assertFalse(BankLease.changes("/api/msp", 112, false, indexed)); assertFalse(BankLease.changes("/api/name", -1, false, indexed))
    }
    // ---- BankWalk: where the banks are, and where they belong
    private class Fc(var pid: Int, var rate: Int) { var sent = ArrayList<Int>(); var deaf = 0; var loseReply = false; var stuck = false
        fun ask(): Pair<Int, Int>? = if (deaf > 0) { deaf--; null } else Pair(pid, rate)
        var told = Pair(-1, -1)
        fun choose(b: Int, home: Pair<Int, Int>): Boolean { sent.add(b); told = home; if (!stuck) { if (b >= 0x80) rate = b and 0x7f else pid = b }; return !loseReply } }
    @Test fun nothingIsSentWhenItIsThereAlready() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; assertTrue(w.goPid(2)); assertTrue(w.goRate(1)); assertTrue(f.sent.isEmpty()); assertTrue(w.goPid(4)); assertTrue(w.goPid(4)); assertEquals(listOf(4), f.sent); assertTrue(w.goRate(3)); assertEquals(listOf(4, 0x83), f.sent) }
    @Test fun noStepWithoutKnowingTheWayBack() { val f = Fc(2, 1); f.deaf = 1; assertTrue(BankWalk.begin(f::ask, f::choose) != null); f.deaf = 2; assertTrue(BankWalk.begin(f::ask, f::choose) == null); assertTrue(f.sent.isEmpty()) }
    @Test fun homeAgainWhateverWasWalked() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; for (b in 0..5) { w.goPid(b); w.look() }; for (r in 0..5) w.goRate(r); assertTrue(w.goHome()); assertEquals(Pair(2, 1), Pair(f.pid, f.rate)) }
    @Test fun theSwitchMovedMeanwhile() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(3); w.look(); w.goPid(4); f.pid = 0; assertEquals(Pair(0, 1), w.look()); w.goPid(5); w.look(); f.rate = 4; w.look(); assertTrue(w.goHome()); assertEquals(Pair(0, 4), Pair(f.pid, f.rate)); assertEquals("the board is told where home is now", Pair(0, 4), f.told) }
    @Test fun theBoardIsToldWhereHomeIs() { assertEquals("/api/msp?fn=210&data=83&walk=1&home=0102", BankWalk.path(0x83, Pair(1, 2))); val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(4); assertEquals(Pair(2, 1), f.told) }
    @Test fun aChoiceWithoutAnAnswerIsNoWordOfTheSwitchs() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(3); w.look(); f.loseReply = true; assertFalse(w.goPid(4)); assertEquals(4, w.look()!!.first); f.stuck = true; assertFalse(w.goPid(5)); assertEquals(4, w.look()!!.first); f.loseReply = false; f.stuck = false; assertTrue(w.goPid(5)); assertTrue(w.goHome()); assertEquals(2, f.pid) }
    @Test fun askedAgainAfterAChoiceWithoutAnAnswer() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; f.loseReply = true; assertFalse(w.goPid(4)); assertFalse(w.goPid(4)); assertEquals(listOf(4, 4), f.sent) }
    @Test fun saidWhenItCannotBePutBack() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(5); f.stuck = true; assertFalse(w.goHome()); f.stuck = false; f.deaf = 99; assertFalse(w.goHome()) }
    @Test fun aRestoreInTheQueueTakesThemAndTheRestWaitOn() {
        assertTrue(BankLease.take("backup"))
        val order = ArrayList<String>()
        BankLease.pageWaits(now, false) { order.add("page 1") }
        BankLease.takeWhenFree("restore") { order.add("restore") }
        BankLease.pageWaits(now, false) { order.add("page 2") }
        BankLease.giveBack()
        assertEquals(listOf("page 1", "restore"), order); assertTrue(BankLease.isTaken); assertTrue(BankLease.wanted)
        BankLease.giveBack()
        assertEquals(listOf("page 1", "restore", "page 2"), order); assertFalse(BankLease.isTaken)
    }
    @Test fun whoComesWhileTheyAreHandedOnIsNotLostAndDoesNotJumpTheQueue() {
        assertTrue(BankLease.take("backup"))
        val order = ArrayList<String>()
        BankLease.pageWaits(now, false) { order.add("first"); assertTrue(BankLease.pageWaits(now, false) { order.add("third") }); assertFalse(BankLease.take("backup")) }
        BankLease.pageWaits(now, false) { order.add("second") }
        BankLease.giveBack()
        assertEquals(listOf("first", "second", "third"), order); assertFalse(BankLease.isTaken); assertFalse(BankLease.wanted)
        assertTrue(BankLease.take("backup")); BankLease.giveBack()
    }
    /** Has the transmitter been on (TxWatch): by hand, then at random against the truth - looks at any moment, question and answer up to 1.4 s on their way. */
    @Test fun theTransmitterBetweenTwoLooks() {
        val w = TxWatch()
        assertFalse("never heard", w.heard(-1, 1000, 1200) || w.heard(-1, 10_000, 10_200)); assertTrue("it is on now", w.heard(0, 13_000, 13_200))
        assertTrue("on for a moment between two looks, off for four seconds", w.heard(3900, 18_000, 18_200)); assertFalse("... said once", w.heard(8900, 23_000, 23_200))
        val r = java.util.Random(7); var missed = 0; var falseAlarm = 0; var heardN = 0; var quietN = 0; fun ms(n: Int) = r.nextInt(n).toLong()
        repeat(3000) {
            val x = TxWatch(); var t = 1_000_000L; var last = if (r.nextBoolean()) t - ms(20_000) else -1_000_000_000L; var on = false; var prev: Long? = null
            repeat(12) {
                val asked = t; val seen = asked + ms(1400); val answered = seen + ms(1400)
                if (r.nextInt(4) == 0) on = true
                var heardIn = on
                if (on) last = seen else if (r.nextInt(5) == 0 && prev != null) { last = maxOf(last, prev!! + 1 + ms((seen - prev!!).toInt().coerceAtLeast(1))); heardIn = last <= seen; if (last > seen) last = seen }
                val h = x.heard(seen - last, asked, answered)
                if (heardIn && !h) missed++
                if (h && !heardIn && seen - last >= 3000 && (prev == null || last < prev!! - 3000)) falseAlarm++
                if (h) heardN++ else quietN++
                prev = seen; if (on && r.nextBoolean()) on = false
                t = answered + ms(9000)
            }
        }
        assertEquals("missed", 0, missed); assertEquals("false alarms", 0, falseAlarm); assertTrue("$heardN heard, $quietN not", heardN > 3000 && quietN > 3000)
    }
    /** Threads as in the app: a page on its own, a backup, a restore. Never two holders; nothing sent while the banks are away; nothing lost. */
    @Test fun atRandomWithThreads() {
        val holders = AtomicInteger(); val bad = AtomicInteger(); val sent = AtomicInteger(); val asked = AtomicInteger(); val walks = AtomicInteger()
        val end = System.nanoTime() + 3_000_000_000L
        val clock = java.util.concurrent.atomic.AtomicLong(now)
        val send = { if (holders.get() != 0) bad.incrementAndGet(); sent.incrementAndGet(); Unit }
        val page = thread { val r = java.util.Random(1); while (System.nanoTime() < end) { asked.incrementAndGet(); if (!BankLease.pageWaits(clock.get(), r.nextInt(9) == 0, send)) sent.incrementAndGet(); clock.addAndGet((r.nextInt(3) * 6000).toLong()); if (r.nextInt(4) == 0) Thread.sleep(0, 200_000) } }
        val backup = thread { while (System.nanoTime() < end) { if (BankLease.takeIfQuiet(clock.get() + 10_001, "backup")) { if (holders.incrementAndGet() != 1) bad.incrementAndGet(); walks.incrementAndGet(); val t = System.nanoTime(); while (!BankLease.wanted && System.nanoTime() - t < 300_000) Thread.yield(); if (holders.decrementAndGet() != 0) bad.incrementAndGet(); BankLease.giveBack() } } }
        val restore = thread { while (System.nanoTime() < end) { val l = CountDownLatch(1); BankLease.takeWhenFree("restore") { l.countDown() }; assertTrue(l.await(2, TimeUnit.SECONDS)); if (holders.incrementAndGet() != 1) bad.incrementAndGet(); Thread.sleep(0, 100_000); if (holders.decrementAndGet() != 0) bad.incrementAndGet(); BankLease.giveBack(); Thread.sleep(1) } }
        listOf(page, backup, restore).forEach { it.join(6000); assertFalse("a thread hangs", it.isAlive) }
        assertEquals("two holders, or a page's request sent while the banks were away", 0, bad.get())
        assertEquals("a page's request was lost", asked.get(), sent.get())
        assertTrue("walks: ${walks.get()}", walks.get() > 100)
    }
}
