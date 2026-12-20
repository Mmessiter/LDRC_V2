// THE LOOK FOR AN LDRC MODEL UNDER A MEMORY SET TO ELRS, run on the Mac (test_ldrclook.py builds this around the firmware's own routines, lifted word for
// word to the place named ROUTINES: LDRC's sending and connecting, the model match, the lights, the door of ElrsLink and the look itself).
// MADE UP here, and only here: the radio and the air, the receivers (LDRC ones as RXV2 answers: the ID's halves turn about in its first 200 answers, on its
// recovery channel, alive for 3 s behind ANY packet, its channels kept as last written), the module's timer and its ELRS receiver, the card's memories,
// the screen, the switches, the main loop's order (main.cpp loop: the chores - the look among them - the channels, SendData).
// THE BOOK: every frame a receiver takes, of either radio, with the memory each of its channels was worked out from.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#define FASTRUN
#define FLASHMEM
#define PROGMEM
#define PSTR(x) (x)
#define CRUMB(x)
#define strlcpy(d, s, n) snprintf((d), (n), "%s", (s))
@DEFINES@
enum { OFF_NONE = 0 };
// ---- the clock: microseconds; whatever takes time says so ----
static uint64_t nowUs = 0;
static void advance(uint64_t us);
static uint32_t millis() { return (uint32_t)(nowUs / 1000); }
static uint32_t micros() { return (uint32_t)nowUs; }
static void delayMicroseconds(int us) { advance((uint64_t)us); }
static void noInterrupts() {} static void interrupts() {}
// ---- the trace (what is compared line for line with the firmware before the look) and the book ----
static bool traceOn = false, traceTimes = true; static std::vector<std::string> traceLines;
static void tr(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void tr(const char *f, ...) { char b[500]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); char l[560]; if (traceTimes) snprintf(l, sizeof l, "%9.3f %s", nowUs / 1000.0, b); else snprintf(l, sizeof l, "%s", b); traceLines.push_back(l); if (traceOn) puts(l); }
static int violations = 0; static std::vector<std::string> violationLines;
static void violation(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void violation(const char *f, ...) { char b[400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); ++violations; if (violationLines.size() < 12) { char l[460]; snprintf(l, sizeof l, "%9.3f %s", nowUs / 1000.0, b); violationLines.push_back(l); } }
// ---- the transmitter's own words (1Definitions.h), as far as the lifted routines read them ----
@TYPES@
CD DataTosend; Payload AckPayload;
union { uint64_t Val64 = 0; uint32_t Val32[2]; uint8_t Val8[8]; } ModelsMacUnion, ModelsMacUnionSaved;
uint64_t DefaultPipe = 0xBABE1E5420ull, TeensyMACAddPipe = 0x00C3A5961E7Bull, BuddyMACAddPipe = 0x00C3A5961E7Bull;
uint8_t NextChannel = 0, CurrentChannel = 0, ParametersToBeSentPointer = 0, Connect_MMmsg = 0, RotorFlight_V = 0, CurrentMode = NORMAL, CurrentView = FRONTVIEW, MotorChannel = 2, MotorChannelZero = 0, ArmingChannel = 6, ModalWaits = 0, ModelMemoryBusy = 0;
uint8_t LastOffReason = 1; /* (a start the transmitter chose) */ uint8_t SafetySwitch = 1, FlightRestartElrsId = 0, ElrsModelId = 0;
uint16_t SendBuffer[CHANNELSUSED + 1], PreviousBuffer[CHANNELSUSED + 1], BuddyBuffer[CHANNELSUSED + 1], ShownBuffer[CHANNELSUSED + 1], RawDataBuffer[CHANNELSUSED + 24], LastBuffer[CHANNELSUSED + 1], PreMixBuffer[CHANNELSUSED + 1], LogLineNumber = 0, PacketNumber = 0;
uint32_t ModelNumber = 1, PreviousModelNumber = 1, LastPacketSentTime = 0, LastHopTime = 0, GapStart = 0, ThisGap = 0, LedGreenMoment = 0, LastShowTime = 0, TotalGoodPackets = 0, RecentGoodPacketsCount = 0, RXSuccessfulPackets = 0, TotalLostPackets = 0, RecentPacketsLost = 0, TotalPacketsAttempted = 0;
uint32_t Inactivity_Timeout = 10 * 60000, Inactivity_Start = 0, LastTimeRead = 0;
bool ModelMatched = false, BoundFlag = false, Connected = false, DontChangePipeAddress = false, UsingDefaultPipeAddress = true, LedWasGreen = false, LedWasRed = true, LedIsBlinking = false, BindingEnabled = false, SendNoData = false, ReceiverUpdateQuiet = false;
bool NewCompressNeeded = false, ParamPause = true, InsideDelayWithDog = false, ElrsModel = false, FlightRestart = false, Force_Early_Sound = false, RXVoltsDetected = false, ModelIdentified = false, VersionsCompared = false, ModelMatchFailed = false, AutoModelSelect = true;
bool MotorEnabled = false, SafetyON = true, Armed = false, BuddyMasterOnWireless = false, BuddyPupilOnWireless = false, BuddyRadioBusy = false, AnnounceConnected = true, UseLog = true, LostContactFlag = true, First_RPM_Data = true, Reconnected = false, ReconnectingNow = false, ForceVoltDisplay = false, UseMotorKill = true;
bool GapStartedDisarmed = false, GapStartedUnlinked = false; uint8_t BuddyState = 0;
char ModelName[32] = "", TextFileName[20] = "", LogWriteName[20] = "", TxName[20] = "Owner", na[1] = "", pFrontView[] = "FrontView", WarnOff[] = "vis Warning,0";
// ---- the screen, the sounds, the log, the card ----
static int sounds[100], boxes = 0, questions = 0, redCalls = 0, greenCalls = 0, powerOffs = 0, motorBoxes = 0, saves = 0, reads = 0, logLines = 0;
static void PlaySound(int s) { if (s >= 0 && s < 100) ++sounds[s]; tr("sound %d", s); }
static void SendCommand(char *c) { (void)c; } static void SendText(char *a, char *b) { (void)a; (void)b; }
static void MsgBox(char *, char *t) { ++boxes; tr("BOX %.40s", t); } static bool GetConfirmation(char *, char *t) { ++questions; tr("QUESTION %.50s", t); return false; }
static void GotoFrontView() { CurrentView = FRONTVIEW; } static void ShowModelImage() {} static void ShowComms() {} static void UpdateModelsNameEveryWhere() { tr("name everywhere: %s", ModelName); }
static void analogWrite(int, int) {} static int GetLEDBrightness() { return 9; } static void KickTheDog() {} static void CheckPowerOffButton() {}
static void RecordsPacketSuccess(uint8_t) {} static void StoreNewCommsGap() { GapStart = 0; } static void PerfSilent() {} static void PerfNoteSend() {} static uint8_t GetExtraParameters() { return 0; } static void SendSpecialPacket() {}
static void ParseTelemetryItem() {} static bool rxUpdateBusy = false; static bool ReceiverUpdateBusy() { return rxUpdateBusy; } static void ElrsFlightOver() {} static void RfModelGone() {} static void SendInitialSetupParams() { tr("initial setup params"); } static void ResetMotorTimer() {}
static void LogText(char *t, size_t, bool) { ++logLines; tr("log %s", t); } static void LogConnection() { ++logLines; tr("log Connected"); } static void LogDisConnection() { ++logLines; tr("log Disconnected"); }
static void LogModelMatched() { ++logLines; tr("log model matched"); } static void LogModelFound() { ++logLines; tr("log MODEL FOUND %u", ModelNumber); } static void LogModelNotFound() { ++logLines; tr("log model memory NOT found"); }
static void ElrsSay(const char *l) { ++logLines; tr("log %s", l); }
static bool SafetyIsDefined() { return SafetySwitch != 0; } static bool SafetyIsOff() { return SafetySwitch && !SafetyON; } static bool RadiosMustBeOff() { return SafetyIsDefined() ? SafetyIsOff() : MotorEnabled; }
static bool ArmingManaged() { return RotorFlight_V && ArmingChannel >= 1 && ArmingChannel <= CHANNELSUSED; }
static uint16_t IntoHigherRes(uint8_t) { return 900; }   // "motor off", as the book reads it
static void StartInactvityTimeout() { Inactivity_Start = millis(); }
static void CheckInactivityTimeout() { const int left = (int)(Inactivity_Timeout / 1000) - (int)((millis() - Inactivity_Start) / 1000); if (left <= 0 && !powerOffs) { ++powerOffs; tr("POWER OFF (inactivity)"); } }   // (transceiver.h's own sum; the power itself is made up)
static void EnsureMotorIsOff() { if (UseMotorKill && !BuddyPupilOnWireless && !FlightRestart && MotorEnabled) { ++motorBoxes; SendNoData = true; tr("BOX the motor switch is ON"); } }   // (main.cpp's: its box and its silence, without its loop)
struct Mem { uint64_t id = 0; bool elrs = false, rf = false, used = false; }; static Mem mem[MAXMODELNUMBER + 1];
static uint32_t readUs = 3000, saveWaitMs = 100;   // (made up: what a memory's read costs; the save's own wait is SDcard.h OpenModelsFile's)
static void DelayWithDog(uint32_t HowLong);
static bool ReadOneModel(uint32_t n) { ++reads; ++ModelMemoryBusy; advance(readUs); const Mem &m = mem[n <= MAXMODELNUMBER ? n : 0]; ModelsMacUnionSaved.Val64 = m.id; ElrsModel = m.elrs; RotorFlight_V = m.rf ? 2 : 0; snprintf(ModelName, sizeof ModelName, m.used ? "memory %u" : "Not in use", (unsigned)n); --ModelMemoryBusy; return true; }
static void SaveOneModel(uint32_t n) { ++saves; tr("SAVE ONE model %u id %llx", n, (unsigned long long)ModelsMacUnionSaved.Val64); mem[n].id = ModelsMacUnionSaved.Val64; }
static void SaveAllParameters() { ++saves; tr("SAVE ALL, model %u", ModelNumber); DelayWithDog(saveWaitMs); }
// ---- the driver's own state, as far as the lifted routines read it (ElrsCrsf.h) ----
static struct { bool green = false, silent = false, motorEverOn = false; } ElrsState;
static bool heardThisLink = false; static int lookAfterHeard = 0; static bool ElrsBusy = false, ElrsTitleOurs = false, ElrsWantLast = false, ElrsHeld = false, ElrsHeldSaid = false; static uint32_t ElrsWantSinceMs = 0, ElrsLinkModel = 0, ElrsConnects = 0; static uint16_t ElrsAlsoOff = 0, LastConnectionQuality = 0;
static volatile uint16_t ElrsChannels[16]; static volatile uint32_t ElrsCopyMs = 0, ElrsTickUs = 0; static uint8_t ElrsLinkId = 0, ElrsThrottleWas = 255, ElrsCh5 = 0, ElrsAmsStep = 0;
static bool ElrsBuddySet = false, ElrsBuddyRadio = false; static struct { uint32_t intervalUs = 4000; } ElrsPacer;
static void ElrsTitleLook(uint32_t) {} static void ElrsNewNumber() { ElrsLinkId = ElrsModelId; } static void ElrsBuddyTakeBack() {} static void GetBuddyData() {} static void ElrsBuddyAsk(uint32_t) {}
@RULES@
@VARS@
// ---- prototypes ----
static void RedLedOn(); static void GreenLedOn(); static void BindNow(); static void ClearMostParameters(); static void CompareModelsIDs(); static void SendData(); static void SuccessfulPacket(); static void FailedPacket(); static void CheckGap();
static void TryToConnect(); static void TryToReconnect(); static void TryOtherPipe(); static void SetThePipe(uint64_t); static void HopToNextChannel(); static void FlushFifos(); static void ParseAckPayload(); static void GetModelsMacAddress(); static uint32_t GetIntFromAckPayload();
static uint8_t EncodeTheChangedChannels(); static void Compress(uint16_t *, uint16_t *, uint8_t); static void Decompress(uint16_t *, uint16_t *, uint8_t); static void FixArmingChannel(); static void FixMotorChannel(); static void SafetyOffAtConnect(); static void SafetyHoldUpdate();
static void AnnounceConnection(uint8_t); static void ElrsBegin(); static void ElrsEnd(); static void ElrsService(); static bool ElrsLink(); static bool ElrsCarries(); static bool ElrsFlies(); static bool ElrsLdrcFlies(); static bool ElrsMayFly(); static void GetNewChannelValues();
bool ElrsLookRefused();
// ---- THE AIR ----
static int memOf(uint16_t v, int ch) { if (v == 900) return -2; if (v == 667) return -3; if (v == 2233) return -4; if (v < 1000 || (v - 1000) % 16 != ch) return -9; return (v - 1000) / 16; }   // -2 motor off, -3 disarmed, -4 ARMED, -9 nothing the book knows (a zero, a mixture)
struct Rx {   // AN LDRC RECEIVER (as RXV2 answers; RXV2/src/Radio.h)
    const char *name = ""; bool on = false, listener = false; uint64_t id = 0, pipe = 0; int want = 0;   // listener: hears and does not answer (a receiver that is not this transmitter's: RXV2 unbound has its answers off)
      // want: the memory whose channels it may be given (0: none - no channel frame at all)
    bool noId = false;   // it answers and never gives its ID (S1)
    int dropEven = 0;   // so many of its answers with the ID's first half are lost on the way back
    uint8_t ch = 82; uint32_t acks = 0; int64_t lastUs = -1, ackUs = -1; double loss = 0; uint32_t seed = 12345;
    uint16_t out[16]; int outMem[16]; int64_t wroteUs[16];
    int empties = 0, frames = 0, wrong = 0, whileElrs = 0, revives = 0, heard = 0; int64_t firstEmptyUs = -1, firstFrameUs = -1, reviveUs = -1, freshUs = -1, lastTakenUs = -1; double staleMsMax = 0, staleMsLast = -1; int firstFramesToFresh = 0, framesSinceRevive = 0, emptiesSinceRevive = 0, emptiesToFresh = 0;
    Rx() { for (int i = 0; i < 16; ++i) { out[i] = 1500; outMem[i] = -1; wroteUs[i] = -1; } }
    bool alive() const { return lastUs >= 0 && (int64_t)nowUs - lastUs <= 3000000; }   // (Output.h: failsafe = nothing for OUTPUT_FAILSAFE_MS)
    double rnd() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; }
    void power(bool p) { on = p; if (p) { ch = 82; acks = 0; lastUs = ackUs = -1; for (int i = 0; i < 16; ++i) { out[i] = 1500; outMem[i] = -1; } } tr("-- receiver %s %s", name, p ? "ON" : "off"); }
};
static std::vector<Rx *> rxs; static Rx *lastAcker = nullptr; bool altAnswer = false;
struct BookLine { int64_t fromUs, toUs; std::string who, what; int n; }; static std::vector<BookLine> book;
static void bookAdd(const std::string &who, const std::string &what) { if (!book.empty() && book.back().who == who && book.back().what == what) { book.back().toUs = (int64_t)nowUs; ++book.back().n; return; } book.push_back({(int64_t)nowUs, (int64_t)nowUs, who, what, 1}); }
static int64_t modulePowerUs = -1; static bool elrsOnNow(); static bool truthMayFly(); static bool elrsRxLinked = false, elrsRxOn = false; static int64_t elrsRxSinceUs = -1; static uint32_t elrsLinkMs = 600;
static int lookWrites = 0, lookAnswered = 0, lookWhileFly = 0, lookWhileGreen = 0, lookWrongPipe = 0, lookNotEmpty = 0, lookWhileBuddy = 0, lookInWait = 0, lookInWindow = 0, lookLate = 0, ldrcWrites = 0, defaultPipeWritesUnderElrs = 0; static int64_t lastLookUs = -1; static uint32_t lookGapMinMs = 99999;
struct FakeRadio {
    uint64_t pipe = 0; uint8_t channel = 0; std::vector<uint8_t> rx; bool rxAvail = false;
    void openWritingPipe(uint64_t p) { pipe = p; advance(40); } void stopListening() { advance(280); } /* (made up: the library's own wait before it sends, and its registers) */ void setChannel(uint8_t c) { channel = c; } uint32_t flushPhase = 0; void flush_tx() {} void flush_rx() { rxAvail = false; flushPhase = (uint32_t)nowUs - ElrsTickUs; }
    bool available() { return rxAvail; } uint8_t getDynamicPayloadSize() { return (uint8_t)rx.size(); } void read(void *b, uint8_t n) { memcpy(b, rx.data(), n < rx.size() ? n : rx.size()); rxAvail = false; }
    bool write(const void *b, uint8_t n) {
        const uint8_t *p = (const uint8_t *)b; rxAvail = false; const bool under = elrsOnNow();
        if (under) {   // THE MODULE HAS THE LINK: whatever LDRC's radio says now is the look's - and it may say only this
            ++lookWrites; if (heardThisLink) { ++lookAfterHeard; violation("S2: a look packet on a link on which an ELRS model has been heard"); }
            if (n != 2 || p[0] || p[1]) ++lookNotEmpty, violation("LDRC's radio, under the module's link, sent a packet that is not empty (%d bytes)", n);
            if (pipe != TeensyMACAddPipe) ++lookWrongPipe, violation("a look packet on a pipe that is not the transmitter's own");
            if (pipe == DefaultPipe) ++defaultPipeWritesUnderElrs;
            if (truthMayFly()) ++lookWhileFly, violation("a look packet while the model may fly (safety %d, motor %d)", SafetyON, MotorEnabled);
            if (elrsRxLinked && ElrsState.green) ++lookWhileGreen, violation("a look packet while an ELRS model is connected");
            if (BuddyMasterOnWireless || BuddyPupilOnWireless || BuddyRadioBusy || ElrsBuddySet || ElrsBuddyRadio) ++lookWhileBuddy, violation("a look packet while LDRC's radio is the buddy's");
            if (rxUpdateBusy || ReceiverUpdateQuiet) violation("a look packet while a receiver update has the radio");
            if (ModelNumber != ElrsLinkModel) violation("a look packet while the memory in the board (%u) is not the link's (%u)", (unsigned)ModelNumber, (unsigned)ElrsLinkModel);
            if (InsideDelayWithDog || ModalWaits) ++lookInWait;
            if (lastLookUs >= 0) lookGapMinMs = std::min(lookGapMinMs, (uint32_t)((nowUs - lastLookUs) / 1000)); lastLookUs = (int64_t)nowUs;
            if (flushPhase >= 2250 && flushPhase < 2700 + 200) ++lookInWindow; else ++lookLate;   // (the place where its fifos were emptied - one pass of this loop, 0.2 ms, behind the decision)
        } else ++ldrcWrites;
        Rx *got = nullptr;
        for (Rx *r : rxs) if (r->on && r->pipe == pipe && r->ch == channel) { if (r->listener) { ++r->heard; if (under) { ++r->whileElrs; violation("a look packet reached %s, a receiver that is not this transmitter's", r->name); } continue; } if (r->loss > 0 && r->rnd() < r->loss) continue; if (altAnswer && r == lastAcker && !r->listener) { bool other = false; for (Rx *q : rxs) if (q != r && q->on && !q->listener && q->pipe == pipe && q->ch == channel) other = true; if (other) continue; } got = r; break; }
        if (traceOn || !under) tr("radio write %d bytes mask %04x pipe %s ch %d -> %s", n, n >= 2 ? (unsigned)(p[0] | (p[1] << 8)) : 0, pipe == DefaultPipe ? "default" : pipe == TeensyMACAddPipe ? "own" : "?", channel, got ? got->name : "-");
        if (!got) { advance(1900); return false; }
        Rx &r = *got; const uint16_t mask = (uint16_t)(p[0] | (p[1] << 8)); const bool wasAlive = r.alive();
        if (under) ++lookAnswered;
        if (!wasAlive) { ++r.revives; r.reviveUs = (int64_t)nowUs; r.freshUs = -1; r.framesSinceRevive = 0; r.emptiesSinceRevive = 0; for (int i = 0; i < 16; ++i) r.wroteUs[i] = -1; }
        r.lastUs = r.lastTakenUs = (int64_t)nowUs;
        if (r.ackUs >= 0 && (int64_t)nowUs - r.ackUs > 500000) r.acks = 0;   // (Radio.h: the ID's window begins again behind half a second without an answer)
        r.ackUs = (int64_t)nowUs;
        if (n <= 2 || !mask) { ++r.empties; ++r.emptiesSinceRevive; if (r.firstEmptyUs < 0) r.firstEmptyUs = (int64_t)nowUs; if (under) ++r.whileElrs; bookAdd(r.name, "EMPTY (alive, no channel written)"); }
        else {
            int count = 0; for (int i = 0; i < 16; ++i) count += (mask >> i) & 1;
            uint16_t raw[24] = {0}, comp[24] = {0}; memcpy(comp, p + 2, std::min<int>(n - 2, sizeof comp)); const uint8_t unc = (uint8_t)(n / 1.5); Decompress(raw, comp, unc);
            ++r.frames; ++r.framesSinceRevive; if (r.firstFrameUs < 0) r.firstFrameUs = (int64_t)nowUs; int k = 0, from = -100; bool mixed = false;
            for (int i = 0; i < 16; ++i) if ((mask >> i) & 1) { const uint16_t v = raw[k++]; const int m = memOf(v, i); r.out[i] = v; r.outMem[i] = m; r.wroteUs[i] = (int64_t)nowUs; if (m >= 0 || m == -9) { if (from == -100) from = m; else if (from != m) mixed = true; } }
            (void)count;
            if (mixed || from == -9 || (from >= 0 && from != r.want)) { ++r.wrong; violation("receiver %s took channels of memory %d (its own: %d)%s", r.name, from, r.want, under ? " UNDER THE MODULE'S LINK" : ""); }
            if (from >= 0 && mem[from].elrs) violation("receiver %s took LDRC channels worked out from a memory set to ELRS (%d)", r.name, from);
            char w[80]; snprintf(w, sizeof w, "CHANNELS of memory %d", from); bookAdd(r.name, w);
            if (r.freshUs < 0) { bool all = true; for (int i = 0; i < 16; ++i) if (r.wroteUs[i] < r.reviveUs) all = false; if (all) { r.freshUs = (int64_t)nowUs; r.staleMsLast = (r.freshUs - r.reviveUs) / 1000.0; r.staleMsMax = std::max(r.staleMsMax, r.staleMsLast); r.firstFramesToFresh = r.framesSinceRevive; r.emptiesToFresh = r.emptiesSinceRevive; } }
        }
        if (!(r.acks & 1) && r.dropEven > 0) { --r.dropEven; ++r.acks; advance(1900); return false; }
        // its answer: in its first 200, the halves of its ID turn about; behind them nothing the match reads
        rx.assign(6, 0); if (r.acks < 200 && !r.noId) { const int half = r.acks & 1; rx[0] = (uint8_t)half; const uint32_t v = (uint32_t)(half ? r.id >> 32 : r.id); memcpy(&rx[1], &v, 4); } else rx[0] = 40;
        rx[5] = 14; ++r.acks; rxAvail = true; lastAcker = &r; advance(560); return true;
    }
} Radio1;
// ---- THE MODULE (made up): its timer, its frames from the copy ElrsLink makes, its ELRS receiver ----
static uint64_t nextTickUs = 1000; static uint32_t tickPeriodUs = 4000; static int moduleFrames = 0, moduleWrong = 0, moduleTaken = 0, moduleStale = 0, elrsRxWant = 0; static bool modulePower = false;
static bool elrsOnNow() { return modulePower; }
static bool truthMayFly() { return SafetySwitch ? (!SafetyON || MotorEnabled) : MotorEnabled; }
static void tick(uint64_t at) {
    ElrsTickUs = (uint32_t)at; if (!modulePower) return;
    if (elrsRxOn && !elrsRxLinked && modulePowerUs >= 0 && elrsRxSinceUs >= 0 && (int64_t)at - std::max(modulePowerUs, elrsRxSinceUs) >= (int64_t)elrsLinkMs * 1000) { elrsRxLinked = true; const uint64_t keep = nowUs; nowUs = at; tr("-- the ELRS receiver has the module's link"); nowUs = keep; }
    if (!ElrsCopyMs || (uint32_t)(at / 1000) - ElrsCopyMs >= 100) { ++moduleStale; return; }   // (STICKS_STALE_MS: the timer says nothing of sticks that old)
    ++moduleFrames; int from = -100; bool mixed = false;
    for (int i = 0; i < 16; ++i) { const int m = memOf(ElrsChannels[i], i); if (m >= 0 || m == -9) { if (from == -100) from = m; else if (from != m) mixed = true; } }
    if (mixed || from == -9 || (from >= 0 && !mem[from].elrs)) { ++moduleWrong; const uint64_t keep = nowUs; nowUs = at; violation("the module was sent channels of memory %d - no memory set to ELRS (or a mixture, or zeros)", from); nowUs = keep; }
    if (elrsRxOn && elrsRxLinked) { ++moduleTaken; if (from != elrsRxWant) { const uint64_t keep = nowUs; nowUs = at; violation("the ELRS receiver took channels of memory %d (its own: %d)", from, elrsRxWant); nowUs = keep; } const uint64_t keep = nowUs; nowUs = at; char w[80]; snprintf(w, sizeof w, "CHANNELS of memory %d", from); bookAdd("ELRS receiver", w); nowUs = keep; }
}
static void advance(uint64_t us) { const uint64_t to = nowUs + us; while (nextTickUs <= to) { tick(nextTickUs); nextTickUs += tickPeriodUs; } nowUs = to; }
static void elrsRxPower(bool p) { elrsRxOn = p; elrsRxSinceUs = p ? (int64_t)nowUs : -1; if (!p) elrsRxLinked = false; tr("-- ELRS receiver %s", p ? "ON" : "off"); }
// the driver's own beginning and end of the link, and its service: THEIR EFFECTS ON LDRC'S SIDE, as ElrsCrsf.h has them (test_ldrclook.py holds the lines)
static void ElrsOnSet(bool v);
static void ElrsConnectedSim() { BoundFlag = true; ModelMatched = true; UsingDefaultPipeAddress = false; ParametersToBeSentPointer = 0; Connect_MMmsg = 0; tr("ELRS: model connected"); GreenLedOn(); }
static void ElrsBegin() { heardThisLink = false; ElrsOnSet(true); ElrsLinkModel = ModelNumber; ElrsLinkId = ElrsModelId; ElrsState.green = ElrsState.silent = ElrsState.motorEverOn = false; modulePower = true; modulePowerUs = (int64_t)nowUs; ElrsCopyMs = 0; tr("ELRS BEGIN (module power on), memory %u", ModelNumber);
    if (LedWasGreen || !LedWasRed) RedLedOn(); BoundFlag = false; ModelMatched = false; Connected = false; }
static void ElrsEndSim1() { modulePower = false; modulePowerUs = -1; elrsRxLinked = false; ElrsCopyMs = 0; ElrsState.green = ElrsState.silent = ElrsState.motorEverOn = false; ElrsHeld = false; tr("ELRS END (module power off)"); }
static uint32_t wordWaitMs = 0; static int64_t heardAtUs = -1;   // (the model HEARD, its word 'connected' waiting for the module's on its number: ElrsHeardFirst's ElrsWordPending)
static void ElrsService() {
    bool heard = elrsRxLinked; if (!ElrsState.green && SendNoData) heard = false;
    if (MotorEnabled && ElrsState.green) ElrsState.motorEverOn = true;
    if (heard && !ElrsState.green) { ElrsState.green = true; ElrsState.silent = false; ++ElrsConnects; heardThisLink = true; heardAtUs = (int64_t)nowUs; tr("ELRS: model heard"); if (!wordWaitMs) ElrsConnectedSim(); }
    else if (!heard && ElrsState.green && !ElrsMayFly()) { ElrsState.green = false; tr("ELRS: model gone (given up on the ground)"); RedLedOn(); }
    else if (ElrsState.green && !LedWasGreen && (int64_t)nowUs - heardAtUs >= (int64_t)wordWaitMs * 1000) ElrsConnectedSim();
}
// ---- THE FIRMWARE'S OWN ROUTINES, word for word ----
@ROUTINES@
static void NoteConnectionLostShim() {}
// ---- the rest of the transmitter, made up: the wait, the channels, the main loop's order ----
static void GetNewChannelValues() { if (NewCompressNeeded) return; for (int i = 0; i < 16; ++i) SendBuffer[i] = (uint16_t)(1000 + 16 * ModelNumber + i); NewCompressNeeded = true; }   // (each channel says which memory it was worked out from)
static void FixMotorChannel() { if (MotorChannel > 15 || MotorEnabled || BindingEnabled) return; SendBuffer[MotorChannel] = IntoHigherRes(MotorChannelZero); }
static void DelayWithDog(uint32_t HowLong) {   // (Utilities.h, its own condition for sending - test_ldrclook.py holds the line)
    const uint32_t t0 = millis(); if (InsideDelayWithDog) return; InsideDelayWithDog = true;
    while (millis() - t0 < HowLong) { if (((ModelMatched && BoundFlag) || ElrsFlies()) && !ModelMemoryBusy) { GetNewChannelValues(); FixMotorChannel(); SendData(); } advance(250); }
    InsideDelayWithDog = false; }
static bool leverSafetyOn = true, leverMotor = false; static void (*afterChores)() = nullptr;
static void pass() {
    // (main.cpp loop: ManageTransmitter - the switches, the chores, ElrsAmsPoll which calls the look - then the channels, then SendData)
    SafetyHoldUpdate();
    if (SafetyON != leverSafetyOn) { SafetyON = leverSafetyOn; tr("-- safety %s", SafetyON ? "ON" : "OFF"); } Armed = !SafetyON;
    if (MotorEnabled != leverMotor) { MotorEnabled = leverMotor; if (!MotorEnabled) SendNoData = false; tr("-- motor switch %s", MotorEnabled ? "ON" : "off"); }
    const int32_t elapsed = (int32_t)(millis() - LastPacketSentTime);
    if (!((int32_t)FHSS_data::PaceMaker - elapsed < 1 && ModelMatched) && !ThisGap) {
#ifdef HAS_LOOK
        // WHAT THE LOOK MAY LEAVE BEHIND IT: none of LDRC's flags changed ("no model" stays "no model" - half an ID heard, a whole one, a find), and
        // no half of an ID once it has let the radio go
        const bool quiet = ElrsOn && UsingDefaultPipeAddress && !BoundFlag && !ModelMatched, had = ElrsLookPipe;
        ElrsLookPoll(millis());
        if (quiet && (!UsingDefaultPipeAddress || BoundFlag || ModelMatched)) violation("the look left LDRC's flags changed (default pipe %d, bound %d, matched %d)", UsingDefaultPipeAddress, BoundFlag, ModelMatched);
        if (had && !ElrsLookPipe && (MacHalfSeen[0] || MacHalfSeen[1] || MacHalfStable || ModelsMacUnion.Val64)) violation("the look let the radio go and kept an ID's halves");
#endif
    }
    if (afterChores) afterChores();
    GetNewChannelValues();
    if (CurrentMode == NORMAL) { FixMotorChannel(); FixArmingChannel(); SendData(); }
    // every pass: nothing stands "matched and bound" for long without a connection (no match outlives its model)
    static int64_t lieSince = -1; if (BoundFlag && ModelMatched && !LedWasGreen) { if (lieSince < 0) lieSince = (int64_t)nowUs; else if ((int64_t)nowUs - lieSince > 3600000) { violation("'matched and bound' for more than 3.6 s with nothing connected"); lieSince = (int64_t)nowUs; } } else lieSince = -1;
    if (ElrsModel && !modulePower && BoundFlag && ModelMatched && LedWasGreen && !ElrsLdrcHeld) violation("an LDRC receiver is CONNECTED under a memory set to ELRS");
    advance(200);
}
static void run(uint32_t ms) { const uint64_t to = nowUs + (uint64_t)ms * 1000; while (nowUs < to) pass(); }
static void setup(uint32_t model) {   // the start: the memory read, the radio on the default pipe, then setup() is over
    for (int i = 0; i <= MAXMODELNUMBER; ++i) if (mem[i].id || mem[i].elrs) mem[i].used = true;
    ModelNumber = PreviousModelNumber = model; ReadOneModel(model); ElrsModelId = (uint8_t)model; SetThePipe(DefaultPipe); RedLedOn(); advance(1500000); ElrsSetupDone = true; StartInactvityTimeout(); tr("-- setup over, memory %u (%s)", model, ElrsModel ? "ELRS" : "LDRC");
}
static void chooseByHand(uint32_t model) { tr("-- the pilot chooses memory %u on the Models page", model); ModelNumber = model; ReadOneModel(model); ElrsModelId = (uint8_t)model; SaveAllParameters(); ModelMatchFailed = false; }   // (MenuOptions.h ModelViewEnd's own last lines)
static void result(const char *k, double v) { printf("RESULT %s=%g\n", k, v); }
static void report(Rx &r) {
    char k[60];
#define R(n, v) snprintf(k, sizeof k, "%s.%s", r.name, n); result(k, (double)(v));
    R("heard", r.heard) R("empties", r.empties) R("frames", r.frames) R("wrong", r.wrong) R("emptiesUnderElrs", r.whileElrs) R("revives", r.revives) R("staleMsMax", r.staleMsMax) R("staleMsLast", r.staleMsLast) R("framesToFresh", r.firstFramesToFresh) R("emptiesToFresh", r.emptiesToFresh)
    R("firstEmptyMs", r.firstEmptyUs / 1000.0) R("firstFrameMs", r.firstFrameUs / 1000.0) R("emptyToFrameMs", r.firstEmptyUs >= 0 && r.firstFrameUs >= 0 ? (r.firstFrameUs - r.firstEmptyUs) / 1000.0 : -1) R("lastTakenMs", r.lastTakenUs / 1000.0)
#undef R
}
static Rx A, U, S, T, K, B;   // A: its ID in LDRC memory 7. U: in no memory. S: a stranger's, waiting on the default pipe. T: bound to another transmitter. K: its ID in memories set to ELRS. B: in LDRC memory 9 (a Rotorflight one)
static void world() {
    A.name = "A"; A.id = 0x1111AAAA2222BBBBull; A.pipe = TeensyMACAddPipe; A.want = 7; U.name = "U"; U.id = 0x5555EEEE6666FFFFull; U.pipe = TeensyMACAddPipe; U.want = 0;
    S.name = "S"; S.id = 0x7777000088881111ull; S.pipe = DefaultPipe; S.want = 0; S.on = true; S.ch = 82; S.listener = true; T.name = "T"; T.id = 0x9999222200003333ull; T.pipe = 0x00D4B6A72F8Cull; T.want = 0; T.on = true; T.listener = true;
    K.name = "K"; K.id = 0x3333CCCC4444DDDDull; K.pipe = TeensyMACAddPipe; K.want = 0; B.name = "B"; B.id = 0x0BADF00D0DDBA11Full; B.pipe = TeensyMACAddPipe; B.want = 9;
    rxs = {&A, &U, &K, &B, &S, &T};
    mem[3].elrs = true; mem[3].id = K.id;   // the memory in the board: set to ELRS (and it keeps an LDRC receiver's ID from its earlier life)
    mem[5].elrs = true; mem[5].id = K.id; mem[7].id = A.id; mem[9].id = B.id; mem[9].rf = true; mem[12].id = 0x1212121234343434ull; mem[20].elrs = true; mem[20].id = 0x2020202020202020ull;
    elrsRxWant = 3;
}
static void finish() {
    for (Rx *r : rxs) report(*r);
    result("lookWrites", lookWrites); result("lookAnswered", lookAnswered); result("lookWhileFly", lookWhileFly); result("lookWhileGreen", lookWhileGreen); result("lookWrongPipe", lookWrongPipe); result("lookNotEmpty", lookNotEmpty); result("lookWhileBuddy", lookWhileBuddy);
    result("lookInWait", lookInWait); result("lookInWindow", lookInWindow); result("lookLate", lookLate); result("lookGapMinMs", lookGapMinMs); result("defaultPipeUnderElrs", defaultPipeWritesUnderElrs); result("ldrcWrites", ldrcWrites);
    result("moduleFrames", moduleFrames); result("moduleWrong", moduleWrong); result("moduleTaken", moduleTaken); result("violations", violations); result("boxes", boxes); result("questions", questions); result("motorBoxes", motorBoxes); result("powerOffs", powerOffs);
    result("redCalls", redCalls); result("greenCalls", greenCalls); result("saves", saves); result("reads", reads); result("notFoundSounds", sounds[NOTFOUND]); result("foundSounds", sounds[MMFOUND]); result("matchedSounds", sounds[MMMATCHED]); result("connectedSounds", sounds[CONNECTEDMSG]); result("disconnectedSounds", sounds[DISCONNECTEDMSG]);
    result("ModelNumber", ModelNumber); result("ElrsModel", ElrsModel); result("ElrsOn", ElrsOn); result("LedWasGreen", LedWasGreen); result("ModelMatched", ModelMatched); result("BoundFlag", BoundFlag); result("ModelMatchFailed", ModelMatchFailed); result("UsingDefaultPipe", UsingDefaultPipeAddress); result("SafetyHold", SafetyHold);
    result("lookAfterHeard", lookAfterHeard); result("modulePower", modulePower); result("elrsGreen", ElrsState.green); result("nowMs", nowUs / 1000.0);
    for (auto &l : violationLines) printf("VIOLATION %s\n", l.c_str());
    for (auto &b : book) printf("BOOK %9.3f..%9.3f  %-13s %6d x %s\n", b.fromUs / 1000.0, b.toUs / 1000.0, b.who.c_str(), b.n, b.what.c_str());
}
static void dumpTrace() { for (auto &l : traceLines) printf("TRACE %s\n", l.c_str()); }
// ---- hooks for "at the instant of" ----
static uint32_t hookModelWas = 0; static bool hookDone = false; static int hookKind = 0; static bool hookOnWas = false;
static void hook() {
    if (hookDone) return;
    if (hookKind == 1 && ModelNumber != hookModelWas) { hookDone = true; leverSafetyOn = false; SafetyON = false; Armed = true; tr("-- safety OFF (in the pass of the find)"); }
    if (hookKind == 2 && ModelNumber != hookModelWas) { hookDone = true; elrsRxLinked = true; tr("-- the ELRS receiver has the module's link (in the pass of the find)"); }
    if (hookKind == 3 && hookOnWas && !ElrsOn) { hookDone = true; leverSafetyOn = false; tr("-- safety OFF (as the module's link ended)"); }
    if (hookKind == 4 && ModelNumber != hookModelWas) { hookDone = true; leverMotor = true; MotorEnabled = true; tr("-- motor switch ON (in the pass of the find)"); }
    hookOnWas = ElrsOn;
}
static void hookAt(int kind) { hookKind = kind; hookDone = false; hookModelWas = ModelNumber; afterChores = hook; }
int main(int argc, char **argv) {
    const std::string scene = argc > 1 ? argv[1] : ""; const int opt = argc > 2 ? atoi(argv[2]) : 0; bool wantTrace = false;
    world();
    if (scene == "found" || scene == "found-turns" || scene == "found-slowcard" || scene == "found-save150" || scene == "found-save60" || scene == "found-loss") {
        if (scene == "found-turns") { tickPeriodUs = 3003; ElrsPacer.intervalUs = 3003; } if (scene == "found-slowcard") readUs = 40000; if (scene == "found-save150") saveWaitMs = 150; if (scene == "found-save60") saveWaitMs = 60; if (scene == "found-loss") A.loss = 0.4;
        setup(3); run(5000); result("lookWritesBefore", lookWrites); A.power(true); run(8000); result("writesAtEnd", lookWrites);
    } else if (scene == "unknown") {
        setup(3); run(3000); U.power(true); run(20000); result("U.emptiesFirst", U.empties); result("writes1", lookWrites); U.power(false); run(2000); U.power(true); run(10000); result("U.emptiesSecond", U.empties); result("writes2", lookWrites);
        A.power(true); run(5000); result("A.emptiesWhileRefused", A.empties); A.power(false); run(500);
        chooseByHand(3); run(10000); result("U.emptiesThird", U.empties); result("notFoundAfterChoice", sounds[NOTFOUND]);
    } else if (scene == "elrs-first") {
        setup(3); run(1000); elrsRxPower(true); run(3000); result("writesAtGreen", lookWrites); A.power(true); run(10000); leverSafetyOn = false; run(3000); leverMotor = true; run(5000); leverMotor = false; run(1000); leverSafetyOn = true; run(5000);
    } else if (scene == "elrs-word-waits") {   // the ELRS model is HEARD, and not yet called connected (its word waits 6 s for the module's on its number)
        wordWaitMs = 6000; setup(3); run(1000); elrsRxPower(true); run(1500); result("writesAtHeard", lookWrites); result("greenAtHeard", ElrsState.green); result("ledAtHeard", LedWasGreen); A.power(true); run(4000); result("writesWaiting", lookWrites); run(6000);
    } else if (scene == "half-then-other") {   // one receiver answers three times and goes as the safety goes off; safety on, and ANOTHER answers within 3 s - its first-half answers lost at first
        setup(3); run(2000); A.power(true); { int g = 0; while (A.empties < 3 && ++g < 100000) pass(); } leverSafetyOn = false; run(50); A.power(false); leverSafetyOn = true; B.dropEven = 2; B.power(true); run(10000);
    } else if (scene == "together") {
        setup(3); run(1000); elrsRxPower(true); A.power(true); run(8000);
    } else if (scene == "elrs-mid-id") {   // the ELRS model's link comes between the answers of the LDRC receiver's ID
        elrsLinkMs = (uint32_t)opt; setup(3); elrsRxPower(true); run(2000); A.power(true); run(8000); A.power(false); run(100);
    } else if (scene == "elrs-at-find") {
        setup(3); run(2000); elrsRxOn = true; elrsRxSinceUs = (int64_t)nowUs + 3600000000ll; hookAt(2); A.power(true); run(8000);
    } else if (scene == "safety-during") {
        setup(3); run(2000); leverSafetyOn = false; run(1000); A.power(true); run(6000); result("A.emptiesWhileOff", A.empties); result("writesWhileOff", lookWrites); leverSafetyOn = true; run(1000); result("A.emptiesBeforeStood", A.empties); run(8000);
    } else if (scene == "safety-mid-id") {   // safety off after the second answer
        setup(3); run(2000); A.power(true); { int g = 0; while (A.empties < 2 && ++g < 100000) pass(); } leverSafetyOn = false; run(5000); result("A.emptiesWhileOff", A.empties); result("ModelNumberWhileOff", ModelNumber); leverSafetyOn = true; run(8000);
    } else if (scene == "safety-at-find" || scene == "motor-at-find") {
        setup(3); run(2000); hookAt(scene == "safety-at-find" ? 1 : 4); A.power(true); run(6000); result("ModelNumberWhileOff", ModelNumber); result("ElrsOnWhileOff", ElrsOn); result("matchedWhileOff", ModelMatched && BoundFlag); result("A.framesWhileOff", A.frames); result("A.aliveWhileOff", A.alive());
        leverSafetyOn = true; leverMotor = false; run(8000);
    } else if (scene == "ams-off") {
        AutoModelSelect = false; setup(3); run(2000); A.power(true); U.power(true); run(10000);
    } else if (scene == "fade") {
        setup(3); run(2000); A.power(true); run(6000); result("greenBefore", LedWasGreen); const int e0 = A.empties; A.on = false; tr("-- receiver A out of reach"); run(1000); A.on = true; tr("-- receiver A back"); run(3000); result("greenAfterShort", LedWasGreen); result("staleShort", A.staleMsLast);
        A.on = false; tr("-- receiver A out of reach"); run(6000); result("greenDuringLong", LedWasGreen); result("ElrsOnDuringLong", ElrsOn); A.on = true; tr("-- receiver A back"); run(6000); result("staleLong", A.staleMsLast); result("framesToFreshLong", A.firstFramesToFresh); result("A.emptiesInFades", A.empties - e0);
    } else if (scene == "reconnect") {   // TODAY, under an LDRC memory: a loss of more than 3 s and the model back - how long until every channel is fresh?
        setup(7); run(1000); A.power(true); run(5000); A.on = false; run(5000 + (uint32_t)opt); A.on = true; run(3000);
    } else if (scene == "rotorflight") {
        setup(3); run(2000); B.power(true); run(8000);
    } else if (scene == "rotorflight-hold") {   // the safety goes off as the module's link ends: a Rotorflight model is not connected with its safety off
        setup(3); run(2000); hookAt(3); B.power(true); run(6000); result("holdWhileOff", SafetyHold); result("greenWhileOff", LedWasGreen); result("B.framesWhileOff", B.frames); leverSafetyOn = true; run(8000);
    } else if (scene == "buddy") {
        setup(3); run(1000); const int w0 = lookWrites; BuddyMasterOnWireless = true; tr("-- buddy master on"); A.power(true); run(8000); result("writesBuddyMaster", lookWrites - w0); BuddyMasterOnWireless = false; ElrsBuddySet = true; run(3000); result("writesBuddySet", lookWrites - w0); ElrsBuddySet = false; BuddyRadioBusy = true; run(3000); result("writesRadioBusy", lookWrites - w0); BuddyRadioBusy = false; run(8000);
    } else if (scene == "pupil") {
        BuddyPupilOnWireless = true; CurrentMode = 6; /* (LISTENMODE: its radio listens for its master) */ setup(3); A.power(true); run(8000);
    } else if (scene == "kept-id") {   // the receiver's ID stands in memories set to ELRS only (3, in the board, and 5)
        setup(3); run(2000); K.power(true); run(10000);
    } else if (scene == "kept-id-and-ldrc") {   // ... and in an LDRC memory too: that one is its memory
        mem[30].id = K.id; K.want = 30; setup(3); run(2000); K.power(true); run(8000);
    } else if (scene == "power-on") {
        A.on = true; setup(3); run(8000);
    } else if (scene == "modes") {
        setup(3); run(1000); A.power(true); const int w0 = lookWrites;
        switch (opt) { case 0: CurrentMode = SCANWAVEBAND; break; case 1: ReceiverUpdateQuiet = true; break; case 2: BuddyRadioBusy = true; break; case 3: BindingEnabled = true; break; case 4: CurrentView = MODELSVIEW; break; case 5: ModalWaits = 1; break; case 6: SendNoData = true; break; case 7: InsideDelayWithDog = true; break; case 8: ElrsAmsStep = 1; break; case 9: FlightRestart = true; break; case 10: ModelMemoryBusy = 1; break; case 11: rxUpdateBusy = true; break; case 12: ElrsBuddyRadio = true; Radio1.pipe = 0x1234567890ull; break; }
        if (opt == 3) { run(1); BindingEnabled = true; }
        const int w1 = lookWrites; const int e1 = A.empties; if (opt == 3) { for (int i = 0; i < 20000; ++i) { BindingEnabled = true; if (!((int32_t)FHSS_data::PaceMaker - (int32_t)(millis() - LastPacketSentTime) < 1 && ModelMatched)) {
#ifdef HAS_LOOK
            ElrsLookPoll(millis());
#endif
            } advance(200); } } else run(4000);
        result("writesInMode", lookWrites - w1); result("A.emptiesInMode", A.empties - e1); (void)w0; result("pipeKept", Radio1.pipe == 0x1234567890ull);
    } else if (scene == "nobody") {   // a minute of looking with nobody there; then a receiver that answers twice and goes; the module's sticks all the while
        setup(3); run(60000); result("redCallsLooking", redCalls); result("writesMinute", lookWrites); A.power(true); { int g = 0; while (A.empties < 2 && ++g < 100000) pass(); } A.power(false); run(10000); result("redCallsAfter", redCalls); result("halvesKept", MacHalfSeen[0] || MacHalfSeen[1] || MacHalfStable);
    } else if (scene == "idle-then-found") {   // half an hour under the memory set to ELRS (the power-off time: ten minutes), then the LDRC model
        setup(3); run(30 * 60000); result("powerOffsIdle", powerOffs); A.power(true); run(8000);
    } else if (scene == "no-safety-switch") {
        SafetySwitch = 0; setup(3); run(2000); leverMotor = true; run(1000); A.power(true); run(4000); result("writesMotorOn", lookWrites); result("A.emptiesMotorOn", A.empties); leverMotor = false; run(8000);
    } else if (scene == "no-safety-elrs-gone") {   // no safety switch: an ELRS model heard on this link and gone (it may glide): no look for the rest of the link
        SafetySwitch = 0; setup(3); run(1000); elrsRxPower(true); run(3000); elrsRxPower(false); run(3000); const int w0 = lookWrites; A.power(true); run(8000); result("writesAfterGone", lookWrites - w0);
    } else if (scene == "ldrc-session" || scene == "elrs-session" || scene == "elrs-session-late") {   // WHAT MUST BE AS IT WAS: compared line for line with the firmware before the look
        wantTrace = true;
        if (scene == "ldrc-session") { setup(7); run(2000); A.power(true); run(5000); leverSafetyOn = false; run(1000); leverMotor = true; run(4000); A.on = false; tr("-- A out of reach"); run(1000); A.on = true; tr("-- A back"); run(3000); A.on = false; tr("-- A out of reach"); run(5000); A.on = true; tr("-- A back"); run(4000);
            leverMotor = false; run(1000); leverSafetyOn = true; run(3000); A.power(false); run(5000); U.power(true); run(3000); U.power(false); run(4000); chooseByHand(3); run(3000); }
        else { if (scene == "elrs-session") { elrsLinkMs = 0; elrsRxOn = true; elrsRxSinceUs = 0; } else traceTimes = false;
            setup(3); if (scene == "elrs-session-late") { run(10000); elrsRxPower(true); } run(4000); A.power(true); run(3000); leverSafetyOn = false; run(1000); leverMotor = true; run(5000); A.power(false); run(1000); leverMotor = false; run(1000); leverSafetyOn = true; run(4000);
            chooseByHand(7); run(3000); A.power(true); run(5000); A.power(false); run(5000); chooseByHand(3); run(4000); }

    } else if (scene == "r-glide") {   // REVIEW: an ELRS model flown with the safety ON (a glide), its link fades; an LDRC model of the pilot's is powered in the pits
        setup(3); run(1000); elrsRxPower(true); run(4000); result("greenFlying", ElrsState.green); result("writesWhileConnected", lookWrites);
        elrsRxOn = false; elrsRxLinked = false; tr("-- the ELRS model out of range (safety ON all the time)"); run(opt ? (uint32_t)opt : 3000); result("greenAfterFade", ElrsState.green); result("writesAfterFade", lookWrites);
        A.power(true); run(8000); result("modulePowerAfterFind", modulePower); result("ModelAfterFind", ModelNumber);
        elrsRxOn = true; elrsRxSinceUs = (int64_t)nowUs; tr("-- the ELRS model back in range"); run(6000); result("elrsBack", elrsRxLinked);
        result("lookWritesEnd", lookWrites);
    } else if (scene == "afresh") {   // S2: WHAT BEGINS THE LINK AFRESH. An ELRS model heard and gone (switched off, on the ground); then opt 0: nothing more; 1: another memory set to ELRS by hand; 2: an LDRC memory by hand and the ELRS one again
        setup(3); run(1000); elrsRxPower(true); run(4000); elrsRxPower(false); run(4000); result("greenGone", ElrsState.green); const int w0 = lookWrites;
        if (opt == 1) { chooseByHand(5); run(2000); } if (opt == 2) { chooseByHand(12); run(2000); chooseByHand(3); run(2000); }
        result("writesBeforeA", lookWrites - w0); A.power(true); run(8000);
    } else if (scene == "hand-settle") {   // TODAY'S OWN (for the random scenes' reading): an LDRC model connected, the ELRS memory chosen by hand, the save's wait shorter than the door's 100 ms
        setup(7); run(1000); A.power(true); run(5000); saveWaitMs = 92; chooseByHand(3); run(3000);
    } else if (scene == "two-today") {   // TODAY'S OWN: two of the pilot's LDRC models switched on under an LDRC memory - both listen on this transmitter's pipe
        setup(9); run(1000); B.power(true); run(4000); A.power(true); run(4000);   // (the book gives each packet to one receiver: the second one on is the one that takes them here)
    } else if (scene == "s1-round") {   // S1: an LDRC model connected (far past the answers that carry its ID), the safety on; the ELRS memory chosen by hand
        setup(7); run(1000); A.power(true); run(5000); result("greenLdrc", LedWasGreen); result("A.acksAtChoice", A.acks); chooseByHand(3); const int64_t t0 = (int64_t)nowUs; const int e0 = A.empties;
        run(3900); result("answersRound1", lookAnswered); result("A.aliveInRest", A.alive()); result("A.keptAliveMs", (A.lastTakenUs - t0) / 1000.0); result("ModelInRest", ModelNumber); result("A.emptiesRound1", A.empties - e0); run(8000);
    } else if (scene == "q-toggle") {   // RE-REVIEW (M1): a receiver that gives no ID; the look's permission taken away and given back every opt ms (a page away, and back)
        setup(3); run(2000); A.noId = true; A.power(true); double longest = 0; int64_t since = -1;
        for (int i = 0; i < 60000 / (2 * opt); ++i) { CurrentView = MODELSVIEW; run((uint32_t)opt); CurrentView = FRONTVIEW; run((uint32_t)opt);
            if (A.alive()) { if (since < 0) since = (int64_t)nowUs; longest = std::max(longest, ((int64_t)nowUs - since) / 1000.0); } else since = -1; }
        result("aliveLongestMs", longest); result("A.emptiesIn60s", A.empties); result("failedAtEnd", ModelMatchFailed);
    } else if (scene == "q-pause") {   // M1: a real model, the look stopped between the answers of its ID (a page away for opt ms) - the round counted, the rest owed from its last answer, then found
        setup(3); run(2000); A.power(true); { int g = 0; while (A.empties < 2 && ++g < 100000) pass(); } const int64_t t0 = (int64_t)nowUs; CurrentView = MODELSVIEW; run((uint32_t)opt); CurrentView = FRONTVIEW; const int e0 = A.empties;
        run(3900 - (uint32_t)opt); result("A.emptiesInRest", A.empties - e0); run(6000); result("A.nextEmptyMs", (A.reviveUs - t0) / 1000.0);
    } else if (scene == "q-poor") {   // RE-REVIEW: a real model on a poor link (loss opt %), seed argv[3]
        setup(3); run(2000); A.loss = opt / 100.0; A.seed = (uint32_t)(argc > 3 ? atoi(argv[3]) : 1) * 7919u + 1; A.power(true); run(20000); result("foundMs", LedWasGreen ? 1 : 0);
    } else if (scene == "q-s2") {   // RE-REVIEW: an ELRS model heard, then everything that might open the look again without a new link
        uint32_t seed = (uint32_t)opt * 2654435761u + 99u; auto rnd = [&](uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
        if (rnd(4) == 0) SafetySwitch = 0; if (rnd(3) == 0) { tickPeriodUs = 3003; ElrsPacer.intervalUs = 3003; }
        setup(3); run(500 + rnd(1000)); A.power(true); A.on = false; elrsRxPower(true); run(3000); A.on = true;   // (the LDRC receiver is there from now on, and answers)
        for (int step = 0; step < 30; ++step) {
            switch (rnd(12)) {
            case 0: if (elrsRxOn) elrsRxPower(false); else elrsRxPower(true); break;
            case 1: leverSafetyOn = !leverSafetyOn; break;
            case 2: leverMotor = !leverMotor; break;
            case 3: if (!truthMayFly()) chooseByHand(rnd(2) ? 5 : 20); break;   // another memory set to ELRS
            case 4: BuddyMasterOnWireless = !BuddyMasterOnWireless; break;
            case 5: ElrsBuddySet = !ElrsBuddySet; break;
            case 6: BuddyRadioBusy = true; run(rnd(500)); BuddyRadioBusy = false; break;
            case 7: CurrentView = MODELSVIEW; run(rnd(3000)); CurrentView = FRONTVIEW; break;
            case 8: FlightRestart = !FlightRestart; break;
            case 9: ModalWaits = 1; run(rnd(2000)); ModalWaits = 0; break;
            case 10: elrsRxOn = false; elrsRxLinked = false; run(20000 + rnd(60000)); break;   // a long fade
            case 11: if (!truthMayFly() && rnd(2)) chooseByHand(3); break; }
            run(1 + rnd(rnd(2) ? 500 : 5000));
        }
        FlightRestart = false; BuddyMasterOnWireless = false; ElrsBuddySet = false; leverSafetyOn = true; leverMotor = false; run(15000);
        result("endModel", ModelNumber);
    } else if (scene == "s1-noid") {   // S1: a receiver that answers and NEVER gives an ID (opt 1: and answers one packet in five only)
        setup(3); run(2000); A.noId = true; if (opt) A.loss = 0.8; A.power(true); double longest = 0; int64_t since = -1; int w30 = 0, a30 = 0;
        for (int i = 0; i < 60000; ++i) { run(1); if (A.alive()) { if (since < 0) since = (int64_t)nowUs; longest = std::max(longest, ((int64_t)nowUs - since) / 1000.0); } else since = -1; if (i == 29999) { w30 = lookWrites; a30 = lookAnswered; } }
        result("A.longestAliveMs", longest); result("answersFirst30s", a30); result("writesLast30s", lookWrites - w30); result("failedFirst", ModelMatchFailed); result("A.aliveEnd", A.alive());
        chooseByHand(3); run(3000); result("answersAfterHand", lookAnswered - a30); run(27000); result("answersAfterHand30s", lookAnswered - a30); const int w2 = lookWrites; run(10000); result("writesAfterSecondGiveUp", lookWrites - w2);
    } else if (scene == "pupil-flag") {   // M3/M5: the look has the radio; this transmitter is made a pupil (its radio listens for its master on a pipe of its own)
        setup(3); run(2000); const int w0 = lookWrites; BuddyPupilOnWireless = true; Radio1.pipe = 0x1234567890ull; CurrentMode = 6; A.power(true); run(3000); result("writesAsPupil", lookWrites - w0); result("pipeKept", Radio1.pipe == 0x1234567890ull); result("ElrsOnAsPupil", ElrsOn);
    } else if (scene == "buddy-takes") {   // M3: the look has the radio; the buddy takes it (turned to the pupil: ElrsBuddyRadio) - the look lets go and does not touch its pipe
        setup(3); run(2000); const int w0 = lookWrites; BuddyMasterOnWireless = true; ElrsBuddySet = ElrsBuddyRadio = true; Radio1.pipe = 0x1234567890ull; A.power(true); run(3000); result("writesBuddy", lookWrites - w0); result("pipeKept", Radio1.pipe == 0x1234567890ull);
        BuddyMasterOnWireless = false; ElrsBuddySet = false; run(3000); result("writesRadioAlone", lookWrites - w0); result("pipeKeptAlone", Radio1.pipe == 0x1234567890ull);
    } else if (scene == "busy-takes") {   // M3: the look has the radio; a model file goes over it (BuddyRadioBusy) and leaves it on the default pipe; then the look again
        setup(3); run(2000); BuddyRadioBusy = true; Radio1.pipe = 0x1234567890ull; run(1000); result("pipeKept", Radio1.pipe == 0x1234567890ull); SetThePipe(DefaultPipe); BuddyRadioBusy = false; S.listener = true; A.power(true); run(8000);
    } else if (scene == "half-flags") {   // M5: half an ID heard (three answers, the receiver gone): LDRC's flags say "no model" as before, the halves go with the round
        setup(3); run(2000); A.power(true); { int g = 0; while (A.empties < 3 && ++g < 100000) pass(); } A.power(false); result("usingDefaultAfterHalf", UsingDefaultPipeAddress); result("boundAfterHalf", BoundFlag); run(700);
        result("halvesAfterRound", MacHalfSeen[0] || MacHalfSeen[1] || MacHalfStable); result("usingDefaultAfterRound", UsingDefaultPipeAddress); const int w0 = lookWrites; run(3000); result("writesInRest", lookWrites - w0); run(2000); result("writesAfterRest", lookWrites - w0);
    } else if (scene == "r-handchoice") {   // REVIEW: LDRC model connected under memory 7 (on the ground); the pilot chooses the ELRS memory by hand; the LDRC model stays powered
        setup(7); run(1000); A.power(true); run(5000); result("greenLdrc", LedWasGreen); chooseByHand(3); run(10000);
    } else if (scene == "r-two") {   // REVIEW: two of the pilot's LDRC receivers on at once (same pipe): answers turn about
        setup(3); run(2000); A.power(true); B.power(true); extern bool altAnswer; altAnswer = true; run(10000);
    } else if (scene == "r-stale") {   // REVIEW: an unknown receiver refused under an LDRC memory ("No"); the ELRS memory chosen by hand; then a KNOWN receiver whose first answer is lost
        setup(12); run(1000); U.power(true); run(5000); result("questions1", questions); result("halves", MacHalfStable); U.power(false); chooseByHand(3); result("halvesAtChoice", MacHalfStable); result("identifiedAtChoice", ModelIdentified);
        run(400); result("halvesUnderElrs", MacHalfStable); A.dropEven = opt; A.acks = 1; A.on = true; A.ackUs = (int64_t)nowUs; tr("-- A on (its first answer carries the second half)"); run(8000);
    } else if (scene == "r-pipe") {   // REVIEW: somebody else puts the radio on the default pipe while the look has it (ElrsLookPipe stays true)
        setup(3); run(2000);
#ifdef HAS_LOOK
        result("pipeFlag", ElrsLookPipe);
#endif
        SetThePipe(DefaultPipe); tr("-- another routine sets the default pipe"); S.listener = true; run(5000);
    } else if (scene == "r-fuzz") {   // REVIEW: random order and timing of everything
        uint32_t seed = (uint32_t)opt * 2654435761u + 12345u; auto rnd = [&](uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
        saveWaitMs = 90 + rnd(30); readUs = 500 + rnd(8000); elrsLinkMs = 200 + rnd(1500); if (rnd(3) == 0) { tickPeriodUs = 3003; ElrsPacer.intervalUs = 3003; } if (rnd(6) == 0) SafetySwitch = 0; if (rnd(4) == 0) wordWaitMs = rnd(3000);
        setup(3); run(200 + rnd(1500));
        for (int step = 0; step < 14; ++step) {
            switch (rnd(opt >= 200000 ? 11 : 9)) {
            case 9: case 10: if (ModelNumber != 3 && !truthMayFly()) { chooseByHand(3); run(rnd(3) ? 20 + rnd(300) : 600 + rnd(3000)); } break;
            case 0: if (!A.on) A.power(true); break;
            case 1: if (!elrsRxOn) elrsRxPower(true); break;
            case 2: leverSafetyOn = !leverSafetyOn; break;
            case 3: leverMotor = !leverMotor; break;
            case 4: if (A.on && rnd(2)) A.power(false); break;
            case 5: if (elrsRxOn && rnd(2)) elrsRxPower(false); break;
            case 6: if (opt >= 100000) break; if (!U.on && rnd(3) == 0) U.power(true); else if (U.on) U.power(false); break;
            case 7: if (opt >= 100000) break; if (!B.on && rnd(3) == 0) B.power(true); break;
            case 8: if (opt >= 200000 && ModelNumber != 3 && !truthMayFly() && rnd(2)) { chooseByHand(3); run(rnd(3) ? 20 + rnd(300) : 600 + rnd(3000)); } break; }
            run(1 + rnd(rnd(2) ? 400 : 4000));
        }
        leverSafetyOn = true; leverMotor = false; run(12000);
        const bool ldrc = LedWasGreen && !ElrsOn, elrs = ElrsOn && ElrsState.green;
        result("endLdrc", ldrc); result("endAAlive", A.alive()); result("endAFrames", A.frames); result("endElrs", elrs); result("endPipeOwn", Radio1.pipe == TeensyMACAddPipe);
        if (ldrc && !(BoundFlag && ModelMatched && !UsingDefaultPipeAddress && Radio1.pipe == TeensyMACAddPipe && !ElrsModel)) violation("END: LDRC green but flags/pipe do not agree (bound %d matched %d usingDefault %d pipeOwn %d elrsModel %d)", BoundFlag, ModelMatched, UsingDefaultPipeAddress, Radio1.pipe == TeensyMACAddPipe, ElrsModel);
        if (elrs && !(ElrsModel && ModelNumber == ElrsLinkModel)) violation("END: ELRS model connected but the memory in the board is %u (ELRS flag %d)", ModelNumber, ElrsModel);
        if (ElrsOn && !ElrsModel) violation("END: the module has the link and the memory in the board is an LDRC one (%u), on the ground for 12 s", ModelNumber);

    } else if (scene == "r-same") {   // REVIEW: as it was? opt < 500000: an LDRC memory in the board, anything happens but a memory set to ELRS; else: the ELRS memory with its model linked from the first pass and never off
        uint32_t seed = (uint32_t)opt * 2654435761u + 777u; auto rnd = [&](uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
        const bool elrsCase = opt >= 500000; wantTrace = true;
        saveWaitMs = 90 + rnd(30); readUs = 500 + rnd(8000); if (rnd(3) == 0) { tickPeriodUs = 3003; ElrsPacer.intervalUs = 3003; } if (rnd(6) == 0) SafetySwitch = 0;
        if (elrsCase) { elrsLinkMs = 0; elrsRxOn = true; elrsRxSinceUs = 0; setup(3); } else setup(rnd(2) ? 7 : 12);
        run(200 + rnd(1500));
        for (int step = 0; step < 16; ++step) {
            switch (rnd(8)) {
            case 0: if (!A.on) A.power(true); else if (rnd(3) == 0) A.power(false); break;
            case 1: if (!U.on && rnd(2)) U.power(true); else if (U.on) U.power(false); break;
            case 2: leverSafetyOn = !leverSafetyOn; break;
            case 3: leverMotor = !leverMotor; break;
            case 4: if (!B.on && rnd(3) == 0) B.power(true); else if (B.on && rnd(2)) B.power(false); break;
            case 5: if (!elrsCase && !elrsRxOn && rnd(2)) elrsRxPower(true); break;
            case 6: if (!elrsCase && rnd(3) == 0 && !truthMayFly()) chooseByHand(rnd(2) ? 7 : 12); break;
            case 7: if (A.on && rnd(2)) { A.on = false; run(200 + rnd(5000)); A.on = true; } break; }
            run(1 + rnd(rnd(2) ? 400 : 4000));
        }
        leverSafetyOn = true; leverMotor = false; run(6000);

    } else if (scene == "r-hand2") {   // REVIEW: LDRC model connected, the safety OFF; the ELRS memory chosen by hand (LDRC goes on: it may fly); then the safety ON
        setup(7); run(1000); A.power(true); run(4000); leverSafetyOn = false; run(2000); chooseByHand(3); run(3000); result("A.framesHeldUnderElrsMemory", A.frames); result("A.wrongBeforeSafetyOn", A.wrong);
        leverSafetyOn = true; tr("-- safety ON"); run(opt ? opt : 30000); result("A.aliveAtEnd", A.alive()); result("A.lastTakenMs", A.lastTakenUs / 1000.0); result("endMs", nowUs / 1000.0);
        elrsRxPower(true); run(5000); result("elrsConnectedAfter", ElrsState.green); result("A.aliveAfterElrs", A.alive());

    } else if (scene == "r-fadeair") {   // REVIEW: found by the look, flown (safety off, motor on), a fade of 20 s in the air, back; then landed
        setup(3); run(2000); A.power(true); run(4000); leverSafetyOn = false; run(1000); leverMotor = true; run(3000); result("greenFlying", LedWasGreen);
        A.on = false; tr("-- A out of reach, in the air"); run(20000); result("ElrsOnInFade", ElrsOn); result("modulePowerInFade", modulePower); result("ModelInFade", ModelNumber); result("lookWritesInFade", lookWrites);
        A.on = true; tr("-- A back"); run(3000); result("greenBack", LedWasGreen); result("wrongBack", A.wrong);
        leverSafetyOn = true; A.on = false; tr("-- A out of reach again, the pilot puts the safety ON by mistake, motor still on"); run(10000); result("ElrsOnSafetyOn", ElrsOn); leverMotor = false; run(10000); result("ElrsOnAllOff", ElrsOn); result("lookWritesEnd", lookWrites);
        A.on = true; run(3000); result("greenEnd", LedWasGreen);

    } else if (scene == "r-hand3") {   // REVIEW: as r-handchoice, but the pilot needs opt ms on the Models page behind the choice (the look begins on the front page)
        setup(7); run(1000); A.power(true); run(5000); CurrentView = MODELSVIEW; chooseByHand(3); run((uint32_t)opt); CurrentView = FRONTVIEW; tr("-- front page"); run(10000);
    } else { fprintf(stderr, "scene?\n"); return 2; }
    if (getenv("RTRACE")) wantTrace = true;
    finish(); if (wantTrace) dumpTrace();
    return 0;
}
