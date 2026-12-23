// LockDownRadioControl — RXV2App  ::  BankLease.swift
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
// Main thread only. Every page request and every request of a walk passes
// there, so nothing can slip in between a look and a step.
// Android: BankLease.kt, the same rules, the same names.

import Foundation

enum BankLease {
    private(set) static var taken = false
    private static var waiting: [() -> Void] = []

    /// Somebody waits for the banks.
    static var wanted: Bool { !waiting.isEmpty }

    /// Take the banks now, if they are free.
    static func take() -> Bool {
        dispatchPrecondition(condition: .onQueue(.main))
        guard !taken else { return false }
        taken = true
        return true
    }

    /// Take the banks as soon as they are free, then go on.
    static func takeWhenFree(_ go: @escaping () -> Void) {
        dispatchPrecondition(condition: .onQueue(.main))
        if take() { go() } else { waiting.append { _ = take(); go() } }
    }

    /// A page's request. false = the banks are free: send it. true = they are
    /// away: `go` runs when they are back.
    static func pageWaits(_ go: @escaping () -> Void) -> Bool {
        dispatchPrecondition(condition: .onQueue(.main))
        guard taken else { return false }
        waiting.append(go)
        return true
    }

    /// The flight controller is on its own banks again. Those who waited go
    /// on in their order; if one of them takes the banks, the rest wait on.
    static func giveBack() {
        dispatchPrecondition(condition: .onQueue(.main))
        taken = false
        var queue = waiting
        waiting = []
        while !queue.isEmpty {
            if taken { waiting = queue + waiting; return }
            queue.removeFirst()()
        }
    }
}
