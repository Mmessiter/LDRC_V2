#!/usr/bin/env python3
"""Host test of THE MODEL MATCH AND A MEMORY SET TO ELRS (3 Dec 2026, priority one; found by the review of the ELRS driver for a release).
LDRC's model match (CompareModelsIDs, ModelMatch.h) loaded whichever memory held the receiver's ID - one set to ELRS too - and called it
connected: an LDRC model flown under a memory the module takes the link from at the next "ground", LDRC silent from then on.
The real routine is lifted out and run on the Mac over made-up model memories, three ways:
  was    as it was (as_test37.h, word for word);
  plain  as it is now in a build WITHOUT the ELRS driver (its #ifdef ELRS_TEST lines taken out): must be `was`, case for case;
  now    as it is now in a build WITH the driver: `was` wherever no memory is set to ELRS; and with such memories -
         never bound under one by the search; the pilot asked, and told which memory keeps the ID; nothing stored in one.
   python3 dev/test_modelmatch/test_modelmatch.py"""
import os, re, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
def src(rel): return open(os.path.join(ROOT, 'TransmitterCode', rel), encoding='utf-8', errors='replace').read()
def body(text):
    a = text.index('#define MACS_MATCHED'); b = text.rindex('#endif')
    return text[a:b]
def without_elrs(text):
    """the text as a build without -DELRS_TEST compiles it (#ifdef ELRS_TEST / #else / #endif, not nested)"""
    out, state = [], None
    for l in text.split('\n'):
        t = l.strip()
        if t == '#ifdef ELRS_TEST': assert state is None; state = 'in'; continue
        if t == '#else' and state: state = 'else'; continue
        if t == '#endif' and state: state = None; continue
        if state != 'in': out.append(l)
    assert state is None
    return '\n'.join(out)
NOW = body(src('include/ModelMatch.h')); WAS = body(open(os.path.join(HERE, 'as_test37.h'), encoding='utf-8').read())
assert '#ifdef ELRS_TEST' in NOW and 'ELRS' not in WAS
PLAIN = without_elrs(NOW)
def lift(text, head):
    lines = text.split('\n')
    for i, l in enumerate(lines):
        if l.startswith(head):
            for j in range(i + 1, len(lines)):
                if lines[j] == '}': return '\n'.join(lines[i:j + 1]) + '\n'
    raise SystemExit('cannot lift ' + head)
# (3 Dec 2026) the buddy PUPIL'S search for the master's model (BuddyWireless.h LoadCorrectModel): the same rule, the same three ways
BNOW = lift(src('include/BuddyWireless.h'), 'bool LoadCorrectModel(uint64_t ModelID)'); BWAS = lift(open(os.path.join(HERE, 'buddy_as_test39.h'), encoding='utf-8').read(), 'bool LoadCorrectModel(uint64_t ModelID)')
BPLAIN = without_elrs(BNOW)
# (17 Dec 2026) an ELRS master sends its model's id MARKED: the marks are the firmware's own lines (ElrsCrsf.h)
_E = src('include/ElrsCrsf.h').split('\n')
def line(head):
    g = [l for l in _E if l.startswith(head)]; assert len(g) == 1, head; return g[0] + '\n'
# (the search itself would take a memory with no id for a marked id of none: its ONE caller keeps that from it - and dev/test_buddypair runs it)
_B = src('include/BuddyWireless.h'); assert len(re.findall(r'(?<!bool )LoadCorrectModel\(', _B)) == 1 and 'if (marked ? (bare && !(ElrsModel && bare == ModelsMacUnionSaved.Val64)) : (bare != ModelsMacUnionSaved.Val64))' in _B, "no search for an ELRS master's model with no id"
MARKS = 'namespace ElrsCrsf {\n' + line('constexpr uint64_t BUDDY_ID_BYTE7') + ''.join(line('inline ' + h) for h in ('uint64_t buddyMarked(', 'bool buddyIsMarked(', 'uint64_t buddyBare(')) + '}\n' + ''.join(line('FLASHMEM ' + h) for h in ('uint64_t ElrsBuddyMark(', 'bool ElrsBuddyIsMarked(', 'uint64_t ElrsBuddyBare('))
assert '#ifdef ELRS_TEST' in BNOW and 'Elrs' not in BWAS and BPLAIN.split() == BWAS.split(), "the pupil's search in a build without the driver is the old one, word for word"
assert 'Elrs' not in PLAIN and 'ELRS' not in PLAIN, 'a build without the driver holds no word of ELRS'
PROG = r'''
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#define FLASHMEM
#define PSTR(s) (s)
#define ELRS_TEST
#define MAXMODELNUMBER 91
#define NOTFOUND 75
#define MMMATCHED 29
#define MMFOUND 28
#define BINDSUCCEEDED 26
// (strlcpy: macOS has it, as the Teensy's library does)
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { if (++fails < 30) fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)
union Mac { uint64_t Val64; uint8_t b[8]; };
static Mac ModelsMacUnion, ModelsMacUnionSaved;
static uint8_t ModelNumber = 1, Connect_MMmsg = 0, CurrentView = 0;
static bool ModelMatched, BuddyPupilOnWireless, ModelMatchFailed, AutoModelSelect, ModelIdentified, UseLog, AnnounceConnected, BoundFlag, ElrsModel;
static char ModelName[40]; static char pFrontView[] = "page FrontView";
// ---- the made-up memories
struct Mem { uint64_t mac; bool elrs; char name[40]; };
static Mem mem[MAXMODELNUMBER + 1];
static std::string said; static bool answer = false, radiosOff = false; static int binds = 0, boundUnder = 0, saves = 0; static bool boundElrs = false; static std::string asked, boxed;
static void ReadOneModel(uint8_t n) { ModelsMacUnionSaved.Val64 = mem[n].mac; ElrsModel = mem[n].elrs; strcpy(ModelName, mem[n].name); }
static void SaveOneModel(uint8_t n) { mem[n].mac = ModelsMacUnionSaved.Val64; mem[n].elrs = ElrsModel; ++saves; said += "save" + std::to_string(n) + ";"; }
static void SaveAllParameters() { said += "saveall;"; }
static void BindNow() { ++binds; boundUnder = ModelNumber; boundElrs = ElrsModel; BoundFlag = true; said += "bind" + std::to_string(ModelNumber) + ";"; }
static void UpdateModelsNameEveryWhere() { said += "names;"; }
static void LogModelMatched() { said += "logmatched;"; } static void LogModelFound() { said += "logfound;"; } static void LogModelNotFound() { said += "lognotfound;"; }
static void PlaySound(int s) { said += "sound" + std::to_string(s) + ";"; }
static bool GetConfirmation(char *page, char *msg) { asked = msg; said += std::string("ask[") + page + "|" + msg + "];"; return answer; }
static void MsgBox(char *page, char *msg) { boxed = msg; said += std::string("box[") + page + "|" + msg + "];"; }
static void GotoFrontView() { said += "front;"; }
static bool RadiosMustBeOff() { return radiosOff; }
static void CheckModelName() { said += "checkname;"; } static void ShowModelImage() { said += "image;"; }
static bool held = false;   // an LDRC model has been connected and may still be flying (the driver's latch)
''' + MARKS + r'''
namespace was {
''' + BWAS + r'''
''' + WAS + r'''
}
namespace plain {
''' + BPLAIN + r'''
''' + PLAIN + r'''
}
namespace now {
static bool ElrsLdrcFlies() { return held; }
bool ElrsLookRefused() { return false; }   // (20 Dec 2026: the look for an LDRC model is not the one that heard the receiver in these cases - its own are dev/test_ldrclook)
''' + BNOW + r'''
''' + NOW + r'''
}
struct State { Mem m[MAXMODELNUMBER + 1]; uint64_t mac, saved; uint8_t num, msg, view; bool f[9]; char name[40]; std::string said; int binds, under; };
static State keep() { State s; memcpy(s.m, mem, sizeof(mem)); s.mac = ModelsMacUnion.Val64; s.saved = ModelsMacUnionSaved.Val64; s.num = ModelNumber; s.msg = Connect_MMmsg; s.view = CurrentView;
    const bool f[9] = {ModelMatched, BuddyPupilOnWireless, ModelMatchFailed, AutoModelSelect, ModelIdentified, UseLog, AnnounceConnected, BoundFlag, ElrsModel}; memcpy(s.f, f, sizeof(f));
    memcpy(s.name, ModelName, 40); s.said = said; s.binds = binds; s.under = boundUnder; return s; }
static void put(const State &s) { memcpy(mem, s.m, sizeof(mem)); ModelsMacUnion.Val64 = s.mac; ModelsMacUnionSaved.Val64 = s.saved; ModelNumber = s.num; Connect_MMmsg = s.msg; CurrentView = s.view;
    ModelMatched = s.f[0]; BuddyPupilOnWireless = s.f[1]; ModelMatchFailed = s.f[2]; AutoModelSelect = s.f[3]; ModelIdentified = s.f[4]; UseLog = s.f[5]; AnnounceConnected = s.f[6]; BoundFlag = s.f[7]; ElrsModel = s.f[8];
    memcpy(ModelName, s.name, 40); said = s.said; binds = s.binds; boundUnder = s.under; }
static bool same(const State &a, const State &b) { return !memcmp(a.m, b.m, sizeof(a.m)) && a.mac == b.mac && a.saved == b.saved && a.num == b.num && a.msg == b.msg && a.view == b.view && !memcmp(a.f, b.f, sizeof(a.f)) && !memcmp(a.name, b.name, 40) && a.said == b.said && a.binds == b.binds && a.under == b.under; }
static unsigned rnd = 4711;
static unsigned r() { rnd = rnd * 1103515245u + 12345u; return (rnd >> 8) & 0xffff; }
static const uint64_t ID = 0x1122334455ull;
static void world(int current, bool elrsMemories)   // 90 memories with IDs of their own; the receiver that answers has ID
{
    memset(mem, 0, sizeof(mem));
    for (int n = 1; n < MAXMODELNUMBER; ++n) { mem[n].mac = 0x9000000000ull + n * 977u; mem[n].elrs = elrsMemories && r() % 4 == 0; snprintf(mem[n].name, 40, "Model %d", n); }
    ModelsMacUnion.Val64 = ID; ModelNumber = current; ReadOneModel(current);
    ModelMatched = BuddyPupilOnWireless = ModelMatchFailed = false; AutoModelSelect = ModelIdentified = true; UseLog = r() & 1; AnnounceConnected = r() & 1; BoundFlag = false;
    held = false; Connect_MMmsg = 0; CurrentView = 3; said.clear(); asked.clear(); boxed.clear(); binds = boundUnder = saves = 0; boundElrs = false; answer = false; radiosOff = false;
}
static int longest(const std::string &s) { int best = 0, cur = 0; for (char c : s) { if (c == '\r') continue; if (c == '\n') { if (cur > best) best = cur; cur = 0; } else ++cur; } return cur > best ? cur : best; }

int main() {
    // =========== A. the routine in a build without the driver IS the old one; and with the driver, wherever no memory is set to ELRS ===========
    for (int t = 0; t < 6000; ++t) {
        const int cur = 1 + r() % 90; world(cur, false);
        const int kind = r() % 8;
        if (kind == 1) mem[cur].mac = ID, ReadOneModel(cur);                 // the memory in use is the receiver's
        if (kind == 2 || kind == 3) mem[1 + r() % 90].mac = ID;              // another memory is
        if (kind == 4) { mem[1 + r() % 90].mac = ID; mem[1 + r() % 90].mac = ID; }
        if (kind == 5) AutoModelSelect = false;
        if (kind == 6) { const int w = r() % 4; if (w == 0) ModelMatched = true; else if (w == 1) BuddyPupilOnWireless = true; else if (w == 2) ModelMatchFailed = true; else ModelIdentified = false; }
        answer = r() & 1; radiosOff = r() & 1; held = r() & 1; ReadOneModel(cur);
        const State s0 = keep(); was::CompareModelsIDs(); const State a = keep();
        put(s0); plain::CompareModelsIDs(); const State b = keep();
        put(s0); now::CompareModelsIDs(); const State c = keep();
        CHECK(same(a, b)); CHECK(same(a, c));
    }
    // =========== B. with memories set to ELRS ===========
    // 1. the ID is kept ONLY by a memory set to ELRS (another memory is in use, an LDRC one): not connected under it; the pilot asked, both memories named
    for (int t = 0; t < 400; ++t) for (int yes = 0; yes < 2; ++yes) {
        const int cur = 1 + r() % 90; int k; do k = 1 + r() % 90; while (k == cur);
        world(cur, false); mem[k].mac = ID; mem[k].elrs = true; snprintf(mem[k].name, 40, "Thunder %d", k); answer = yes; ReadOneModel(cur);
        const State s0 = keep(); now::CompareModelsIDs();
        CHECK(asked.find(mem[k].name) != std::string::npos && asked.find(mem[cur].name) != std::string::npos && asked.find("set to ELRS") != std::string::npos && asked.find("Save this ID for") != std::string::npos);
        CHECK(asked.size() <= 180 && longest(asked) <= 40);
        CHECK(asked.find(std::string("kept by\r\n'") + mem[k].name + "'") != std::string::npos && asked.find(std::string("Save this ID for\r\n'") + mem[cur].name + "' now ?") != std::string::npos);   // which is which
        CHECK(said.find("sound75;") != std::string::npos && ModelNumber == cur && !ElrsModel && !strcmp(ModelName, mem[cur].name));   // the memory that was in use is in use again
        CHECK(mem[k].mac == ID && mem[k].elrs);                                                                                     // the ELRS memory itself is not touched
        if (yes) { CHECK(binds == 1 && boundUnder == cur && !boundElrs && mem[cur].mac == ID && !mem[cur].elrs && !ModelMatchFailed); }
        else { CHECK(binds == 0 && ModelMatchFailed && !ModelMatched && !BoundFlag && !memcmp(mem, s0.m, sizeof(mem))); }
        // ... as it was: bound under the ELRS memory, with no question
        put(s0); asked.clear(); was::CompareModelsIDs(); CHECK(binds == 1 && boundUnder == k && ElrsModel && asked.empty());
    }
    // 1b. a memory set to ELRS that does NOT hold the ID is nobody's keeper: with the ID nowhere, the question as it always was; with the ID in a
    //     later ELRS memory, that one is named
    for (int t = 0; t < 400; ++t) {
        const int cur = 2 + r() % 60; int u, k; do u = 1 + r() % 30; while (u == cur); do k = 31 + r() % 60; while (k == cur);
        world(cur, false); mem[u].elrs = true; snprintf(mem[u].name, 40, "Bystander %d", u); ReadOneModel(cur);
        const State s0 = keep(); was::CompareModelsIDs(); const State a = keep(); put(s0); now::CompareModelsIDs(); CHECK(same(a, keep()) && asked.find("AMS is on and model's ID was not found!") == 0);
        put(s0); mem[k].mac = ID; mem[k].elrs = true; snprintf(mem[k].name, 40, "Keeper %d", k); asked.clear(); now::CompareModelsIDs();
        CHECK(asked.find(mem[k].name) != std::string::npos && asked.find("Bystander") == std::string::npos && binds == 0);
    }
    // 2. an ELRS memory AND an LDRC memory hold the ID: the LDRC one is the receiver's, whichever comes first; no question
    for (int t = 0; t < 400; ++t) {
        const int cur = 1 + r() % 90; int k, j; do k = 1 + r() % 90; while (k == cur); do j = 1 + r() % 90; while (j == cur || j == k);
        world(cur, false); mem[k].mac = ID; mem[k].elrs = true; mem[j].mac = ID; ReadOneModel(cur);
        now::CompareModelsIDs();
        CHECK(binds == 1 && boundUnder == j && !boundElrs && ModelMatched && ModelNumber == j && asked.empty() && boxed.empty());
    }
    // 3. THE MEMORY IN USE is set to ELRS and holds the ID. No LDRC memory does: refused - the sound, nothing bound, nothing stored, no further try;
    //    a box only when the model cannot be flying. An LDRC memory does: that one is loaded and flown.
    for (int t = 0; t < 200; ++t) for (int off = 0; off < 2; ++off) {
        const int cur = 1 + r() % 90; world(cur, false); mem[cur].mac = ID; mem[cur].elrs = true; radiosOff = off; answer = true; ReadOneModel(cur);
        const State s0 = keep(); now::CompareModelsIDs();
        CHECK(binds == 0 && saves == 0 && asked.empty() && ModelMatchFailed && !ModelMatched && !BoundFlag && ModelNumber == cur && !memcmp(mem, s0.m, sizeof(mem)));
        CHECK(said.find("sound75;") != std::string::npos && (boxed.find("set to ELRS") != std::string::npos) == !off && boxed.size() <= 180 && longest(boxed) <= 40 && said.find("front;") != std::string::npos);
        int j; do j = 1 + r() % 90; while (j == cur);
        put(s0); mem[j].mac = ID; said.clear(); boxed.clear(); binds = 0; now::CompareModelsIDs();
        CHECK(binds == 1 && boundUnder == j && !boundElrs && ModelMatched && boxed.empty() && asked.empty());
    }
    // 4. the memory in use is set to ELRS and NO memory holds the ID (a new receiver): refused; its ID is not stored in the ELRS memory (it was: asked, and on Yes stored and bound)
    for (int t = 0; t < 200; ++t) {
        const int cur = 1 + r() % 90; world(cur, false); mem[cur].elrs = true; answer = true; ReadOneModel(cur);
        const State s0 = keep(); now::CompareModelsIDs();
        CHECK(binds == 0 && saves == 0 && asked.empty() && ModelMatchFailed && !BoundFlag && !memcmp(mem, s0.m, sizeof(mem)));
        put(s0); binds = saves = 0; was::CompareModelsIDs(); CHECK(binds == 1 && saves == 1 && boundElrs);
    }
    // 5. AMS off: bound under the memory in use, whatever it is - as ever (LDRC speaks under an ELRS memory only while an LDRC model may be flying: control first)
    for (int t = 0; t < 200; ++t) {
        const int cur = 1 + r() % 90; world(cur, true); AutoModelSelect = false; ReadOneModel(cur);
        const State s0 = keep(); was::CompareModelsIDs(); const State a = keep(); put(s0); now::CompareModelsIDs(); CHECK(same(a, keep()) && binds == 1 && boundUnder == cur);
    }
    // 6. AT RANDOM, with a quarter of the memories set to ELRS and the ID anywhere, kept once, twice or not at all, the pilot answering either way:
    //    the search never binds under a memory set to ELRS, never stores an ID in one, never changes one; and what is in use afterwards is either
    //    the memory that was in use, or an LDRC memory that holds the ID
    for (int t = 0; t < 20000; ++t) {
        const int cur = 1 + r() % 90; world(cur, true);
        const int n = r() % 3; for (int q = 0; q < n; ++q) mem[1 + r() % 90].mac = ID;
        if (r() % 5 == 0) mem[cur].mac = ID;
        answer = r() & 1; radiosOff = r() & 1; ReadOneModel(cur);
        const State s0 = keep(); now::CompareModelsIDs();
        if (binds) { CHECK(!boundElrs); CHECK(!mem[boundUnder].elrs && mem[boundUnder].mac == ID); }
        for (int q = 1; q < MAXMODELNUMBER; ++q) if (s0.m[q].elrs) CHECK(!memcmp(&mem[q], &s0.m[q], sizeof(Mem)));
        CHECK(ModelNumber == cur || (!mem[ModelNumber].elrs && mem[ModelNumber].mac == ID));
        CHECK(binds <= 1 && (binds == 1) == BoundFlag);
        bool ldrcHolds = false; for (int q = 1; q < MAXMODELNUMBER; ++q) ldrcHolds |= !s0.m[q].elrs && s0.m[q].mac == ID;
        if (ldrcHolds) CHECK(binds == 1 && asked.empty() && boxed.empty());      // a receiver that HAS an LDRC memory is always found and flown under it
    }
    // 7. A MODEL THAT MAY BE IN THE AIR IS TAKEN BACK AS EVER (the latch held): with memories set to ELRS anywhere, the ID anywhere, the memory in
    //    use any, AMS on or off, either answer - the routine does, case for case, what it always did: no memory passed over, no new question, no refusal
    for (int t = 0; t < 30000; ++t) {
        const int cur = 1 + r() % 90; world(cur, true);
        const int n = r() % 3; for (int q = 0; q < n; ++q) mem[1 + r() % 90].mac = ID;
        if (r() % 3 == 0) mem[cur].mac = ID;
        if (r() % 3 == 0) { const int e = 1 + r() % 90; mem[e].mac = ID; mem[e].elrs = true; }
        if (r() % 4 == 0) mem[cur].elrs = true;
        if (r() % 6 == 0) AutoModelSelect = false;
        answer = r() & 1; radiosOff = r() & 1; held = true; ReadOneModel(cur);
        const State s0 = keep(); was::CompareModelsIDs(); const State a = keep(); put(s0); now::CompareModelsIDs();
        CHECK(same(a, keep())); CHECK(boxed.empty() && asked.find("set to ELRS") == std::string::npos);
    }
    //    ... the review's two cases, by name: the memory in use is set to ELRS and holds the ID - a fade, the receiver answers: bound again at once;
    //    and only a memory set to ELRS holds it while another is in use: that memory is loaded and bound, with no question in the air
    { world(7, false); mem[7].mac = ID; mem[7].elrs = true; held = true; radiosOff = true; ReadOneModel(7); now::CompareModelsIDs();
      CHECK(binds == 1 && boundUnder == 7 && ModelMatched && !ModelMatchFailed && asked.empty() && boxed.empty() && said.find("sound75") == std::string::npos); }
    { world(7, false); mem[40].mac = ID; mem[40].elrs = true; held = true; radiosOff = true; ReadOneModel(7); now::CompareModelsIDs();
      CHECK(binds == 1 && boundUnder == 40 && ModelMatched && asked.empty() && boxed.empty()); }
    // =========== C. THE BUDDY PUPIL'S SEARCH for the master's model (LoadCorrectModel) ===========
    // (each call with an ID of its own: the routine remembers the last ID it failed on)
    for (int t = 0; t < 3000; ++t) {            // no memory set to ELRS: the three are one
        const int cur = 1 + r() % 90; world(cur, false); const uint64_t id = 0x7000000000ull + t * 3u; if (r() % 3) mem[1 + r() % 90].mac = id; ReadOneModel(cur);
        const State s0 = keep(); const bool a = was::LoadCorrectModel(id); const State sa = keep(); put(s0); const bool b = plain::LoadCorrectModel(id); const State sb = keep(); put(s0); const bool c = now::LoadCorrectModel(id);
        CHECK(a == b && a == c && same(sa, sb) && same(sa, keep()));
    }
    for (int t = 0; t < 1000; ++t) {            // only a memory set to ELRS holds the master's ID: not loaded - "not found", the memory in use back in use
        const int cur = 1 + r() % 90; int k; do k = 1 + r() % 90; while (k == cur);
        world(cur, false); const uint64_t id = 0x7100000000ull + t * 3u; mem[k].mac = id; mem[k].elrs = true; ReadOneModel(cur); const State s0 = keep();
        CHECK(!now::LoadCorrectModel(id) && ModelNumber == cur && !ElrsModel && !ModelMatched && said.find("sound75;") != std::string::npos && !memcmp(mem, s0.m, sizeof(mem)));
        put(s0); CHECK(was::LoadCorrectModel(id) && ModelNumber == k && ElrsModel);          // (as it was: loaded, and the module's link would begin)
    }
    for (int t = 0; t < 1000; ++t) {            // a memory set to ELRS and an LDRC one hold it: the LDRC one, whichever comes first
        const int cur = 1 + r() % 90; int k, j; do k = 1 + r() % 90; while (k == cur); do j = 1 + r() % 90; while (j == cur || j == k);
        world(cur, false); const uint64_t id = 0x7200000000ull + t * 3u; mem[k].mac = id; mem[k].elrs = true; mem[j].mac = id; ReadOneModel(cur);
        CHECK(now::LoadCorrectModel(id) && ModelNumber == j && !ElrsModel && ModelMatched);
    }
    for (int t = 0; t < 5000; ++t) {            // at random, a quarter of the memories set to ELRS: what is in use afterwards is never such a memory unless it was in use before
        const int cur = 1 + r() % 90; world(cur, true); const uint64_t id = 0x7300000000ull + t * 3u; const int n = r() % 3; for (int q = 0; q < n; ++q) mem[1 + r() % 90].mac = id; ReadOneModel(cur);
        const bool ok = now::LoadCorrectModel(id);
        CHECK(ok ? (!mem[ModelNumber].elrs && mem[ModelNumber].mac == id) : ModelNumber == cur);
    }
    // =========== D. AN ELRS MASTER: ITS ID COMES MARKED (17 Dec 2026): only a memory set to ELRS with that id will do; no id, none; a transmitter without the rule finds nothing ===========
    CHECK(ElrsBuddyIsMarked(ElrsBuddyMark(0x7400000000ull)) && !ElrsBuddyIsMarked(0x7400000000ull) && ElrsBuddyBare(ElrsBuddyMark(0xD000007400000003ull)) == 0xD000007400000003ull && ElrsBuddyBare(0xD000007400000003ull) == 0xD000007400000003ull);
    for (int t = 0; t < 3000; ++t) {
        const int cur = 1 + r() % 90; int k, j; do k = 1 + r() % 90; while (k == cur); do j = 1 + r() % 90; while (j == cur || j == k);
        const int kind = r() % 4; const uint64_t id = 0x7400000000ull + t * 3u + (r() & 1 ? 0xD000000000000000ull : 0ull);
        world(cur, false); if (kind & 1) { mem[k].mac = id; mem[k].elrs = true; } if (kind & 2) mem[j].mac = id; ReadOneModel(cur); const State s0 = keep();
        const bool ok = now::LoadCorrectModel(ElrsBuddyMark(id));
        CHECK(ok == ((kind & 1) != 0) && ModelNumber == (ok ? k : cur) && ElrsModel == ok && !memcmp(mem, s0.m, sizeof(mem)));
        put(s0); CHECK(!was::LoadCorrectModel(ElrsBuddyMark(id)) && ModelNumber == cur);
    }
    printf("test_modelmatch: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    open(os.path.join(d, 't.cpp'), 'w').write(PROG)
    r = subprocess.run(['clang++', '-std=c++17', '-O1', '-Wall', '-Wno-unused-function', '-Wno-unused-variable', '-o', os.path.join(d, 't'), os.path.join(d, 't.cpp')], capture_output=True, text=True)
    if r.returncode: sys.exit(r.stdout + r.stderr)
    r = subprocess.run([os.path.join(d, 't')], capture_output=True, text=True)
    sys.stdout.write(r.stdout); sys.stderr.write(r.stderr)
sys.exit(r.returncode)
