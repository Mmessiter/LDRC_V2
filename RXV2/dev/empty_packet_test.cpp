// A packet without channels does not wake the outputs (20 Dec 2026) - run by dev/empty_packet_test.sh against the
// REAL code: the lines themselves are cut out of the sources and compiled here, with the hardware stubbed:
//   1Defs.h    LINK-AGES (the hold), CONTROL-ALIVE (the rule), failsafeDrive, SIM-NOTX
//   Channels.h the whole decoder
//   Radio.h    radioPoll() from "rx.packets += 1" to its end: the routing, the acknowledgement's payload, the hop
//   Output.h   sbusTick() from "linkRef" to the frame builders: the failsafe, the CRSF line let go, the silence
//   main.cpp   the simulator's "lost", and the choice of radio (the swap)
//   TXV2       the transmitter's own EncodeTheChangedChannels() and Compress() (the public snapshot beside this tree)
// Every play is run twice, a fresh power-on each time (a child process): by the rule as the sources have it, and by
// the OLD rule (the output goes by the age of the last packet of any kind). What must be THE SAME and what must
// DIFFER is said play by play. One millisecond = one pass of loop(): radioPoll, the swap, sbusTick, as loop() has them.
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <functional>
#include <unistd.h>
#include <sys/wait.h>

// ------------------------------------------------------------------ the clock, and the receiver's hardware (stubs)
static uint32_t g_now = 0;
static uint32_t millis() { return g_now; }
static void delayMicroseconds(uint32_t) {}
struct EventLogStub { std::string all; void add(const char* m) { all += m; all += '\n'; } };
static EventLogStub events;
struct SerialStub { void println(const char*) {} void end() {} };
static SerialStub Serial;
static int g_detaches = 0, g_reattaches = 0;
struct Serial1Stub { void end() { g_detaches++; } };
static Serial1Stub Serial1;
static const int PIN_SBUS_TX = 6, OUTPUT = 1, HIGH = 1;
static void pinMode(int, int) {}
static void digitalWrite(int, int) {}
enum Protocol : uint8_t { PROTO_SBUS = 0, PROTO_CRSF, PROTO_IBUS, PROTO_IBUS2, PROTO_FBUS, PROTO_PPM };
enum NetMode : uint8_t { NET_BOOT, NET_WIFI_CONNECTING, NET_WIFI_UP, NET_AP, NET_NO_WIFI };
static Protocol currentProtocol = PROTO_CRSF;
static NetMode  netMode = NET_NO_WIFI;
static bool     fcTelemetryEnabled = true;
static bool     g_ble = false;
static bool bleAdvertising() { return g_ble; }
static bool bleHasClient()   { return false; }
static bool isIdleHighProto(Protocol p) { return p == PROTO_CRSF || p == PROTO_IBUS || p == PROTO_IBUS2; }   // Output.h
static bool outputDetachedForFailsafe = false;
static void configureOutputDriver(Protocol) { g_reattaches++; }

struct RxStats { uint32_t packets = 0; uint32_t lastMillis = 0; uint32_t aliveMillis = 0; uint8_t lastPayload = 0; uint8_t lastBytes[32] = {0}; };
static RxStats rx;
struct BindState { bool bound = true; };
static BindState bindState;
static uint16_t channelMicros[16];
static uint32_t channelPacketsRx = 0, lastChannelDataMs = 0;
static bool     beingFlown = false;
static uint8_t  armingChannel = 5;
static uint16_t lastRxArmUs = 0;
static const uint16_t CH_MIN_MICROS = 500, CH_MAX_MICROS = 2500, MAC_STICK_DEADBAND = 200;
static const uint8_t  MAC_MOVE_CONFIRM = 3;
static bool     failsafeSet = false;
static uint16_t failsafeMicros[16];
static uint16_t failsafeMask = 0;
static int g_holdCalls = 0; static bool g_holdWindow = false, g_holdNever = false;
static void applyPreLinkHolds(bool window, bool neverLinked) { g_holdCalls++; g_holdWindow = window; g_holdNever = neverLinked; }

#include LINK_BLOCK
#ifdef ALIVE_BLOCK
#include ALIVE_BLOCK
#endif
#include FS_BLOCK
#include SIM_BLOCK
#define inline static
#include CHANNELS_BLOCK
#undef inline

// ------------------------------------------------------------------ Radio.h: what radioPoll does with a packet read
static int g_binds = 0, g_params = 0, g_acks = 0, g_hops = 0;
static void tryBind(const uint8_t*, uint8_t) { g_binds++; }
static void readExtraParameters(const uint8_t*, uint8_t) { g_params++; }
static bool     hopPending = false;
static uint32_t lastHopMs = 0;
static uint8_t  nextChannelIdx = 0;
static const uint8_t FHSS_CHANNELS[83] = {0};
static void loadNextAck() {                      // the real one writes the payload; here: counted, and a hop asked for as it does
    g_acks++;
    if (!hopPending && (uint32_t)(millis() - lastHopMs) >= 8) { nextChannelIdx = (nextChannelIdx + 1) % 83; hopPending = true; }
}
struct RadioStub { void stopListening() {} void startListening() {} void setChannel(uint8_t) { g_hops++; } };
static RadioStub  g_radio;
static RadioStub* currentRadio = &g_radio;
static bool g_oldRule = false;                    // the play's second run: the output goes by the last packet of any kind
static void packetRead(const uint8_t* bytes, uint8_t size) {
    memcpy(rx.lastBytes, bytes, size); rx.lastPayload = size;
#include ROUTE_BLOCK
    if (g_oldRule) rx.aliveMillis = rx.lastMillis;
}

// ------------------------------------------------------------------ main.cpp: the choice of radio, the simulator's "lost"
static uint8_t  numRadiosPresent = 1, activeRadioIdx = 1;
static uint32_t lastRadioSwapMs = 0, radioSwaps = 0;
static uint64_t g_swapDigest = 1469598103934665603ull;
static const uint32_t RADIO_SWAP_PACKET_TIMEOUT_MS = RADIO_SWAP_TIMEOUT, RADIO_SWAP_COOLDOWN_MS = RADIO_SWAP_COOLDOWN, RADIO_SWAP_DEAD_RETRY_MS = RADIO_SWAP_DEAD;
struct StallScope { StallScope(const char*) {} };
static void swapRadios() {
    if (numRadiosPresent < 2) return;
    activeRadioIdx = (uint8_t)(activeRadioIdx % numRadiosPresent + 1);
    radioSwaps++; lastRadioSwapMs = millis();
    g_swapDigest = (g_swapDigest ^ millis()) * 1099511628211ull;
}
static void swapTick() {
#include SWAP_BLOCK
}
static bool simLost() {
#include SIMLOST_BLOCK
    return lost;
}

// ------------------------------------------------------------------ Output.h: one pass of sbusTick (past its period gate)
static char g_frame = '-';
static void outputBody() {
#include OUTPUT_BLOCK
    g_frame = failsafe ? 'F' : frameLost ? 'L' : 'V';      // a frame goes out: Valid, flagged Lost, flagged Failsafe
}

// ------------------------------------------------------------------ the transmitter: its own two routines
#define FASTRUN
#define CHANNELSUSED 16
static uint16_t SendBuffer[17], PreviousBuffer[17], RawDataBuffer[17];
struct CD { uint16_t ChannelBitMask = 0; uint16_t CompressedData[40]; };
static CD DataTosend;
static uint8_t ParametersToBeSentPointer = 0;
static bool    ParamPause = true, NewCompressNeeded = false;
#include TX_BLOCK
typedef std::vector<uint8_t> Bytes;
// SendData() from "uint8_t NumberOfChangedChannels" to the write (transceiver.h): the packet it would send now.
static Bytes txSendData() {
    uint8_t n = 0, bytes = 2;
    if (ParametersToBeSentPointer && !ParamPause) {         // GetExtraParameters: mask 0, an ID and eleven words
        RawDataBuffer[0] = 5; for (int i = 1; i < 12; ++i) RawDataBuffer[i] = 100 + i;
        DataTosend.ChannelBitMask = 0; n = 12;
        if (!--ParametersToBeSentPointer) ParamPause = true;
    } else n = EncodeTheChangedChannels();
    if (n) {
        bytes = (uint8_t)(((float)n * 1.5f) + 4);
        NewCompressNeeded = true;                           // (GetNewChannelValues, each pass of the transmitter's loop)
        Compress(DataTosend.CompressedData, RawDataBuffer, (uint8_t)(bytes / 1.5));
    }
    Bytes b(bytes); memcpy(b.data(), &DataTosend, bytes);
    return b;
}
static const Bytes EMPTY = {0, 0};                          // the look's packet, SimplePing's, TryToReconnect's: the flags only
static Bytes paramsOnly() { Bytes b(22, 0); b[2] = 0x50; return b; }
static Bytes crazy()      { Bytes b = {0x01, 0x00, 0x00, 0x10, 0, 0, 0}; return b; }   // mask: channel 1; value 1: no servo position
static Bytes oneChannel(uint8_t ch, uint16_t us) {          // a channel packet as the transmitter packs it (3 words for 4 values)
    uint16_t raw[4] = {us, 0, 0, 0}, c[3];
    c[0] = (uint16_t)((raw[0] << 4) | (raw[1] >> 8)); c[1] = (uint16_t)((raw[1] << 8) | (raw[2] >> 4)); c[2] = (uint16_t)((raw[2] << 12) | raw[3]);
    Bytes b(5); uint16_t mask = (uint16_t)(1u << (ch - 1)); memcpy(b.data(), &mask, 2); memcpy(b.data() + 2, c, 3);
    return b;
}
static void sticks(uint16_t arm, uint16_t throttle) {
    for (int i = 0; i < 16; ++i) SendBuffer[i] = (uint16_t)(1500 + 10 * i);
    SendBuffer[2] = throttle; SendBuffer[4] = arm;
}

// ------------------------------------------------------------------ a play, and its run
struct Pkt { uint32_t t; Bytes b; };
typedef std::vector<Pkt> Traffic;
struct Cfg {
    Protocol proto = PROTO_CRSF; bool fcTelem = true; bool saved = false; bool wifi = false; uint8_t radios = 1; bool bound = true;
    const char* name = "CRSF to Rotorflight";
};
struct Res {
    std::string frames, sim, ev;      // per millisecond: the frame; the simulator's lost (1/0). The event log.
    uint64_t digest = 0, swapDigest = 0;
    uint32_t acks = 0, hops = 0, params = 0, binds = 0, swaps = 0, detaches = 0, reattaches = 0, packets = 0, lastMillis = 0, aliveMillis = 0;
    uint16_t ch[16] = {0};
    bool ok = false;
};
static void wr(int fd, const void* p, size_t n) { const char* c = (const char*)p; while (n) { ssize_t k = write(fd, c, n); if (k <= 0) _exit(3); c += k; n -= (size_t)k; } }
static bool rd(int fd, void* p, size_t n) { char* c = (char*)p; while (n) { ssize_t k = read(fd, c, n); if (k <= 0) return false; c += k; n -= (size_t)k; } return true; }
static void wrs(int fd, const std::string& s) { uint32_t n = (uint32_t)s.size(); wr(fd, &n, 4); wr(fd, s.data(), n); }
static bool rds(int fd, std::string& s) { uint32_t n; if (!rd(fd, &n, 4)) return false; s.resize(n); return n == 0 || rd(fd, &s[0], n); }

static void playInChild(const Traffic& tr, uint32_t from, uint32_t to, const Cfg& c, bool oldRule, int fd) {
    g_oldRule = oldRule;
    currentProtocol = c.proto; fcTelemetryEnabled = c.fcTelem; netMode = c.wifi ? NET_WIFI_UP : NET_NO_WIFI;
    numRadiosPresent = c.radios; bindState.bound = c.bound;
    for (int i = 0; i < 16; ++i) channelMicros[i] = i < 5 ? 1500 : 500;                 // setup(): sticks centred, switches low
    if (c.saved) { failsafeSet = true; failsafeMask = 0xFFFF; for (int i = 0; i < 16; ++i) failsafeMicros[i] = 1000; }
    Res r; uint64_t d = 1469598103934665603ull;
    size_t k = 0;
    for (uint32_t t = from; t != to; ++t) {
        g_now = t;
        while (k < tr.size() && tr[k].t == t) { packetRead(tr[k].b.data(), (uint8_t)tr[k].b.size()); ++k; }
        swapTick();
        g_frame = '-'; outputBody();
        r.frames += g_frame; r.sim += simLost() ? '1' : '0';
        d = (d ^ (uint8_t)g_frame) * 1099511628211ull; d = (d ^ (outputDetachedForFailsafe ? 1u : 0u)) * 1099511628211ull;
        for (int i = 0; i < 16; ++i) d = (d ^ channelMicros[i]) * 1099511628211ull;
        d = (d ^ (g_holdWindow ? 2u : 0u) ^ (g_holdNever ? 1u : 0u)) * 1099511628211ull;
    }
    r.digest = d; r.swapDigest = g_swapDigest; r.ev = events.all;
    r.acks = g_acks; r.hops = g_hops; r.params = g_params; r.binds = g_binds; r.swaps = radioSwaps; r.detaches = g_detaches; r.reattaches = g_reattaches;
    r.packets = rx.packets; r.lastMillis = rx.lastMillis; r.aliveMillis = rx.aliveMillis; memcpy(r.ch, channelMicros, sizeof r.ch);
    wrs(fd, r.frames); wrs(fd, r.sim); wrs(fd, r.ev);
    wr(fd, &r.digest, 8); wr(fd, &r.swapDigest, 8); wr(fd, &r.acks, 4 * 10); wr(fd, r.ch, sizeof r.ch);
}
static int g_fails = 0, g_checks = 0;
static Res play(const Traffic& tr, uint32_t from, uint32_t to, const Cfg& c, bool oldRule) {
    Res r; int p[2];
    fflush(stdout);
    if (pipe(p)) { perror("pipe"); exit(2); }
    pid_t pid = fork();
    if (pid == 0) { close(p[0]); playInChild(tr, from, to, c, oldRule, p[1]); close(p[1]); _exit(0); }
    close(p[1]);
    r.ok = rds(p[0], r.frames) && rds(p[0], r.sim) && rds(p[0], r.ev) && rd(p[0], &r.digest, 8) && rd(p[0], &r.swapDigest, 8) && rd(p[0], &r.acks, 4 * 10) && rd(p[0], r.ch, sizeof r.ch);
    close(p[0]); int st = 0; waitpid(pid, &st, 0);
    if (!r.ok || !WIFEXITED(st) || WEXITSTATUS(st)) { printf("FAIL a play did not run to its end\n"); g_fails++; r.ok = false; }
    // EMPTY_TEST_PLAYS=1: every play's result on stderr, to lay two builds side by side (the sources before the change, by the old rule)
    static long seq = 0; ++seq;
    if (getenv("EMPTY_TEST_PLAYS")) fprintf(stderr, "PLAY %ld %s %016llx %016llx %zu %u %u %u %u %u %u %u\n", seq, oldRule ? "old" : "new", (unsigned long long)r.digest, (unsigned long long)r.swapDigest,
                                            std::hash<std::string>()(r.frames + r.sim), r.acks, r.hops, r.params, r.swaps, r.detaches, r.reattaches, r.lastMillis);
    return r;
}
static bool sameOutputs(const Res& a, const Res& b) { return a.ok && b.ok && a.frames == b.frames && a.digest == b.digest && a.sim == b.sim && !memcmp(a.ch, b.ch, sizeof a.ch) && a.detaches == b.detaches && a.reattaches == b.reattaches; }
static bool sameAll(const Res& a, const Res& b) { return sameOutputs(a, b) && a.swapDigest == b.swapDigest && a.swaps == b.swaps && a.acks == b.acks && a.hops == b.hops && a.params == b.params && a.packets == b.packets && a.lastMillis == b.lastMillis; }
static void expect(const std::string& what, long got, long want) {
    g_checks++;
    if (got != want) { g_fails++; printf("FAIL %s: %ld, wanted %ld\n", what.c_str(), got, want); }
    else if (!getenv("EMPTY_TEST_QUIET")) printf("PASS %s: %ld\n", what.c_str(), got);
}
// the first millisecond at or after `from` whose frame is not `c` (-1: none)
static long firstNot(const std::string& f, char c, size_t from, uint32_t t0) { for (size_t i = from; i < f.size(); ++i) if (f[i] != c) return (long)(t0 + i); return -1; }
static long firstIs(const std::string& f, char c, size_t from, uint32_t t0)  { for (size_t i = from; i < f.size(); ++i) if (f[i] == c) return (long)(t0 + i); return -1; }
static long countOf(const std::string& f, char c, size_t from, size_t to) { long n = 0; for (size_t i = from; i < to && i < f.size(); ++i) n += f[i] == c; return n; }

// The transmitter flying: SendData every `pace` ms, the link up from..to. Returns what the receiver hears.
static uint32_t g_tx = 100000;                               // the transmitter's clock runs on from play to play (its statics do)
static void txFly(Traffic& tr, uint32_t from, uint32_t to, uint8_t pace, bool heard, long* longestEmptyRun = nullptr, long* longestMsNoChannels = nullptr) {
    long run = 0, lastCh = -1;
    for (uint32_t t = from; t < to; t += pace) {
        g_now = t; Bytes b = txSendData();
        const bool hasCh = b.size() > 2 && (b[0] | b[1]);
        if (hasCh) { if (longestMsNoChannels && lastCh >= 0 && (long)t - lastCh > *longestMsNoChannels) *longestMsNoChannels = (long)t - lastCh; lastCh = (long)t; run = 0; }
        else if (longestEmptyRun && ++run > *longestEmptyRun) *longestEmptyRun = run;
        if (heard) tr.push_back({t, b});
    }
}
static uint32_t rnd(uint32_t& s) { s = s * 1664525u + 1013904223u; return s >> 8; }

int main() {
    const uint32_t HOLD = OUTPUT_FAILSAFE_MS;
    const Cfg cfgs[] = {
        { PROTO_CRSF, true,  false, false, 1, true, "CRSF to Rotorflight" },
        { PROTO_CRSF, true,  false, true,  1, true, "CRSF to Rotorflight, WiFi up (the line stays taken)" },
        { PROTO_CRSF, false, true,  false, 1, true, "CRSF to a converter, failsafe saved" },
        { PROTO_SBUS, true,  false, false, 1, true, "SBUS, no failsafe saved" },
        { PROTO_SBUS, true,  true,  false, 1, true, "SBUS, failsafe saved" },
        { PROTO_PPM,  true,  false, false, 1, true, "PPM" },
        { PROTO_IBUS, true,  true,  false, 1, true, "IBUS, failsafe saved" },
    };

    // ---------------------------------------------------------------- 0. the rule itself
#ifdef ALIVE_BLOCK
    expect("rule: channels taken, never connected: alive now (first contact)", controlAliveAfterPacket(0, 5000, true, HOLD), 5000);
    expect("rule: no channels, never connected: not alive", controlAliveAfterPacket(0, 5000, false, HOLD), 0);
    expect("rule: no channels, alive 2 ms ago: stays alive (THE TRAP)", controlAliveAfterPacket(4998, 5000, false, HOLD), 5000);
    expect("rule: no channels, alive exactly the hold ago: stays alive (Output.h: 'age > hold' is the failsafe)", controlAliveAfterPacket(2000, 2000 + HOLD, false, HOLD), 2000 + HOLD);
    expect("rule: no channels, one ms over the hold (in failsafe): NOT woken", controlAliveAfterPacket(2000, 2001 + HOLD, false, HOLD), 2000);
    expect("rule: channels taken, in failsafe: alive now (the failsafe ends)", controlAliveAfterPacket(2000, 99000, true, HOLD), 99000);
    expect("rule: across the clock's wrap, alive 5 ms ago: stays alive", controlAliveAfterPacket(0xFFFFFFFEu, 3, false, HOLD), 3);
    expect("rule: alive at 0xFFFFFF00, 240 ms later (alive + hold would wrap; the age is what counts): stays alive", controlAliveAfterPacket(0xFFFFFF00u, 0xFFFFFF00u + 240, false, HOLD) == 0xFFFFFF00u + 240, 1);
    expect("rule: no channels 200 ms after power-on, never connected (0 is 'never', not a time): not alive", controlAliveAfterPacket(0, 200, false, HOLD), 0);
#endif

    // ---------------------------------------------------------------- 1. the transmitter's packets, as it makes them
    // Still sticks: how long is the longest run of packets without channels? (transceiver.h Channel_Priority: 50 / 150 ms)
    for (uint8_t pace : {2, 4, 5}) {
        sticks(2233, 1800); Traffic tr; long run = 0, ms = 0;
        g_tx += 10000; txFly(tr, g_tx, g_tx + 20000, pace, true, &run, &ms);
        printf("MEASURED still sticks, a packet every %u ms: longest run without channels %ld packets; longest time between channel packets %ld ms\n", pace, run, ms);
        expect("still sticks, pace " + std::to_string(pace) + " ms: channel packets never more than 50 ms apart (+ one pace)", ms <= 50 + pace, 1);
        expect("... and most packets ARE empty (the trap is real): the run is at least 8", run >= 8, 1);
        // connected for 20 s on them: the two rules give the same outputs, every millisecond, and no failsafe
        for (const Cfg& c : cfgs) for (uint8_t radios : {1, 2, 3}) {
            Cfg cc = c; cc.radios = radios;
            const uint32_t t0 = tr[0].t - 500, t1 = g_tx + 20000 + 5000;      // 0.5 s before it comes on .. 5 s after it goes off
            Res n = play(tr, t0, t1, cc, false), o = play(tr, t0, t1, cc, true);
            std::string w = std::string(c.name) + ", " + std::to_string(radios) + " radio(s), pace " + std::to_string(pace);
            expect(w + ": 20 s connected then off - every output, the swaps, the acknowledgements, the hops as by the old rule", sameAll(n, o), 1);
            const size_t on = tr[0].t - t0, off = tr.back().t - t0;
            expect(w + ": no failsafe and no lost frame while connected", countOf(n.frames, 'V', on, off + 1), (long)(off + 1 - on));
            // the failsafe: the first pass more than the hold after the last packet - CRSF/PPM/IBUS silent or the saved positions, SBUS flagged
            // (during the hold a frame goes out every pass with the held values: 'L' here = older than 100 ms, a flag only SBUS/FBUS carry)
            const bool drives = c.saved && (c.proto != PROTO_CRSF || !c.fcTelem);
            const char held = 'L';
            const char lost = c.proto == PROTO_SBUS ? 'F' : '-';
            if (!drives) {
                expect(w + ": the values arrived and are held (channel 5 = the arm switch's 2233)", n.ch[4] == 2233 && n.ch[2] == 1800 && n.ch[15] == 1650, 1);
                expect(w + ": the failsafe begins exactly hold + 1 ms after the last packet", firstIs(n.frames, lost, off, t0), (long)(tr.back().t + HOLD + 1));
                expect(w + ": ... held until then", countOf(n.frames, held, off + 101, off + HOLD + 1), (long)(HOLD - 100));
            } else expect(w + ": the saved positions are driven at the hold's end", n.ch[2] == 1000 && n.ev.find("RX failsafe positions applied") != std::string::npos, 1);
            expect(w + ": the simulator's 'lost' begins at the same millisecond", firstIs(n.sim, '1', off, t0), (long)(tr.back().t + HOLD + 1));
        }
    }

    // ---------------------------------------------------------------- 2. a live link fed ONLY packets without channels
    // (No transmitter does this for long; the receiver must not care: a live link stays alive on them, as it always did.)
    for (const Cfg& c : cfgs) for (int kind = 0; kind < 3; ++kind) {
        Traffic tr; sticks(2233, 1800); g_tx += 10000; const uint32_t t0 = g_tx;
        txFly(tr, t0 + 100, t0 + 1100, 2, true);                               // connected for a second
        const uint32_t e0 = t0 + 1100, e1 = e0 + 60000;
        uint32_t s = 77 + kind;
        for (uint32_t t = e0; t < e1; ) {                                      // then a minute with no channels at all
            tr.push_back({t, kind == 0 ? EMPTY : kind == 1 ? paramsOnly() : crazy()});
            t += kind == 0 ? 2 : 2 + rnd(s) % 2990;                            // kinds 1, 2: gaps of up to 2.99 s between them
        }
        const uint32_t last = tr.back().t;
        Res n = play(tr, t0, last + 5000, c, false), o = play(tr, t0, last + 5000, c, true);
        std::string w = std::string(c.name) + (kind == 0 ? ": a minute of empty packets" : kind == 1 ? ": a minute of parameter packets, gaps to 2.99 s" : ": a minute of refused channel packets, gaps to 2.99 s");
        expect(w + " on a live link - as by the old rule in every output", sameAll(n, o), 1);
        const bool drives = c.saved && (c.proto != PROTO_CRSF || !c.fcTelem);
        if (!drives) {
            const char lost = c.proto == PROTO_SBUS ? 'F' : '-';
            expect(w + ": NO failsafe in that minute", countOf(n.frames, lost, 100, last - t0 + 1), 0);
            expect(w + ": and the failsafe exactly hold + 1 ms after the last of them (not earlier, not later)", firstIs(n.frames, lost, 100, t0), (long)(last + HOLD + 1));
        } else expect(w + ": the saved positions not driven in that minute, driven after", n.ev.find("RX failsafe positions applied") != std::string::npos && n.ch[2] == 1000, 1);
    }

    // ---------------------------------------------------------------- 3. IN FAILSAFE: packets without channels
    for (const Cfg& c : cfgs) for (uint8_t radios : {1, 2, 3}) for (int kind = 0; kind < 3; ++kind) {
        Cfg cc = c; cc.radios = radios;
        Traffic fl; sticks(2233, 1800); g_tx += 10000; const uint32_t t0 = g_tx;       // flown ARMED, throttle up ...
        txFly(fl, t0 + 100, t0 + 2100, 2, true);
        const uint32_t lastFlown = fl.back().t, look0 = lastFlown + HOLD + 2000, look1 = look0 + 10000;   // ... lost; 2 s into the failsafe:
        Traffic lk = fl;
        for (uint32_t t = look0; t < look1; t += 2) lk.push_back({t, kind == 0 ? EMPTY : kind == 1 ? paramsOnly() : crazy()});   // the look, 10 s
        const uint32_t ch0 = look1 + 500;                                      // then a transmitter with channels: safety on, throttle off
        Traffic back = lk, backSilent = fl;
        back.push_back({ch0, oneChannel(5, 667)}); backSilent.push_back({ch0, oneChannel(5, 667)});
        const uint32_t end = ch0 + 1000;
        Res n = play(back, t0, end, cc, false), o = play(back, t0, end, cc, true), q = play(backSilent, t0, end, cc, false);
        std::string w = std::string(c.name) + ", " + std::to_string(radios) + " radio(s), in failsafe, 10 s of " + (kind == 0 ? "empty packets" : kind == 1 ? "parameter packets" : "refused channel packets");
        expect(w + ": every output as if NOTHING had been sent (frames, the line, the channels, the simulator)", sameOutputs(n, q), 1);
        expect(w + ": every one of them acknowledged with its payload", (long)n.acks, (long)back.size());
        expect(w + ": the radio is heard (rx.lastMillis moved, rx.aliveMillis did not, until the channels)", n.lastMillis == ch0 && n.aliveMillis == ch0 && n.packets == back.size(), 1);
        expect(w + ": the hopping goes on with them (as by the old rule)", n.hops == o.hops && n.hops > 1000, 1);
        expect(w + ": the choice of radio as by the old rule", n.swapDigest == o.swapDigest && n.swaps == o.swaps, 1);
        expect(w + ": said once in the log", n.ev.find("Transmitter heard: waiting for its channels (failsafe kept)") != std::string::npos, 1);
        if (kind == 1) expect(w + ": the parameters are still read, each one", n.params == o.params && n.params >= 5000, 1);
        const bool drives = c.saved && (c.proto != PROTO_CRSF || !c.fcTelem);
        const size_t a = look0 - t0, b = look1 - t0;
        if (!drives) {
            expect(w + ": not one valid frame during the look", countOf(n.frames, 'V', a, b + 400), 0);
            expect(w + ": (the old rule gave valid frames with the lost model's ARMED values: the fault this cures)", countOf(o.frames, 'V', a, b) > 9000 && o.ch[4] == 667, 1);
        } else {
            expect(w + ": the saved positions stay driven during the look", countOf(n.frames, 'V', a, b), (long)(b - a));
        }
        expect(w + ": the first packet WITH channels ends the failsafe in that same pass", n.frames[ch0 - t0] == 'V' && n.ch[4] == 667, 1);
        expect(w + ": ... as by the old rule from there on", n.frames.substr(ch0 - t0) == o.frames.substr(ch0 - t0), 1);
    }

    // ---------------------------------------------------------------- 4. NEVER CONNECTED since power-on
    for (const Cfg& c : cfgs) for (int kind = 0; kind < 3; ++kind) {
        g_tx += 10000; const uint32_t t0 = g_tx; Traffic lk, none;
        for (uint32_t t = t0 + 4000; t < t0 + 14000; t += 2) lk.push_back({t, kind == 0 ? EMPTY : kind == 1 ? paramsOnly() : crazy()});
        const uint32_t ch0 = t0 + 14500;
        lk.push_back({ch0, oneChannel(5, 667)}); none.push_back({ch0, oneChannel(5, 667)});
        Res n = play(lk, t0, ch0 + 1000, c, false), o = play(lk, t0, ch0 + 1000, c, true);
        std::string w = std::string(c.name) + ", never connected, 10 s of " + (kind == 0 ? "empty packets" : kind == 1 ? "parameter packets" : "refused channel packets");
        // (up to the first contact: behind it the throttle's hold counts 25 channel packets, and refused ones were always counted)
        expect(w + ": every output as if NOTHING had been sent", sameOutputs(play(lk, t0, ch0, c, false), play(none, t0, ch0, c, false)), 1);
        expect(w + ": every one acknowledged with its payload", (long)n.acks, (long)lk.size());
        expect(w + ": said once in the log", n.ev.find("Transmitter heard: waiting for its channels (not connected yet)") != std::string::npos, 1);
        expect(w + ": the first channel packet is the first contact, in that pass", n.frames[ch0 - t0] == 'V' && n.aliveMillis == ch0, 1);
        if (c.proto == PROTO_SBUS) expect(w + ": (the old rule took the flags off the SBUS frames - start-up values given as a pilot's)", countOf(o.frames, 'V', 4000, 14000) > 9000, 1);
    }

    // ---------------------------------------------------------------- 4b. the first seconds after power-on (the clock at 0)
    // Empty packets from 200 ms on: the clock is still inside the hold counted from 0, and 0 means "never".
    for (const Cfg& c : cfgs) for (uint8_t radios : {1, 2, 3}) {
        Cfg cc = c; cc.radios = radios; Traffic lk, none;
        for (uint32_t t = 200; t < 9000; t += 2) lk.push_back({t, EMPTY});
        Res n = play(lk, 0, 9500, cc, false), q = play(none, 0, 9500, cc, false), o = play(lk, 0, 9500, cc, true);
        std::string w = std::string(c.name) + ", " + std::to_string(radios) + " radio(s), power-on at 0, empty packets from 200 ms";
        expect(w + ": every output as if NOTHING had been sent", sameOutputs(n, q), 1);
        expect(w + ": never alive, every packet heard and acknowledged", n.aliveMillis == 0 && n.lastMillis == 8998 && n.acks == lk.size(), 1);
        expect(w + ": the choice of radio and the hopping as by the old rule", n.swapDigest == o.swapDigest && n.hops == o.hops, 1);
        // (the first 100 ms of the clock are "fresh" with or without a transmitter, as they always were: age = the clock itself)
        if (c.proto == PROTO_SBUS) expect(w + ": not one SBUS frame without its flags from 200 ms on (the old rule gave them)", countOf(n.frames, 'V', 200, 9500) == 0 && countOf(o.frames, 'V', 200, 9500) > 8000, 1);
        lk.push_back({9600, oneChannel(5, 667)});
        Res f = play(lk, 0, 10000, cc, false);
        expect(w + ": then the first channel packet is the first contact", f.frames[9600] == 'V' && f.aliveMillis == 9600, 1);
    }
    // ---------------------------------------------------------------- 4c. three bytes with a mask: no room for a channel
    for (const Cfg& c : cfgs) for (int state = 0; state < 2; ++state) {
        const Bytes three = {0x01, 0x00, 0x55};
        Traffic lk, none; sticks(2233, 1800); g_tx += 10000; const uint32_t t0 = g_tx; uint32_t a = t0 + 4000;
        if (state) { txFly(lk, t0 + 100, t0 + 2100, 2, true); none = lk; a = lk.back().t + HOLD + 2000; }      // state 1: flown armed, then lost
        for (uint32_t t = a; t < a + 10000; t += 2) lk.push_back({t, three});
        Res n = play(lk, t0, a + 10500, c, false), q = play(none, t0, a + 10500, c, false);
        std::string w = std::string(c.name) + (state ? ", in failsafe" : ", never connected") + ", 10 s of 3-byte packets with a mask";
        expect(w + ": every output as if NOTHING had been sent", sameOutputs(n, q), 1);
        expect(w + ": heard and acknowledged, not alive", n.lastMillis == a + 9998 && n.aliveMillis == q.aliveMillis && n.acks == lk.size(), 1);
    }
    {   // ... and on a live link such a packet keeps it alive like any other
        const Bytes three = {0x01, 0x00, 0x55}; Traffic tr; sticks(2233, 1800); g_tx += 10000; const uint32_t t0 = g_tx;
        txFly(tr, t0 + 100, t0 + 1100, 2, true);
        for (uint32_t t = t0 + 1100; t < t0 + 21100; t += 2) tr.push_back({t, three});
        Res n = play(tr, t0, t0 + 26000, cfgs[0], false), o = play(tr, t0, t0 + 26000, cfgs[0], true);
        expect("20 s of 3-byte packets with a mask on a live link: as by the old rule, no failsafe in them", sameAll(n, o) && countOf(n.frames, '-', 100, 21100) == 0, 1);
    }

    // ---------------------------------------------------------------- 5. the edge of the hold
    for (long over : {0L, 1L}) {
        Traffic tr; sticks(2233, 1800); g_tx += 10000; const uint32_t t0 = g_tx;
        txFly(tr, t0 + 100, t0 + 1100, 2, true);
        const uint32_t last = tr.back().t, e = last + HOLD + (uint32_t)over;
        for (uint32_t t = e; t < e + 4000; t += 2) tr.push_back({t, EMPTY});
        Res n = play(tr, t0, e + 4000, cfgs[0], false), o = play(tr, t0, e + 4000, cfgs[0], true);
        if (!over) expect("an empty packet exactly at the hold's end (age = hold, no failsafe yet): the link lives on, as by the old rule", sameAll(n, o) && countOf(n.frames, '-', 100, n.frames.size()) == 0, 1);
        else       expect("an empty packet 1 ms later (age = hold + 1: the failsafe): it does not end it", countOf(n.frames, 'V', e - t0, n.frames.size()), 0);
    }
    {   // the clock's wrap (49.7 days), connected and flying across it
        Traffic tr; sticks(2233, 1800); const uint32_t t0 = 0xFFFFFFFFu - 4000;
        for (uint32_t i = 0; i < 4000; ++i) { const uint32_t t = t0 + 100 + 2 * i; g_now = t; tr.push_back({t, txSendData()}); }
        Res n = play(tr, t0, t0 + 9000, cfgs[0], false), o = play(tr, t0, t0 + 9000, cfgs[0], true);
        expect("flying across the millisecond clock's wrap: as by the old rule", sameAll(n, o), 1);
        expect("... and no lost frame in it", countOf(n.frames, 'V', 100, 8098), 7998);
    }
    {   // not bound: nothing new
        Cfg c = cfgs[3]; c.bound = false; Traffic tr; g_tx += 10000; const uint32_t t0 = g_tx;
        for (uint32_t t = t0 + 100; t < t0 + 3000; t += 2) tr.push_back({t, EMPTY});
        Res n = play(tr, t0, t0 + 8000, c, false), o = play(tr, t0, t0 + 8000, c, true);
        expect("not bound: packets go to the binding only, outputs as by the old rule", sameAll(n, o) && n.binds == tr.size() && n.aliveMillis == 0, 1);
    }

    // ---------------------------------------------------------------- 6. an OLD transmitter finding its model again
    // The link gone for more than the hold (the receiver in failsafe; the transmitter kept trying: its channel clocks
    // ran on, its packets went nowhere). It is heard again at every phase of its 50/150 ms rhythm, first by a ping
    // (TryToReconnect) or by a packet of SendData. How much LATER than by the old rule does the failsafe end?
    for (uint8_t pace : {2, 4, 5}) {
        long worst = 0, sum = 0, cnt = 0;
        for (int ping = 0; ping < 2; ++ping) for (uint32_t phase = 0; phase < 160; ++phase) {
            Traffic tr; sticks(2233, 1800); g_tx += 10000; const uint32_t t0 = g_tx;
            txFly(tr, t0 + 100, t0 + 1100, pace, true);
            const uint32_t back = t0 + 1100 + HOLD + 500 + phase;
            txFly(tr, t0 + 1100, back, 1, false);                             // the outage: FailedPacket asks for the next packet at once
            if (ping) tr.push_back({back, EMPTY});
            txFly(tr, back + (ping ? 1 : 0), back + 400, pace, true);
            Res n = play(tr, t0, back + 400, cfgs[0], false), o = play(tr, t0, back + 400, cfgs[0], true);
            const long tn = firstIs(n.frames, 'V', back - t0, t0), to = firstIs(o.frames, 'V', back - t0, t0);
            if (tn < 0 || to < 0 || to != (long)back) { expect("reconnection: both rules end the failsafe", 0, 1); continue; }
            const long late = tn - to; sum += late; cnt++; if (late > worst) worst = late;
            if (n.frames.substr(tn - t0) != o.frames.substr(tn - t0)) expect("reconnection: from the first channel packet on, as by the old rule", 0, 1);
        }
        printf("MEASURED an old transmitter finds its model again after a failsafe, pace %u ms, still sticks: the failsafe ends at most %ld ms later than by the old rule (mean %ld ms, %ld plays)\n", pace, worst, cnt ? sum / cnt : 0, cnt);
        expect("reconnection, pace " + std::to_string(pace) + " ms: never more than 50 ms + one pace later", worst <= 50 + pace, 1);
    }
    {   // ... and a link gone for LESS than the hold: nothing differs at all
        long bad = 0;
        for (uint32_t gap : {200u, 1000u, 2500u, 2990u}) for (uint32_t phase = 0; phase < 60; phase += 7) {
            Traffic tr; sticks(2233, 1800); g_tx += 10000; const uint32_t t0 = g_tx;
            txFly(tr, t0 + 100, t0 + 1100, 2, true);
            const uint32_t back = tr.back().t + gap + phase > tr.back().t + HOLD ? tr.back().t + HOLD : tr.back().t + gap + phase;
            txFly(tr, t0 + 1100, back, 1, false); tr.push_back({back, EMPTY}); txFly(tr, back + 1, back + 300, 2, true);
            for (uint8_t radios : {1, 2, 3}) { Cfg c = cfgs[0]; c.radios = radios; bad += !sameAll(play(tr, t0, back + 300, c, false), play(tr, t0, back + 300, c, true)); }
        }
        expect("a link gone for less than the hold, back with a ping first (1, 2, 3 radios): plays that differ from the old rule", bad, 0);
    }

    // ---------------------------------------------------------------- 7. random flights: connected, the rules never differ
    {
        long bad = 0, plays = 0, fsSame = 0;
        for (uint32_t seed = 1; seed <= 150; ++seed) {
            uint32_t s = seed * 2654435761u; Traffic tr; g_tx += 10000; const uint32_t t0 = g_tx; uint32_t t = t0 + 50 + rnd(s) % 500;
            sticks(2233, 1800); tr.push_back({t, oneChannel(5, 2233)});
            for (int i = 0; i < 4000; ++i) {
                const uint32_t r = rnd(s) % 1000;
                // mostly 2 ms; drop-outs of all lengths; one in 400 is LONGER than the hold - and then the next packet has channels
                const uint32_t gap = r < 900 ? 2 : r < 990 ? 2 + rnd(s) % 300 : r < 997 ? rnd(s) % (HOLD + 1) : HOLD + 1 + rnd(s) % 4000;
                t += gap;
                const uint32_t k = rnd(s) % 100;
                if (gap > HOLD || k < 10) tr.push_back({t, oneChannel((uint8_t)(1 + rnd(s) % 16), (uint16_t)(600 + rnd(s) % 1800))});
                else if (k < 14) tr.push_back({t, paramsOnly()});
                else if (k < 16) tr.push_back({t, crazy()});
                else tr.push_back({t, EMPTY});
            }
            Cfg c = cfgs[seed % 7]; c.radios = (uint8_t)(1 + seed % 3);
            Res n = play(tr, t0, t + 5000, c, false), o = play(tr, t0, t + 5000, c, true);
            plays++; if (!sameAll(n, o)) bad++; else fsSame++;
        }
        expect("150 random flights (drop-outs of every length; behind one longer than the hold the next packet has channels): plays that differ from the old rule", bad, 0);
        expect("... all 150 played", plays == 150 && fsSame == 150, 1);
    }

    printf("\n%d checks\n%s\n", g_checks, g_fails ? "FAILED" : "ALL PASS");
    return g_fails ? 1 : 0;
}
