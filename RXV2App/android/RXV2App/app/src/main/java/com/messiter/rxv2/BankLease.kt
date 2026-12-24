// LockDownRadioControl — RXV2App (Android)  ::  BankLease.kt
//
// WHO HAS THE FLIGHT CONTROLLER'S BANKS (23 Dec 2026).
//
// A dongle user wrote: PIDs "written and verified", and after a reconnect
// numbers that were neither the old ones nor the new. The cause was ours. The
// automatic backup walks the flight controller through all its banks after
// every connection; it waited for the pages to be quiet BEFORE it began, and
// never looked again. A page that read or saved in the middle of the walk got
// whichever bank the walk had reached - read back the same, and "verified".
//
// So the banks have ONE holder at a time. The backup, the restore and the
// sending of offline edits TAKE them. A page's request that reads, writes or
// asks about the banks then WAITS: it is not sent at all until the banks are
// given back, and they are given back only when the flight controller is on
// its own banks again. A backup only reads: it gives them back at once when
// somebody waits. A restore and the edits write: they finish first.
//
// iPhone: BankLease.swift, the same rules, the same names. There everything
// passes the main thread; here pages and walks have threads of their own, so
// one lock stands round every look-and-step. What waited runs outside it.
// No Android in this file: the unit test (BankLeaseTest) runs it on the Mac.

package com.messiter.rxv2

object BankLease {
    private val lock = Any()
    private var taken = false
    /** Who has them ("backup", "restore", "edits"; "" = nobody): a page that waits says so. */
    @Volatile var holder = ""; private set
    private var giving = false                       // giveBack is handing on: nobody new slips in front of those who waited
    private val waiting = ArrayDeque<() -> Unit>()

    /** When a page last asked anything about the banks (ms; 0 = not yet). */
    private var lastPageMs = 0L

    /** How many settings have been changed since this connection began, by a
     *  page or by the app itself (a restore, offline edits). The automatic copy
     *  holds the settings as they were BEFORE the session's changes: after the
     *  first it can no longer be taken, and the one from the last connection
     *  stays. A backup the pilot asked for ends when something is changed
     *  under it. */
    private var changes = 0
    val writes: Int get() = synchronized(lock) { changes }
    /** The app itself changes something. */
    fun appWrites() = synchronized(lock) { changes++; Unit }

    val isTaken: Boolean get() = synchronized(lock) { taken }

    /** Somebody waits for the banks. */
    val wanted: Boolean get() = synchronized(lock) { waiting.isNotEmpty() }

    /** A new connection: nothing has been changed in it yet. */
    fun connected() = synchronized(lock) { changes = 0 }

    /** Which requests must not meet a walk through the banks: all that ask or
     *  say anything about the flight controller's settings, and every change
     *  (some restart the flight controller or the receiver: with the walk's bank
     *  as the boot bank, or with nobody left to put it back). */
    fun concerns(path: String, method: String): Boolean =
        path == "/api/msp" || path == "/api/banks.json" || path.startsWith("/api/cli") ||
        (method.uppercase() != "GET" && path != "/api/time")
    /** ... and which of them change a setting (a bank select, 210, does not; nor do the reads whose index rides in data=). */
    fun changes(path: String, fn: Int, hasData: Boolean, indexedReads: Set<Int>): Boolean =
        path.startsWith("/api/cli") || path.startsWith("/api/fc/telemetry") ||
        (path == "/api/msp" && hasData && fn != 210 && fn !in indexedReads)

    /** The pages (and the app's own writes) have asked nothing about the banks for ten seconds. */
    fun quiet(now: Long): Boolean = synchronized(lock) { now - lastPageMs > 10_000 }

    /** The app itself is at work on the flight controller: the next backup waits a moment behind it. */
    fun stamp(now: Long) = synchronized(lock) { lastPageMs = now }

    /** Take the banks now, if they are free. */
    fun take(who: String): Boolean = synchronized(lock) { if (taken || giving) false else { taken = true; holder = who; true } }

    /** The backup's way in, the look at the pages and the step in one: only
     *  after ten quiet seconds. */
    fun takeIfQuiet(now: Long, who: String): Boolean = synchronized(lock) {
        if (now - lastPageMs <= 10_000) false else take(who)
    }

    /** Take the banks as soon as they are free, then go on. */
    fun takeWhenFree(who: String, go: () -> Unit) {
        val now = synchronized(lock) { if (take(who)) true else { waiting.addLast { synchronized(lock) { taken = true; holder = who }; go() }; false } }
        if (now) go()
    }

    /** A page's request that concerns the banks (above). false = they are free:
     *  send it. true = they are away: `go` runs when they are back.
     *  write = it changes a setting. */
    fun pageWaits(now: Long, write: Boolean, go: () -> Unit): Boolean = synchronized(lock) {
        lastPageMs = now
        if (write) changes++
        if (!taken && !giving) false else { waiting.addLast(go); true }
    }

    /** The flight controller is on its own banks again. Those who waited go
     *  on in their order; if one of them takes the banks, the rest wait on. */
    fun giveBack() {
        synchronized(lock) { taken = false; holder = ""; giving = true }
        while (true) {
            val next = synchronized(lock) {
                if (taken || waiting.isEmpty()) { giving = false; null } else waiting.removeFirst()
            } ?: return
            next()
        }
    }
}

/** WHERE the banks are while the app itself walks them, and where they BELONG.
 *  Every step of a backup and of a restore goes through here. (iPhone: BankWalk
 *  in BankLease.swift, the same.) */
class BankWalk private constructor(
    private val ask: () -> Pair<Int, Int>?,      // MSP 101: where the flight controller is (PID bank, rates bank)
    private val choose: (Int, Pair<Int, Int>) -> Int,   // MSP 210 (the bank, and where home is: the board is told with every step) -> the board's answer, 200 = done
    now: Pair<Int, Int>) {
    private var cur = now                        // where this walk has put it
    private var seen = now                       // where it last said it was
    private var surePid = true; private var sureRate = true   // the last choice was answered
    var home = now; private set                  // where it belongs: where it was - or where the model's own switch has moved it since
    var stepped = false; private set             // a bank was chosen: before that nothing has been moved, and nothing need be said

    companion object {
        /** null = the flight controller does not say where it is: not one step without knowing the way back. */
        fun begin(ask: () -> Pair<Int, Int>?, choose: (Int, Pair<Int, Int>) -> Int): BankWalk? =
            (ask() ?: ask())?.let { BankWalk(ask, choose, it) }
        /** What every request of a walk carries: &walk=1 = the app's own walk,
         *  &home= where the banks belong (PID bank, rates bank). A receiver
         *  from 0.9.932 on puts them back there; older boards ignore both. */
        fun mark(home: Pair<Int, Int>): String = "&walk=1&home=%02X%02X".format(home.first, home.second)
        /** ... and the request for a bank. */
        fun path(b: Int, home: Pair<Int, Int>): String = "/api/msp?fn=210&data=%02X".format(b) + mark(home)
        /** What the pilot must know when goHome() did not succeed. */
        const val WARNING = "Before you fly, move your bank switch once, or switch the model off and on"
        /** ... and when the transmitter came on in the middle: the banks went
         *  back, but a switch that had been moved to the very bank the walk
         *  stood on cannot be told from the walk itself. */
        fun warningTx(what: String) = "The transmitter came on during the $what. $WARNING_ONCE"
        const val WARNING_ONCE = "Before you fly, move your bank switch once"
    }

    /** Choose a bank. Nothing is sent when the flight controller is on it
     *  already: every choice makes it write its flash, a brief twitch of the
     *  swash. false = it is not there, or nobody knows. */
    fun goPid(b: Int): Boolean {
        if (cur.first == b && surePid) return true
        val code = choose(b, home)
        if (notDone(code)) return false
        cur = Pair(b, cur.second); stepped = true; surePid = code == 200
        return surePid
    }
    fun goRate(b: Int): Boolean {
        if (cur.second == b && sureRate) return true
        val code = choose(0x80 or b, home)
        if (notDone(code)) return false
        cur = Pair(cur.first, b); stepped = true; sureRate = code == 200
        return sureRate
    }
    /** 400 to 503: the board did not send it (its transmitter has come on, the
     *  model is armed), or the flight controller would not have it. It stands
     *  where it stood, and the bank it is found on next is the switch's word,
     *  even if it is this very one. Anything else (504, or silence): done or
     *  not, nobody knows. */
    private fun notDone(code: Int) = code in 400..503

    /** Where is it now? Not where this walk put it: the model's own switch has
     *  moved it (a dongle cannot see that transmitter) - there is where it
     *  belongs from now on. Only behind a choice without an answer it may
     *  simply stand where it was before. null = no answer (or armed: then it
     *  says yes to a choice and does not do it):
     *  nobody knows where it is, the next bank is chosen afresh (the board puts
     *  the banks back when it hears nothing for a while: a restore wrote a
     *  block into the bank he flies, 23 Dec 2026). */
    fun look(): Pair<Int, Int>? {
        val now = ask() ?: ask()
        if (now == null) { surePid = false; sureRate = false; return null }
        if (now.first != cur.first && (surePid || now.first != seen.first)) home = Pair(now.first, home.second)
        if (now.second != cur.second && (sureRate || now.second != seen.second)) home = Pair(home.first, now.second)
        cur = now; seen = now; surePid = true; sureRate = true
        return now
    }

    /** Back where it belongs - always, and LOOKED at. settleMs: the transmitter
     *  has just come on. Rotorflight applies its bank switch only when it MOVES:
     *  with the switch where it was, the flight controller would stay on the
     *  walk's bank, into the air. So the switch may speak first, then the banks
     *  are put back all the same. false = it could not be done, or not be seen. */
    fun goHome(settleMs: Long = 0): Boolean {
        if (settleMs > 0) Thread.sleep(settleMs)
        for (turn in 1..3) {
            val now = look() ?: return false
            if (now == home) return true
            // (A yes is not believed here: a flight controller that says it and
            // does not do it must be noticed, not taken for the switch's word.)
            if (now.first != home.first) { goPid(home.first); surePid = false }
            if (now.second != home.second) { goRate(home.second); sureRate = false }
        }
        return look() == home
    }
}

/** HAS THE TRANSMITTER BEEN ON since this walk last looked? "Is it on now" is
 *  not enough: one that was on for a second between two looks has taken the
 *  banks out of the board's care, and may have moved the bank switch. The board
 *  counts every packet it hears: a count that has moved on says it, whatever a
 *  phone's clock does (a phone falls asleep in the middle of a backup).
 *  (iPhone: TxWatch in BankLease.swift, the same.) */
class TxWatch {
    private var count = -1L                      // the board's count at the last look (-1 = none yet)
    /** Out of the board's state.json: rf.last_pkt_ms (an AGE, -1 = never) and rf.packets.
     *  true = heard in the last three seconds, or since the last look. */
    fun heard(ageMs: Long, packets: Long): Boolean {
        val before = count
        count = packets
        return ageMs in 0 until 3000 || (before >= 0 && before != packets)
    }
}
