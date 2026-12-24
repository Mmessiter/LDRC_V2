// android_test: the ANDROID app's REAL walks - backup, restore, offline edits, cut out of MainActivity.kt (android_cut.py), SessionCache.kt and BankLease.kt whole -
// over the board's REAL bank code (world.cpp behind world_pipe.cpp). The scenes are those of main.swift, word for word: one scene a process. See android_test.sh.
package com.messiter.rxv2
import java.util.concurrent.*
import org.json.JSONObject
import kotlin.system.exitProcess

/** Time runs SPEED times faster, for the app and the board alike (android_test.sh sends the sources' clock, sleeps and waits through here). */
object Fast { val speed = (System.getenv("SPEED") ?: "4").toDouble(); private val t0 = System.nanoTime(); private val d0 = System.currentTimeMillis()
    val ms: Double get() = (System.nanoTime() - t0) / 1e6 * speed + 2000
    fun now(): Long = d0 + ms.toLong()
    fun sleep(x: Long) { val n = (x * 1e6 / speed).toLong(); if (n > 0) Thread.sleep(n / 1_000_000, (n % 1_000_000).toInt()) }
    fun await(l: CountDownLatch, s: Long) = l.await((s * 1000 / speed).toLong(), TimeUnit.MILLISECONDS) }
object Ui { private val x = Executors.newSingleThreadExecutor { r -> Thread(r).apply { isDaemon = true } }; fun post(f: () -> Unit) { x.execute { try { f() } catch (e: Throwable) { note("*** " + e); e.printStackTrace() } } } }
private val later = Executors.newScheduledThreadPool(2) { r -> Thread(r).apply { isDaemon = true } }
fun after(ms: Double, f: () -> Unit) { later.schedule({ f() }, (maxOf(0.0, ms) * 1000 / Fast.speed).toLong(), TimeUnit.MICROSECONDS) }
object Shown { @Volatile var text = ""; @Volatile var gone = false }        // the offline edits' own window

/** The board, the flight controller and the transmitter: world.cpp, in a process of its own. */
object World { private val p = ProcessBuilder(System.getenv("WORLD")).start(); private val w = p.outputStream.bufferedWriter(); private val r = p.inputStream.bufferedReader()
    @Synchronized fun ask(l: String): String { w.write(l); w.newLine(); w.flush(); return r.readLine() }
    fun to(ms: Double) = ask("T ${ms.toLong()}"); fun event(at: Double, kind: Char, v: Int) = ask("E ${at.toLong()} $kind $v")
    private fun st(i: Int) = ask("S").split(" ")[i].toLong()
    val age get() = st(0); val packets get() = st(1); val liveSteps get() = st(2).toInt(); fun bank(r: Int) = st(3 + r).toInt(); fun switch(r: Int) = st(5 + r).toInt(); val saves get() = st(7).toInt(); fun boot(r: Int) = st(8 + r).toInt()
    fun block(k: Int, b: Int, flash: Boolean) = ask("B $k $b ${if (flash) 1 else 0}"); fun spoil(k: Int, b: Int, v: Int) = ask("X $k $b $v") }
private val lines = ArrayList<String>()
fun note(s: String) = synchronized(lines) { World.ask("L").split('\u001f').filter { it.isNotEmpty() }.forEach { lines.add(it) }; lines.add("%8.2f ".format(Fast.ms / 1000) + s); Unit }

sealed class Act { object Go : Act(); object LoseRequest : Act(); object LoseAnswer : Act(); class Late(val ms: Double) : Act() }   // Late: the phone falls asleep on it
class Ask(val path: String, val fn: Int, val data: String, val state: Boolean, val phase: String, val bank: Int, val nth: Int)        // bank: the one the walk has chosen last (0x80 + b: rates); nth: the nth such request on this bank in this phase
/** Bluetooth: one request at a time, in their order, as Rxv2Ble has it. An answer that is lost costs 14 s (/api/msp) or 4 s. */
class Rxv2Ble {
    class Response(val code: Int, val contentType: String, val location: String, val body: ByteArray)
    sealed class State { object Idle : State(); data class Ready(val name: String) : State() }
    @Volatile var state: State = State.Ready("Test"); @Volatile var breaks = 0; @Volatile var phase = ""; @Volatile var bank = -1; @Volatile var hook: (Ask) -> Act = { Act.Go }
    private val seen = HashMap<String, Int>(); private val bg = Executors.newSingleThreadExecutor { r -> Thread(r).apply { isDaemon = true } }
    fun cut(ms: Double) { note("THE LINK BREAKS"); state = State.Idle; breaks++; after(ms) { state = State.Ready("Test"); note("the link is back"); SessionCache.connectionStarted() } }
    fun request(method: String, path: String, headers: Map<String, String>, body: ByteArray?, conn: Int = -1, cb: (kotlin.Result<Response>) -> Unit) { val b0 = breaks; bg.execute {
        fun gone() = state !is State.Ready || b0 != breaks || (conn >= 0 && conn != breaks)
        fun hold(ms: Double) { val end = Fast.ms + ms; while (Fast.ms < end && !gone()) Thread.sleep(0, 500_000) }
        fun finish(ms: Double, r: Response?) { hold(ms); cb(if (r == null || gone()) kotlin.Result.failure(Exception("no answer")) else kotlin.Result.success(r)) }
        if (gone()) { finish(0.0, null); return@execute }
        hold(35.0); val q = path.substringAfter("?", "").split("&").filter { it.contains("=") }.associate { it.substringBefore("=") to it.substringAfter("=") }; val bare = path.substringBefore("?"); val fn = q["fn"]?.toIntOrNull() ?: 0; val data = q["data"] ?: ""
        if (fn == 210) bank = data.toIntOrNull(16) ?: -1
        val what = "$phase $bare $fn $bank"; val nth = (seen[what] ?: 0) + 1; seen[what] = nth
        val act = hook(Ask(path, fn, data, bare == "/api/state.json", phase, bank, nth)); val dead = if (fn > 0) 14000.0 else 4000.0
        if (act is Act.LoseRequest) { note("$path LOST on its way"); finish(dead, null); return@execute }
        var code = 200; var type = "application/json"; var out = "{}"; var end = Fast.ms; World.to(end)
        if (fn > 0) { val a = World.ask("M $fn ${data.ifEmpty { "-" }} ${if ("walk" in q) 1 else 0} ${q["home"] ?: "-"}").split(" "); code = a[0].toInt(); end = a[1].toDouble(); type = "text/plain"
            out = if (code == 409) "ARMED - the flight controller says it is armed. Disarm first." else if (a[2] == "-") "" else a[2]
            if (fn in listOf(101, 210, 202, 95, 149, 147, 204, 250) || code != 200) note("app MSP $fn${if (fn == 210) " $data home ${q["home"] ?: "-"}" else ""} -> $code (the flight controller is on ${World.bank(0) + 1}/${World.bank(1) + 1})")
        } else if (bare == "/api/state.json") { note("app looks: the transmitter heard ${World.age} ms ago")
            out = JSONObject().put("dongle", dongle).put("info", JSONObject().put("name", "Test").put("fw_version", "0.9.932")).put("rf", JSONObject().put("packets", World.packets).put("last_pkt_ms", World.age).put("armed", false)).toString()
        } else if (bare == "/api/flights.json") out = "[]"
        val ready = maxOf(0.0, end - Fast.ms); val r = Response(code, type, "", out.toByteArray())
        when (act) { is Act.LoseAnswer -> { note("   its answer LOST"); finish(dead, null) }; is Act.Late -> { note("   the phone falls asleep"); finish(act.ms, r) }; else -> finish(ready + if (fn > 0) 45 else 190, r) } } }
}

// ---- one scene
@Volatile var dongle = false; val link = Rxv2Ble(); val app = Lifted(link); var me = ""
class End(val ok: Boolean, val error: String, val warn: String, val page: String = "")
/** What rotorflight-backup.html writes under the button at the end of a restore: its own code (page_says.js). */
fun page(json: String): String { val p = ProcessBuilder("node", System.getenv("PAGE_SAYS"), System.getenv("PAGE"), json).redirectErrorStream(true).start(); val o = p.inputStream.bufferedReader().readText().trim(); if (p.waitFor() != 0) { println("FAIL $me: $o"); exitProcess(1) }; return org.json.JSONTokener(o).nextValue() as String }
fun wait(says: () -> String): JSONObject { val until = Fast.ms + 900_000; while (true) { val o = JSONObject(says()); if (o.getString("phase") == "done") { note("END " + o.toString().take(400)); return o }; if (Fast.ms > until) { note("*** it never ends"); return JSONObject().put("ok", false).put("failures", 99).put("error", "never").put("warn", "never") }; Thread.sleep(2) } }
fun snapshot(): End { link.phase = "backup"; link.bank = World.bank(0); app.backup(); val o = wait { app.backupSays() }; return End(o.getBoolean("ok"), o.getString("error"), o.getString("warn")) }
fun restore(): End { link.phase = "restore"; link.bank = World.bank(0); app.restore(); val o = wait { app.restoreSays() }; return End(o.getInt("failures") == 0, o.getString("error"), o.getString("warn"), page(app.restoreSays())) }
val KIND = listOf("PIDs", "advanced PIDs", "governor profile", "rescue", "rates"); var was = listOf<List<String>>()
/** Everything is changed by somebody after the backup: a restore has 30 blocks to write. */
fun spoil() { was = (0..4).map { k -> (0..5).map { World.block(k, it, true) } }; for (k in 0..4) for (b in 0..5) World.spoil(k, b, 99) }
/** The flash against the backup: blocks that lie in another bank, and how many are not back. */
fun flash(): Pair<List<String>, Int> { val s = ArrayList<String>(); var m = 0; for (k in 0..4) for (b in 0..5) { val x = World.block(k, b, true); if (x == was[k][b]) continue; val from = was[k].indexOf(x); if (from >= 0) s.add("${KIND[k]} of bank ${b + 1} are bank ${from + 1}'s") else m++ }; return Pair(s, m) }
fun at(ms: Double, kind: Char, v: Int = 0) = World.event(Fast.ms + ms, kind, v)     // o/f transmitter on/off, s its bank switch (S: just behind the board's next look), r its rates switch, d the flight controller silent, a armed
/** The transmitter on for a moment, its bank switch moved to bank (index) or not. */
fun moment(from: Double = 0.0, long: Double = 600.0, to: Int? = null) { at(from, 'o'); if (to != null) at(from + 40, 's', to); at(from + long, 'f') }
var bad = 0; fun ok(c: Boolean, what: String) { if (!c) bad++; println((if (c) "PASS " else "FAIL ") + me + ": " + what) }
/** Twelve quiet seconds, then he goes to fly, his switches where they are: which bank? */
fun home() { val live = World.liveSteps; ok(live == 0, "under a live transmitter the walk chose $live banks other than home"); var t = Fast.ms; World.to(t); t += 12_000; World.to(t); World.event(t + 10, 'o', 0); World.to(t + 1500); note("he flies")
    ok(World.bank(0) == World.switch(0) && World.bank(1) == World.switch(1), "flown on bank ${World.bank(0) + 1}/${World.bank(1) + 1}, his switches say ${World.switch(0) + 1}/${World.switch(1) + 1}") }
/** The bank it was saved on is the one it starts on: the switch's. */
fun boot() = ok(World.boot(0) == World.switch(0) && World.boot(1) == World.switch(1), "saved on bank ${World.boot(0) + 1}/${World.boot(1) + 1}, his switches say ${World.switch(0) + 1}/${World.switch(1) + 1}")
fun begin(kind: String, bank: Int = 3, word: Int = 15) { dongle = kind == "dongle"; World.ask("I ${if (dongle) 1 else 0} $word $bank"); World.to(Fast.ms); SessionCache.connectionStarted() }
var once = false; fun first(): Boolean { if (once) return false; once = true; return true }
/** whole = every block is back in the flash and the page says so; else what the page must say. */
fun judge(r: End, whole: Boolean, says: String? = null) { val f = flash(); ok(f.first.isEmpty(), if (f.first.isEmpty()) "no block lies in another bank" else f.first.joinToString(", "))
    if (whole) ok(f.second == 0 && r.page.startsWith("✅"), "${f.second} blocks not restored; the page: ${r.page.take(150)}") else ok(f.second == 0 || !r.page.startsWith("✅"), "${f.second} blocks not restored; the page: ${r.page.take(260).replace("\n", " / ")}")
    if (says != null) ok(r.page.contains(says), "the page says \"$says\"") }
fun hook(f: (Ask) -> Act) { link.hook = f }
fun quietly(ms: Double) { val t = Fast.ms; World.to(t); World.to(t + ms) }
fun editHex(b: Int): String { val h = IntArray(34) { 7 }; h[0] = b + 1; h[1] = 1; h[2] = 77; return h.joinToString("") { "%02X".format(it) } }
fun edits(): String { link.phase = "edits"; Shown.gone = false; Ui.post { app.edits(listOf(1, 2, 4).map { SessionCache.PendingEdit(202, editHex(it), "PIDs", it) }) }; val until = Fast.ms + 200_000; while (!Shown.gone && Fast.ms < until) Thread.sleep(2); note("THE APP: " + Shown.text); return Shown.text }
/** The banks whose flash holds an edit - 100 + b when it is another bank's. */
fun edited(): List<Int> = (0..5).mapNotNull { b -> val x = World.block(0, b, true); if (x.substring(4, 6) == "4D") (if (x.substring(0, 2).toInt(16) - 1 == b) b else 100 + b) else null }

val scenes: List<Pair<String, () -> Unit>> = listOf(
    "receiver-backup-and-restore" to { begin("receiver"); val b = snapshot(); ok(b.ok && b.warn.isEmpty(), "backed up, nothing to warn of"); spoil(); judge(restore(), whole = true); boot(); home() },
    "dongle-backup-and-restore" to { begin("dongle"); val b = snapshot(); ok(b.ok && b.warn.isEmpty(), "backed up, nothing to warn of"); spoil(); judge(restore(), whole = true); boot(); home() },
    // One answer lost (14 s): the board puts the banks back. Then the switch moves to the very bank the walk had stood on
    "dongle-lost-then-moved" to { begin("dongle"); hook { a -> if (a.fn == 94 && a.bank == 1 && first()) { moment(from = 8500.0, to = 1); Act.LoseAnswer } else Act.Go }; val b = snapshot(); ok(b.ok, "backed up"); home() },
    "receiver-asleep-then-moved" to { begin("receiver"); hook { a -> if (a.state && a.bank == 1 && first()) { moment(from = 9000.0, long = 1000.0, to = 1); Act.Late(20_000.0) } else Act.Go }; val b = snapshot(); ok(b.warn.isNotEmpty(), "he is told: ${b.warn}"); home() },
    // No transmitter at all: the look behind a block gets no answer, twice; the board has put the banks back meanwhile
    "receiver-two-looks-lost" to { begin("receiver", bank = 0); snapshot(); spoil(); hook { a -> if (a.fn == 101 && a.bank == 1) (if (a.nth == 2) Act.LoseRequest else if (a.nth == 3) Act.LoseAnswer else Act.Go) else Act.Go }; judge(restore(), whole = true); home() },
    "dongle-two-looks-lost" to { begin("dongle", bank = 0); snapshot(); spoil(); hook { a -> if (a.fn == 101 && a.bank == 1) (if (a.nth == 2) Act.LoseRequest else if (a.nth == 3) Act.LoseAnswer else Act.Go) else Act.Go }; judge(restore(), whole = true); home() },
    // The transmitter on for a moment
    "receiver-tx-in-a-backup" to { begin("receiver"); hook { a -> if (a.fn == 148 && a.bank == 4 && first()) moment(); Act.Go }; val b = snapshot(); ok(!b.ok && b.warn.isNotEmpty(), "stopped, and he is told: ${b.warn}"); home() },
    "receiver-tx-moves-in-a-backup" to { begin("receiver"); hook { a -> if (a.fn == 148 && a.bank == 4 && first()) moment(to = 1); Act.Go }; val b = snapshot(); ok(!b.ok && b.warn.isNotEmpty(), "stopped, and he is told"); home() },
    "receiver-tx-moves-to-the-next-step" to { begin("receiver"); hook { a -> if (a.state && a.bank == 1 && first()) moment(from = 100.0, to = 2); Act.Go }; val b = snapshot(); ok(b.warn.isNotEmpty(), "he is told"); home() },
    "receiver-tx-between-look-and-step" to { begin("receiver"); hook { a -> if (a.state && a.bank == 1 && first()) moment(from = 100.0); Act.Go }; val b = snapshot(); ok(b.warn.isNotEmpty(), "he is told"); home() },
    "receiver-tx-on-the-way-home" to { begin("receiver"); hook { a -> if (a.fn == 101 && a.bank == 0x85 && a.nth == 2 && first()) moment(from = 1.0, to = 1); Act.Go }; val b = snapshot(); ok(b.warn.isNotEmpty(), "he is told"); home() },
    "receiver-tx-before-the-first-look" to { begin("receiver", bank = 1); hook { a -> if (a.fn == 210) once = true; if (a.state && a.nth == 3 && first()) { moment(from = 200.0, long = 500.0, to = 4); Act.LoseRequest } else Act.Go }; val b = snapshot(); ok(!b.ok, "noticed: ${b.error}"); home() },
    "receiver-tx-moves-in-a-restore" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.fn == 94 && a.bank == 1 && first()) moment(to = 0); Act.Go }; val r = restore(); judge(r, whole = false, says = "run the restore again"); ok(flash().second > 20, "nothing was written after that: ${flash().second} blocks"); ok(r.page.contains("bank switch"), "... and what to do about the bank"); home() },
    "receiver-tx-in-a-restore" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.fn == 95 && a.bank == 1 && first()) moment(from = 200.0); Act.Go }; val r = restore(); judge(r, whole = false, says = "restore stopped"); ok(flash().second > 20, "nothing was written after that: ${flash().second} blocks"); home() },
    // The same, and the look for it lost on its way: the banks go home when the transmitter is no longer live
    "receiver-tx-in-a-restore-noticed-late" to { begin("receiver"); snapshot(); spoil(); var lost = 0; hook { a -> if (a.fn == 95 && a.bank == 1 && first()) moment(from = 200.0, long = 300.0); if (once && a.state && lost < 1) { lost++; Act.LoseRequest } else Act.Go }; judge(restore(), whole = false, says = "restore stopped"); home() },
    "receiver-tx-on-the-way-home-of-a-restore" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 210 && a.data == "80" && first()) moment(from = 1.0, to = 1); Act.Go }; val r = restore(); ok(r.page.contains("bank switch"), "he is told: ${r.page.takeLast(120).replace("\n", " ")}"); home() },
    // A dongle does not hear its transmitter. The bank switch moves between the board's own look and the block behind it: the block lands in the switch's bank, and he must run the restore again
    "dongle-switch-moves-inside-a-write" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 95 && a.bank == 1 && first()) { at(1.0, 'o'); at(2.0, 'S', 0) }; Act.Go }; val r = restore(); val f = flash(); ok(f.first.isNotEmpty(), "(the scene has met its moment: ${f.first.joinToString(", ")})"); ok(r.page.contains("run the restore again"), "the page: ${r.page.take(200)}"); home() },
    // ... and the look behind that block is lost once, 14 s; ... and a flick: it moves away and back at once, the block lands in his own bank
    "dongle-switch-moves-inside-a-write-look-lost" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 95 && a.bank == 1 && first()) { at(1.0, 'o'); at(2.0, 'S', 0) }; if (a.phase == "restore" && a.fn == 101 && a.bank == 1 && a.nth == 2) Act.LoseAnswer else Act.Go }; val r = restore(); val f = flash(); ok(f.first.isNotEmpty(), "(the scene has met its moment: ${f.first.joinToString(", ")})"); ok(r.page.contains("run the restore again"), "the page: ${r.page.take(200)}"); home() },
    "dongle-switch-flicks-inside-a-write" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 95 && a.bank == 5 && first()) { at(1.0, 'o'); at(2.0, 'D', 0) }; Act.Go }; val r = restore(); val f = flash(); ok(f.first.isNotEmpty(), "(the scene has met its moment: ${f.first.joinToString(", ")})"); ok(r.page.contains("run the restore again"), "the page: ${r.page.take(200)}"); home() },
    // ... it moves in the middle of a bank's reads: that bank is read once more, and the backup holds every bank's own
    "dongle-switch-moves-in-a-backup" to { begin("dongle"); hook { a -> if (a.phase == "backup" && a.fn == 148 && a.bank == 2 && first()) { at(1.0, 'o'); at(5.0, 's', 4) }; Act.Go }; val b = snapshot(); ok(b.ok, "backed up"); spoil(); judge(restore(), whole = true); boot(); home() },
    // ARMED in the middle, just before a choice of bank that is answered and not done; disarmed a minute later
    "dongle-armed-in-a-backup" to { begin("dongle"); hook { a -> if (a.fn == 210 && a.data == "03" && first()) { at(1.0, 'o'); at(2.0, 'a', 1); at(60_000.0, 'a', 0) }; Act.Go }; val b = snapshot(); ok(!b.ok && b.error.contains("model is armed") && b.warn.contains("bank switch"), "not backed up, and he is told: ${b.error} / ${b.warn}"); quietly(70_000.0); home() },
    "dongle-armed-in-a-restore" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 210 && a.data == "02" && first()) { at(1.0, 'o'); at(2.0, 'a', 1); at(60_000.0, 'a', 0) }; Act.Go }; val t = Fast.ms; val r = restore(); judge(r, whole = false, says = "NOTHING IS SAVED: the model is armed"); ok(r.page.contains("bank switch"), "... and what to do about the bank"); ok(Fast.ms - t < 60_000, "it stops at once: ${((Fast.ms - t) / 1000).toInt()} s"); quietly(70_000.0); home() },
    "dongle-armed-before-a-restore" to { begin("dongle"); snapshot(); spoil(); at(1.0, 'o'); at(2.0, 'a', 1); World.to(Fast.ms + 600); val t = Fast.ms; val r = restore(); judge(r, whole = false, says = "the model is armed — nothing was written"); ok(Fast.ms - t < 20_000, "at once: ${((Fast.ms - t) / 1000).toInt()} s"); at(1.0, 'a', 0); home() },
    // His switch moves to the very bank the walk came from, and he arms at once: that is its word, after the flight too
    "dongle-switch-moves-back-and-armed" to { begin("dongle"); hook { a -> if (a.fn == 94 && a.bank == 2 && first()) { at(1.0, 'o'); at(5.0, 's', 1); at(60.0, 'a', 1); at(60_000.0, 'a', 0) }; Act.Go }; val b = snapshot(); ok(!b.ok && b.error.contains("model is armed"), "not backed up: ${b.error}"); quietly(70_000.0); home() },
    // One answer lost behind a block that was written: the board puts the banks back meanwhile. Nothing has moved, and nothing is said to have moved
    "dongle-one-look-lost" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 101 && a.bank == 1 && a.nth == 2) Act.LoseAnswer else Act.Go }; judge(restore(), whole = true); boot(); home() },
    "receiver-one-look-lost" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 101 && a.bank == 1 && a.nth == 2) Act.LoseAnswer else Act.Go }; judge(restore(), whole = true); boot(); home() },
    // The wire loses the answer to a choice of bank: done, and the board tells the phone that nobody knows
    "dongle-choice-answer-lost" to { begin("dongle"); hook { a -> if (a.fn == 210 && a.nth == 1 && (a.data == "02" || a.data == "82")) at(0.0, 'l', 210); Act.Go }; val b = snapshot(); ok(b.ok && b.warn.isEmpty(), "backed up: ${b.error} ${b.warn}"); spoil(); judge(restore(), whole = true); boot(); home() },
    // The transmitter on, and armed, all while one bank is read: never "not backed up" without a reason
    "receiver-tx-and-armed-in-a-backup" to { begin("receiver"); hook { a -> if (a.fn == 112 && a.bank == 2 && first()) { at(1.0, 'o'); at(400.0, 'a', 1); at(30_000.0, 'a', 0); at(31_000.0, 'f') }; Act.Go }; val b = snapshot(); ok(!b.ok && b.error.contains("transmitter came on") && b.warn.isNotEmpty(), "not backed up: ${b.error} / ${b.warn}") },
    // (from the independent reader, 24 Dec 2026) He arms in the very moment the board itself puts the banks back; his three-position switch passes through a middle bank while a block is written, and
    // moves on (or to the walk's own bank) before it is read back; the phone asleep on the read-back, or the write's answer lost: no false alarm
    "dongle-armed-in-the-put-back" to { begin("dongle"); hook { a -> if (a.fn == 94 && a.bank == 1 && first()) { after(1.0) { link.cut(3000.0) }; at(1.0, 'o'); at(2500.0, 'A'); at(40_000.0, 'a', 0) }; Act.Go }; val b = snapshot(); ok(!b.ok, b.error); quietly(70_000.0); home() },
    "dongle-switch-passes-inside-a-write" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 95 && a.bank == 1 && first()) { at(1.0, 'o'); at(2.0, 'S', 0); at(200.0, 's', 4) }; Act.Go }; val r = restore(); val f = flash(); ok(f.first.isNotEmpty(), "(the scene has met its moment: ${f.first.joinToString(", ")})"); ok(r.page.contains("run the restore again"), "the page: ${r.page.take(200)}"); home() },
    "dongle-switch-passes-to-the-walks-bank" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 95 && a.bank == 1 && first()) { at(1.0, 'o'); at(2.0, 'S', 0); at(200.0, 's', 1) }; Act.Go }; val r = restore(); val f = flash(); ok(f.first.isNotEmpty(), "(the scene has met its moment: ${f.first.joinToString(", ")})"); ok(r.page.contains("run the restore again"), "the page: ${r.page.take(200)}") },
    "dongle-asleep-on-the-read-back" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 95 && a.bank == 1 && a.nth == 1) Act.Late(12_000.0) else Act.Go }; judge(restore(), whole = true); boot(); home() },
    "dongle-writes-answer-lost" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 95 && a.bank == 1 && a.nth == 1) Act.LoseAnswer else Act.Go }; judge(restore(), whole = true); boot(); home() },
    // ... it passes, and the read-back of that block is lost, 14 s: the look behind it says that the switch has moved
    "dongle-switch-passes-read-back-lost" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 95 && a.bank == 1 && first()) { at(1.0, 'o'); at(2.0, 'S', 0); at(200.0, 's', 4) }; if (a.phase == "restore" && a.fn == 94 && a.bank == 1 && a.nth == 2) Act.LoseAnswer else Act.Go }; val r = restore(); val f = flash(); ok(f.first.isNotEmpty(), "(the scene has met its moment: ${f.first.joinToString(", ")})"); ok(r.page.contains("run the restore again"), "the page: ${r.page.take(200)}"); home() },
    "receiver-writes-answer-lost" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.phase == "restore" && a.fn == 95 && a.bank == 1 && a.nth == 1) Act.LoseAnswer else Act.Go }; judge(restore(), whole = true); boot(); home() },
    // The save fails when every block is written - he has armed, or no answer; he does what the page says and runs it again: it finds everything there, and SAVES it
    "dongle-armed-at-the-save-then-again" to { begin("dongle"); snapshot(); spoil(); hook { a -> if (a.fn == 250 && first()) { at(1.0, 'o'); at(2.0, 'a', 1); at(20_000.0, 'a', 0) }; Act.Go }; val r = restore(); judge(r, whole = false, says = "NOTHING IS SAVED"); ok(r.page.contains("run the restore again"), "... and he is told to run it again"); Fast.sleep(30_000); judge(restore(), whole = true); home() },
    "receiver-save-unanswered-then-again" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.fn == 250 && a.nth <= 2) Act.LoseRequest else Act.Go }; val r = restore(); judge(r, whole = false, says = "NOTHING IS SAVED"); ok(r.page.contains("run the restore again"), "... and he is told to run it again"); judge(restore(), whole = true); val n = World.saves; restore(); ok(World.saves == n, "a third run has nothing to save"); home() },
    // Armed in the middle of a backup, he lands and does what the app says: backs up again. Behind its tick the model stands on his switch's bank
    "dongle-lands-and-backs-up-again" to { begin("dongle"); var down = 0.0; hook { a -> if (a.phase == "backup" && a.fn == 148 && a.bank == 2 && first()) { at(1.0, 'o'); at(20.0, 'a', 1); at(14_000.0, 'a', 0); down = Fast.ms + 14_000 }; Act.Go }; val b = snapshot(); ok(!b.ok && b.error.contains("back up again"), b.error); while (Fast.ms < down + 3000) Fast.sleep(200); val c = snapshot(); ok(c.ok, "the second one is good ${c.error}"); ok(World.bank(0) == World.switch(0), "straight behind its tick on bank ${World.bank(0) + 1}, his switch says ${World.switch(0) + 1}"); home() },
    // How a restore can end
    "receiver-fc-silent-at-the-end" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.bank == 0x85 && a.fn == 40 && first()) at(300.0, 'd', 1); Act.Go }; val r = restore(); judge(r, whole = false, says = "NOTHING IS SAVED"); ok(!r.page.contains("off and on"), "... and no advice that would lose what was written") },
    "receiver-fc-silent-for-a-while" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.bank == 2 && a.fn == 95 && first()) { at(1.0, 'd', 1); at(40_000.0, 'd', 0) }; Act.Go }; judge(restore(), whole = false, says = "Could not verify"); home() },
    "receiver-link-lost-in-the-middle" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.bank == 2 && a.fn == 95 && first()) after(1.0) { link.cut(3000.0) }; Act.Go }; judge(restore(), whole = false, says = "the link was lost and NOTHING IS SAVED"); ok(World.saves == 0, "nothing was saved behind it"); home() },
    "receiver-link-lost-at-the-save" to { begin("receiver"); snapshot(); spoil(); hook { a -> if (a.fn == 250 && first()) { after(1.0) { link.cut(3000.0) }; Act.LoseRequest } else Act.Go }; judge(restore(), whole = false, says = "the link was lost while the settings were being saved") },
    // Offline edits: PIDs for banks 2, 3 and 5; the transmitter on for a moment behind the second choice, its switch to bank 6
    "receiver-offline-edits" to { begin("receiver"); val s = edits(); ok(edited() == listOf(1, 2, 4), "each edit in its own bank, saved: banks ${edited().map { it + 1 }}"); ok(s.startsWith("✅"), s); boot(); home() },
    "receiver-tx-in-offline-edits" to { begin("receiver"); hook { a -> if (a.fn == 210 && a.data == "02" && first()) moment(from = 150.0, long = 200.0); Act.Go }; edits(); val e = edited(); ok(e.isEmpty() || e == listOf(1, 2, 4), "no edit in another bank: ${e.map { it + 1 }}"); home() },
    "receiver-tx-moves-in-offline-edits" to { begin("receiver", bank = 0); hook { a -> if (a.fn == 210 && a.data == "02" && first()) moment(from = 150.0, to = 5); Act.Go }; val s = edits(); val e = edited(); ok(e.isEmpty() || e == listOf(1, 2, 4), "no edit in another bank: ${e.map { it + 1 }}"); ok(e == listOf(1, 2, 4) || !s.startsWith("✅"), "the app: $s"); home() },
)
fun main(args: Array<String>) {
    if (args.isEmpty() || args[0] == "list") { scenes.forEach { println(it.first) }; exitProcess(0) }
    me = args[0]; val scene = scenes.firstOrNull { it.first == me } ?: run { println("FAIL no scene $me"); exitProcess(1) }
    SessionCache.init(android.content.Context(java.io.File(System.getenv("DOCS"))))
    Thread { while (true) { World.to(Fast.ms); Thread.sleep(1) } }.apply { isDaemon = true }.start()
    try { scene.second() } catch (e: Throwable) { ok(false, "it broke: $e"); e.printStackTrace() }
    if (bad > 0 || System.getenv("SHOW") != null) { note("---"); synchronized(lines) { println(lines.joinToString("\n")) } }
    exitProcess(if (bad == 0) 0 else 1)
}
