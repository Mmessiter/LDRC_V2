// A dongle, and the phone app's walk through the banks (0.9.932) - run by dev/dongle_banks_test.sh against the REAL code of src/MspFc.h.
// The pretend flight controller does what Rotorflight 4.6 does (read in its sources, seen on the bench): a select while armed is
// answered and not done; its bank switch is applied when it MOVES, and afresh after every save (250).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <random>
#include <string>
#include <vector>
static int fails = 0, checks = 0;
#define OK(c, what) do { ++checks; const bool good_ = (c); if (!good_) ++fails; printf("%s %s\n", good_ ? "PASS" : "FAIL", what); } while (0)
#define QUIET(c, what) do { ++checks; if (!(c)) { ++fails; printf("FAIL %s\n", what); } } while (0)
// ---- what the code stands on
static uint32_t nowMs = 100000;
static uint32_t millis() { return nowMs; }
struct EventLog { static constexpr size_t MSG_LEN = 80; std::vector<std::string> said; void add(const char* m) { said.push_back(m); } } events;
static bool dongleEnabled = true, fcTelemetryEnabled = true, mspBridgeActive = false, txParamBusy = false, bbCheckActive = false;
struct { bool detected = true, armed = false; uint32_t armedMs = 1; } fcInfo;
struct { uint32_t lastMillis = 0; } rx;
enum { PROTO_CRSF = 1, PROTO_SBUS = 2 }; static int currentProtocol = PROTO_CRSF;
constexpr uint32_t LINK_QUIET_MS = 3500, FC_ARMED_HOLD_MS = 5000;
namespace UsbHostMsp { static bool on = false; static bool active() { return on; } }
static volatile uint8_t mspWaitFunction = 0xFF; static bool mspProbeOutstanding() { return false; }
static uint8_t telemGuardBeforeSave(const char*) { return 0; }
constexpr uint8_t MSP_PID = 112, MSP_SET_PID = 202, MSP_PID_PROFILE = 94, MSP_SET_PID_PROFILE = 95, MSP_RC_TUNING = 111, MSP_SET_RC_TUNING = 204, MSP_SELECT_SETTING = 210, MSP_STATUS = 101,
                  MSP_EEPROM_WRITE = 250, MSP_REBOOT = 68, MSP_GOVERNOR_PROFILE = 148, MSP_SET_GOVERNOR_PROFILE = 149;
#include STATE_BLOCK
#include RULES_BLOCK
// ---- the pretend flight controller
struct Fc { int armBehind101 = 0, swBehindSelect = -1; bool armLater = false, deafBehindSelect = false;   // armed just behind the n-th question where it is
   
    int pid = 0, rate = 0, sw = -1, swLast = 0;        // sw: its bank switch says (-1: it has none, or no signal), swLast: what the switch last applied
    int swR = -1, swRLast = 0;                         // ... and a rates switch of its own
    bool armed = false, deaf = false; int P[6], boot = 0, bootR = 0; int V[4][6];   // V: advanced PIDs (95), rescue (147), governor (149), rates (204), one number a bank
    int loseReply = 0, loseReq = 0, saves = 0;          // in 1000: done but the answer lost; lost on the way there
    int only = 0;                                       // ... for this function alone (0: all)
    int good101 = 0, lose101 = 0;                       // after so many good answers to "where are you" the next ones are lost
    char by = 'S';                                      // who moved the bank last: S its switch (or its start), P the phone or the dongle
    void reset() { pid = rate = 0; sw = swR = -1; swLast = swRLast = 0; armed = deaf = false; boot = bootR = 0; by = 'S'; loseReply = loseReq = saves = only = 0; for (int i = 0; i < 6; ++i) { P[i] = 1000 + i; for (auto& v : V) v[i] = 2000 + i; } }
    void look() { if (sw >= 0 && sw != swLast) { pid = sw; swLast = sw; by = 'S'; } if (swR >= 0 && swR != swRLast) { rate = swR; swRLast = swR; } }
    void moveSwitch(int b) { sw = b; look(); }
    void moveRates(int b) { swR = b; look(); }
    void restart() { pid = boot; rate = bootR; swLast = pid; swRLast = rate; look(); }                 // the battery off and on
} fc;
static std::mt19937 wire(7);
static std::vector<int> selects;                       // every select that reached it
static long asks101 = 0;                                // how often the flight controller was asked where it is
static bool mspRequestAndWait(uint8_t fn, const uint8_t* req, uint8_t len, uint8_t* out, uint16_t* outLen, uint32_t) { if (fc.armLater) { fc.armLater = false; fc.armed = true; } if (fn == 101) { ++asks101; if (fc.armBehind101 && --fc.armBehind101 == 0) fc.armLater = true; }
    nowMs += 12; if (fc.deaf) { nowMs += 1200; return false; }
    if (outLen) *outLen = 0;
    const bool may = !fc.only || fc.only == fn;
    if (may && fc.loseReq && (int)(wire() % 1000) < fc.loseReq) { nowMs += 1200; return false; }
    bool lost = may && fc.loseReply && (int)(wire() % 1000) < fc.loseReply;
    if (fn == MSP_STATUS && fc.lose101) { if (fc.good101) --fc.good101; else { --fc.lose101; lost = true; } }
    if (fn == MSP_SELECT_SETTING && len && fc.deafBehindSelect) { fc.deafBehindSelect = false; fc.deaf = true; }
    if (fn == MSP_SELECT_SETTING && len) { selects.push_back(req[0]); if (!fc.armed) { int v = req[0] & 0x7F; if (v >= 6) v = 0; (req[0] & 0x80 ? fc.rate : fc.pid) = v; if (!(req[0] & 0x80)) fc.by = 'P'; } if (fc.swBehindSelect >= 0) { const int b = fc.swBehindSelect; fc.swBehindSelect = -1; fc.moveSwitch(b); } }
    else if (fn == MSP_SET_PID && len >= 2) fc.P[fc.pid] = req[0] | req[1] << 8;
    else if (fn == MSP_PID && out) { out[0] = fc.P[fc.pid] & 255; out[1] = fc.P[fc.pid] >> 8; if (outLen) *outLen = 2; }
    else if ((fn == 95 || fn == 147 || fn == 149) && len >= 2) fc.V[fn == 95 ? 0 : fn == 147 ? 1 : 2][fc.pid] = req[0] | req[1] << 8;
    else if (fn == 204 && len >= 2) fc.V[3][fc.rate] = req[0] | req[1] << 8;
    else if (fn == MSP_EEPROM_WRITE && fc.armed) return false;   // armed, it refuses a save
    else if (fn == MSP_EEPROM_WRITE) { ++fc.saves; fc.boot = fc.pid; fc.bootR = fc.rate; fc.swLast = fc.pid; fc.swRLast = fc.rate; fc.look(); }
    else if (fn == MSP_STATUS && !lost) {              // the digest, as mspDeliverResponse has it
        fcInfo.armed = fc.armed; fcInfo.armedMs = nowMs; banks.fcPid = fc.pid; banks.fcRate = fc.rate; banks.pidCount = banks.rateCount = 6;
        phonePid.heard(banks.fcPid, nowMs); phoneRate.heard(banks.fcRate, nowMs);
    }
    if (lost) { nowMs += 1200; return false; }
    return true;
}
#include HOLD_BLOCK
// ---- the board: the four-a-second question and the put-back, then the door the phone comes through (handleMspApi)
static uint32_t pollAt = 0; static bool polls = true;   // polls: the dongle's own question goes out (not while the line is somebody else's)
static void run(uint32_t ms) { const uint32_t end = nowMs + ms; while ((int32_t)(end - nowMs) > 0) { nowMs += 10; if (dongleEnabled && polls && nowMs - pollAt >= 250) { pollAt = nowMs; if (!fc.deaf) mspRequestAndWait(MSP_STATUS, nullptr, 0, nullptr, nullptr, 0); } bankPutBackTick(); } }
static uint8_t homeP = 0xFF, homeR = 0xFF;           // what the app's walk says of home (home=PPRR)
static bool sent = true, answered = true;              // the last ask: it went to the flight controller; it was answered
static int ask(uint8_t fn, int d0 = -1, int d1 = -1, bool walk = false) {   // -> the value read, or 0
    uint8_t d[2] = {(uint8_t)d0, (uint8_t)d1}; const uint8_t n = d0 < 0 ? 0 : d1 < 0 ? 1 : 2; uint8_t r[8] = {0}; uint16_t rn = 0;
    sent = bankBeforeClientRequest(fn, d, n, walk, homeP, homeR); if (!sent) { answered = false; for (int i = 0; i < 3; ++i) bankPutBackTick(); return 0; }
    const bool ok = answered = mspRequestAndWait(fn, d, n, r, &rn, 1200); bankAfterClientRequest(fn, d, n, ok);
    for (int i = 0; i < 3; ++i) bankPutBackTick();       // loop() goes round hundreds of times before anything else is asked
    return rn >= 2 ? r[0] | r[1] << 8 : 0;
}
static int toldRate() { return banks.fcRate == 0xFF || (dongleEnabled && phoneRate.holds(banks.fcRate)) ? -1 : banks.fcRate; }   // banks.json's fc_rate
static int told() { return banks.fcPid == 0xFF || (dongleEnabled && phonePid.holds(banks.fcPid)) ? -1 : banks.fcPid; }   // banks.json's fc_pid
static void fresh(bool dongle = true) { banks = BankState(); phonePid = phoneRate = PhoneBank(); oldAppWalk = OldAppWalk(); fc.reset(); fcInfo.armed = false; dongleEnabled = dongle; rx.lastMillis = 0; events.said.clear(); selects.clear(); run(600); }

int main() {
    // ================= 1. what a page is told
    fresh();                                  OK(told() == 0, "a dongle, nothing chosen: the page is told where the flight controller is");
    ask(210, 0); run(9000);                   OK(told() == -1, "a page selects the bank it is on already: its own choice, not told ...");
    run(1500);                                OK(told() == 0, "... told again after ten seconds: the phone has left it where it was");
    { bool ever = false; for (int b = 1; b < 6; ++b) { ask(210, b); run(300); if (told() >= 0) ever = true; ask(112); run(1500); if (told() >= 0) ever = true; } OK(!ever, "the old app's walk, banks 2 to 6: a page open on bank 1 is never told of it - it does not follow"); }
    ask(210, 0); run(300);                    OK(told() == -1, "... nor as it comes back to bank 1"); run(10500); OK(told() == 0, "... told again ten seconds after its end");
    ask(210, 2); run(5000);                   OK(told() == -1 && fc.pid == 2, "a page's own choice, bank 3: not told, and it stays (no put-back for a page on a dongle)");
    fc.moveSwitch(1); run(300);               OK(told() == 1, "the pilot moves his switch to bank 2: told within a third of a second");
    ask(210, 4); run(300);                    OK(told() == -1, "the page chooses bank 5: not told");
    fc.moveSwitch(4); run(300);               OK(fc.pid == 4, "the switch moves to that very bank: nothing changes");
    fc.moveSwitch(3); run(300);               OK(told() == 3, "... and moves on: told");
    fresh(); fc.moveSwitch(1); run(300); ask(210, 3); ask(202, 77, 0); ask(250); run(300);
                                              OK(fc.pid == 1 && told() == 1, "a save on bank 4 with the switch at 2: Rotorflight goes back to its switch, and that is told");
    ask(210, 3); run(300);                    OK(fc.P[3] == 77 && told() == -1, "... the page selects bank 4 again to read it back: not told");
    // ================= 2. an app from before: its walk is refused at its first question, a page's question never is for long
    { OldAppWalk w; OK(!w.sayNo(1000), "no list of flights asked for: nobody is refused");
      w.listAsked(8000, 100000);   OK(w.sayNo(100900), "the list asked for 8 s after connecting: the walk's first MSP 101 is refused");
      OK(!w.sayNo(140000), "... once");
      w.listAsked(8000, 200000);   OK(w.sayNo(230000) && !w.sayNo(230280) && w.sayNo(260000) && !w.sayNo(261000), "a page's question in between: asked again after 0.28 s, answered - and the walk's own, half a minute on, is refused");
      w.listAsked(45000, 300000);  OK(!w.sayNo(300700), "the pilot's own Back up, 45 s after connecting: let through");
      w.listAsked(8000, 400000);   OK(!w.sayNo(400001 + OLDWALK_DUE_MS), "after two and a half minutes nothing is due any more");
      w.listAsked(8000, 4294967290u); OK(w.sayNo(700) && !w.sayNo(900), "the clock turns over in between: the same"); }
    // ================= 3. a walk the pilot asked for (walk=1), cut short
    auto walkTo = [](int upTo) { ask(101, -1, -1, true); for (int b = 1; b <= upTo; ++b) { ask(210, b, -1, true); run(400); ask(112, -1, -1, true); run(400); } };
    fresh(); walkTo(3); OK(fc.pid == 3, "the walk has reached bank 4 and the app is closed");
    run(4000); OK(fc.pid == 3, "... 4 s later still there"); run(3500); OK(fc.pid == 0 && !bankHeld(), "... within 8 s the dongle has put the flight controller back on bank 1");
    OK(fc.boot == 0 && told() == 0, "nothing was saved, and the pages are told bank 1 again (the dongle put it there, not the phone)");
    fresh(); walkTo(5); ask(210, 0, -1, true); selects.clear(); run(12000); OK(selects.empty() && !bankHeld(), "a walk that ends by itself: the dongle finds nothing to do, and sends nothing");
    fresh(); walkTo(3); fc.armed = true; run(60000); OK(fc.pid == 3 && bankHeld(), "armed in the middle: the flight controller takes no select - it is waited out");
    { fresh(); fc.armed = true; run(600); asks101 = 0; run(60000); const long poll = asks101; fresh(); walkTo(3); fc.armed = true; run(600); asks101 = 0; run(60000); OK(bankHeld() && asks101 <= poll + 1, "... and asked nothing more in the air than ever: the dongle's own question"); fc.armed = false; run(12000); OK(fc.pid == 0, "... home once it is down"); fresh(); walkTo(3); fc.armed = true; run(600); polls = false; fc.armed = false; run(20000); OK(fc.pid == 0 && !bankHeld(), "... and with that question silent: its last 'armed' counts five seconds, then the put-back asks itself"); polls = true; fresh(); walkTo(3); fc.armed = true; run(60000); }
    fc.armed = false; run(8000); OK(fc.pid == 0 && !bankHeld(), "... disarmed: put back on bank 1");
    fresh(); fc.moveSwitch(1); run(300); walkTo(3); fc.moveSwitch(2); run(9000); OK(fc.pid == 2 && !bankHeld(), "the pilot's switch moves after the walk was cut short: the switch's bank stands, it is not taken back");
    fresh(); walkTo(3); ask(210, 4); run(20000); OK(fc.pid == 4 && !bankHeld(), "a page chooses a bank after the walk: the page's bank stands");
    fresh(); walkTo(3); fc.deaf = true; run(40000); fc.deaf = false; run(3000); OK(!bankHeld(), "a flight controller that has gone deaf: given up after five tries, no more questions");
    // a restore that goes on after a break in the link longer than the put-back
    fresh(); ask(101, -1, -1, true); ask(210, 3, -1, true); run(9000); OK(fc.pid == 0, "a restore, bank 4 selected, then 9 s without the phone: put back");
    ask(202, 55, 0, true); OK(fc.P[3] == 55 && fc.P[0] == 1000, "... it goes on and writes: into bank 4, not into bank 1"); run(9000); OK(fc.pid == 0, "... and is put back again");
    // the pilot's own switch moves in the middle of a walk he asked for: at its end the flight controller stands where the switch says, not where it was before
    fresh(); fc.moveSwitch(1); run(300); walkTo(3); fc.moveSwitch(5); { const int got = ask(112, -1, -1, true); OK(got == 1005 && fc.pid == 5, "the switch moves in the middle of a walk: its next read is let through as it is - the app sees at its own look that this is another bank"); }
    ask(101, -1, -1, true); ask(210, 1, -1, true); OK(fc.pid == 1, "... an app that then puts back the bank from before ..."); run(8000); OK(fc.pid == 5 && !bankHeld() && told() == 5, "... is put right: the switch's bank stands");
    fresh(); fc.moveSwitch(1); run(300); walkTo(3); fc.moveSwitch(0); ask(210, 4, -1, true); run(500); ask(210, 5, -1, true); run(500); ask(210, 1, -1, true); run(8000); OK(fc.pid == 0 && !bankHeld(), "the switch moves and the walk goes on over it, to its end: the switch's bank all the same");
    fresh(); fc.moveSwitch(1); run(300); ask(101, -1, -1, true); ask(210, 3, -1, true); fc.moveSwitch(2); ask(202, 55, 0, true); OK(fc.P[3] == 55 && fc.P[2] == 1002, "a restore's write a moment after the switch has moved: into the bank it is meant for"); ask(210, 1, -1, true); ask(250, -1, -1, true); run(8000); OK(fc.pid == 2 && !bankHeld(), "... and at its end the switch's bank");
    fresh(); ask(210, 3); run(300); fc.moveSwitch(1); run(300); selects.clear(); ask(112); OK(selects.empty() && fc.pid == 1, "a PAGE's read after the switch has moved: no bank is selected behind the pilot's back (as before)");
    // ================= 4. at random, with a page that looks every 0.4 s and follows what it is told (app.js followSwitch): it may be moved by the pilot's switch alone
    { std::mt19937 r(932); long followed = 0, wrong = 0, notTold = 0, left = 0, walks = 0, cut = 0, plays = 0, moved = 0;
      for (int g = 0; g < 2000; ++g) {
        fresh(); fc.moveSwitch(r() % 6); run(300); int page = told();
        auto look = [&](uint32_t ms) { for (uint32_t t = 0; t < ms; t += 400) { run(400); const int b = told(); if (b >= 0 && b != page) { if (fc.by == 'S') ++followed; else ++wrong; page = b; } } };
        for (int k = 0; k < 14; ++k) {
            const int what = r() % 6;
            if (what == 0) { const int b = r() % 6; ask(210, b); page = b; look(800); }                                   // the pilot taps a bank on the page
            else if (what == 1) { ask(210, page); ask(202, 9, 9); ask(250); ask(210, page); ask(112); look(800); }        // ... saves
            else if (what == 2) { const int b = r() % 6; const bool seen = b != fc.pid && b != fc.swLast; fc.moveSwitch(b); look(800); if (seen && page != b) ++notTold; }   // ... moves his switch
            else if (what == 3) { const int was = fc.pid; for (int b = 0; b < 6; ++b) { ask(210, b); look(1200); } ask(210, was); look(400); }   // an old app's walk, the page open and looking
            else if (what == 4) {                                                                                          // the newer app's: the page waits meanwhile; sometimes cut short
                run(9000); const int was = fc.pid; int home = was; ++walks; ask(101, -1, -1, true); const int n = r() % 6, moves = r() % 3 ? -1 : r() % (n + 1); const bool whole = r() % 2;
                for (int b = 0; b <= n; ++b) { ask(210, b, -1, true); run(r() % 300); if (b == moves) { int s = r() % 6; if (s == fc.swLast || s == fc.pid) s = -1; if (s >= 0) { fc.moveSwitch(s); home = s; ++moved; } } run(r() % 300); if (r() % 2) ask(101, -1, -1, true); if (r() % 2) ask(112, -1, -1, true); }
                if (whole) ask(210, was, -1, true); else ++cut;
                run(9000); if (fc.pid != home) ++left; if (home != was) { if (told() != home) ++notTold; page = home; } look(400); }   // (the switch has moved: the page is told of ITS bank, and follows)
            else look(r() % 3000);
        }
        ++plays; }
      char m[320]; snprintf(m, sizeof m, "%ld plays at random: the page followed the switch %ld times (%ld not told), was moved by a walk or a page %ld times; %ld walks, %ld cut short, the switch moved in %ld of them: %ld left the flight controller on another bank", plays, followed, notTold, wrong, walks, cut, moved, left);
      OK(followed > 800 && wrong == 0 && notTold == 0 && walks > 500 && cut > 200 && moved > 100 && left == 0, m); }
    // ================= 5. a receiver: as before (a phone's banks are put back while its transmitter is off, never touched under a live one)
    fresh(false); ask(210, 3); run(300); OK(fc.pid == 3 && bankHeld() && !banks.walk, "a receiver, its transmitter off: a page's select opens the hold, as ever");
    run(8000); OK(fc.pid == 0 && !bankHeld(), "... put back when the phone is quiet"); OK(told() == 0, "... and the pages are told as ever");
    ask(112); OK(fc.pid == 3, "... a read of the page's gets its bank back first, as ever"); run(8000);
    rx.lastMillis = nowMs; fresh(false); rx.lastMillis = nowMs; ask(210, 3); OK(!bankHeld(), "its transmitter on: no hold, as ever"); QUIET(told() == 3, "a receiver tells a phone's own bank as ever");
    // ================= 6. the rates side and the other blocks, as the PIDs (the independent reader, 23 Dec)
    fresh(); ask(210, 0x82); run(5000); OK(toldRate() == -1 && fc.rate == 2, "RATES: a page's own choice is not told, and stays"); fc.moveRates(4); run(300); OK(toldRate() == 4, "... the rates switch moves: told");
    fresh(); fc.moveRates(1); run(300); ask(101, -1, -1, true); ask(210, 0x83, -1, true); run(400); ask(210, 0x85, -1, true); run(9000); OK(fc.rate == 1 && toldRate() == 1, "RATES: a walk cut short: put back, and told");
    fresh(); fc.moveRates(1); run(300); ask(101, -1, -1, true); ask(210, 0x83, -1, true); fc.moveRates(4); run(400); ask(210, 0x85, -1, true); ask(210, 0x81, -1, true); run(9000); OK(fc.rate == 4 && toldRate() == 4, "RATES: the rates switch moves in the middle: its bank stands");
    { const int fn[] = {202, 95, 147, 149, 204}; bool good = true, held = true; for (int f : fn) { fresh(); const bool r = f == 204; ask(101, -1, -1, true); ask(210, r ? 0x83 : 3, -1, true); if (r) fc.moveRates(1); else fc.moveSwitch(1); ask(f, 0x34, 0x12, true); const int* a = f == 202 ? fc.P : fc.V[f == 95 ? 0 : f == 147 ? 1 : f == 149 ? 2 : 3];
        for (int b = 0; b < 6; ++b) if ((a[b] == 0x1234) != (b == 3)) good = false; run(9000); if ((r ? fc.rate : fc.pid) != 1) held = false; }
      OK(good, "every write of a walk (PIDs, advanced, rescue, governor, rates), the switch moved a moment before: into its own bank"); OK(held, "... and the switch's bank at the end"); }
    // a page that opens behind a walk is told at once where the switch has the flight controller (else it opens on the bank the phone remembers, and takes it there)
    fresh(); fc.moveSwitch(2); fc.moveRates(1); run(11000); ask(101, -1, -1, true); for (int b = 0; b < 6; ++b) { ask(210, b, -1, true); run(300); } for (int b = 0; b < 6; ++b) { ask(210, 0x80 | b, -1, true); run(300); } ask(210, 2, -1, true); ask(210, 0x81, -1, true); ask(101, -1, -1, true);
    OK(told() == 2 && toldRate() == 1, "a walk come home: the pages are told both banks at once, not ten seconds later");
    // ================= 7. a write whose bank nobody knows is not sent (a restore, and the battery off and on in the middle)
    fresh(); ask(101, -1, -1, true); ask(210, 3, -1, true); ask(202, 55, 0, true); banks = BankState(); phonePid = phoneRate = PhoneBank(); fc.restart(); run(600); ask(202, 66, 0, true);
    OK(!sent && fc.P[0] == 1000, "a restore goes on after the board has restarted: its write is not sent (it went into bank 1)"); ask(210, 3, -1, true); ask(202, 66, 0, true); OK(sent && fc.P[3] == 66 && fc.P[0] == 1000, "... its bank chosen again: sent, into that bank");
    fresh(); ask(204, 5, 0, true); OK(!sent && fc.V[3][0] == 2000, "... the same for the rates"); ask(43, 1, 1, true); OK(sent, "... a block that belongs to no bank goes through"); ask(250, -1, -1, true); OK(sent, "... and so does the save"); ask(202, 9, 9); OK(sent, "... a PAGE's write goes as ever");
    fresh(); ask(101, -1, -1, true); ask(210, 3, -1, true); run(9000); fc.loseReq = 1000; ask(202, 66, 0, true); fc.loseReq = 0; OK(!sent && fc.P[0] == 1000, "a walk's write after a put-back, and nobody says where the flight controller is: not sent");
    fresh(); ask(101, -1, -1, true); ask(210, 3, -1, true); run(9000); fc.loseReq = 1000; fc.only = 210; ask(202, 66, 0, true); fc.loseReq = 0; OK(!sent && fc.P[0] == 1000, "... it says so, but its bank cannot be chosen again: not sent");
    for (int way = 0; way < 2; ++way) { fresh(); ask(101, -1, -1, true); ask(210, 2, -1, true); (way ? fc.loseReq : fc.loseReply) = 1000; fc.only = 210; ask(210, 3, -1, true); fc.loseReq = fc.loseReply = 0; ask(202, 66, 0, true);
      OK(!sent && fc.P[2] == 1002 && fc.P[3] == 1003, way ? "... nor when the select never arrived" : "a select without an answer, and a write straight behind it: not sent"); run(9000); OK(fc.pid == 0 && told() == 0, "... and put back at the end, told"); }
    // ================= 8. answers lost on the wire: walks and restores at random, one in a hundred lost on each way
    { std::mt19937 r(4711); long walks = 0, astray = 0, stray = 0, boots = 0, lostAny = 0;
      for (int g = 0; g < 4000; ++g) { fresh(); fc.moveSwitch(r() % 6); fc.moveRates(r() % 6); run(600); int home = fc.pid, homeR = fc.rate; fc.loseReply = 10; fc.loseReq = 10; const bool writes = r() % 2; ++walks;
        const int was = home, wasR = homeR; int lost = 0; const uint32_t t0 = nowMs; ask(101, -1, -1, true); if (!answered) ++lost;
        for (int side = 0; side < 2; ++side) for (int b = 0; b < 6; ++b) { bool on = false; for (int k = 0; k < 2 && !on; ++k) { ask(210, side ? 0x80 | b : b, -1, true); on = answered; if (!on) ++lost; }
            if (on && writes && r() % 3 == 0) { const int f = side ? 204 : (const int[]){202, 95, 147, 149}[r() % 4]; ask(f, 7 + b, 77, true); }
            run(r() % 300); if (r() % 2) ask(101, -1, -1, true); if (r() % 40 == 0) { int s = r() % 6; if (s != fc.pid && s != fc.swLast) { fc.moveSwitch(s); home = s; } } }
        for (int k = 0; k < 2; ++k) { ask(210, was, -1, true); if (answered) break; } for (int k = 0; k < 2; ++k) { ask(210, 0x80 | wasR, -1, true); if (answered) break; }
        if (writes) { ask(250, -1, -1, true); } fc.loseReply = fc.loseReq = 0; run(16000); (void)t0; if (lost) ++lostAny;
        if (fc.pid != home || fc.rate != homeR) ++astray; if (fc.saves && (fc.boot != home || fc.bootR != homeR) && fc.boot != was) ++boots;
        for (int b = 0; b < 6; ++b) { if (fc.P[b] != 1000 + b && fc.P[b] != ((7 + b) | 77 << 8)) ++stray; for (auto& v : fc.V) if (v[b] != 2000 + b && v[b] != ((7 + b) | 77 << 8)) ++stray; } }
      char m[260]; snprintf(m, sizeof m, "%ld walks and restores, an answer lost in %ld: %ld ended on another bank, %ld blocks in another bank, %ld wrong boot banks", walks, lostAny, astray, stray, boots); OK(lostAny > 300 && astray == 0 && stray == 0 && boots == 0, m); }
    // the board's OWN put-back (the phone gone for five seconds), and he arms between its look and its choice: answered, not done - no word of his switch's
    for (int r = 0; r < 2; ++r) { fresh(); fc.moveSwitch(3); fc.moveRates(1); run(300); ask(101, -1, -1, true); ask(210, r ? 0x82 : 2, -1, true); run(4900); polls = false; fc.armBehind101 = 1; run(300); polls = true; const bool race = fc.armed && (r ? fc.rate : fc.pid) == 2; run(20000); fc.armed = false; run(12000);
      OK(race && fc.pid == 3 && fc.rate == 1, r ? "... the rates bank too" : "armed in the very moment of the board's own put-back: home all the same, after the flight"); }
    // ... the same behind a restore's save: the put-back saves too, and the armed flight controller refuses it
    { fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); ask(210, 2, -1, true); ask(250, -1, -1, true); fc.moveSwitch(3); fc.pid = 2; run(4900); polls = false; fc.armBehind101 = 1; run(300); polls = true; const bool race = fc.armed && fc.pid == 2; run(20000); fc.armed = false; run(12000);
      OK(race && fc.pid == 3 && fc.boot == 3, "... with a save to make good as well: home, and saved there"); }
    // ... not armed, and his switch moves to the very bank the walk stood on, right behind the board's own choice: that IS its word
    { fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); ask(210, 2, -1, true); run(4900); polls = false; fc.swBehindSelect = 2; run(300); polls = true; const bool met = fc.swBehindSelect < 0 && fc.pid == 2; run(20000);
      OK(met && fc.pid == 2, "not armed, his switch moves to the walk's bank right behind the board's own choice: its word"); }
    // ... and a write whose way back is not known (the bank had been put back; asked where it stands, the flight controller does not answer): not sent
    { fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); ask(210, 2, -1, true); run(12000); const bool home1 = fc.pid == 3; polls = false; fc.good101 = 1; fc.lose101 = 2; ask(202, 7, 7, true); fc.lose101 = 0; polls = true; const bool not_ = !sent && fc.P[2] == 1002; ask(210, 4, -1, true); run(12000);
      OK(home1 && not_ && fc.pid == 3, "a write with no known way back: not sent, and home all the same"); }
    // ================= 9. a receiver and the newer apps' marks: as without them - but a write goes into its bank or not at all
    { std::mt19937 r(99); long differ = 0, refused = 0, wrongBank = 0, asks = 0;
      for (int g = 0; g < 1500; ++g) { std::string log[2]; const uint32_t seed = r();
        for (int marked = 0; marked < 2; ++marked) { std::mt19937 q(seed); fresh(false); fc.moveSwitch(q() % 6); run(300); selects.clear(); events.said.clear(); int chosen = -1; const bool txFrom = q() % 3 == 0; const int txAt = q() % 14;
          for (int k = 0; k < 16; ++k) { if (txFrom && k >= txAt) rx.lastMillis = nowMs; const int w = q() % 5, b = q() % 6; ++asks;
            if (w == 0) { ask(210, b, -1, marked); chosen = b; } else if (w == 1) ask(112, -1, -1, marked); else if (w == 2) ask(101, -1, -1, marked); else if (w == 3) ask(94, -1, -1, marked); else run(q() % 7000);
            if (txFrom && k >= txAt) rx.lastMillis = nowMs; log[marked] += std::to_string(fc.pid) + "/" + std::to_string(selects.size()) + "/" + std::to_string(told()) + " "; }
          for (auto& e : events.said) log[marked] += e + "|"; (void)chosen; }
        if (log[0] != log[1]) ++differ;
        fresh(false); fc.moveSwitch(r() % 6); run(300); ask(101, -1, -1, true); const int b = r() % 6; ask(210, b, -1, true); if (r() % 2) run(8000); if (r() % 2) rx.lastMillis = nowMs; if (r() % 3 == 0) { banks = BankState(); run(10); }
        ask(202, 5, 5, true); if (!sent) ++refused; for (int k = 0; k < 6; ++k) if (fc.P[k] == (5 | 5 << 8) && k != b) ++wrongBank; }
      char m[240]; snprintf(m, sizeof m, "a receiver, %ld requests with and without the mark walk=1: %ld of 1500 lives differ; a marked write refused %ld times, in another bank %ld times", asks, differ, refused, wrongBank); OK(differ == 0 && refused > 200 && wrongBank == 0, m); }
    // the transmitter on for a moment in the middle of a walk, and off again
    auto txFor = [](uint32_t ms) { const uint32_t end = nowMs + ms; while ((int32_t)(end - nowMs) > 0) { rx.lastMillis = nowMs; run(20); } run(3700); };
    for (int says = 0; says < 2; ++says) { fresh(false); fc.moveSwitch(1); fc.moveRates(2); run(300); ask(101, -1, -1, true); if (says) { homeP = 1; homeR = 2; } for (int b = 2; b < 5; ++b) { ask(210, b, -1, true); run(300); } ask(210, 0x84, -1, true); txFor(600); ask(210, 5, -1, true); run(300); ask(210, 1, -1, true); ask(210, 0x82, -1, true); run(9000);
      OK(says ? fc.pid == 1 && fc.rate == 2 && !bankHeld() : fc.pid == 4 || fc.rate == 4, says ? "a receiver, its transmitter on for a moment in the middle of a walk that says where home is: home at the end" : "(a walk that does not say it: taken to the walk's own bank, as ever until now)"); homeP = homeR = 0xFF; }
    fresh(false); fc.moveSwitch(1); run(300); ask(101, -1, -1, true); homeP = 1; homeR = 0; ask(210, 3, -1, true); run(300); txFor(300); fc.moveSwitch(4); rx.lastMillis = nowMs; run(60); run(3700); ask(210, 5, -1, true); run(9000); OK(fc.pid == 4, "... but the switch moved while it was on: the switch's bank, whatever the walk believes"); homeP = homeR = 0xFF;
    fresh(false); fc.moveSwitch(1); run(300); homeP = 0; homeR = 0; ask(101); ask(210, 3); run(9000); OK(fc.pid == 1, "a PAGE's select says nothing of home, whatever stands behind it"); homeP = 9; homeR = 9; ask(101, -1, -1, true); ask(210, 3, -1, true); run(9000); OK(fc.pid == 1, "... and a bank that does not exist is no home"); homeP = homeR = 0xFF;
    fresh(); fc.moveSwitch(1); run(300); ask(101, -1, -1, true); homeP = 1; homeR = 0; ask(210, 3, -1, true); run(300); fc.moveSwitch(5); run(300); ask(210, 4, -1, true); ask(210, 1, -1, true); run(9000); OK(fc.pid == 5, "a dongle: the switch it has seen moving counts more than what the walk believes"); homeP = homeR = 0xFF;
    { auto h = [](const char* s) { uint8_t p = 9, r = 9; bankHomeOf(s, p, r); return p << 8 | r; }; OK(h("0102") == 0x0102 && h("0500") == 0x0500 && h("1a2B") == 0x1A2B, "home=PPRR: the PID bank first, then the rates bank"); OK(h("") == 0xFFFF && h("01") == 0xFFFF && h("010") == 0xFFFF && h("01020") == 0xFFFF && h("0x02") == 0xFFFF, "... anything else is no home"); }
    // the board has put the banks back itself (an answer lost, the phone asleep), then the switch moves to the very bank the walk stood on: what the board sees is newer than the app's old home (third review, 1)
    for (int dongle = 0; dongle < 2; ++dongle) { fresh(dongle); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); homeP = 3; homeR = 0; ask(210, 1, -1, true); run(9000); const bool back = fc.pid == 3; if (dongle) fc.moveSwitch(1); else { rx.lastMillis = nowMs; run(20); fc.moveSwitch(1); } txFor(300);
      ask(210, 2, -1, true); run(300); ask(210, 3, -1, true); run(9000); OK(back && fc.pid == 1, dongle ? "... the same on a dongle" : "a receiver has put the banks back itself, then the switch moves to the bank the walk stood on: the switch's bank at the end"); homeP = homeR = 0xFF; }
    // ... and once more on the same walk: put back by the board, then the transmitter on for a moment: home is home again
    fresh(false); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); homeP = 3; homeR = 0; ask(210, 1, -1, true); run(9000); ask(210, 2, -1, true); txFor(300); ask(210, 4, -1, true); run(9000); OK(fc.pid == 3, "... put back by the board once, then the transmitter on for a moment: still home at the end"); homeP = homeR = 0xFF;
    fresh(); fc.moveSwitch(1); run(300); ask(101, -1, -1, true); homeP = 1; homeR = 0; ask(210, 2, -1, true); ask(210, 4); ask(210, 3, -1, true); run(9000); OK(fc.pid == 4, "a dongle never asks a walk where home is: a page's own bank, chosen in the middle, stays as ever"); homeP = homeR = 0xFF;
    { fresh(false); ask(210, 2); const long n = asks101; ask(202, 1, 1); ask(204, 1, 1); ask(112); ask(250); OK(asks101 == n, "a receiver: a PAGE's reads, writes and saves ask the flight controller nothing more than before"); }
    // a dongle, ARMED in the middle of a walk. Before the board's look: the step is not sent. Between that look and the select: answered with yes, not done
    { fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); ask(210, 0, -1, true); run(300); fc.armed = true; ask(210, 1, -1, true); OK(!sent && fc.pid == 0, "a dongle, armed in the middle of a walk: its next step is not sent"); run(9000); fc.armed = false; run(12000); OK(fc.pid == 3, "... and home when it is disarmed");
      fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); fc.armed = true; ask(210, 0, -1, true); OK(!sent, "... nor its very first step"); fc.armed = false; }
    for (int say = 0; say < 3; ++say) { fresh(); fc.moveSwitch(3); fc.moveRates(1); run(300); ask(101, -1, -1, true); ask(210, 0, -1, true); run(300); const bool r = say == 1; ask(210, r ? 0x82 : 2, -1, true); run(300); ask(101, -1, -1, true); fc.armBehind101 = 1; ask(210, r ? 0x84 : 4, -1, true); const bool not_ = sent && answered && (r ? fc.rate == 2 : fc.pid == 2); run(4000);
      if (say == 2) fc.moveSwitch(5); run(9000); fc.armed = false; run(12000); OK(not_ && fc.pid == (say == 2 ? 5 : 3) && fc.rate == 1, say == 0 ? "a dongle, armed between the look and the select (answered, not done): home all the same when it is disarmed" : say == 1 ? "... the rates bank too" : "... and the switch moved in the flight: its bank"); }
    { fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); ask(210, 2, -1, true); run(300); fc.armBehind101 = 1; ask(210, 4, -1, true); const bool race = answered && fc.pid == 2; ask(202, 7, 7, true); OK(race && !sent, "... a block straight behind it: not sent"); run(9000); fc.armed = false; run(12000); OK(fc.pid == 3, "... and home all the same");
      fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); ask(210, 2, -1, true); run(300); fc.armBehind101 = 1; ask(210, 4, -1, true); fc.moveSwitch(5); run(9000); fc.moveSwitch(2); run(9000); fc.armed = false; run(12000); OK(fc.pid == 2, "... the switch moved twice in the flight, at last to the bank the walk had stood on before: its bank"); }
    for (int r = 0; r < 2; ++r) { fresh(); fc.moveSwitch(3); fc.moveRates(3); run(300); ask(101, -1, -1, true); ask(210, r ? 0x81 : 1, -1, true); run(300); ask(101, -1, -1, true); ask(210, r ? 0x82 : 2, -1, true); if (r) fc.moveRates(1); else fc.moveSwitch(1); fc.armed = true; run(20000); fc.armed = false; run(12000);
      OK((r ? fc.rate : fc.pid) == 1 && (r ? fc.pid : fc.rate) == 3, r ? "... the rates switch too" : "a dongle: his switch moves to the very bank the walk came from, and he arms at once: that is its word, after the flight too"); }
    { fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); ask(210, 1, -1, true); run(300); ask(101, -1, -1, true); fc.armBehind101 = 1; fc.deafBehindSelect = true; ask(210, 2, -1, true); const bool not_ = answered && fc.pid == 1; fc.deaf = false; run(9000); fc.armed = false; run(12000);
      OK(not_ && fc.pid == 3, "... a select not done, and the look behind it without an answer: home all the same"); }
    { fresh(); fc.moveSwitch(3); walkTo(4); fc.moveSwitch(1); run(600); fc.moveSwitch(4); run(12000); OK(fc.pid == 4, "a dongle, the app gone: his switch moves away and back to the very bank the walk stands on: its bank"); }
    { fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); ask(210, 1, -1, true); run(300); ask(101, -1, -1, true); fc.swBehindSelect = 1; ask(210, 2, -1, true); const bool back = answered && fc.pid == 1; run(12000); OK(back && fc.pid == 1, "... not armed, his switch moves to the bank the walk came from right behind its next select: its word"); }
    // a select of the walk whose answer the wire lost - done, or never arrived: the loop goes round before the dongle's next question
    for (int k = 0; k < 4; ++k) { const bool r = k & 1, done = k & 2; fresh(); fc.moveSwitch(3); fc.moveRates(3); run(300); ask(101, -1, -1, true); ask(210, r ? 0x81 : 1, -1, true); run(300); ask(101, -1, -1, true); fc.only = 210; (done ? fc.loseReply : fc.loseReq) = 1000; ask(210, r ? 0x82 : 2, -1, true); fc.only = fc.loseReply = fc.loseReq = 0;
      const bool lost = !answered && (r ? fc.rate : fc.pid) == (done ? 2 : 1); for (int i = 0; i < 20; ++i) bankPutBackTick(); run(12000);
      OK(lost && fc.pid == 3 && fc.rate == 3, k == 0 ? "a select of the walk lost on its way: home all the same" : k == 1 ? "... of a rates bank" : k == 2 ? "... done, its answer lost" : "... of a rates bank, its answer lost"); }
    // ... and the board's own re-select before a write of the walk (the bank had been put back meanwhile): its answer lost
    { fresh(); fc.moveSwitch(3); run(300); ask(101, -1, -1, true); ask(210, 2, -1, true); run(12000); const bool home1 = fc.pid == 3; fc.only = 210; fc.loseReply = 1000; ask(202, 7, 7, true); fc.only = fc.loseReply = 0; const bool there = fc.pid == 2 && !sent; for (int i = 0; i < 20; ++i) bankPutBackTick(); run(12000);
      OK(home1 && there && fc.pid == 3, "the board's own re-select before a write, its answer lost: the write is not sent, and home all the same"); }
    // a WRITE of the walk: its transmitter was on for a moment, the switch moved - into its own bank, never the switch's (third review, 3)
    { const int fn[] = {202, 95, 147, 149, 204}; bool good = true, ends = true, live2 = true; for (int f : fn) { const bool r = f == 204; const int* a = f == 202 ? fc.P : fc.V[f == 95 ? 0 : f == 147 ? 1 : f == 149 ? 2 : 3];
        fresh(false); fc.moveSwitch(1); run(300); ask(101, -1, -1, true); homeP = 1; homeR = 0; ask(210, r ? 0x82 : 2, -1, true); rx.lastMillis = nowMs; run(20); if (r) fc.moveRates(4); else fc.moveSwitch(4); rx.lastMillis = nowMs; ask(f, 0x34, 0x12, true); if (sent) live2 = false; txFor(100); ask(f, 0x34, 0x12, true); if (!sent) good = false;
        for (int b = 0; b < 6; ++b) if ((a[b] == 0x1234) != (b == 2)) good = false; run(9000); if (r ? fc.rate != 4 || fc.pid != 1 : fc.pid != 4) ends = false; homeP = homeR = 0xFF; }
      OK(good, "a receiver, its transmitter on for a moment in a restore, the switch moved: every kind of block goes into its own bank"); OK(live2, "... and while it is on: not sent"); OK(ends, "... the switch's bank at the end"); }
    // the rates part of a walk: the PID bank stands on the walk's last one; a write brings its rates bank back - and knows where the PID bank belongs
    fresh(false); fc.moveSwitch(1); run(300); ask(101, -1, -1, true); homeP = 1; homeR = 0; ask(210, 5, -1, true); ask(210, 0x83, -1, true); rx.lastMillis = nowMs; run(20); fc.moveRates(4); txFor(200); ask(204, 9, 0, true); run(9000); OK(fc.pid == 1 && fc.rate == 4, "... a rates block after such a moment: the PID bank goes home, the rates bank to its switch"); homeP = homeR = 0xFF;
    // the rates side of home, and a home that is none
    fresh(false); fc.moveRates(1); run(300); ask(101, -1, -1, true); homeP = 0; homeR = 1; ask(210, 0x83, -1, true); rx.lastMillis = nowMs; run(20); fc.moveRates(5); txFor(200); ask(210, 0x84, -1, true); ask(210, 0x81, -1, true); run(9000); OK(fc.rate == 5, "RATES: the switch moved while it was on: its bank, whatever the walk believes"); homeP = homeR = 0xFF;
    for (int bad = 0; bad < 2; ++bad) { fresh(false); fc.moveSwitch(1); fc.moveRates(1); run(300); ask(101, -1, -1, true); homeP = bad ? 1 : 6; homeR = bad ? 6 : 1; ask(210, 3, -1, true); txFor(200); homeP = bad ? 1 : 6; ask(210, 4, -1, true); run(9000); OK(fc.pid == 3 && fc.rate == 1, bad ? "... nor with a rates bank that does not exist" : "half a home is none: a PID bank that does not exist"); homeP = homeR = 0xFF; }
    // the transmitter on: the app's walk goes home and nowhere else (a receiver hears it before the app can ask)
    auto live = []() { rx.lastMillis = nowMs; run(20); rx.lastMillis = nowMs; };
    fresh(false); fc.moveSwitch(1); fc.moveRates(2); run(300); ask(101, -1, -1, true); homeP = 1; homeR = 2; ask(210, 3, -1, true); ask(210, 0x84, -1, true); live(); fc.moveSwitch(5); live();
    ask(210, 4, -1, true); OK(!sent && fc.pid == 5, "a receiver, its transmitter on: the walk's next bank is not chosen, the switch's word stands"); ask(210, 0x85, -1, true); OK(!sent && fc.rate == 4, "... nor its next rates bank");
    ask(210, 0x82, -1, true); OK(sent && fc.rate == 2, "... the way home is free, the rates"); homeP = 1; ask(210, 1, -1, true); OK(!sent && fc.pid == 5, "... but not back over what the switch has just said (offline edits go home without a look)"); homeP = 5; ask(101, -1, -1, true); ask(210, 5, -1, true); OK(sent && fc.pid == 5, "... looked at, it is home where the switch has it");
    fresh(false); fc.moveSwitch(1); run(300); ask(101, -1, -1, true); homeP = 1; homeR = 0; ask(210, 3, -1, true); ask(210, 0x82, -1, true); live(); fc.moveRates(4); live(); ask(210, 0x80, -1, true); OK(!sent && fc.rate == 4, "... the same for the rates bank"); ask(210, 1, -1, true); OK(sent && fc.pid == 1, "... and the PID bank, which nobody has moved, goes home"); ask(210, 2); OK(sent && fc.pid == 2, "... a PAGE chooses as ever");
    homeP = homeR = 0xFF; live(); ask(210, 4, -1, true); OK(sent && fc.pid == 4, "... and so does a walk that does not say where home is"); rx.lastMillis = nowMs - LINK_QUIET_MS - 10; homeP = 5; homeR = 2; ask(210, 3, -1, true); OK(sent && fc.pid == 3, "... off again: the walk goes on");
    fresh(); homeP = 0; homeR = 0; ask(101, -1, -1, true); ask(210, 3, -1, true); OK(sent && fc.pid == 3, "... a dongle hears no transmitter: nothing changes there"); homeP = homeR = 0xFF;
    { OldAppWalk w; w.listAsked(8000, 100000); OK(w.sayNo(100900), "an older app: its walk refused ..."); w.listAsked(10500, 102500); OK(!w.sayNo(110000), "... it asks for the list once more as it ends: the pilot's restore a moment later is not refused"); w.listAsked(8000, 200000); OK(w.sayNo(201000), "... the next connection: refused again"); }
    printf("%d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
