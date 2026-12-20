// THE PAIR: two transmitters (tx.cpp, each a library of its own), one air between them, one clock. argv: the master's library, the pupil's, a scene [and its words].
// The whole trace goes to stdout (TRACE), or the scene's own result lines alone.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <functional>
#include <dlfcn.h>
#include "host.h"
struct Mem { uint64_t id; bool elrs; const char *name; };
static const uint64_t PIPE[2] = {0xA1B2C3D4E5ull, 0x51627384A6ull};
struct World : Host {
    const Tx *tx[2] = {nullptr, nullptr}; uint32_t t = 1000; bool busy[2] = {false, false}; bool on[2] = {true, true}; bool print = true;
    struct R { int rate = 2; uint8_t ch = 0; uint64_t w = 0, r = 0; bool listening = false; std::vector<std::vector<uint8_t>> rx, ack; } r[2];
    bool modelOn = true; double share = 1, loss = 0; bool burst = false, keep = false, capturing = false; std::vector<uint8_t> captured; uint32_t rng = 20261217;
    std::vector<Mem> mem[2]; std::vector<std::pair<uint32_t, std::function<void()>>> script;
    int saves[2] = {0, 0}, savedUnused[2] = {0, 0}, reads[2] = {0, 0}, writes[2] = {0, 0}, modelGot = 0, answered = 0; uint64_t lastId = 0; char lastCmd = 0; uint32_t lines = 0; bool pin[2] = {false, false}; int pinHighs[2] = {0, 0};
    uint16_t ch[16] = {0};   // what the model has: the packets unpacked as the receiver does (Compress turned round)
    void heard(const uint8_t *b, uint8_t n) { uint16_t mask; memcpy(&mask, b, 2); if (n <= 4) return; uint16_t c[24] = {0}, u[40] = {0}; memcpy(c, b + 2, n - 2); for (int i = 0, p = 0; i + 2 < 24; i += 3) { u[p++] = c[i] >> 4; u[p++] = (uint16_t)(((c[i] & 0xF) << 8) | (c[i + 1] >> 8)); u[p++] = (uint16_t)(((c[i + 1] & 0xFF) << 4) | (c[i + 2] >> 12)); u[p++] = c[i + 2] & 0xFFF; }
        for (int i = 0, p = 0; i < 16; ++i) if (mask & (1 << i)) ch[i] = u[p++]; if (model_) { printf("%u HAS", t); for (int i = 0; i < 16; ++i) printf(" %u", ch[i]); printf("\n"); } }
    bool model_ = false; void say(const char *w) { printf("%u == %s\n", t, w); }
    double rnd() { rng = rng * 1103515245u + 12345u; return (double)((rng >> 8) & 0xFFFF) / 65536.0; }
    uint32_t now() override { return t; }
    void trace(int me, const char *l) override { ++lines; if (print) printf("%u %c %s\n", t, me ? 'P' : 'M', l); }
    void rate(int m, int v) override { r[m].rate = v; } void wpipe(int m, uint64_t p) override { r[m].w = p; } void rpipe(int m, uint64_t p) override { r[m].r = p; } void channel(int m, uint8_t c) override { r[m].ch = c; }
    void listen(int m, bool v) override { if (!v && !keep) r[m].ack.clear(); r[m].listening = v; }   // (RF24 1.4.10, stopListening: the transmit FIFO is emptied where acknowledgement payloads are on)
    void flushTx(int m) override { r[m].ack.clear(); } void flushRx(int m) override { r[m].rx.clear(); }
    bool available(int m) override { return !r[m].rx.empty(); } uint8_t size(int m) override { return r[m].rx.empty() ? 0 : (uint8_t)r[m].rx[0].size(); }
    void read(int m, uint8_t *b, uint8_t n) override { if (r[m].rx.empty()) { memset(b, 0, n); return; } memcpy(b, r[m].rx[0].data(), std::min<size_t>(n, r[m].rx[0].size())); r[m].rx.erase(r[m].rx.begin()); }
    void ackLoad(int m, const uint8_t *b, uint8_t n) override { std::vector<uint8_t> v(b, b + n); if (capturing) captured = v; if (r[m].ack.size() < 3) r[m].ack.push_back(v); }
    void go(int m) { if (busy[m] || !on[m] || !tx[m]) return; busy[m] = true; tx[m]->loop(); busy[m] = false; }
    bool write(int m, const uint8_t *b, uint8_t n) override {
        ++writes[m]; R &a = r[m], &o = r[1 - m];   // (an answer left unread stays: only a flush takes it)
        if (on[1 - m] && !a.listening && o.listening && a.rate == o.rate && a.ch == o.ch && a.w == o.r) {
            if (n == 24) { memcpy(&lastId, b + 8, 8); lastCmd = (char)b[0]; }
            if (burst || (loss > 0 && rnd() < loss)) return false;
            if (o.rx.size() < 3) o.rx.push_back(std::vector<uint8_t>(b, b + n));
            std::vector<uint8_t> k; if (!o.ack.empty()) { k = o.ack[0]; o.ack.erase(o.ack.begin()); }   // (the hardware answers with what lies in the FIFO)
            else if (share > 0 && rnd() < share && !busy[1 - m]) { capturing = true; captured.clear(); go(1 - m); capturing = false; k = captured; o.ack.clear(); }   // (or with what the pupil wrote for this very packet, in time)
            if (!k.empty() && a.rx.size() < 3) a.rx.push_back(k); ++answered; return true; }
        if (m == 0 && modelOn && a.rate == 2 && a.w == PIPE[0] && !a.listening) { ++modelGot; heard(b, n); return true; }
        return false; }
    void model(int m, uint32_t n, uint64_t &id, bool &e) override { ++reads[m]; if (n >= 1 && n <= mem[m].size()) { id = mem[m][n - 1].id; e = mem[m][n - 1].elrs; } else { id = 0; e = false; } }
    const char *modelName(int m, uint32_t n) override { return n >= 1 && n <= mem[m].size() ? mem[m][n - 1].name : "Not in use"; }
    void saved(int m, uint32_t n) override { ++saves[m]; if (!strcmp(modelName(m, n), "Not in use")) ++savedUnused[m]; } void pin10(int m, bool v) override { pin[m] = v; if (v) ++pinHighs[m]; }
    void clock() { ++t; for (size_t i = 0; i < script.size(); ++i) if (script[i].first == t) { auto f = script[i].second; f(); } }
    void tick(int m) override { clock(); go(1 - m); }
    void run(int ms) { const uint32_t e = t + (uint32_t)ms; while ((int32_t)(e - t) > 0) { clock(); go(0); go(1); } }
    void at(int ms, std::function<void()> f) { script.emplace_back(t + (uint32_t)ms, f); }
    void set(int m, const char *n, int64_t v) { tx[m]->set(n, v); } int64_t get(int m, const char *n) { return tx[m]->get(n); } void call(int m, const char *n, int64_t v = 0) { const bool b = busy[m]; busy[m] = true; tx[m]->call(n, v); busy[m] = b; }
} W;
static const Mem NOT = {0, false, "Not in use"};
static void memories(int m, std::vector<Mem> v) { v.resize(90, NOT); W.mem[m] = v; }
static const uint64_t IDA = 0x0000A1A2A3A4A5ull, IDB = 0x0000B1B2B3B4B5ull, IDZ = 0x0000999999999999ull;
static void begin(int pupilBoard, bool all) {   // both switched on; the pupil's memories: 1 another LDRC one, 2 an LDRC one of the master's id, 3 an ELRS one with another id, 4 an ELRS one of the master's id, 5 LDRC B
    memories(0, {{IDA, false, "Raw"}, {IDB, false, "Goblin"}, {IDZ, false, "Nobody's"}, {0, false, "No id"}});
    memories(1, {{0x1111, false, "Other"}, {IDA, false, "Raw L"}, {0x2222, true, "Other E"}, {IDA, true, "Raw E"}, {IDB, false, "Goblin"}});
    if (pupilBoard > 10) { pupilBoard -= 10; W.set(1, "AutoModelSelect", 0); }   // (the pupil's own choice stands: 13 - the ELRS memory stays in its board)
    for (int m = 0; m < 2; ++m) { W.set(m, "TeensyMACAddPipe", (int64_t)PIPE[m]); W.set(m, "BuddyMACAddPipe", (int64_t)PIPE[0]); W.set(m, "stickBase", m ? 300 : 0); W.set(m, "lever1", 1); }
    W.set(0, "BuddyMasterOnWireless", 1); W.set(0, "BuddyControlled", 0xFF7F); W.set(0, "BuddyHasAllSwitches", all); W.set(1, "BuddyPupilOnWireless", 1); W.set(1, "ModelNumber", pupilBoard);
    W.call(0, "start"); W.call(1, "start"); W.run(1500); }
static void fly(int motorM = 3, int motorP = 3) { for (int m = 0; m < 2; ++m) W.set(m, "lever1", 3); W.set(0, "lever2", motorM); W.set(1, "lever2", motorP); W.run(400); }
static void scene(const std::string &s, int board) {
    if (s == "switch") { for (int all = 0; all < 2; ++all) { if (!all) begin(board, false); else W.set(0, "BuddyHasAllSwitches", 1); fly();
            for (int p : {1, 3, 2, 3, 1, 2, 1}) { W.set(0, "lever4", p); W.run(900); }
            W.set(0, "lever4", 3); for (int k = 0; k < 4; ++k) { W.set(0, "lever2", k & 1 ? 3 : 1); W.run(500); W.set(1, "lever2", k & 2 ? 3 : 1); W.run(500); W.set(0, "lever3", 1 + k % 3); W.run(300); W.set(1, "lever3", 3 - k % 3); W.run(300); } W.set(0, "lever4", 1); W.run(300); } }
    else if (s == "lost") { begin(board, false); fly(); W.set(0, "lever4", 3); W.run(1500); for (int ms : {60, 300, 700, 3000, 9000}) { W.on[1] = false; W.r[1].listening = false; W.run(ms); W.on[1] = true; W.call(1, "listen"); W.run(2500); } W.burst = true; W.run(2000); W.burst = false; W.run(2000); }
    else if (s == "masterlost") { begin(board, true); fly(); W.set(0, "lever4", 3); W.run(1500); for (int ms : {60, 700, 5000}) { W.on[0] = false; W.run(ms); W.on[0] = true; W.run(2500); } }
    else if (s == "modellost") { begin(board, false); fly(); W.set(0, "lever4", 3); W.run(1500); for (int ms : {200, 2500, 5000}) { W.modelOn = false; W.run(ms); W.modelOn = true; W.run(2500); } W.call(0, "red"); W.run(500); W.set(0, "lever4", 2); W.run(500); W.call(0, "red"); W.run(1500); }
    else if (s == "models") { begin(board, false); W.set(0, "lever4", 3); W.run(1000); for (int n : {2, 1, 3, 1, 4, 2, 4, 3, 4, 1}) { W.call(0, "choose", n); W.run(2500); } W.set(1, "AutoModelSelect", 0); for (int n : {2, 1, 3}) { W.call(0, "choose", n); W.run(800); } }
    else if (s == "waits") { begin(board, false); fly(); W.set(0, "lever4", 3); W.run(1000); W.at(700, [] { W.set(0, "lever4", 1); }); W.at(1200, [] { W.set(0, "lever4", 3); }); W.call(0, "wait", 2000); W.run(700); W.set(0, "lever4", 2); W.run(500); W.call(0, "wait", 1000); W.call(1, "wait", 1500); W.run(700); W.call(1, "wait", 400); W.run(700); }
    else if (s == "page") { begin(board, false); W.set(0, "lever4", 3); W.run(1000); W.set(1, "pageP", 0); W.set(1, "pageM", 0); W.call(1, "page"); W.run(1200); W.set(1, "pageP", 1); W.call(1, "page"); W.run(1500); W.set(0, "pageM", 1); W.set(0, "pageP", 0); W.call(0, "page"); W.run(1200);   // (left with Master still ticked, the switch held)
        W.set(0, "lever4", 1); W.run(300); W.set(0, "pageM", 0); W.call(0, "page"); W.run(1200); W.set(0, "pageM", 1); W.call(0, "page"); W.run(600); W.set(0, "lever4", 3); W.run(900);   // (Master unticked with the switch released; ticked again)
        fly(); W.set(1, "pageP", 0); W.call(1, "page"); W.run(300); W.set(1, "pageP", 1); W.call(1, "page"); W.run(1000); W.set(0, "PupilIsAlive", 0); W.set(1, "FlightRestart", 1); W.call(1, "warn"); W.call(0, "warn"); W.run(500); }
    else if (s == "untick2" || s == "untick3" || s == "untick2r" || s == "untick3r") {   // MASTER UNTICKED WITH THE SWITCH HELD at nudge (2) or Buddy (3); ticked again with it still held, or released (r)
        begin(board, false); fly(); W.set(0, "stickBase", 500); W.set(0, "lever4", s[6] - '0'); W.run(1500); W.set(0, "lever2", 1); W.run(400); W.set(0, "pageM", 0); W.set(0, "pageP", 0); W.call(0, "page"); W.say("UNTICKED"); W.run(2000);
        W.set(0, "lever2", 3); W.run(600); W.set(0, "lever2", 1); W.run(200); W.say("OFF AGAIN"); W.run(1500); if (s.size() > 7) { W.set(0, "lever4", 1); W.run(300); } W.set(0, "pageM", 1); W.call(0, "page"); W.run(600); W.say("TICKED"); W.run(1500); W.set(0, "lever2", 3); W.run(800); }
    else if (s == "params") { begin(board, false); fly(); W.set(0, "lever4", 3); W.share = 0.5; W.run(1000); for (int k = 0; k < 10; ++k) { W.set(1, "ParametersToBeSentPointer", 3); W.set(1, "ParamPause", k & 1); W.run(120); } W.set(1, "ParametersToBeSentPointer", 0); W.run(500); }
    else if (s == "storm") { begin(board, false); fly(); uint32_t q = 7; auto n = [&](int m) { q = q * 1103515245u + 12345u; return (int)((q >> 8) % (uint32_t)m); };
        for (int k = 0; k < 220; ++k) { switch (n(13)) { case 0: W.on[1] = !W.on[1]; W.r[1].listening = false; if (W.on[1]) W.call(1, "listen"); break; case 1: W.burst = !W.burst; break; case 2: W.loss = n(4) * 0.2; break; case 3: W.share = n(5) * 0.25; break; case 4: case 5: W.set(0, "lever4", 1 + n(3)); break;
            case 6: W.set(0, "lever2", 1 + 2 * n(2)); break; case 7: W.set(1, "lever2", 1 + 2 * n(2)); break; case 8: W.set(0, "lever1", 1 + 2 * n(2)); break; case 9: W.set(0, "BuddyHasAllSwitches", n(2)); break; case 10: W.call(0, "choose", 1 + n(4)); break; case 11: W.modelOn = !W.modelOn; break; default: W.call(n(2), "wait", 20 + n(300)); }
            W.run(10 + n(200)); } }
    else { fprintf(stderr, "scene %s?\n", s.c_str()); exit(3); } }
int main(int argc, char **argv) {
    if (argc < 5) return 2;
    for (int m = 0; m < 2; ++m) { void *h = dlopen(argv[1 + m], RTLD_NOW | RTLD_LOCAL); if (!h) { fprintf(stderr, "%s\n", dlerror()); return 2; } W.tx[m] = ((const Tx *(*)())dlsym(h, "txEntry"))(); W.tx[m]->init(&W, m); }
    const std::string s = argv[3]; const int board = atoi(argv[4]); W.share = argc > 5 ? atof(argv[5]) : 1; W.keep = argc > 6 && atoi(argv[6]); W.model_ = s.rfind("untick", 0) == 0;
    if (s == "match") {   // argv 7..: the master's model: elrs, its id, its D0 mark; the pupil's id of "the same heli" marked D0 too; which of them the pupil holds (1: LDRC, 2: ELRS, 4: one with no id)
        W.print = argc > 12; const bool me = atoi(argv[7]); const uint64_t mid = strtoull(argv[8], nullptr, 16), pid = strtoull(argv[9], nullptr, 16); const int hold = atoi(argv[10]); const int before = argc > 11 ? atoi(argv[11]) : 0;
        memories(0, {{IDZ, me, "Before"}, {mid, me, "The heli"}, {0, me, "No id"}}); std::vector<Mem> v = {{0x1111, false, "Other"}, {0x2222, true, "Other E"}}; v.push_back(hold & 1 ? Mem{pid, false, "Heli L"} : NOT); v.push_back(hold & 2 ? Mem{pid, true, "Heli E"} : NOT); if (hold & 4) v.push_back({0, me, "No id yet"}); memories(1, v);
        for (int m = 0; m < 2; ++m) { W.set(m, "TeensyMACAddPipe", (int64_t)PIPE[m]); W.set(m, "BuddyMACAddPipe", (int64_t)PIPE[0]); W.set(m, "stickBase", m ? 300 : 0); }
        W.set(0, "ModelNumber", before ? 1 : 2); W.set(0, "BuddyMasterOnWireless", 1); W.set(0, "BuddyControlled", 0xFF7F); W.set(1, "BuddyPupilOnWireless", 1); W.set(1, "ModelNumber", board); W.modelOn = !me;
        W.call(0, "start"); W.call(1, "start"); W.run(5000); if (before) { W.call(0, "choose", 2); W.run(3000); if (before == 2) { W.call(0, "choose", 3); W.run(3000); } } const int rd = W.reads[1], sv = W.saves[1]; const uint32_t ln = W.lines; W.run(10000); (void)ln;
        printf("RESULT sent=%llx cmd=%c pupil=%lld elrs=%lld reads=%d saves=%d savedUnused=%d laterReads=%d laterSaves=%d pin10=%d alive=%lld answered=%d\n", (unsigned long long)W.lastId, W.lastCmd, (long long)W.get(1, "ModelNumber"), (long long)W.get(1, "ElrsModel"), W.reads[1], W.saves[1], W.savedUnused[1], W.reads[1] - rd, W.saves[1] - sv, W.pinHighs[1], (long long)W.get(1, "MasterIsAlive"), W.answered);
        return 0; }
    scene(s, board); printf("END lines=%u writes=%d/%d model=%d answered=%d pin10=%d/%d\n", W.lines, W.writes[0], W.writes[1], W.modelGot, W.answered, W.pinHighs[0], W.pinHighs[1]); return 0; }
