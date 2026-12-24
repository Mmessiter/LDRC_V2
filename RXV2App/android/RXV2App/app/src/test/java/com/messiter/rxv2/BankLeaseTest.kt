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
    private class Fc(var pid: Int, var rate: Int) { var sent = ArrayList<Int>(); var deaf = 0; var loseReply = false; var stuck = false; var refuse = 0
        fun ask(): Pair<Int, Int>? = if (deaf > 0) { deaf--; null } else Pair(pid, rate)
        var told = Pair(-1, -1)
        fun choose(b: Int, home: Pair<Int, Int>): Int { sent.add(b); told = home; if (refuse != 0) return refuse; if (!stuck) { if (b >= 0x80) rate = b and 0x7f else pid = b }; return if (loseReply) 504 else 200 } }
    @Test fun aStepTheBoardRefusesIsNoStep() { for (code in listOf(503, 409, 502)) { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(3); w.look(); f.refuse = code; assertFalse(w.goPid(5)); assertFalse(w.goRate(4)); f.pid = 5; f.rate = 4; w.look(); f.refuse = 0
        assertEquals("the switch moves to that very bank: its word", Pair(5, 4), w.home); assertTrue(w.goHome()); assertEquals(Pair(5, 4), Pair(f.pid, f.rate)) }
        val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; f.refuse = 503; assertFalse(w.goPid(5)); assertFalse(w.stepped); assertTrue(w.goHome()); f.refuse = 0; f.loseReply = true; assertFalse(w.goPid(5)); assertTrue("silence: it may have been done", w.stepped) }
    @Test fun nothingIsSentWhenItIsThereAlready() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; assertTrue(w.goPid(2)); assertTrue(w.goRate(1)); assertTrue(f.sent.isEmpty()); assertTrue(w.goPid(4)); assertTrue(w.goPid(4)); assertEquals(listOf(4), f.sent); assertTrue(w.goRate(3)); assertEquals(listOf(4, 0x83), f.sent) }
    @Test fun noStepWithoutKnowingTheWayBack() { val f = Fc(2, 1); f.deaf = 1; assertTrue(BankWalk.begin(f::ask, f::choose) != null); f.deaf = 2; assertTrue(BankWalk.begin(f::ask, f::choose) == null); assertTrue(f.sent.isEmpty()) }
    @Test fun homeAgainWhateverWasWalked() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; for (b in 0..5) { w.goPid(b); w.look() }; for (r in 0..5) w.goRate(r); assertTrue(w.goHome()); assertEquals(Pair(2, 1), Pair(f.pid, f.rate)) }
    @Test fun theSwitchMovedMeanwhile() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(3); w.look(); w.goPid(4); f.pid = 0; assertEquals(Pair(0, 1), w.look()); w.goPid(5); w.look(); f.rate = 4; w.look(); assertTrue(w.goHome()); assertEquals(Pair(0, 4), Pair(f.pid, f.rate)); assertEquals("the board is told where home is now", Pair(0, 4), f.told) }
    @Test fun onlyAWalkThatChoseABankHasSomethingToSay() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; assertTrue(w.goHome()); assertTrue(w.goPid(2)); assertFalse(w.stepped); w.goRate(3); assertTrue(w.stepped) }
    @Test fun theBoardIsToldWhereHomeIs() { assertEquals("/api/msp?fn=210&data=83&walk=1&home=0102", BankWalk.path(0x83, Pair(1, 2))); val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(4); assertEquals(Pair(2, 1), f.told) }
    @Test fun aChoiceWithoutAnAnswerIsNoWordOfTheSwitchs() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(3); w.look(); f.loseReply = true; assertFalse(w.goPid(4)); assertEquals(4, w.look()!!.first); f.stuck = true; assertFalse(w.goPid(5)); assertEquals(4, w.look()!!.first); f.loseReply = false; f.stuck = false; assertTrue(w.goPid(5)); assertTrue(w.goHome()); assertEquals(2, f.pid) }
    @Test fun askedAgainAfterAChoiceWithoutAnAnswer() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; f.loseReply = true; assertFalse(w.goPid(4)); assertFalse(w.goPid(4)); assertEquals(listOf(4, 4), f.sent) }
    @Test fun saidWhenItCannotBePutBack() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(5); f.stuck = true; assertFalse(w.goHome()); f.stuck = false
        val g = Fc(2, 1); val v = BankWalk.begin(g::ask, g::choose)!!; v.goRate(5); g.stuck = true; assertFalse("nor the rates bank", v.goHome())
        f.deaf = 99; assertFalse(w.goHome()) }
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
    /** Has the transmitter been on (TxWatch), by the board's own count of packets: by hand, then at random against the truth - looks at any moment, a phone asleep between them. */
    @Test fun theTransmitterBetweenTwoLooks() {
        val w = TxWatch()
        assertFalse("never heard", w.heard(-1, 0) || w.heard(-1, 0)); assertTrue("it is on now", w.heard(40, 200)); assertTrue("on for a moment between two looks", w.heard(3900, 260))
        assertFalse("... said once", w.heard(8900, 260)); assertTrue("one packet ten minutes ago, the phone asleep since", w.heard(600_000, 261))
        val a = TxWatch(); assertTrue("on at the very first look", a.heard(40, 500)); val b = TxWatch(); assertTrue("three seconds ...", b.heard(2900, 500)); assertFalse("... no more", b.heard(3100, 500))
        val v = TxWatch(); assertFalse("it was on before the walk", v.heard(5000, 777) || v.heard(9000, 777))
        val r = java.util.Random(7); var missed = 0; var falseAlarm = 0; var heardN = 0; var quietN = 0
        repeat(3000) {
            val x = TxWatch(); var n = r.nextInt(100_000).toLong(); var t = 0L; var last = if (r.nextBoolean()) -r.nextInt(20_000).toLong() else Long.MIN_VALUE; var prev: Long? = null
            repeat(12) {
                val seen = t; var heardIn = false
                if (prev != null && r.nextInt(4) == 0) { val a = prev!! + r.nextInt((seen - prev!!).toInt().coerceAtLeast(1)); val long = 5L + r.nextInt(3000); n += maxOf(1L, long / 5); last = minOf(seen, a + long); heardIn = true }
                val h = x.heard(if (last == Long.MIN_VALUE) -1 else seen - last, n)
                if (heardIn && !h) missed++
                if (h && !heardIn && seen - last >= 3000) falseAlarm++
                if (h) heardN++ else quietN++
                prev = seen; t = seen + if (r.nextInt(20) == 0) r.nextInt(900_000) else r.nextInt(9000)
            }
        }
        assertEquals("missed", 0, missed); assertEquals("false alarms", 0, falseAlarm); assertTrue("$heardN heard, $quietN not", heardN > 3000 && quietN > 3000)
    }
    /** The switch moves to the bank the walk stood on just before: the choice since then was answered, so it is the switch's word; without an answer it may simply not have been done. */
    @Test fun theSwitchMovesToTheBankBefore() { val f = Fc(0, 0); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(2); w.look(); w.goPid(3); f.pid = 2; w.look(); assertEquals(Pair(2, 0), w.home)
        w.goRate(2); w.look(); w.goRate(3); f.rate = 2; w.look(); assertEquals(Pair(2, 2), w.home)
        val g = Fc(0, 0); val v = BankWalk.begin(g::ask, g::choose)!!; v.goPid(2); v.look(); g.loseReply = true; g.stuck = true; v.goPid(3); v.look(); v.goRate(3); v.look(); assertEquals("nobody's word", Pair(0, 0), v.home) }
    /** An ARMED flight controller answers a choice of bank with yes and does not do it: for a walk it is as if it gave no answer. */
    @Test fun anArmedFlightControllerIsNoPlaceForAWalk() { val b = ByteArray(30); b[23] = 2; b[24] = 6; b[25] = 1; b[26] = 6; fun hex() = b.joinToString("") { "%02X".format(it) }
        assertEquals(Pair(2, 1), SessionCache.fcBanks(hex())); b[6] = 1; assertTrue(SessionCache.fcBanks(hex()) == null); b[6] = 4; assertEquals(Pair(2, 1), SessionCache.fcBanks(hex())) }
    /** No answer to the look behind a block, twice (28 s): the board has put the banks back meanwhile. The next block's bank is chosen again, though it is "the same one". */
    @Test fun aLookWithoutAnAnswerAndTheBankIsChosenAfresh() { val f = Fc(0, 0); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(1); w.look(); f.deaf = 2; assertTrue(w.look() == null); f.pid = 0; f.sent.clear(); assertTrue(w.goPid(1)); assertEquals(listOf(1), f.sent); assertEquals(1, f.pid)
        w.goRate(3); w.look(); f.deaf = 2; w.look(); f.rate = 0; f.sent.clear(); assertTrue(w.goRate(3)); assertEquals(listOf(0x83), f.sent); assertEquals(3, f.rate) }
    @Test fun aRatesBankSaysWhereHomeIsToo() { val f = Fc(2, 1); val w = BankWalk.begin(f::ask, f::choose)!!; w.goPid(4); w.look(); w.goRate(5); assertEquals("home, not where it stands", Pair(2, 1), f.told); assertEquals(listOf(4, 0x85), f.sent); assertEquals("&walk=1&home=0500", BankWalk.mark(Pair(5, 0))) }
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
