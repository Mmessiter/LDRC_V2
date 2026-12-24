// BankLease.swift on the Mac (23 Dec 2026): the flight controller's banks have one holder at a time, and a walk knows where they belong.
// dev/bank_test.sh. The Android twin: app/src/test/.../BankLeaseTest.kt - the same rules, the same names.
import Foundation
var checks = 0, fails = 0
func ok(_ c: Bool, _ what: String) { checks += 1; if !c { fails += 1; print("FAIL \(what)") } }
// ---- the lease
do {
    var ran: [String] = []
    ok(!BankLease.pageWaits { ran.append("x") } && ran.isEmpty && !BankLease.wanted, "the banks are free: a page's request goes straight out (its caller sends it)")
    ok(BankLease.take("backup") && BankLease.holder == "backup", "a backup takes them"); ok(!BankLease.take("restore") && BankLease.holder == "backup", "nobody else can")
    for i in 1...3 { ok(BankLease.pageWaits { ran.append("page \(i)") }, "a page's request waits") }
    ok(BankLease.wanted && ran.isEmpty, "... it is not sent, and the backup hears that somebody waits")
    BankLease.giveBack(); ok(ran == ["page 1", "page 2", "page 3"] && !BankLease.taken && !BankLease.wanted && BankLease.holder == "", "given back: they go on in their order")
    ran = []; _ = BankLease.take("backup"); _ = BankLease.pageWaits { ran.append("page 1") }; BankLease.takeWhenFree("restore") { ran.append("restore") }; _ = BankLease.pageWaits { ran.append("page 2") }
    BankLease.giveBack(); ok(ran == ["page 1", "restore"] && BankLease.taken && BankLease.holder == "restore" && BankLease.wanted, "a restore in the queue takes them, and the rest wait on")
    BankLease.giveBack(); ok(ran == ["page 1", "restore", "page 2"] && !BankLease.taken && !BankLease.wanted, "... until it has finished")
    ran = []; _ = BankLease.take("backup"); _ = BankLease.pageWaits { ran.append("first"); ok(!BankLease.pageWaits { }, "asked again out of the queue: the banks are free") }; BankLease.giveBack(); ok(ran == ["first"], "... nothing twice")
    var now = false; BankLease.takeWhenFree("edits") { now = true }; ok(now && BankLease.holder == "edits", "free: taken at once"); BankLease.giveBack()
}
// ---- the walk
final class Fc {
    var pid: Int, rate: Int, sent: [Int] = [], deaf = 0, loseReply = false, stuck = false, refuse = 0
    init(_ p: Int, _ r: Int) { pid = p; rate = r }
    func ask() -> BankWalk.Banks? { if deaf > 0 { deaf -= 1; return nil }; return (pid: pid, rate: rate) }
    var told: BankWalk.Banks = (pid: -1, rate: -1)
    func choose(_ b: Int, _ home: BankWalk.Banks) -> Int { sent.append(b); told = home; if refuse != 0 { return refuse }; if !stuck { if b >= 0x80 { rate = b & 0x7f } else { pid = b } }; return loseReply ? 504 : 200 }
    func walk() -> BankWalk? { BankWalk(ask: ask, choose: choose) }
}
do { let f = Fc(2, 1), w = f.walk()!; ok(w.go(pid: 2) && w.go(rate: 1) && f.sent.isEmpty, "nothing is sent when it is there already"); ok(w.go(pid: 4) && w.go(pid: 4) && f.sent == [4], "... and nothing twice"); ok(w.go(rate: 3) && f.sent == [4, 0x83], "a rates bank is 0x80 + its number") }
do { let f = Fc(2, 1); f.deaf = 1; ok(f.walk() != nil, "asked twice where it is"); do { let g = Fc(2, 1), w = g.walk()!; ok(w.goHome() && !w.stepped && w.go(pid: 2) && !w.stepped && w.go(rate: 3) && w.stepped, "has a bank been chosen at all: only then is there anything to say") }; f.deaf = 2; ok(f.walk() == nil && f.sent.isEmpty, "no step without knowing the way back") }
do { let f = Fc(2, 1), w = f.walk()!; for b in 0...5 { _ = w.go(pid: b); _ = w.look() }; for r in 0...5 { _ = w.go(rate: r) }; ok(w.goHome() && f.pid == 2 && f.rate == 1, "home again, whatever was walked") }
do { let f = Fc(2, 1), w = f.walk()!; _ = w.go(pid: 3); _ = w.look(); _ = w.go(pid: 4); f.pid = 0; ok(w.look()!.pid == 0, "the model's switch moves in the middle"); _ = w.go(pid: 5); _ = w.look(); f.rate = 4; _ = w.look(); ok(w.goHome() && f.pid == 0 && f.rate == 4 && f.told == (pid: 0, rate: 4), "... both switches: that is home from then on, and the board is told so") }
for code in [503, 409, 502] { let f = Fc(2, 1), w = f.walk()!; _ = w.go(pid: 3); _ = w.look(); f.refuse = code; ok(!w.go(pid: 5) && !w.go(rate: 4), "a step the board refuses (\(code)) is no step"); f.pid = 5; f.rate = 4; _ = w.look(); f.refuse = 0; ok(w.home == (pid: 5, rate: 4) && w.goHome() && f.pid == 5 && f.rate == 4, "... the switch moves to that very bank: its word") }
do { let f = Fc(2, 1), w = f.walk()!; f.refuse = 503; ok(!w.go(pid: 5) && !w.stepped && w.goHome(), "... and if every step was refused nothing has been moved"); f.refuse = 0; f.loseReply = true; ok(!w.go(pid: 5) && w.stepped, "... silence is another matter: it may have been done") }
ok(BankWalk.path(0x83, home: (pid: 1, rate: 2)) == "/api/msp?fn=210&data=83&walk=1&home=0102", "what the board is asked for a bank")
do { let f = Fc(2, 1), w = f.walk()!; _ = w.go(pid: 3); _ = w.look(); f.loseReply = true; ok(!w.go(pid: 4) && w.look()!.pid == 4, "a choice without an answer, done all the same"); f.stuck = true; ok(!w.go(pid: 5) && w.look()!.pid == 4, "... or not done"); f.loseReply = false; f.stuck = false; ok(w.go(pid: 5) && w.goHome() && f.pid == 2, "... is no word of the switch's: home is where it was") }
do { let f = Fc(2, 1), w = f.walk()!; f.loseReply = true; ok(!w.go(pid: 4) && !w.go(pid: 4) && f.sent == [4, 4], "after a choice without an answer it is chosen again") }
do { let f = Fc(2, 1), w = f.walk()!; _ = w.go(pid: 5); f.stuck = true; ok(!w.goHome(), "said when it cannot be put back"); f.stuck = false; do { let g = Fc(2, 1), v = g.walk()!; _ = v.go(rate: 5); g.stuck = true; ok(!v.goHome(), "... nor the rates bank") }; f.deaf = 99; ok(!w.goHome(), "... or when nobody can look") }
// ---- at random: answers lost, the switches moved; at the end it stands where the switch - or nobody - has put it
do {
    var astray = 0, moved = 0
    for _ in 0..<3000 {
        let f = Fc(Int.random(in: 0..<6), Int.random(in: 0..<6)); guard let w = f.walk() else { continue }; var hp = f.pid, hr = f.rate
        for _ in 0..<12 {
            f.loseReply = Int.random(in: 0..<20) == 0; f.stuck = f.loseReply && Bool.random(); f.deaf = Int.random(in: 0..<20) == 0 ? 1 : 0
            let b = Int.random(in: 0..<6), was = (f.pid, f.rate), lossy = f.loseReply; if Bool.random() { _ = w.go(pid: b) } else { _ = w.go(rate: b) }
            f.loseReply = false; f.stuck = false
            if Int.random(in: 0..<8) == 0 { let s = Int.random(in: 0..<6); if Bool.random() { if s != f.pid && (s != was.0 || !lossy) && s != b { f.pid = s; hp = s; moved += 1 } } else if s != f.rate && (s != was.1 || !lossy) && s != b { f.rate = s; hr = s; moved += 1 } }
            _ = w.look()
        }
        f.deaf = 0; if !w.goHome() || f.pid != hp || f.rate != hr { astray += 1 }
    }
    ok(astray == 0 && moved > 1000, "3000 walks at random, the switches moved \(moved) times: \(astray) ended elsewhere")
}
// ---- HAS THE TRANSMITTER BEEN ON (TxWatch): by the board's own count of packets - at random, on and off, looks at any moment, a phone asleep between them - against the truth
func said(_ age: Int, _ n: Int) -> [String: Any] { ["rf": ["last_pkt_ms": age, "packets": n]] }
do {
    var w = TxWatch()
    ok(!w.heard(said(-1, 0)) && !w.heard(said(-1, 0)), "never heard"); ok(w.heard(said(40, 200)), "it is on now"); ok(w.heard(said(3900, 260)), "on for a moment between two looks, off for four seconds")
    ok(!w.heard(said(8900, 260)), "... and that is said once: not heard since the last look"); ok(w.heard(said(600000, 261)), "one packet, ten minutes ago, the phone asleep since: heard"); var u = TxWatch(); ok(!u.heard([:]) && !u.heard([:]), "a board that says nothing of it: not heard")
    var a = TxWatch(); ok(a.heard(said(40, 500)), "it is on at the very first look"); var b = TxWatch(); ok(b.heard(said(2900, 500)) && !b.heard(said(3100, 500)), "... three seconds, no more")
    var v = TxWatch(); ok(!v.heard(said(5000, 777)) && !v.heard(said(9000, 777)), "it was on before the walk: no reason to stop")
    var missed = 0, falseAlarm = 0, heardN = 0, quietN = 0
    for _ in 0..<3000 {
        var w = TxWatch(), n = Int.random(in: 0..<100000), last = -1.0e9, t = 0.0, prev: Double? = nil; if Bool.random() { last = -Double.random(in: 0..<20) }
        for _ in 0..<12 {
            let seen = t; var heardIn = false
            if let p = prev, Int.random(in: 0..<4) == 0 { let a = Double.random(in: p..<max(seen, p + 0.001)), long = Double.random(in: 0.005..<3); n += max(1, Int(long / 0.005)); last = min(seen, a + long); heardIn = true }
            let h = w.heard(said(last < -1.0e8 ? -1 : Int((seen - last) * 1000), n))
            if heardIn && !h { missed += 1 }; if h && !heardIn && seen - last >= 3 { falseAlarm += 1 }
            if h { heardN += 1 } else { quietN += 1 }; prev = seen; t = seen + (Int.random(in: 0..<20) == 0 ? Double.random(in: 0..<900) : Double.random(in: 0..<9))
        }
    }
    ok(missed == 0 && falseAlarm == 0 && heardN > 3000 && quietN > 3000, "36000 looks at random (\(heardN) heard, \(quietN) not): \(missed) missed, \(falseAlarm) false alarms")
}
// ---- the switch moves to the bank the walk stood on just before: the choice since then was answered, so it is the switch's word; without an answer it may simply not have been done
do { let f = Fc(0, 0), w = f.walk()!; _ = w.go(pid: 2); _ = w.look(); _ = w.go(pid: 3); f.pid = 2; _ = w.look(); ok(w.home == (pid: 2, rate: 0), "the switch moves to the bank before, the choice had been answered: its word")
     _ = w.go(rate: 2); _ = w.look(); _ = w.go(rate: 3); f.rate = 2; _ = w.look(); ok(w.home == (pid: 2, rate: 2), "... the rates bank too")
     let g = Fc(0, 0), v = g.walk()!; _ = v.go(pid: 2); _ = v.look(); g.loseReply = true; g.stuck = true; _ = v.go(pid: 3); _ = v.look(); _ = v.go(rate: 3); _ = v.look(); ok(v.home == (pid: 0, rate: 0), "... no answer, and not done: nobody's word") }
// ---- no answer to the look behind a block, twice (28 s): the board has put the banks back meanwhile. The next block's bank is chosen again, though it is "the same one"
do { let f = Fc(0, 0), w = f.walk()!; _ = w.go(pid: 1); _ = w.look(); f.deaf = 2; ok(w.look() == nil, "a look without an answer"); f.pid = 0; f.sent = []; ok(w.go(pid: 1) && f.sent == [1] && f.pid == 1, "... the bank is chosen afresh (a restore wrote bank 2's block into the bank he flies)")
     _ = w.go(rate: 3); _ = w.look(); f.deaf = 2; _ = w.look(); f.rate = 0; f.sent = []; ok(w.go(rate: 3) && f.sent == [0x83] && f.rate == 3, "... the rates bank too") }
do { let f = Fc(2, 1), w = f.walk()!; _ = w.go(pid: 4); _ = w.look(); _ = w.go(rate: 5); ok(f.told == (pid: 2, rate: 1), "a rates bank says where home is as well, not where it stands"); ok(BankWalk.mark((pid: 5, rate: 0)) == "&walk=1&home=0500", "what every request of a walk carries") }
print("\(checks) checks, \(fails) failures"); print(fails == 0 ? "ALL PASS" : "FAILED"); exit(fails == 0 ? 0 : 1)
