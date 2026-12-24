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
    /// Who has them ("backup", "restore", "edits"; "" = nobody): a page that waits says so.
    private(set) static var holder = ""
    private static var waiting: [() -> Void] = []

    /// Somebody waits for the banks.
    static var wanted: Bool { !waiting.isEmpty }

    /// Take the banks now, if they are free.
    static func take(_ who: String) -> Bool {
        dispatchPrecondition(condition: .onQueue(.main))
        guard !taken else { return false }
        taken = true; holder = who
        return true
    }

    /// Take the banks as soon as they are free, then go on.
    static func takeWhenFree(_ who: String, _ go: @escaping () -> Void) {
        dispatchPrecondition(condition: .onQueue(.main))
        if take(who) { go() } else { waiting.append { _ = take(who); go() } }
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
        taken = false; holder = ""
        var queue = waiting
        waiting = []
        while !queue.isEmpty {
            if taken { waiting = queue + waiting; return }
            queue.removeFirst()()
        }
    }
}

/// WHERE the banks are while the app itself walks them, and where they BELONG.
/// Every step of a backup and of a restore goes through here. (Android: BankWalk
/// in BankLease.kt, the same.)
final class BankWalk {
    typealias Banks = (pid: Int, rate: Int)
    private let ask: () -> Banks?         // MSP 101: where the flight controller is
    private let choose: (Int, Banks) -> Int      // MSP 210 (the bank, and where home is: the board is told with every step) -> the board's answer, 200 = done
    private var cur: Banks                // where this walk has put it
    private var seen: Banks               // where it last said it was
    private var surePid = true, sureRate = true   // the last choice was answered
    private(set) var home: Banks          // where it belongs: where it was - or where the model's own switch has moved it since
    private(set) var stepped = false      // a bank was chosen: before that nothing has been moved, and nothing need be said

    /// nil = the flight controller does not say where it is: not one step without knowing the way back.
    init?(ask: @escaping () -> Banks?, choose: @escaping (Int, Banks) -> Int) {
        guard let now = ask() ?? ask() else { return nil }
        self.ask = ask; self.choose = choose
        cur = now; seen = now; home = now
    }

    /// What every request of a walk carries: &walk=1 = the app's own walk,
    /// &home= where the banks belong (PID bank, rates bank). A receiver from
    /// 0.9.932 on puts them back there; older boards ignore both.
    static func mark(_ home: Banks) -> String { "&walk=1&home=" + String(format: "%02X%02X", home.pid, home.rate) }
    /// ... and the request for a bank.
    static func path(_ b: Int, home: Banks) -> String { "/api/msp?fn=210&data=" + String(format: "%02X", b) + mark(home) }

    /// Choose a bank. Nothing is sent when the flight controller is on it
    /// already: every choice makes it write its flash, a brief twitch of the
    /// swash. false = it is not there, or nobody knows.
    func go(pid b: Int) -> Bool {
        if cur.pid == b && surePid { return true }
        let code = choose(b, home)
        if Self.notDone(code) { return false }
        cur.pid = b; stepped = true; surePid = code == 200
        return surePid
    }
    func go(rate b: Int) -> Bool {
        if cur.rate == b && sureRate { return true }
        let code = choose(0x80 | b, home)
        if Self.notDone(code) { return false }
        cur.rate = b; stepped = true; sureRate = code == 200
        return sureRate
    }
    /// 400 to 503: the board did not send it (its transmitter has come on, the
    /// model is armed), or the flight controller would not have it. It stands
    /// where it stood, and the bank it is found on next is the switch's word,
    /// even if it is this very one. Anything else (504, or silence): done or
    /// not, nobody knows.
    private static func notDone(_ code: Int) -> Bool { (400...503).contains(code) }

    /// Where is it now? Not where this walk put it: the model's own switch has
    /// moved it (a dongle cannot see that transmitter) - there is where it
    /// belongs from now on. Only behind a choice without an answer it may
    /// simply stand where it was before. nil = no answer (or armed: then it
    /// says yes to a choice and does not do it):
    /// nobody knows where it is, the next bank is chosen afresh (the board puts
    /// the banks back when it hears nothing for a while: a restore wrote a
    /// block into the bank he flies, 23 Dec 2026).
    func look() -> Banks? {
        guard let now = ask() ?? ask() else { surePid = false; sureRate = false; return nil }
        if now.pid != cur.pid && (surePid || now.pid != seen.pid) { home.pid = now.pid }
        if now.rate != cur.rate && (sureRate || now.rate != seen.rate) { home.rate = now.rate }
        cur = now; seen = now; surePid = true; sureRate = true
        return now
    }

    /// Back where it belongs - always, and LOOKED at. settle: the transmitter
    /// has just come on. Rotorflight applies its bank switch only when it MOVES:
    /// with the switch where it was, the flight controller would stay on the
    /// walk's bank, into the air. So the switch may speak first, then the banks
    /// are put back all the same. false = it could not be done, or not be seen.
    func goHome(settle: TimeInterval = 0) -> Bool {
        if settle > 0 { Thread.sleep(forTimeInterval: settle) }
        for _ in 1...3 {
            guard let now = look() else { return false }
            if now == home { return true }
            // (A yes is not believed here: a flight controller that says it and
            // does not do it must be noticed, not taken for the switch's word.)
            if now.pid != home.pid { _ = go(pid: home.pid); surePid = false }
            if now.rate != home.rate { _ = go(rate: home.rate); sureRate = false }
        }
        return look().map { $0 == home } ?? false
    }

    /// What the pilot must know when that did not succeed.
    static let warning = "Before you fly, move your bank switch once, or switch the model off and on"
    /// ... and when the transmitter came on in the middle: the banks went back,
    /// but a switch that had been moved to the very bank the walk stood on
    /// cannot be told from the walk itself.
    static func warningTx(_ what: String) -> String { "The transmitter came on during the \(what). " + warningOnce }
    static let warningOnce = "Before you fly, move your bank switch once"
}

/// HAS THE TRANSMITTER BEEN ON since this walk last looked? "Is it on now" is
/// not enough: one that was on for a second between two looks has taken the
/// banks out of the board's care, and may have moved the bank switch. The board
/// counts every packet it hears: a count that has moved on says it, whatever a
/// phone's clock does (a phone falls asleep in the middle of a backup).
struct TxWatch {
    private var count: Int64? = nil       // the board's count at the last look
    /// state = the board's state.json. true = heard in the last three seconds, or since the last look.
    mutating func heard(_ state: [String: Any]) -> Bool {
        let rf = state["rf"] as? [String: Any]
        let n = (rf?["packets"] as? NSNumber)?.int64Value ?? 0, age = (rf?["last_pkt_ms"] as? NSNumber)?.int64Value ?? -1   // (an AGE: -1 = never)
        let before = count
        count = n
        return (age >= 0 && age < 3000) || (before != nil && before != n)
    }
}
