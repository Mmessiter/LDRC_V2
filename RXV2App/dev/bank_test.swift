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
    var pid: Int, rate: Int, sent: [Int] = [], deaf = 0, loseReply = false, stuck = false
    init(_ p: Int, _ r: Int) { pid = p; rate = r }
    func ask() -> BankWalk.Banks? { if deaf > 0 { deaf -= 1; return nil }; return (pid: pid, rate: rate) }
    var told: BankWalk.Banks = (pid: -1, rate: -1)
    func choose(_ b: Int, _ home: BankWalk.Banks) -> Bool { sent.append(b); told = home; if !stuck { if b >= 0x80 { rate = b & 0x7f } else { pid = b } }; return !loseReply }
    func walk() -> BankWalk? { BankWalk(ask: ask, choose: choose) }
}
do { let f = Fc(2, 1), w = f.walk()!; ok(w.go(pid: 2) && w.go(rate: 1) && f.sent.isEmpty, "nothing is sent when it is there already"); ok(w.go(pid: 4) && w.go(pid: 4) && f.sent == [4], "... and nothing twice"); ok(w.go(rate: 3) && f.sent == [4, 0x83], "a rates bank is 0x80 + its number") }
do { let f = Fc(2, 1); f.deaf = 1; ok(f.walk() != nil, "asked twice where it is"); f.deaf = 2; ok(f.walk() == nil && f.sent.isEmpty, "no step without knowing the way back") }
do { let f = Fc(2, 1), w = f.walk()!; for b in 0...5 { _ = w.go(pid: b); _ = w.look() }; for r in 0...5 { _ = w.go(rate: r) }; ok(w.goHome() && f.pid == 2 && f.rate == 1, "home again, whatever was walked") }
do { let f = Fc(2, 1), w = f.walk()!; _ = w.go(pid: 3); _ = w.look(); _ = w.go(pid: 4); f.pid = 0; ok(w.look()!.pid == 0, "the model's switch moves in the middle"); _ = w.go(pid: 5); _ = w.look(); f.rate = 4; _ = w.look(); ok(w.goHome() && f.pid == 0 && f.rate == 4 && f.told == (pid: 0, rate: 4), "... both switches: that is home from then on, and the board is told so") }
ok(BankWalk.path(0x83, home: (pid: 1, rate: 2)) == "/api/msp?fn=210&data=83&walk=1&home=0102", "what the board is asked for a bank")
do { let f = Fc(2, 1), w = f.walk()!; _ = w.go(pid: 3); _ = w.look(); f.loseReply = true; ok(!w.go(pid: 4) && w.look()!.pid == 4, "a choice without an answer, done all the same"); f.stuck = true; ok(!w.go(pid: 5) && w.look()!.pid == 4, "... or not done"); f.loseReply = false; f.stuck = false; ok(w.go(pid: 5) && w.goHome() && f.pid == 2, "... is no word of the switch's: home is where it was") }
do { let f = Fc(2, 1), w = f.walk()!; f.loseReply = true; ok(!w.go(pid: 4) && !w.go(pid: 4) && f.sent == [4, 4], "after a choice without an answer it is chosen again") }
do { let f = Fc(2, 1), w = f.walk()!; _ = w.go(pid: 5); f.stuck = true; ok(!w.goHome(), "said when it cannot be put back"); f.stuck = false; f.deaf = 99; ok(!w.goHome(), "... or when nobody can look") }
// ---- at random: answers lost, the switches moved; at the end it stands where the switch - or nobody - has put it
do {
    var astray = 0, moved = 0
    for _ in 0..<3000 {
        let f = Fc(Int.random(in: 0..<6), Int.random(in: 0..<6)); guard let w = f.walk() else { continue }; var hp = f.pid, hr = f.rate
        for _ in 0..<12 {
            f.loseReply = Int.random(in: 0..<20) == 0; f.stuck = f.loseReply && Bool.random(); f.deaf = Int.random(in: 0..<20) == 0 ? 1 : 0
            let b = Int.random(in: 0..<6), was = (f.pid, f.rate); if Bool.random() { _ = w.go(pid: b) } else { _ = w.go(rate: b) }
            f.loseReply = false; f.stuck = false
            if Int.random(in: 0..<8) == 0 { let s = Int.random(in: 0..<6); if Bool.random() { if s != f.pid && s != was.0 && s != b { f.pid = s; hp = s; moved += 1 } } else if s != f.rate && s != was.1 && s != b { f.rate = s; hr = s; moved += 1 } }
            _ = w.look()
        }
        f.deaf = 0; if !w.goHome() || f.pid != hp || f.rate != hr { astray += 1 }
    }
    ok(astray == 0 && moved > 1000, "3000 walks at random, the switches moved \(moved) times: \(astray) ended elsewhere")
}
// ---- HAS THE TRANSMITTER BEEN ON (TxWatch): at random - on and off, looks at any moment, the question and the answer up to 1.4 s on their way - against the truth
do {
    var w = TxWatch(); let t0 = Date(timeIntervalSince1970: 5000); func at(_ s: Double) -> Date { t0.addingTimeInterval(s) }
    ok(!w.heard(ageMs: -1, asked: at(0), answered: at(0.2)) && !w.heard(ageMs: -1, asked: at(9), answered: at(9.2)), "never heard")
    ok(w.heard(ageMs: 0, asked: at(12), answered: at(12.2)), "it is on now"); ok(w.heard(ageMs: 3900, asked: at(17), answered: at(17.2)), "on for a moment between two looks, off for four seconds")
    ok(!w.heard(ageMs: 8900, asked: at(22), answered: at(22.2)), "... and that is said once: not heard since the last look")
    var missed = 0, falseAlarm = 0, heardN = 0, quietN = 0
    for _ in 0..<3000 {
        var w = TxWatch(), last = -1.0e9, on = false, t = 0.0, prev: Double? = nil; let before = Double.random(in: 0..<20); if Bool.random() { last = -before }
        for _ in 0..<12 {
            let asked = t, seen = asked + Double.random(in: 0..<1.4), answered = seen + Double.random(in: 0..<1.4), start = prev ?? -1.0e9
            if Int.random(in: 0..<4) == 0 { on = true }; var heardIn = on
            if on { last = seen } ; if Int.random(in: 0..<5) == 0 && !on { let p = max(start + 0.001, 0), q = seen; if q > p { last = max(last, Double.random(in: p..<q)); heardIn = true } }
            let h = w.heard(ageMs: Int64((seen - last) * 1000), asked: at(asked), answered: at(answered))
            if heardIn && !h && prev != nil { missed += 1 }; if h && !heardIn && (seen - last) >= 3 && (prev == nil || last < prev! - 3) { falseAlarm += 1 }
            if h { heardN += 1 } else { quietN += 1 }; prev = seen; if on && Bool.random() { on = false }; t = answered + Double.random(in: 0..<9)
        }
    }
    ok(missed == 0 && falseAlarm == 0 && heardN > 3000 && quietN > 3000, "36000 looks at random (\(heardN) heard, \(quietN) not): \(missed) missed, \(falseAlarm) false alarms")
}
print("\(checks) checks, \(fails) failures"); print(fails == 0 ? "ALL PASS" : "FAILED"); exit(fails == 0 ? 0 : 1)
