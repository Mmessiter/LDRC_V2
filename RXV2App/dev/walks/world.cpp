// The world of walk_test: the board's REAL bank code - cut out of RXV2/src/MspFc.h by walk_test.sh: BANKSTATE, DONGLEBANKS, BANKHOLD and bankFollowTick -
// over a pretend Rotorflight and a pretend transmitter.
// Rotorflight 4.6, as read in its sources: it applies its bank switch only when the switch MOVES, and afresh after every save (MSP 250); only while it
// gets frames. ARMED it answers a choice of bank (MSP 210) with yes and does not do it; its bank switch works all the same. The receiver sends the last channels for three seconds after the transmitter went silent. A dongle does not hear the transmitter.
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "world.h"
static uint32_t nowMs = 0; static uint32_t millis() { return nowMs; }
static std::string logText; static void say(const char* f, ...) { char m[300]; va_list a; va_start(a, f); vsnprintf(m, sizeof m, f, a); va_end(a); char l[340]; snprintf(l, sizeof l, "%8.2f   %s\n", nowMs / 1000.0, m); logText += l; }
struct EventLog { static constexpr size_t MSG_LEN = 160; void add(const char* m) { say("{board: %s}", m); } } events;
static bool dongleEnabled = false, fcTelemetryEnabled = true, mspBridgeActive = false, txParamBusy = false, bbCheckActive = false;
struct { bool detected = true, armed = false; uint32_t armedMs = 1; } fcInfo; struct { uint32_t lastMillis = 0, packets = 0; } rx; struct { uint32_t onSinceMs = 0; } armSwitch;
enum { PROTO_CRSF = 1 }; static int currentProtocol = PROTO_CRSF;
namespace UsbHostMsp { static bool cliMode = false; static bool active() { return false; } }
static volatile uint8_t mspWaitFunction = 0xFF; static uint32_t mspProbeSentMs = 0, mspLastForegroundMs = 0; static uint16_t channelMicros[16];
static bool mspProbeOutstanding() { return mspProbeSentMs && nowMs - mspProbeSentMs < 500; } static uint8_t telemGuardBeforeSave(const char*) { return 0; } static bool bleHasClient() { return true; }
constexpr uint8_t MSP_PID = 112, MSP_SET_PID = 202, MSP_PID_PROFILE = 94, MSP_SET_PID_PROFILE = 95, MSP_RC_TUNING = 111, MSP_SET_RC_TUNING = 204, MSP_SELECT_SETTING = 210, MSP_STATUS = 101,
                  MSP_EEPROM_WRITE = 250, MSP_REBOOT = 68, MSP_GOVERNOR_PROFILE = 148, MSP_SET_GOVERNOR_PROFILE = 149;
#include TIMES_BLOCK
#include STATE_BLOCK
#include RULES_BLOCK
// ---- the flight controller, the transmitter
typedef std::vector<uint8_t> Bytes;
static const int LEN[5] = {34, 43, 17, 28, 25}, GET[5] = {112, 94, 148, 146, 111}, SET[5] = {202, 95, 149, 147, 204};
static struct { int pid, rate, swLast, swRLast, boot, bootR, saves; bool deaf, armed; Bytes V[5][6], S[5][6]; } fc;
static struct { bool on; int sw, swR; } tx; static int heardSw, heardSwR; static uint32_t fcFrameMs = 0, probeAt = 0, pollAt = 0; static int W = 15, behindLook = -1, loseFn = 0; static bool andBack = false, armBehindLook = false;
struct Ev { uint32_t at; char kind; int v; }; static std::vector<Ev> evs;
static void fcLook() { if (fc.deaf || !fcFrameMs || nowMs - fcFrameMs > 3000) return;
    if (heardSw != fc.swLast) { fc.pid = fc.swLast = heardSw; say("the bank switch: the flight controller goes to bank %d", fc.pid + 1); } if (heardSwR != fc.swRLast) { fc.rate = fc.swRLast = heardSwR; say("the rates switch: the flight controller goes to rates bank %d", fc.rate + 1); } }
static void digest(int pid, int rate) { fcInfo.armed = fc.armed; fcInfo.armedMs = nowMs; banks.fcPid = pid; banks.fcRate = rate; banks.pidCount = banks.rateCount = 6; phonePid.heard(banks.fcPid, nowMs); phoneRate.heard(banks.fcRate, nowMs); }   // (mspDeliverResponse, case MSP_STATUS)
static void mspSendRequest(uint8_t) { probeAt = nowMs + W; }
static void bankPutBackTick(); static void bankFollowTick();
static void step(uint32_t ms, bool loop) { for (const uint32_t end = nowMs + ms; nowMs < end;) { nowMs += std::min<uint32_t>(5, end - nowMs);
    for (size_t i = 0; i < evs.size();) { if (evs[i].at > nowMs) { ++i; continue; } const Ev e = evs[i]; evs.erase(evs.begin() + i);
        if (e.kind == 'o') { tx.on = true; say("THE TRANSMITTER is on"); } else if (e.kind == 'f') { tx.on = false; say("the transmitter is off"); } else if (e.kind == 's') tx.sw = e.v; else if (e.kind == 'S' || e.kind == 'D') { behindLook = e.v; andBack = e.kind == 'D'; } else if (e.kind == 'r') tx.swR = e.v; else if (e.kind == 'd') { fc.deaf = e.v; say(e.v ? "the flight controller gives no answer any more" : "the flight controller answers again"); } else if (e.kind == 'l') loseFn = e.v; else if (e.kind == 'A') armBehindLook = true; else if (e.kind == 'a') { fc.armed = e.v; say(e.v ? "ARMED" : "disarmed"); } }
    if (tx.on) { heardSw = tx.sw; heardSwR = tx.swR; fcFrameMs = nowMs; if (!dongleEnabled) { rx.lastMillis = nowMs; ++rx.packets; channelMicros[7] = 1000 + 150 * heardSw; channelMicros[8] = 1000 + 150 * heardSwR; } }
    fcLook(); if (probeAt && nowMs >= probeAt) { probeAt = 0; if (!fc.deaf) { mspProbeSentMs = 0; digest(fc.pid, fc.rate); } }
    if (loop) { bankPutBackTick(); if (!dongleEnabled) bankFollowTick(); else if (nowMs - pollAt >= 250 && !mspProbeOutstanding()) { pollAt = mspProbeSentMs = nowMs; mspSendRequest(MSP_STATUS); } } } }
static bool mspRequestAndWait(uint8_t fn, const uint8_t* req, uint8_t len, uint8_t* out, uint16_t* outLen, uint32_t) {
    while (mspProbeOutstanding()) step(5, false); mspWaitFunction = fn; Bytes r; if (outLen) *outLen = 0; if (fc.deaf) { step(1200, false); mspWaitFunction = 0xFF; return false; }
    step(W / 3 + 1, false); int kind = -1, set = -1; for (int k = 0; k < 5; ++k) { if (fn == GET[k]) kind = k; if (fn == SET[k]) set = k; } const int pid = fc.pid, rate = fc.rate;
    if (fn == MSP_SELECT_SETTING && len && fc.armed) say("a choice of bank: yes, says the armed flight controller, and does not do it"); else if (fn == MSP_SELECT_SETTING && len) { const int v = (req[0] & 0x7F) % 6; (req[0] & 0x80 ? fc.rate : fc.pid) = v; }
    else if (set >= 0) { fc.V[set][set == 4 ? fc.rate : fc.pid].assign(req, req + len); }
    else if (kind >= 0) r = fc.V[kind][kind == 4 ? fc.rate : fc.pid];
    else if (fn == MSP_EEPROM_WRITE) { for (int k = 0; k < 5; ++k) for (int b = 0; b < 6; ++b) fc.S[k][b] = fc.V[k][b]; ++fc.saves; fc.boot = fc.swLast = fc.pid; fc.bootR = fc.swRLast = fc.rate; say("saved, on bank %d/%d", fc.pid + 1, fc.rate + 1); }
    else if (fn == MSP_STATUS) { r.assign(30, 0); r[6] = fc.armed; r[23] = fc.pid; r[24] = 6; r[25] = fc.rate; r[26] = 6; } else r.assign(20, 1);
    if (fn == loseFn) { loseFn = 0; say("the wire loses the answer to %d", fn); step(1200, false); mspWaitFunction = 0xFF; return false; }
    step(W * 2 / 3 + 1, false); if (fn == MSP_STATUS) digest(pid, rate);
    if (fn == MSP_STATUS && armBehindLook) { armBehindLook = false; fc.armed = true; say("ARMED, just behind the board's own look"); }
    if (fn == MSP_STATUS && behindLook >= 0) { const int was = tx.sw; tx.sw = behindLook; behindLook = -1; step(10, false); if (andBack) { andBack = false; tx.sw = was; step(10, false); } }
    mspWaitFunction = 0xFF; mspLastForegroundMs = nowMs; if (out && outLen) { memcpy(out, r.data(), r.size()); *outLen = r.size(); } return true; }
#include HOLD_BLOCK
#include FOLLOW_BLOCK
// ---- the door (handleMspApi: what of it concerns the banks)
static int liveSteps = 0; int world_live_steps(void) { return liveSteps; }
int world_msp(int fn, const unsigned char* d, int n, int walk, const char* home, unsigned char* out, int* outLen, unsigned* end) {
    uint8_t hp = 0xFF, hr = 0xFF, r[640]; uint16_t rn = 0; if (walk) bankHomeOf(home, hp, hr); *outLen = 0; int code = 503;
    if ((fcInfo.armed && nowMs - fcInfo.armedMs < FC_ARMED_HOLD_MS) || (!dongleEnabled && tx.on && fc.armed)) { *end = nowMs; return 409; }   // (the door itself: nothing is asked of an armed model; a receiver sees the arm switch on its link at once)
    if (bankBeforeClientRequest(fn, d, n, walk, hp, hr)) { if (fn == MSP_REBOOT) code = 200; else { const bool ok = mspRequestAndWait(fn, d, n, r, &rn, 1200); bankAfterClientRequest(fn, d, n, ok); code = ok ? 200 : 504; if (fn == 210 && walk && n && !dongleEnabled && bankTxLive() && (d[0] & 0x7F) != (d[0] & 0x80 ? hr : hp)) ++liveSteps; if (ok) { memcpy(out, r, rn); *outLen = rn; } } }
    *end = nowMs; return code; }
void world_to(unsigned ms) { if (ms > nowMs) step(ms - nowMs, true); }
void world_init(int dongle, int word, int bank) { dongleEnabled = dongle; W = word; nowMs = 1000; tx = {false, bank, 0}; heardSw = bank; heardSwR = 0; fc.pid = fc.swLast = fc.boot = bank; fc.rate = fc.swRLast = fc.bootR = 0; fc.saves = 0; fc.deaf = fc.armed = false; behindLook = -1; andBack = armBehindLook = false; loseFn = 0;
    for (int k = 0; k < 5; ++k) for (int b = 0; b < 6; ++b) { fc.V[k][b].assign(LEN[k], 7); fc.V[k][b][0] = b + 1; fc.V[k][b][1] = k + 1; fc.S[k][b] = fc.V[k][b]; } channelMicros[7] = 1000 + 150 * bank; channelMicros[8] = 1000; }
void world_event(unsigned at, char kind, int v) { evs.push_back({at, kind, v}); std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.at < b.at; }); }
long world_age(void) { return !dongleEnabled && rx.lastMillis ? (long)(nowMs - rx.lastMillis) : -1; } unsigned world_packets(void) { return rx.packets; }
int world_bank(int rates) { return rates ? fc.rate : fc.pid; } int world_switch(int rates) { return rates ? tx.swR : tx.sw; } int world_saves(void) { return fc.saves; } int world_boot(int rates) { return rates ? fc.bootR : fc.boot; }
int world_block(int kind, int bank, int flash, unsigned char* out) { const Bytes& b = (flash ? fc.S : fc.V)[kind][bank]; memcpy(out, b.data(), b.size()); return b.size(); }
void world_spoil(int kind, int bank, int v) { fc.V[kind][bank][2] = fc.S[kind][bank][2] = v; }
const char* world_log(void) { static std::string last; last.swap(logText); logText.clear(); return last.c_str(); }
