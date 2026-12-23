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
    private let choose: (Int, Banks) -> Bool     // MSP 210 (the bank, and where home is: the board is told with every step): true = answered
    private var cur: Banks                // where this walk has put it
    private var seen: Banks               // where it last said it was
    private var surePid = true, sureRate = true   // the last choice was answered
    private(set) var home: Banks          // where it belongs: where it was - or where the model's own switch has moved it since

    /// nil = the flight controller does not say where it is: not one step without knowing the way back.
    init?(ask: @escaping () -> Banks?, choose: @escaping (Int, Banks) -> Bool) {
        guard let now = ask() ?? ask() else { return nil }
        self.ask = ask; self.choose = choose
        cur = now; seen = now; home = now
    }

    /// The request for a bank: &walk=1 = the app's own walk, &home= where it
    /// belongs (PID bank, rates bank). Receivers and dongles from 0.9.932 on
    /// put it back there when the walk is cut short; older ones ignore both.
    static func path(_ b: Int, home: Banks) -> String {
        "/api/msp?fn=210&data=" + String(format: "%02X", b) + "&walk=1&home=" + String(format: "%02X%02X", home.pid, home.rate)
    }

    /// Choose a bank. Nothing is sent when the flight controller is on it
    /// already: every choice makes it write its flash, a brief twitch of the
    /// swash. false = no answer: nobody knows where it is.
    func go(pid b: Int) -> Bool {
        if cur.pid == b && surePid { return true }
        cur.pid = b; surePid = choose(b, home)
        return surePid
    }
    func go(rate b: Int) -> Bool {
        if cur.rate == b && sureRate { return true }
        cur.rate = b; sureRate = choose(0x80 | b, home)
        return sureRate
    }

    /// Where is it now? Neither where this walk put it nor where it was before
    /// that: the model's own switch has moved it (a dongle cannot see that
    /// transmitter) - there is where it belongs from now on.
    func look() -> Banks? {
        guard let now = ask() ?? ask() else { return nil }
        if now.pid != cur.pid && now.pid != seen.pid { home.pid = now.pid }
        if now.rate != cur.rate && now.rate != seen.rate { home.rate = now.rate }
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
            if now.pid != home.pid { _ = go(pid: home.pid) }
            if now.rate != home.rate { _ = go(rate: home.rate) }
        }
        return look().map { $0 == home } ?? false
    }

    /// What the pilot must know when that did not succeed.
    static let warning = "Before you fly, move your bank switch once, or switch the model off and on"
    /// ... and when the transmitter came on in the middle: the banks went back,
    /// but a switch that had been moved to the very bank the walk stood on
    /// cannot be told from the walk itself.
    static let warningTx = "The transmitter came on during a backup. Before you fly, move your bank switch once"
}

/// HAS THE TRANSMITTER BEEN ON since this walk last looked? "Is it on now" is
/// not enough: one that was on for a second between two looks has taken the
/// banks out of the board's care, and may have moved the bank switch. The
/// board tells an AGE: how long ago it last heard the transmitter (-1 = never).
struct TxWatch {
    private var lookedAt: Date? = nil     // when the last answer came
    /// asked = when this question was sent. true = heard in the last three seconds, or since the last look.
    mutating func heard(ageMs: Int64, asked: Date, answered: Date = Date()) -> Bool {
        let since = lookedAt.map { max(0, asked.timeIntervalSince($0)) * 1000 } ?? 0
        lookedAt = answered
        return ageMs >= 0 && Double(ageMs) < 3000 + since
    }
    /// The age out of the board's state.json.
    static func age(_ state: [String: Any]) -> Int64 {
        ((state["rf"] as? [String: Any])?["last_pkt_ms"] as? NSNumber)?.int64Value ?? -1
    }
}
