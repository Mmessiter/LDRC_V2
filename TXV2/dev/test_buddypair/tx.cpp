// ONE TRANSMITTER of the pair (test_buddypair.py): the stand-ins. The firmware's own routines come behind them, word for word, at the place named ROUTINES - from this tree or from the
// pinned copy of B219. Everything it says to the outside goes through Host: the radio, the sounds, the screen, the models file; each with a line in the trace.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#include "host.h"
#define FASTRUN
#define FLASHMEM
#define PROGMEM
#define PSTR(x) (x)
#define CRUMB(x)
@DEFINES@
typedef enum { RF24_1MBPS = 0, RF24_2MBPS, RF24_250KBPS } rf24_datarate_e; enum { RF24_PA_MAX = 3, RF24_CRC_16 = 2 };
static Host *H; static int ME;
static void tr(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void tr(const char *f, ...) { char b[400]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); H->trace(ME, b); }
static uint32_t millis() { return H->now(); }
__attribute__((unused)) static uint32_t micros() { return H->now() * 1000u; }   // (19 Dec 2026, taking turns: ElrsBuddyAsk reads it)
static void delayMicroseconds(int us) { tr("us %d", us); }
static void noInterrupts() {} static void interrupts() {}
struct RadioT {
    void setDataRate(rf24_datarate_e r) { tr("radio rate %d", r); H->rate(ME, r); } void openWritingPipe(uint64_t p) { tr("radio wpipe %llx", (unsigned long long)p); H->wpipe(ME, p); }
    void openReadingPipe(uint8_t n, uint64_t p) { tr("radio rpipe %d %llx", n, (unsigned long long)p); H->rpipe(ME, p); }
    void stopListening() { tr("radio stop"); H->listen(ME, false); } void startListening() { tr("radio listen"); H->listen(ME, true); } void setChannel(uint8_t c) { tr("radio ch %d", c); H->channel(ME, c); }
    void flush_tx() { tr("radio flush_tx"); H->flushTx(ME); } void flush_rx() { tr("radio flush_rx"); H->flushRx(ME); }
    void setPALevel(int l, bool b) { tr("radio pa %d %d", l, b); } void enableAckPayload() { tr("radio ackpayload"); } void enableDynamicPayloads() { tr("radio dynamic"); } void setAutoAck(bool b) { tr("radio autoack %d", b); }
    void maskIRQ(int a, int b, int c) { tr("radio irq %d%d%d", a, b, c); } void setRetries(uint8_t a, uint8_t b) { tr("radio retries %d %d", a, b); } void setAddressWidth(int w) { tr("radio width %d", w); } void setCRCLength(int c) { tr("radio crc %d", c); }
    bool available() { return H->available(ME); } uint8_t getDynamicPayloadSize() { return H->size(ME); }
    void read(void *b, uint8_t n) { H->read(ME, (uint8_t *)b, n); char s[200] = ""; for (int i = 0; i < n && i < 60; ++i) snprintf(s + 2 * i, 3, "%02x", ((uint8_t *)b)[i]); tr("radio read %d %s", n, s); }
    bool write(const void *b, uint8_t n) { char s[200] = ""; for (int i = 0; i < n && i < 60; ++i) snprintf(s + 2 * i, 3, "%02x", ((const uint8_t *)b)[i]); const bool ok = H->write(ME, (const uint8_t *)b, n); tr("radio write %d %s -> %d", n, s, ok); return ok; }
    void writeAckPayload(uint8_t p, const void *b, uint8_t n) { char s[200] = ""; for (int i = 0; i < n && i < 60; ++i) snprintf(s + 2 * i, 3, "%02x", ((const uint8_t *)b)[i]); tr("radio ack %d %d %s", p, n, s); H->ackLoad(ME, (const uint8_t *)b, n); }
} Radio1;
long map(long x, long a, long b, long c, long d) { return (x - a) * (d - c) / (b - a) + c; }
#define constrain(x, lo, hi) ((x) < (lo) ? (lo) : ((x) > (hi) ? (hi) : (x)))
using std::min; using std::max;
@TYPES@
extern spd SpecialPacketData; spd SpecialPacketData; CD_buddy DataReceived; CD DataTosend; uint16_t RawDataIn[21]; bool MasterIsInControl = true, NeedToRecover = false; uint8_t ChannelSentLastTime = 0, Index = 82;
union { uint64_t Val64; uint32_t Val32[2]; uint8_t Val8[8]; } ModelsMacUnionSaved, ModelsMacUnion;
bool BuddyMasterOnWireless = false, BuddyPupilOnWireless = false, WirelessBuddy = false, WasBuddyPupilOnWireless = false, BuddyHasAllSwitches = false, LinkRatesToBanks = false, AutoModelSelect = true;
uint8_t BuddyState = 0, CurrentBuddyState = 0, PupilIsAlive = 0, MasterIsAlive = 0, DualRateInUse = 1, Bank = 1, CurrentMode = 0, CurrentView = FRONTVIEW, MotorChannel = 2, MotorChannelZero = 0, ArmingChannel = 6;
uint16_t BuddyControlled = 0; uint32_t LastPassivePacketTime = 0, TotalLostPackets = 0, PacketsPerSecond = 0, LastPacketSentTime = 0, LastHopTime = 0, TotalPacketsAttempted = 0, ModelNumber = 1, LedGreenMoment = 0, GapStart = 0, ThisGap = 0, GapSum = 0;
uint64_t TeensyMACAddPipe = 0, BuddyMACAddPipe = 0, DefaultPipe = 0xBABE1E5420ull;
uint8_t NextChannel = 0, CurrentChannel = 0, RetryCount = 2, RetryWait = 1, ParametersToBeSentPointer = 0; bool ParamPause = true;
uint16_t SendBuffer[16], BuddyBuffer[16], PreMixBuffer[16], PreviousBuffer[16], ShownBuffer[16], RawDataBuffer[40], LastBuffer[16], InputsBuffer[16];
bool MotorEnabled = false, SafetyON = true, Armed = false, BindingEnabled = false, ModelMatched = false, BoundFlag = false, Connected = false, DontChangePipeAddress = false, LedWasGreen = false, LedWasRed = true, SendNoData = false, ReceiverUpdateQuiet = false, SafetyHold = false;
bool NewCompressNeeded = false, UseMacros = false, InsideDelayWithDog = false, ModelMemoryBusy = false, ElrsModel = false, FlightRestart = false, Force_Early_Sound = false, UsingDefaultPipeAddress = true, RXVoltsDetected = false, ModelIdentified = false, VersionsCompared = false;
uint8_t FlightRestartElrsId = 0, ModalWaits = 0, MacHalfSeen[2], MacHalfStable = 0; uint32_t LastShowTime = 0, TotalGoodPackets = 0, RecentGoodPacketsCount = 0, RXSuccessfulPackets = 0, RecentPacketsLost = 0; uint16_t LogLineNumber = 0; char TextFileName[20] = "";
uint8_t SwitchNumber[8] = {32, 33, 34, 35, 36, 37, 38, 39}, BuddySwitch = 4, SafetySwitch = 1, Autoswitch = 2, Buddy_Low_Position = 0, Buddy_Mid_Position = 1, Buddy_Hi_Position = 2; bool Switch[8], SwitchReversed[8]; uint16_t ChannelMin[17], ChannelMax[17], FrontSwitchRaw[4]; uint8_t FrontSwitchPos[4];
char pBuddyView[] = "page BuddyView"; static bool elrsStart = false; static int lever[9] = {0, 1, 1, 1, 1, 1, 1, 1, 1}; static int stickBase = 0; static bool wantsLoop = true;
static void PlaySound(int s) { tr("sound %d", s); } static void SendText(const char *a, const char *b) { tr("text %s=%s", a, b); } static void SendCommand(const char *a) { tr("cmd %s", a); } static void SendValue(const char *a, int v) { tr("val %s=%d", a, v); }
static uint32_t GetValue(char *n); static void UpdateModelsNameEveryWhere() { tr("modelname %s (%u)", H->modelName(ME, ModelNumber), ModelNumber); } static void CheckModelName() { tr("checkname"); } static void ShowModelImage() { tr("image"); }
static void ShowServoPos() {} static void ShowSwitchPositions() {} static void ShowInputMovement() {} static void ExecuteMacro() {} static void SendBindingPipe() {} static void CalibrateSticks() {} static void ChannelCentres() {} static void CalibrationSwitchesSeen() {} static void ScanAllChannels(bool) {} static void PlayPong() {} static void BackupRun() {}
static void FwTrialTick() {} static void CheckPowerOffButton() {} static void PerfSilent() {} static void PerfNoteSend() {} static uint8_t GetExtraParameters() { return 0; } static void StashPendingEventBytes() {} static uint8_t BanksCount() { return 6; } static void LogBuddyChange() { tr("log buddy %d", BuddyState); }
static uint16_t IntoHigherRes(int) { return 1000; } static bool ArmingManaged() { return true; } static void GetAllInputs(); static void MixInputs() {} static void CalculateAllOutputs() {} static void SlowAnyServos() {} static void MixOutputs() {} static void DoTrimsAndSubtrims() {} static void RerouteOutputs() {} static void ServoReverse() {}
static void analogWrite(int p, int v) { tr("led %d %d", p, v); } static int GetLEDBrightness() { return 9; } static bool LedWasGreen_() { return LedWasGreen; } static void CheckInactivityTimeout() {} static void RecordsPacketSuccess(uint8_t) {} static bool ReconnectingNow = false, Reconnected = false;
static bool ReadOneModel(uint32_t n) { tr("read model %u", n); uint64_t id; bool e; H->model(ME, n, id, e); ModelsMacUnionSaved.Val64 = id; ElrsModel = e; return true; } static void SaveAllParameters() { tr("SAVE ALL, model %u id %llx", ModelNumber, (unsigned long long)ModelsMacUnionSaved.Val64); H->saved(ME, ModelNumber); }
static bool GetConfirmation(char *, char *) { tr("question"); return true; } static bool ViewReturnFrom(uint8_t v) { tr("return from %d", v); return true; } static void GotoFrontView() {} static void KickTheDog() { H->tick(ME); }
static int digitalRead(uint8_t pin) { static const uint8_t P[4][2] = {{7, 6}, {5, 4}, {1, 0}, {3, 2}}; for (int s = 0; s < 4; ++s) { if (pin - 32 == P[s][0]) return lever[s + 1] != 3; if (pin - 32 == P[s][1]) return lever[s + 1] != 1; } return 1; }
struct { int analogRead(int in) { const int k = in - 54; return k < 0 || k > 3 ? 512 : lever[5 + k] == 1 ? 120 : lever[5 + k] == 2 ? 500 : 900; } } adc_, *adc = &adc_; uint16_t AnalogueInput[8] = {50, 51, 52, 53, 54, 55, 56, 57};
static bool SafetyIsDefined() { return SafetySwitch != 0; } static bool SafetyIsOff() { return SafetySwitch && !SafetyON; }
static bool RadiosMustBeOff() { return MotorEnabled || SafetyIsOff(); }
static void ElrsSay(const char *l) { tr("log %s", l); }
static struct { bool green = false, motorEverOn = false; } ElrsState; static bool ElrsBusy = false, ElrsTitleOurs = false, ElrsWantLast = false; static uint32_t ElrsWantSinceMs = 0; static uint32_t ElrsCopyMs = 0;
static void ElrsTitleLook(uint32_t) {} static void LogDisConnection() { tr("log disconnection"); }
@PROTOS@
static void RedLedOn(); static void GreenLedOn() { if (!LedWasGreen) { tr("GREEN"); LedWasGreen = true; LedWasRed = false; LedGreenMoment = millis(); } }
static void ElrsBegin() { tr("ELRS BEGIN: pin 10 high"); H->pin10(ME, true); ElrsOnSet(true); } static void ElrsEnd();
static void SuccessfulPacket() { Connected = true; BoundFlag = true; ModelMatched = true; DontChangePipeAddress = true; GapStart = 0; GreenLedOn(); }   // (the model's acknowledgement: here it is connected at once)
static void FailedPacket() { Reconnected = false; ReconnectingNow = true; LastPacketSentTime = 0; CheckGap(); if (!LedWasGreen || BuddyMasterOnWireless) TryToConnect(); else TryToReconnect(); }
static void CheckGap() { if (!GapStart) GapStart = millis(); else if (millis() - GapStart > 3000 && (!LedWasRed || ((ModelMatched || DontChangePipeAddress) && !LedWasGreen))) RedLedOn(); }
static void RedLedOn() { tr("RED"); LedWasGreen = false; ClearMostParameters(); GapStart = 0; LedWasRed = true; }   // (main.cpp's, without its screen; ClearMostParameters is the firmware's)
static void GetAllInputs() { for (int i = 0; i < 16; ++i) { const int v = 1000 + stickBase + 40 * i + (int)((H->now() / (7 + i)) % 11) * 5; SendBuffer[i] = PreMixBuffer[i] = (uint16_t)v; } }   // (sticks that move: each transmitter its own)
static void GetBankAndSwitches() { if (CurrentMode != NORMAL && CurrentMode != LISTENMODE) return;   // (main.cpp GetBank's own order and condition)
    if (!BuddyPupilOnWireless || BuddyHasAllSwitches) { SafetyON = SafetySwitch && GetSwitchPosition(SafetySwitch) != 3; ReadBuddySwitch(); const uint8_t b = (uint8_t)lever[3]; if (b != Bank) { Bank = b; tr("bank %d", Bank); } MotorEnabled = GetSwitchPosition(Autoswitch) == 3; } Armed = !SafetyON; }
static void ReadTheSwitches() { for (int i = 0; i < 8; ++i) Switch[i] = !digitalRead(SwitchNumber[i]); ReadFrontSwitches(); }
static void ManageTransmitter() { static uint32_t last = 0; if (millis() - last >= 50) { last = millis(); ReadTheSwitches(); GetBankAndSwitches(); } }
@ROUTINES@
static uint32_t pageP = 65535, pageM = 65535; static uint32_t GetValue(char *n) { return !strcmp(n, "BuddyP") ? pageP : !strcmp(n, "BuddyM") ? pageM : 65535; }
static int64_t get(const char *n) {
#define V(x) if (!strcmp(n, #x)) return (int64_t)x;
    V(ModelNumber) V(ElrsModel) V(BuddyState) V(CurrentBuddyState) V(PupilIsAlive) V(MasterIsAlive) V(CurrentMode) V(BuddyPupilOnWireless) V(LedWasGreen) V(MotorEnabled) V(MasterIsInControl)
#undef V
    if (!strcmp(n, "ElrsOn")) return ElrsIsOn(); if (!strcmp(n, "id")) return (int64_t)ModelsMacUnionSaved.Val64; if (!strncmp(n, "send", 4)) return SendBuffer[atoi(n + 4)]; fprintf(stderr, "get %s?\n", n); exit(3); }
static void set(const char *n, int64_t v) { tr("-- %s = %lld", n, (long long)v);
#define V(x) if (!strcmp(n, #x)) { x = (decltype(x))v; return; }
    V(BuddyControlled) V(BuddyHasAllSwitches) V(AutoModelSelect) V(BuddySwitch) V(SafetySwitch) V(pageP) V(pageM) V(ElrsModel) V(ModelNumber) V(stickBase) V(PupilIsAlive) V(FlightRestart) V(FlightRestartElrsId) V(TeensyMACAddPipe) V(BuddyMACAddPipe) V(BuddyMasterOnWireless) V(BuddyPupilOnWireless) V(MotorChannel) V(Buddy_Mid_Position) V(ParametersToBeSentPointer) V(ParamPause)
#undef V
    if (!strncmp(n, "lever", 5)) { lever[atoi(n + 5)] = (int)v; return; } fprintf(stderr, "set %s?\n", n); exit(3); }
static void call(const char *n, int64_t v) { tr("-- call %s %lld", n, (long long)v);
    if (!strcmp(n, "start")) { for (int i = 0; i < 8; ++i) { ChannelMin[i] = 120; ChannelMax[i] = 900; } ReadOneModel(ModelNumber); WarnUserIfBuddyBoxIsOn(); ConfigureRadio(); ElrsSetupIsOver(); RationaliseBuddy(); return; }
    if (!strcmp(n, "rationalise")) return RationaliseBuddy(); if (!strcmp(n, "page")) return EndBuddyView(); if (!strcmp(n, "wait")) return DelayWithDog((uint32_t)v); if (!strcmp(n, "red")) return RedLedOn(); if (!strcmp(n, "warn")) return WarnUserIfBuddyBoxIsOn();
    if (!strcmp(n, "choose")) { ModelNumber = (uint32_t)v; ReadOneModel(ModelNumber); return; } if (!strcmp(n, "listen")) return StartBuddyListen(); if (!strcmp(n, "load")) { LoadCorrectModel((uint64_t)v); return; } fprintf(stderr, "call %s?\n", n); exit(3); }
static void init(Host *h, int me) { H = h; ME = me; for (int i = 0; i < 16; ++i) SendBuffer[i] = 1500; }
extern "C" __attribute__((visibility("default"))) const Tx *txEntry() { static const Tx t = {init, loop, get, set, call}; return &t; }
