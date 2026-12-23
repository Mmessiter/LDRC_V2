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
    private var giving = false                       // giveBack is handing on: nobody new slips in front of those who waited
    private val waiting = ArrayDeque<() -> Unit>()

    /** When a page last asked anything about the banks (ms; 0 = not yet). */
    private var lastPageMs = 0L

    /** A page has changed a setting since this connection began. The automatic
     *  copy holds the settings as they were BEFORE the session's changes: it
     *  can no longer be taken, and the one from the last connection stays. */
    private var wrote = false
    val pageWrote: Boolean get() = synchronized(lock) { wrote }

    val isTaken: Boolean get() = synchronized(lock) { taken }

    /** Somebody waits for the banks. */
    val wanted: Boolean get() = synchronized(lock) { waiting.isNotEmpty() }

    /** A new connection: nothing has been changed in it yet. */
    fun connected() = synchronized(lock) { wrote = false }

    /** The pages (and the app's own writes) have asked nothing about the banks for ten seconds. */
    fun quiet(now: Long): Boolean = synchronized(lock) { now - lastPageMs > 10_000 }

    /** The app itself is at work on the flight controller: the next backup waits a moment behind it. */
    fun stamp(now: Long) = synchronized(lock) { lastPageMs = now }

    /** Take the banks now, if they are free. */
    fun take(): Boolean = synchronized(lock) { if (taken || giving) false else { taken = true; true } }

    /** The backup's way in, the look at the pages and the step in one: only
     *  after ten quiet seconds. ownWord = the pilot tapped "Back up"; without
     *  it nothing is taken once a page has changed a setting. */
    fun takeIfQuiet(now: Long, ownWord: Boolean): Boolean = synchronized(lock) {
        if ((wrote && !ownWord) || now - lastPageMs <= 10_000) false else take()
    }

    /** Take the banks as soon as they are free, then go on. */
    fun takeWhenFree(go: () -> Unit) {
        val now = synchronized(lock) { if (take()) true else { waiting.addLast { synchronized(lock) { taken = true }; go() }; false } }
        if (now) go()
    }

    /** A page asks something about the banks (/api/msp, /api/banks.json).
     *  false = they are free: send it. true = they are away: `go` runs when
     *  they are back. fn / write: which MSP call, and whether it changes a
     *  setting (a bank select, 210, does not). */
    fun pageWaits(now: Long, write: Boolean, go: () -> Unit): Boolean = synchronized(lock) {
        lastPageMs = now
        if (write) wrote = true
        if (!taken && !giving) false else { waiting.addLast(go); true }
    }

    /** The flight controller is on its own banks again. Those who waited go
     *  on in their order; if one of them takes the banks, the rest wait on. */
    fun giveBack() {
        synchronized(lock) { taken = false; giving = true }
        while (true) {
            val next = synchronized(lock) {
                if (taken || waiting.isEmpty()) { giving = false; null } else waiting.removeFirst()
            } ?: return
            next()
        }
    }
}
