// walk_test: the iPhone app's REAL walks - SessionCache.swift (backup, restore) and BankLease.swift whole, sendPendingEdits cut out of RXV2App.swift -
// over the board's REAL bank code (world.cpp), one scene a process: walk <scene>. Exit code 0 = as it should be. See walk_test.sh.
import Foundation
import JavaScriptCore

// ---- Time runs SPEED times faster, for the app and the board alike (walk_test.sh sends the sources' Date(), Thread.sleep and .now() + n through here)
enum Fast {
    static let speed = Double(ProcessInfo.processInfo.environment["SPEED"] ?? "6")!, t0 = ProcessInfo.processInfo.systemUptime, d0 = Foundation.Date()
    static var ms: Double { (ProcessInfo.processInfo.systemUptime - t0) * speed * 1000 + 2000 }
    static var now: Foundation.Date { d0.addingTimeInterval(ms / 1000) }
    static func sleep(_ s: Double) { Thread.sleep(forTimeInterval: s / speed) }
    static func s(_ x: Double) -> Double { x / speed }
}
func after(_ ms: Double, _ f: @escaping () -> Void) { DispatchQueue.main.asyncAfter(deadline: .now() + .microseconds(Int(max(0, ms) * 1000 / Fast.speed)), execute: f) }

// ---- what the app's code stands on
struct BleResponse { let code: Int; let contentType: String; let location: String; let body: Data }
final class BleOta { static var busy = false }
extension Notification.Name { static let rxv2CheckBank = Notification.Name("rxv2.checkBank") }
enum Act { case go, loseRequest, loseAnswer, late(Double) }    // late: the phone falls asleep on it, ms
struct Ask { let path: String; let fn: Int; let data: String; let state: Bool; let phase: String; let bank: Int; let nth: Int }   // bank: the one the walk has chosen last (0x80 + b: rates); nth: the nth such request on this bank in this phase
/// Bluetooth: one request at a time, in their order, as BleLink.swift has it. An answer that is lost costs 14 s (/api/msp) or 4 s.
final class BleLink {
    var isReady = true, breaks = 0, phase = "", bank = -1
    var hook: (Ask) -> Act = { _ in .go }
    private var queue: [(String, (Result<BleResponse, Error>) -> Void)] = [], busy = false, seen: [String: Int] = [:]
    private let gone = NSError(domain: "BleLink", code: 503)
    func request(method: String, path: String, headers: [String: String] = [:], body: Data? = nil, completion: @escaping (Result<BleResponse, Error>) -> Void) {
        guard isReady else { completion(.failure(gone)); return }; queue.append((path, completion)); pump()
    }
    func cut(_ ms: Double) { note("THE LINK BREAKS"); isReady = false; breaks += 1; let q = queue; queue = []; for x in q { x.1(.failure(gone)) }; after(ms) { self.isReady = true; note("the link is back"); SessionCache.shared.connectionStarted() } }
    private func pump() {
        guard !busy, !queue.isEmpty else { return }; busy = true; let (path, done) = queue.removeFirst(), b0 = breaks
        func finish(_ ms: Double, _ r: Result<BleResponse, Error>) { after(ms) { self.busy = false; done(self.breaks == b0 ? r : .failure(self.gone)); self.pump() } }
        after(35) {
            let u = URLComponents(string: path)!, q = Dictionary(uniqueKeysWithValues: (u.queryItems ?? []).map { ($0.name, $0.value ?? "") }), fn = Int(q["fn"] ?? "") ?? 0, data = q["data"] ?? ""
            if fn == 210 { self.bank = Int(data, radix: 16) ?? -1 }
            let what = "\(self.phase) \(u.path) \(fn) \(self.bank)"; self.seen[what, default: 0] += 1
            let act = self.hook(Ask(path: path, fn: fn, data: data, state: u.path == "/api/state.json", phase: self.phase, bank: self.bank, nth: self.seen[what]!)), dead = fn > 0 ? 14000.0 : 4000.0
            if case .loseRequest = act { note("\(path) LOST on its way"); finish(dead, .failure(self.gone)); return }
            var code = 200, type = "application/json", body = Data("{}".utf8), end = Fast.ms
            world_to(UInt32(Fast.ms))
            if fn > 0 {
                var d = stride(from: 0, to: data.count - 1, by: 2).map { i in UInt8(data[data.index(data.startIndex, offsetBy: i)...].prefix(2), radix: 16)! }, out = [UInt8](repeating: 0, count: 640), n: Int32 = 0, e: UInt32 = 0; let len = Int32(d.count); d.append(0)
                code = Int(world_msp(Int32(fn), d, len, q["walk"] != nil ? 1 : 0, q["home"] ?? "", &out, &n, &e)); end = Double(e); type = "text/plain"; body = Data((code == 409 ? "ARMED - the flight controller says it is armed. Disarm first." : out[0..<Int(n)].map { String(format: "%02X", $0) }.joined()).utf8)
                if [101, 210, 202, 95, 149, 147, 204, 250].contains(fn) || code != 200 { note("app MSP \(fn)\(fn == 210 ? " " + data + " home " + (q["home"] ?? "-") : "") -> \(code) (the flight controller is on \(world_bank(0) + 1)/\(world_bank(1) + 1))") }
            } else if u.path == "/api/state.json" {
                note("app looks: the transmitter heard \(world_age()) ms ago")
                body = try! JSONSerialization.data(withJSONObject: ["dongle": dongle, "info": ["name": "Test", "fw_version": "0.9.932"], "rf": ["packets": Int(world_packets()), "last_pkt_ms": world_age(), "armed": false]])
            } else if u.path == "/api/flights.json" { body = Data("[]".utf8) }
            let ready = max(0, end - Fast.ms)
            switch act { case .loseAnswer: note("   its answer LOST"); finish(dead, .failure(self.gone)); case .late(let ms): note("   the phone falls asleep"); finish(ms, .success(BleResponse(code: code, contentType: type, location: "", body: body)))
            default: finish(ready + (fn > 0 ? 45 : 190), .success(BleResponse(code: code, contentType: type, location: "", body: body))) }
        }
    }
}
var lines: [String] = []; func note(_ s: String) { let w = String(cString: world_log()); if !w.isEmpty { lines.append(w.hasSuffix("\n") ? String(w.dropLast()) : w) }; lines.append(String(format: "%8.2f ", Fast.ms / 1000) + s) }

// ---- one scene
var dongle = false; let link = BleLink(), arg = CommandLine.arguments, env = ProcessInfo.processInfo.environment
struct End { var phase = "", ok = false, error = "", warn = "", page = "" }
func onMain<T>(_ f: () -> T) -> T { DispatchQueue.main.sync(execute: f) }
/// What rotorflight-backup.html writes under the button at the end of a restore: its own code, cut out of the page.
let page: (String) -> String = {
    let h = try! String(contentsOfFile: env["PAGE"]!, encoding: .utf8), a = h.range(of: "function restoreDoneText(p) {")!, z = h.range(of: "\n}\n", range: a.lowerBound..<h.endIndex)!
    let m = h.range(of: "writtenNames (app 4.18+/4.10+)")!, s = h.range(of: "\n", range: m.upperBound..<h.endIndex)!, e = h.range(of: "if (!p.error", range: s.upperBound..<h.endIndex)!
    let d = h.range(of: "function dongleLost(error) {")!, y = h.range(of: "\n}\n", range: d.lowerBound..<h.endIndex)!      // (26 Dec 2026: why a dongle's link was lost; the page's state is not known here, so it adds nothing)
    let js = JSContext()!; js.exceptionHandler = { _, x in print("FAIL the page's own code: \(x!)"); exit(1) }
    js.evaluateScript("const LDRC = { state: null }; " + String(h[d.lowerBound..<y.upperBound])); js.evaluateScript(String(h[a.lowerBound..<z.upperBound])); js.evaluateScript("function pageSays(p) { const lab = {}; " + String(h[s.upperBound..<e.lowerBound]) + " return lab.textContent; }")
    return { json in js.evaluateScript("pageSays(\(json))").toString()! }
}()
func snapshot() -> End { onMain { link.phase = "backup"; link.bank = world_bank(0) == 0 ? 0 : Int(world_bank(0)); SessionPrefetcher.run(link: link, fast: true, explicit: true) }; return wait { ($0 ? "" : SessionPrefetcher.phase, SessionPrefetcher.progressJSON) } }
func restore() -> End { onMain { link.phase = "restore"; link.bank = Int(world_bank(0)); RestoreRunner.useMine = nil; RestoreRunner.run(link: link) }; var e = wait { ($0 ? "" : RestoreRunner.phase, RestoreRunner.progressJSON) }; e.page = page(String(data: onMain { RestoreRunner.progressJSON }, encoding: .utf8)!); return e }
func wait(_ f: @escaping (Bool) -> (String, Data)) -> End {
    let until = Fast.ms + 900_000; while onMain({ f(false).0 }) != "done" { Thread.sleep(forTimeInterval: 0.005); if Fast.ms > until { onMain { note("*** it never ends") }; return End(phase: "never") } }
    let o = (try! JSONSerialization.jsonObject(with: onMain { f(false).1 })) as! [String: Any]; let e = End(phase: "done", ok: o["ok"] as? Bool ?? ((o["failures"] as? Int ?? 0) == 0), error: o["error"] as? String ?? "", warn: o["warn"] as? String ?? "")
    onMain { note("END \(String(data: f(false).1, encoding: .utf8)!.prefix(400))") }; return e
}
func block(_ k: Int, _ b: Int, flash: Bool) -> [UInt8] { var o = [UInt8](repeating: 0, count: 64); let n = world_block(Int32(k), Int32(b), flash ? 1 : 0, &o); return Array(o[0..<Int(n)]) }
let KIND = ["PIDs", "advanced PIDs", "governor profile", "rescue", "rates"]
var was: [[[UInt8]]] = []
/// Everything is changed by somebody after the backup: a restore has 30 blocks to write.
func spoil() { onMain { was = (0..<5).map { k in (0..<6).map { block(k, $0, flash: true) } }; for k in 0..<5 { for b in 0..<6 { world_spoil(Int32(k), Int32(b), 99) } } } }
/// The flash against the backup: blocks that lie in another bank, and how many are not back.
func flash() -> (stray: [String], missing: Int) { onMain { var s: [String] = [], m = 0; for k in 0..<5 { for b in 0..<6 { let x = block(k, b, flash: true); if x == was[k][b] { continue }; if let from = was[k].firstIndex(of: x) { s.append("\(KIND[k]) of bank \(b + 1) are bank \(from + 1)'s") } else { m += 1 } } }; return (s, m) } }
/// Twelve quiet seconds, then he goes to fly, his switches where they are: which bank?
func flown() -> (on: Int, says: Int, onR: Int, saysR: Int) { onMain { var t = UInt32(Fast.ms); world_to(t); t += 12_000; world_to(t); world_event(t + 10, 111, 0); world_to(t + 1500); note("he flies"); return (Int(world_bank(0)) + 1, Int(world_switch(0)) + 1, Int(world_bank(1)) + 1, Int(world_switch(1)) + 1) } }
func at(_ ms: Double, _ kind: Character, _ v: Int = 0) { world_event(UInt32(Fast.ms + ms), CChar(kind.asciiValue!), Int32(v)) }   // o/f transmitter on/off, s its bank switch (S: just behind the board's next look), r its rates switch, d the flight controller silent, a armed
/// The transmitter on for a moment, its bank switch moved to bank (index) or not.
func moment(from: Double = 0, long: Double = 600, to bank: Int? = nil) { at(from, "o"); if let bank { at(from + 40, "s", bank) }; at(from + long, "f") }
var bad = 0; func ok(_ c: Bool, _ what: String) { if !c { bad += 1 }; print((c ? "PASS " : "FAIL ") + arg[1] + ": " + what) }
func home() { let live = onMain { world_live_steps() }; ok(live == 0, "under a live transmitter the walk chose \(live) banks other than home"); let f = flown(); ok(f.on == f.says && f.onR == f.saysR, "flown on bank \(f.on)/\(f.onR), his switches say \(f.says)/\(f.saysR)") }
/// The bank it was saved on is the one it starts on: the switch's.
func boot() { let b = onMain { (world_boot(0) + 1, world_boot(1) + 1, world_switch(0) + 1, world_switch(1) + 1) }; ok(b.0 == b.2 && b.1 == b.3, "saved on bank \(b.0)/\(b.1), his switches say \(b.2)/\(b.3)") }
func begin(_ kind: String, bank: Int = 3, word: Int = 15) { dongle = kind == "dongle"; onMain { world_init(dongle ? 1 : 0, Int32(word), Int32(bank)); world_to(UInt32(Fast.ms)); SessionCache.shared.connectionStarted() } }
var once = false; func first() -> Bool { if once { return false }; once = true; return true }
/// back = every block is back in the flash and the page says so; else what the page must say.
func judge(_ r: End, whole: Bool, says: String? = nil) { let f = flash(); ok(f.stray.isEmpty, f.stray.isEmpty ? "no block lies in another bank" : f.stray.joined(separator: ", "))
    if whole { ok(f.missing == 0 && r.page.hasPrefix("✅"), "\(f.missing) blocks not restored; the page: \(r.page.prefix(150))") } else { ok(f.missing == 0 || !r.page.hasPrefix("✅"), "\(f.missing) blocks not restored; the page: \(r.page.prefix(260).replacingOccurrences(of: "\n", with: " / "))") }
    if let says { ok(r.page.contains(says), "the page says \"\(says)\"") } }
let sender = EditSender(link: link)

let scenes: [(String, () -> Void)] = [
    ("receiver-backup-and-restore", { begin("receiver"); let b = snapshot(); ok(b.ok && b.warn.isEmpty, "backed up, nothing to warn of"); spoil(); judge(restore(), whole: true); boot(); home() }),
    ("dongle-backup-and-restore", { begin("dongle"); let b = snapshot(); ok(b.ok && b.warn.isEmpty, "backed up, nothing to warn of"); spoil(); judge(restore(), whole: true); boot(); home() }),
    // One answer lost (14 s): the board puts the banks back. Then the switch moves to the very bank the walk had stood on
    ("dongle-lost-then-moved", { begin("dongle"); link.hook = { a in if a.fn == 94, a.bank == 1, first() { moment(from: 8500, to: 1); return .loseAnswer }; return .go }; let b = snapshot(); ok(b.ok, "backed up"); home() }),
    ("receiver-asleep-then-moved", { begin("receiver"); link.hook = { a in if a.state, a.bank == 1, first() { moment(from: 9000, long: 1000, to: 1); return .late(20_000) }; return .go }; let b = snapshot(); ok(!b.warn.isEmpty, "he is told: \(b.warn)"); home() }),
    // No transmitter at all: the look behind a block gets no answer, twice; the board has put the banks back meanwhile
    ("receiver-two-looks-lost", { begin("receiver", bank: 0); _ = snapshot(); spoil(); link.hook = { a in a.fn == 101 && a.bank == 1 ? a.nth == 2 ? .loseRequest : a.nth == 3 ? .loseAnswer : .go : .go }; judge(restore(), whole: true); home() }),
    ("dongle-two-looks-lost", { begin("dongle", bank: 0); _ = snapshot(); spoil(); link.hook = { a in a.fn == 101 && a.bank == 1 ? a.nth == 2 ? .loseRequest : a.nth == 3 ? .loseAnswer : .go : .go }; judge(restore(), whole: true); home() }),
    // The transmitter on for a moment
    ("receiver-tx-in-a-backup", { begin("receiver"); link.hook = { a in if a.fn == 148, a.bank == 4, first() { moment() }; return .go }; let b = snapshot(); ok(!b.ok && !b.warn.isEmpty, "stopped, and he is told: \(b.warn)"); home() }),
    ("receiver-tx-moves-in-a-backup", { begin("receiver"); link.hook = { a in if a.fn == 148, a.bank == 4, first() { moment(to: 1) }; return .go }; let b = snapshot(); ok(!b.ok && !b.warn.isEmpty, "stopped, and he is told"); home() }),
    ("receiver-tx-moves-to-the-next-step", { begin("receiver"); link.hook = { a in if a.state, a.bank == 1, first() { moment(from: 100, to: 2) }; return .go }; let b = snapshot(); ok(!b.warn.isEmpty, "he is told"); home() }),
    ("receiver-tx-between-look-and-step", { begin("receiver"); link.hook = { a in if a.state, a.bank == 1, first() { moment(from: 100) }; return .go }; let b = snapshot(); ok(!b.warn.isEmpty, "he is told"); home() }),
    ("receiver-tx-on-the-way-home", { begin("receiver"); link.hook = { a in if a.fn == 101, a.bank == 0x85, a.nth == 2, first() { moment(from: 1, to: 1) }; return .go }; let b = snapshot(); ok(!b.warn.isEmpty, "he is told"); home() }),
    ("receiver-tx-before-the-first-look", { begin("receiver", bank: 1); link.hook = { a in if a.fn == 210 { once = true }; if a.state, a.nth == 3, first() { moment(from: 200, long: 500, to: 4); return .loseRequest }; return .go }; let b = snapshot(); ok(!b.ok, "noticed: \(b.error)"); home() }),
    ("receiver-tx-moves-in-a-restore", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in if a.fn == 94, a.bank == 1, first() { moment(to: 0) }; return .go }; let r = restore(); judge(r, whole: false, says: "run the restore again"); ok(flash().missing > 20, "nothing was written after that: \(flash().missing) blocks"); ok(r.page.contains("bank switch"), "... and what to do about the bank"); home() }),
    ("receiver-tx-in-a-restore", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in if a.fn == 95, a.bank == 1, first() { moment(from: 200) }; return .go }; let r = restore(); judge(r, whole: false, says: "restore stopped"); ok(flash().missing > 20, "nothing was written after that: \(flash().missing) blocks"); home() }),
    // The same, and the look for it lost on its way: the banks go home when the transmitter is no longer live
    ("receiver-tx-in-a-restore-noticed-late", { begin("receiver"); _ = snapshot(); spoil(); var lost = 0; link.hook = { a in if a.fn == 95, a.bank == 1, first() { moment(from: 200, long: 300) }; if once, a.state, lost < 1 { lost += 1; return .loseRequest }; return .go }; let r = restore(); judge(r, whole: false, says: "restore stopped"); home() }),
    ("receiver-tx-on-the-way-home-of-a-restore", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in if a.phase == "restore", a.fn == 210, a.data == "80", first() { moment(from: 1, to: 1) }; return .go }; let r = restore(); ok(r.page.contains("bank switch"), "he is told: \(r.page.suffix(120).replacingOccurrences(of: "\n", with: " "))"); home() }),
    // A dongle does not hear its transmitter. The bank switch moves between the board's own look and the block behind it: the block lands in the switch's bank, and he must run the restore again
    ("dongle-switch-moves-inside-a-write", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in if a.phase == "restore", a.fn == 95, a.bank == 1, first() { at(1, "o"); at(2, "S", 0) }; return .go }; let r = restore(), f = flash(); ok(!f.stray.isEmpty, "(the scene has met its moment: \(f.stray.joined(separator: ", ")))"); ok(r.page.contains("run the restore again"), "the page: \(r.page.prefix(200))"); home() }),
    // ... and the look behind that block is lost once, 14 s; ... and a flick: it moves away and back at once, the block lands in his own bank
    ("dongle-switch-moves-inside-a-write-look-lost", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in if a.phase == "restore", a.fn == 95, a.bank == 1, first() { at(1, "o"); at(2, "S", 0) }; return a.phase == "restore" && a.fn == 101 && a.bank == 1 && a.nth == 2 ? .loseAnswer : .go }; let r = restore(), f = flash(); ok(!f.stray.isEmpty, "(the scene has met its moment: \(f.stray.joined(separator: ", ")))"); ok(r.page.contains("run the restore again"), "the page: \(r.page.prefix(200))"); home() }),
    ("dongle-switch-flicks-inside-a-write", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in if a.phase == "restore", a.fn == 95, a.bank == 5, first() { at(1, "o"); at(2, "D", 0) }; return .go }; let r = restore(), f = flash(); ok(!f.stray.isEmpty, "(the scene has met its moment: \(f.stray.joined(separator: ", ")))"); ok(r.page.contains("run the restore again"), "the page: \(r.page.prefix(200))"); home() }),
    // ... it moves in the middle of a bank's reads: that bank is read once more, and the backup holds every bank's own
    ("dongle-switch-moves-in-a-backup", { begin("dongle"); link.hook = { a in if a.phase == "backup", a.fn == 148, a.bank == 2, first() { at(1, "o"); at(5, "s", 4) }; return .go }; let b = snapshot(); ok(b.ok, "backed up"); spoil(); judge(restore(), whole: true); boot(); home() }),
    // ARMED in the middle, just before a choice of bank that is answered and not done; disarmed a minute later
    ("dongle-armed-in-a-backup", { begin("dongle"); link.hook = { a in if a.fn == 210, a.data == "03", first() { at(1, "o"); at(2, "a", 1); at(60_000, "a", 0) }; return .go }; let b = snapshot(); ok(!b.ok && b.error.contains("model is armed") && b.warn.contains("bank switch"), "not backed up, and he is told: \(b.error) / \(b.warn)"); onMain { let t = UInt32(Fast.ms); world_to(t); world_to(t + 70_000) }; home() }),
    ("dongle-armed-in-a-restore", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in if a.phase == "restore", a.fn == 210, a.data == "02", first() { at(1, "o"); at(2, "a", 1); at(60_000, "a", 0) }; return .go }; let t = Fast.ms, r = restore(); judge(r, whole: false, says: "NOTHING IS SAVED: the model is armed"); ok(r.page.contains("bank switch"), "... and what to do about the bank"); ok(Fast.ms - t < 60_000, "it stops at once: \(Int((Fast.ms - t) / 1000)) s"); onMain { let t = UInt32(Fast.ms); world_to(t); world_to(t + 70_000) }; home() }),
    ("dongle-armed-before-a-restore", { begin("dongle"); _ = snapshot(); spoil(); at(1, "o"); at(2, "a", 1); onMain { world_to(UInt32(Fast.ms) + 600) }; let t = Fast.ms, r = restore(); judge(r, whole: false, says: "the model is armed — nothing was written"); ok(Fast.ms - t < 20_000, "at once: \(Int((Fast.ms - t) / 1000)) s"); at(1, "a", 0); home() }),
    // His switch moves to the very bank the walk came from, and he arms at once: that is its word, after the flight too
    ("dongle-switch-moves-back-and-armed", { begin("dongle"); link.hook = { a in if a.fn == 94, a.bank == 2, first() { at(1, "o"); at(5, "s", 1); at(60, "a", 1); at(60_000, "a", 0) }; return .go }; let b = snapshot(); ok(!b.ok && b.error.contains("model is armed"), "not backed up: \(b.error)"); onMain { let t = UInt32(Fast.ms); world_to(t); world_to(t + 70_000) }; home() }),
    // One answer lost behind a block that was written: the board puts the banks back meanwhile. Nothing has moved, and nothing is said to have moved
    ("dongle-one-look-lost", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in a.phase == "restore" && a.fn == 101 && a.bank == 1 && a.nth == 2 ? .loseAnswer : .go }; judge(restore(), whole: true); boot(); home() }),
    ("receiver-one-look-lost", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in a.phase == "restore" && a.fn == 101 && a.bank == 1 && a.nth == 2 ? .loseAnswer : .go }; judge(restore(), whole: true); boot(); home() }),
    // The wire loses the answer to a choice of bank: done, and the board tells the phone that nobody knows
    ("dongle-choice-answer-lost", { begin("dongle"); link.hook = { a in if a.fn == 210, a.nth == 1, a.data == "02" || a.data == "82" { at(0, "l", 210) }; return .go }; let b = snapshot(); ok(b.ok && b.warn.isEmpty, "backed up: \(b.error) \(b.warn)"); spoil(); judge(restore(), whole: true); boot(); home() }),
    // The transmitter on, and armed, all while one bank is read: never "not backed up" without a reason
    ("receiver-tx-and-armed-in-a-backup", { begin("receiver"); link.hook = { a in if a.fn == 112, a.bank == 2, first() { at(1, "o"); at(400, "a", 1); at(30_000, "a", 0); at(31_000, "f") }; return .go }; let b = snapshot(); ok(!b.ok && b.error.contains("transmitter came on") && !b.warn.isEmpty, "not backed up: \(b.error) / \(b.warn)") }),
    // (from the independent reader, 24 Dec 2026) He arms in the very moment the board itself puts the banks back; his three-position switch passes through a middle bank while a block is written, and
    // moves on (or to the walk's own bank) before it is read back; the phone asleep on the read-back, or the write's answer lost: no false alarm
    ("dongle-armed-in-the-put-back", { begin("dongle"); link.hook = { a in if a.fn == 94, a.bank == 1, first() { after(1) { link.cut(3000) }; at(1, "o"); at(2500, "A"); at(40_000, "a", 0) }; return .go }; let b = snapshot(); ok(!b.ok, b.error); onMain { let t = UInt32(Fast.ms); world_to(t); world_to(t + 70_000) }; home() }),
    ("dongle-switch-passes-inside-a-write", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in if a.phase == "restore", a.fn == 95, a.bank == 1, first() { at(1, "o"); at(2, "S", 0); at(200, "s", 4) }; return .go }; let r = restore(), f = flash(); ok(!f.stray.isEmpty, "(the scene has met its moment: \(f.stray.joined(separator: ", ")))"); ok(r.page.contains("run the restore again"), "the page: \(r.page.prefix(200))"); home() }),
    ("dongle-switch-passes-to-the-walks-bank", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in if a.phase == "restore", a.fn == 95, a.bank == 1, first() { at(1, "o"); at(2, "S", 0); at(200, "s", 1) }; return .go }; let r = restore(), f = flash(); ok(!f.stray.isEmpty, "(the scene has met its moment: \(f.stray.joined(separator: ", ")))"); ok(r.page.contains("run the restore again"), "the page: \(r.page.prefix(200))") }),
    ("dongle-asleep-on-the-read-back", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in a.phase == "restore" && a.fn == 95 && a.bank == 1 && a.nth == 1 ? .late(12_000) : .go }; judge(restore(), whole: true); boot(); home() }),
    ("dongle-writes-answer-lost", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in a.phase == "restore" && a.fn == 95 && a.bank == 1 && a.nth == 1 ? .loseAnswer : .go }; judge(restore(), whole: true); boot(); home() }),
    // ... it passes, and the read-back of that block is lost, 14 s: the look behind it says that the switch has moved
    ("dongle-switch-passes-read-back-lost", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in if a.phase == "restore", a.fn == 95, a.bank == 1, first() { at(1, "o"); at(2, "S", 0); at(200, "s", 4) }; return a.phase == "restore" && a.fn == 94 && a.bank == 1 && a.nth == 2 ? .loseAnswer : .go }; let r = restore(), f = flash(); ok(!f.stray.isEmpty, "(the scene has met its moment: \(f.stray.joined(separator: ", ")))"); ok(r.page.contains("run the restore again"), "the page: \(r.page.prefix(200))"); home() }),
    ("receiver-writes-answer-lost", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in a.phase == "restore" && a.fn == 95 && a.bank == 1 && a.nth == 1 ? .loseAnswer : .go }; judge(restore(), whole: true); boot(); home() }),
    // The save fails when every block is written - he has armed, or no answer; he does what the page says and runs it again: it finds everything there, and SAVES it
    ("dongle-armed-at-the-save-then-again", { begin("dongle"); _ = snapshot(); spoil(); link.hook = { a in if a.fn == 250, first() { at(1, "o"); at(2, "a", 1); at(20_000, "a", 0) }; return .go }; let r = restore(); judge(r, whole: false, says: "NOTHING IS SAVED"); ok(r.page.contains("run the restore again"), "... and he is told to run it again"); Fast.sleep(30); judge(restore(), whole: true); home() }),
    ("receiver-save-unanswered-then-again", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in a.fn == 250 && a.nth <= 2 ? .loseRequest : .go }; let r = restore(); judge(r, whole: false, says: "NOTHING IS SAVED"); ok(r.page.contains("run the restore again"), "... and he is told to run it again"); judge(restore(), whole: true); let n = onMain { world_saves() }; _ = restore(); ok(onMain { world_saves() } == n, "a third run has nothing to save"); home() }),
    // Armed in the middle of a backup, he lands and does what the app says: backs up again. Behind its tick the model stands on his switch's bank
    ("dongle-lands-and-backs-up-again", { begin("dongle"); var down = 0.0; link.hook = { a in if a.phase == "backup", a.fn == 148, a.bank == 2, first() { at(1, "o"); at(20, "a", 1); at(14_000, "a", 0); down = Fast.ms + 14_000 }; return .go }; let b = snapshot(); ok(!b.ok && b.error.contains("back up again"), b.error); while onMain({ Fast.ms < down + 3000 }) { Fast.sleep(0.2) }; let c = snapshot(); ok(c.ok, "the second one is good \(c.error)"); let on = onMain { (Int(world_bank(0)) + 1, Int(world_switch(0)) + 1) }; ok(on.0 == on.1, "straight behind its tick on bank \(on.0), his switch says \(on.1)"); home() }),
    // How a restore can end
    ("receiver-fc-silent-at-the-end", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in if a.bank == 0x85, a.fn == 40, first() { at(300, "d", 1) }; return .go }; let r = restore(); judge(r, whole: false, says: "NOTHING IS SAVED"); ok(!r.page.contains("off and on"), "... and no advice that would lose what was written") }),
    ("receiver-fc-silent-for-a-while", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in if a.bank == 2, a.fn == 95, first() { at(1, "d", 1); at(40_000, "d", 0) }; return .go }; judge(restore(), whole: false, says: "Could not verify"); home() }),
    ("receiver-link-lost-in-the-middle", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in if a.bank == 2, a.fn == 95, first() { after(1) { link.cut(3000) } }; return .go }; let r = restore(); judge(r, whole: false, says: "the link was lost and NOTHING IS SAVED"); ok(onMain { world_saves() } == 0, "nothing was saved behind it"); home() }),
    ("receiver-link-lost-at-the-save", { begin("receiver"); _ = snapshot(); spoil(); link.hook = { a in if a.fn == 250, first() { after(1) { link.cut(3000) }; return .loseRequest }; return .go }; judge(restore(), whole: false, says: "the link was lost while the settings were being saved") }),
    // Offline edits: PIDs for banks 2, 3 and 5; the transmitter on for a moment behind the second choice, its switch to bank 6
    ("receiver-offline-edits", { begin("receiver"); edits(); ok(edited() == [1, 2, 4], "each edit in its own bank, saved: banks \(edited().map { $0 + 1 })"); ok((sender.sendResult ?? "").hasPrefix("✅"), sender.sendResult ?? ""); boot(); home() }),
    ("receiver-tx-in-offline-edits", { begin("receiver"); link.hook = { a in if a.fn == 210, a.data == "02", first() { moment(from: 150, long: 200) }; return .go }; edits(); let e = edited(); ok(e.isEmpty || e == [1, 2, 4], "no edit in another bank: \(e.map { $0 + 1 })"); home() }),
    ("receiver-tx-moves-in-offline-edits", { begin("receiver", bank: 0); link.hook = { a in if a.fn == 210, a.data == "02", first() { moment(from: 150, to: 5) }; return .go }; edits(); let e = edited(); ok(e.isEmpty || e == [1, 2, 4], "no edit in another bank: \(e.map { $0 + 1 })"); ok(e == [1, 2, 4] || !(sender.sendResult ?? "").hasPrefix("✅"), "the app: \(sender.sendResult ?? "")"); home() }),
]
func editHex(_ b: Int) -> String { var h = [UInt8](repeating: 7, count: 34); h[0] = UInt8(b + 1); h[1] = 1; h[2] = 77; return h.map { String(format: "%02X", $0) }.joined() }
func edits() { onMain { link.phase = "edits"; sender.pendingEdits = [1, 2, 4].map { SessionCache.PendingEdit(fn: 202, hex: editHex($0), label: "PIDs", bank: $0) }; sender.sendPendingEdits() }; let until = Fast.ms + 200_000; while onMain({ sender.sendResult }) == nil && Fast.ms < until { Thread.sleep(forTimeInterval: 0.005) }; onMain { note("THE APP: \(sender.sendResult ?? "-")") } }
/// The banks whose flash holds an edit - 100 + b when it is another bank's.
func edited() -> [Int] { onMain { (0..<6).compactMap { b in let x = block(0, b, flash: true); return x[2] == 77 ? Int(x[0]) - 1 == b ? b : 100 + b : nil } } }

if arg.count < 2 || arg[1] == "list" { print(scenes.map(\.0).joined(separator: "\n")); exit(0) }
guard let scene = scenes.first(where: { $0.0 == arg[1] }) else { print("FAIL no scene \(arg[1])"); exit(1) }
Timer.scheduledTimer(withTimeInterval: 0.002, repeats: true) { _ in world_to(UInt32(Fast.ms)) }
Thread.detachNewThread { scene.1(); if bad > 0 || env["SHOW"] != nil { onMain { note("---") }; print(lines.joined(separator: "\n")) }; exit(bad == 0 ? 0 : 1) }
RunLoop.main.run()
