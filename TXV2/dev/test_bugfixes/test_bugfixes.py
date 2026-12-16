#!/usr/bin/env python3
"""Host tests of the bug-list fixes of 13 Oct 2026 (V2 B94/B95/B96): the functions that were changed, lifted out of
main.cpp and the headers by name and compiled on the Mac over fakes of the screen, the switches, the card and the clock.
Three programs (flight logic; the power button; logs and files) and a set of checks on the source text for the fixes
whose functions are too entangled to lift (the calibration flow, the model loader, the help return).
   python3 dev/test_bugfixes/test_bugfixes.py"""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TC = os.path.join(ROOT, 'TransmitterCode')
SRC = {}
def src(rel):
    if rel not in SRC: SRC[rel] = open(os.path.join(TC, rel), encoding='utf-8', errors='replace').read()
    return SRC[rel]
MOTOROFF = '\n'.join(l for l in open(os.path.join(TC, 'include', 'Utilities.h'), encoding='utf-8', errors='replace').read().split('\n') if l.startswith('uint16_t MotorOffMicros()') or l.startswith('uint8_t MotorOffFromMicros(int32_t us)')) + '\n'
assert MOTOROFF.count('\n') == 2, MOTOROFF
SUBTRIM_MOST_LINE = __import__('re').search(r'^#define SUBTRIM_MOST[ \t]+\d+', src('include/Trims.h'), __import__('re').M).group(0)   # (the most a sub trim may be, as Trims.h has it)
STEADY_LINE = __import__('re').search(r'^#define POWERBUTTONSTEADYMS[ \t]+\d+', src('include/1Definitions.h'), __import__('re').M).group(0)   # (B212: how long the power button must read down, as 1Definitions.h has it)
def lift(rel, head):
    """The function whose first line starts with `head` (column 0, Allman style): from there to the next line that is just '}'."""
    lines = src(rel).split('\n')
    for i, l in enumerate(lines):
        if l.startswith(head):
            for j in range(i + 1, len(lines)):
                if lines[j] == '}':
                    return '\n'.join(lines[i:j + 1]) + '\n'
            break
    raise SystemExit('cannot lift %s from %s' % (head, rel))

COMMON = r'''
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <cmath>
#include <cctype>
#include <string>
#include <map>
#include <vector>
#define FASTRUN
#define FLASHMEM
#ifndef B211_HOST_STUBS   // (B211, Nextion.h / Utilities.h: NO ANSWER IS NOT A NUMBER; A PAGE'S FIELDS ARE TAKEN WHOLE - dev/test_noanswer and dev/test_wholepage are their tests)
#define B211_HOST_STUBS
#include <cstring>
#include <cstdint>
#include <cstddef>
extern uint32_t BoxesLost;
uint32_t BoxesLostAtWork = 0; static bool WorkLostABox() { return BoxesLost != BoxesLostAtWork; }
template <size_t N> struct BoxesWhole { uint8_t *what; uint32_t lost; uint8_t was[N]; explicit BoxesWhole(void *p) : what((uint8_t *)p), lost(BoxesLost) { memcpy(was, what, N); } ~BoxesWhole() { if (BoxesLost != lost) memcpy(what, was, N); } };
#define KEEP_WHOLE(id, thing) BoxesWhole<sizeof(thing)> keepWhole_##id(&(thing))
bool QuestionClosedItself = false, QuestionOvertaken = false;
bool RfKeepTyped = false;   // (Nextion.h: what the pilot typed stays on the page)
static bool TextMustBeNumber(const char *, char *text) { for (const char *p = text; *p; ++p) if (!((*p >= '0' && *p <= '9') || *p == ' ' || *p == '+' || *p == '-' || *p == '.')) { text[0] = 0; ++BoxesLost; return false; } return true; }   // (Nextion.h: A NUMBER FIELD'S TEXT THAT IS NO NUMBER IS NO ANSWER)
#endif
#define PROGMEM
#define DMAMEM
static void LogFrontPageReason(const char *, const char *, const char * = nullptr) {}   // (B172) the front page's log line: nothing on the host
#define constrain(a, l, h) ((a) < (l) ? (l) : ((a) > (h) ? (h) : (a)))
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
static long map(long x, long in_min, long in_max, long out_min, long out_max) { return (x - in_min) * (out_max - out_min) / (in_max - in_min) + out_min; }
struct CrumbGuard { CrumbGuard(int) {} };
#define CRUMB_PASTE(a, b) a##b
#define CRUMB(c) CrumbGuard CRUMB_PASTE(crumbGuard_, __LINE__)(c)
enum { CRUMB_BANK = 1, CRUMB_MOTORTIMER, CRUMB_POWERBUTTON, CRUMB_MAXCURRENT, CRUMB_LOG, CRUMB_SWITCHES };
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static std::map<std::string, std::string> texts; static std::map<std::string, long> values; static std::vector<std::string> cmds; static std::vector<int> sounds;
static int boxes = 0; static std::string lastBox; static bool confirmAnswer = true; static int saves = 0;
static void SendText(char *n, char *t) { texts[n] = t; }
static void SendText(const char *n, const char *t) { texts[n] = t; }
static void SendValue(char *n, int v) { values[n] = v; }
static bool lossCounts = false;   // (the macros page's scenes: a box that says 65535 had NO ANSWER, counted as the real GetValue counts it)
static uint32_t GetValue(char *n) { if (lossCounts && values.count(n) && values[n] == 65535) ++BoxesLost; return values.count(n) ? (uint32_t) values[n] : 0; }
static bool NextionTextMissed = false;   // (10 Nov 2026) as Nextion.h: a box the fake screen does not answer for is missed
uint32_t BoxesLost = 0;   // (B211, Nextion.h: the boxes that had no answer, counted)
static uint16_t GetText(char *n, char *out, uint16_t maxlen) { if (!texts.count(n)) { NextionTextMissed = true; ++BoxesLost; } const std::string s = texts.count(n) ? texts[n] : ""; strncpy(out, s.c_str(), maxlen - 1); out[maxlen - 1] = 0; return (uint16_t) strlen(out); }
static void SendCommand(char *c) { cmds.push_back(c); }
static void PlaySound(int s) { sounds.push_back(s); }
static int savesAtBox = -1; static int boxSaves();
static void MsgBox(char *, char *m) { ++boxes; lastBox = m; savesAtBox = boxSaves(); }
static bool GetConfirmation(char *, char *p) { lastBox = p; return confirmAnswer; }
#ifndef OWN_SAVE_ONE_MODEL
static void SaveOneModel(uint32_t) { ++saves; }
static int boxSaves() { return saves; }
#endif
static int countCmd(const char *c) { int n = 0; for (auto &s : cmds) if (s == c) ++n; return n; }
static int countSound(int s) { int n = 0; for (int x : sounds) if (x == s) ++n; return n; }
static char *Str(char *b, int v, int) { snprintf(b, 8, "%d", v); return b; }
'''

# ------------------------------------------------------------------------------------------------------------ program A: flight
# (3 Dec 2026, stick modes 3 and 4: the trim routines lifted below ask the stick modes' rule - StickAxis, 1Definitions.h: lifted in after SticksMode)
_d1 = src('include/1Definitions.h'); STICKRULE = _d1[_d1.index('static inline bool SticksUpDownSwapped()'):_d1.index('static_assert(TRIM1B == TRIM1A + 1')]
assert STICKRULE.count('static inline') == 3
A_DEFS = r'''
#define CHANNELSUSED 16
#define BANKS_USED 4
#define MAXMIXES 32
#define MAXMACROS 8
#define MACROS_VIEW 11
#define BYTESPERMACRO 6
#define MAXDUALRATE 200
#define MINMICROS 500
#define MAXMICROS 2500
#define NORMAL 0
#define SCANWAVEBAND 3
#define LISTENMODE 6
#define FRONTVIEW 0
#define STICKSVIEW 1
#define MIXESVIEW 3
#define SCANVIEW 4
#define CALIBRATEVIEW 6
#define TXSETUPVIEW 7
#define SUBTRIMVIEW 8
#define SWITCHES_VIEW 12
#define INPUTS_VIEW 16
#define FAILSAFE_VIEW 17
#define REVERSEVIEW 21
#define BUDDYCHVIEW 27
#define RXSETUPVIEW1 28
#define DUALRATESVIEW 29
#define RXSETUPVIEW 31
#define SLOWSERVOVIEW 33
#define RATESVIEW_RF 46
#define ROTORFLIGHTVIEW 47
#define RATESADVANCEDVIEW 48
#define EASYVIEW 81
#define CLICKZERO 0
#define ONEMINUTE 2
#define TWOMINUTES 3
#define THREEMINUTES 4
#define FOURMINUTES 5
#define FIVEMINUTES 6
#define SIXMINUTES 7
#define SEVENMINUTES 8
#define EIGHTMINUTES 9
#define NINEMINUTES 10
#define TENMINUTES 11
#define BEEPCOMPLETE 17
#define WHAHWHAHMSG 25
''' + SUBTRIM_MOST_LINE + r'''
#define MOTORON 31
#define MOTOROFF 32
#define STORAGECHARGE 33
#define PLSTURNOFF 37
#define TEN 62
#define NINE 63
#define EIGHT 64
#define SEVEN 65
#define SIX 66
#define FIVE 67
#define FOUR 68
#define THREE 69
#define TWO 70
#define ONE 71
#define RATE1 80
#define RATE2 81
#define RATE3 82
#define TRIM1A 34
#define TRIM1B 35
#define TRIM2A 36
#define TRIM2B 37
#define TRIM3A 38
#define TRIM3B 39
#define TRIM4A 40
#define TRIM4B 41
#define M_MIX_OUTPUTS 0
#define M_Bank 1
#define M_MasterChannel 2
#define M_SlaveChannel 3
#define M_Reversed 4
#define M_Percent 5
#define M_MIX_INPUTS 6
#define M_R2 7
#define M_ONEDIRECTION 8
#define M_OFFSET 9
#define MIXINPUT 0
#define MIXOUTPUT 1
#define BANK 2
#define MASTERCHANNEL 3
#define SLAVECHANNEL 4
#define ONEDIRECTION 5
#define REVERSED 6
#define OFFSET 7
#define PERCENT 8
#define MACROTRIGGERCHANNEL 0
#define MACROSTARTTIME 1
#define MACRODURATION 2
#define MACROMOVECHANNEL 3
#define MACROMOVETOPOSITION 4
#define MAXTEXTIN 300
static uint8_t Mixes[MAXMIXES + 1][17];
static int Trims[BANKS_USED + 1][CHANNELSUSED + 1];
static char TextIn[MAXTEXTIN + 2];
static uint8_t ServoSpeed[BANKS_USED + 1][CHANNELSUSED + 1];
static uint16_t SendBuffer[17], InputsBuffer[17], PreMixBuffer[17], ChannelMax[17], ChannelCentre[17], ChannelMin[17];
static uint8_t SubTrims[17];
static uint8_t Bank = 1, PreviousBank = 1, DualRateInUse = 1, PreviousDualRateInUse = 1, SticksMode = 1, CurrentMode = NORMAL, MixNumber = 1;
''' + STICKRULE + r'''
static char ChannelNames[CHANNELSUSED][11] = {{"Aileron"}, {"Elevator"}, {"Throttle"}, {"Rudder"}, {"Gear"}, {"AUX1"}, {"AUX2"}, {"AUX3"}, {"AUX4"}, {"AUX5"}, {"AUX6"}, {"AUX7"}, {"AUX8"}, {"AUX9"}, {"AUX10"}, {"AUX11"}};
static int CurrentView = FRONTVIEW;
static uint8_t TrimNumber[8] = {TRIM1A, TRIM1B, TRIM2A, TRIM2B, TRIM3A, TRIM3B, TRIM4A, TRIM4B};
static uint32_t MotorStartTime = 0, LastSeconds = 0, Secs = 0, MotorOnSeconds = 0, PausedSecs = 0, Mins = 0, Hours = 0, ModelNumber = 1, RotorRPM = 0, LastShowTime = 0, LastTimeRead = 0;
static bool LostContactFlag = false, BoundFlag = false, ModelMatched = false, Switch[8], SwitchReversed[8], BuddyHasAllSwitches = true, BuddyPupilOnWireless = false, LedWasGreen = false, LedWasRed = true;
static bool FlightRestart = false;   // (11 Nov 2026: FlightGuard.h's - a restart in flight takes the motor switch as it stands)
static uint8_t Autoswitch = 0, SafetySwitch = 0, DualRatesSwitch = 0, FrontSwitchPos[4], InPutStick[17] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, ChannelOutPut[17] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, InputTrim[4] = {0, 1, 2, 3};
static uint16_t FrontSwitchRaw[4], TrimMultiplier = 5, ReversedChannelBITS = 0, ServoCentrePulse[11], ServoFrequency[11], SFV = 0, TimerStartTime = 300, ScreenData[50], Max_Safe_Amps = 0;
static bool RfSaveHoldsBank() { return false; }   // (B211, e101: RF_Verify.h - a bank page's save holds the bank switch itself; dev/test_bankblock and dev/test_savehold run the real one)
static bool RescueHoldsBanks() { return false; }   // (B211: RF_Rescue.h - the Rescue page's save holds both switches that move the bank; dev/test_rescueswitch runs the real one)
static bool FailSafeChannel[17], UseLog = false, TrimClicks = false, SpeakingClock = true, ClockSpoken = false, ClockSpoken1 = false, AnnounceBanks = false, CopyTrimsToAll = false, UseMotorKill = true, MotorEnabled = false, SendNoData = false, MotorWasEnabled = false, SafetyON = false, SafetyWasOn = false, TimerDownwards = false, TimesUp = false, UseMacros = false, BlockBankChanges = false, LinkRatesToBanks = false, Armed = false, BindingEnabled = false;
static short int RxVoltageCorrection = 0;
static float StopFlyingVoltsPerCell = 0;
static uint8_t MotorChannel = 2, MotorChannelZero = 30, Drate1 = 100, Drate2 = 75, Drate3 = 50, DualRateChannels[8] = {1, 2, 4, 0, 0, 0, 0, 0}, DualRateRate[5], DualRateValue = 100, CountDownIndex = 0, MacrosBuffer[MAXMACROS][BYTESPERMACRO], RotorFlight_V = 0, ModalWaits = 0;
static uint16_t IntoHigherRes(uint8_t LowRes) { return map(LowRes, 0, 180, MINMICROS, MAXMICROS); }
''' + MOTOROFF + r'''   // (B129: the motor-off value's microseconds, lifted from Utilities.h)
static bool Reading_PIDS_Now = false, Reading_PIDS_Advanced_Now = false, Reading_RATES_Now = false, Reading_RATES_Advanced_Now = false, Reading_GOV_Now = false, Reading_GOV_Config_Now = false;
''' + re.search(r'^#define MODELSVIEW[ \t]+\S+', src('include/1Definitions.h'), re.M).group(0) + r'''
static uint32_t PreviousModelNumber = 1; static int modelReads = 0; static bool ReadOneModel(uint32_t) { ++modelReads; return true; }   // (e100b, 18 Nov 2026: Motor_sign.h MotorEnabledHasChanged puts the Models page's earlier model back - dev/test_modelsarmed runs it)
static uint8_t ParametersToBeSentPointer = 0; static bool RfVerifyPending() { return false; } static bool RfVerifyFollows() { return false; } static bool CopyBankRunning() { return false; } static bool EasyHoldsBanks() { return false; }   // (e99c, 17 Nov 2026: Motor_sign.h MotorEnabledHasChanged asks them - dev/test_bankblock parts n and v run them)
static char WarnNow[] = "vis Warning,1", WarnOff[] = "vis Warning,0", pTrimView[] = "page TrimView", pRXSetupView[] = "page RXSetupView", pTXSetupView[] = "page TXSetupView", pFhssView[] = "page FhssView";
static uint32_t now = 0; static uint32_t millis() { return now; }
static int motorChanges = 0, safetyChanges = 0, frontViews = 0, delays = 0;
static void ReadTheSwitchesAndTrims() {}
static void LogNewRateInUse() {} static void ShowRatesBank() {} static void ShowRatesAdvancedBank() {} static void ShowRFRate() {} static void EasyBankChanged() {}
static void ReadBuddySwitch() {} static void ReadBankSwitch() {} static void ReadChannelSwitches9to12() {} static int bankCalls = 0; static uint8_t bankCallWas = 0, bankCallIs = 0; static void BankHasChanged() { ++bankCalls; bankCallWas = PreviousBank; bankCallIs = Bank; }
static void SafetySwitchChanged() { ++safetyChanges; }
static void SafetyHoldUpdate() {} // B194: Motor_sign.h (its own test: test_safetyhold)
static void LogTimer(int) {} static void LogRPM(uint32_t) {} static void LogMotor(int) {}
static void ForceDataRedisplay() {} static void UpdateTrimView() {} static void FixCHNames() {} static void DualRatesRefresh() {} static void UpdateModelsNameEveryWhere() {}
static void DrawFhssBox() {} static void DoScanInit() {} static void BlueLedOn() {} static void ClearText() {}
static void GotoFrontView() { ++frontViews; CurrentView = FRONTVIEW; }
static void DelayWithDog(uint32_t) { ++delays; }
static bool safetyOff = false, safetyDefined = false, justNow = false, radiosOff = false;
static bool SafetyIsOff() { return safetyOff; } static bool SafetyIsDefined() { return safetyDefined; } static bool ModelJustNow() { return justNow; } static bool RadiosMustBeOff() { return radiosOff; }
// prototypes of what is lifted
void RerouteOutputs(); uint8_t SourceOfOutput(uint8_t out); int CheckRange(int v, int min, int max); void UpdateButtonLabels(); void CheckMotorOff(); void GetBank();
static void MaxRangeShow() {} // (B113: the Channels page's max range, tested in dev/test_channel_us)
static void SubTrimPageOut() {} // (B211: the Sub-trim page's slider and boxes, Trims.h - tested in dev/test_wholepage scene_subtrim)
uint8_t GetSwitchPosition(uint8_t ThisSwitchNumber); void ReadAutoAndMotorSwitch(); void ReadSafetySwitch(); void ReadDualRateSwitch();
static bool SixBanks = false; static uint8_t UpperBank() { return 4; } static void SixBanksSet(bool on) { SixBanks = on; } static void ReadModelNoteBox() {}   // (B130: four banks here; the six-bank mapping is test_banks')
void ShowMotorTimer(); void ShowMotor(); void MotorEnabledHasChanged(); void TrimsToSubtrim(); int GetTrimAmount(uint8_t InputChannel); void ResetAllTrims();
void MixInputs(); void ReadDualRatesValues(); void CheckServoSpeeds(); void CheckServoType(); void ReadMixValues(); void ReceiveLotsofData();
static uint8_t PreviousMacroNumber = 200; static int channelNames = 0; static void ShowChannelName() { ++channelNames; }
void ExitMacrosView(); void PopulateMacrosView(); void ReadRXOptionsView(); void StartWifiScan(); uint8_t ScreenStatusNow(); void swap(uint8_t *a, uint8_t *b);
'''
A_LIFT = [
    ('src/main.cpp', 'void RerouteOutputs()'), ('src/main.cpp', 'uint8_t SourceOfOutput(uint8_t out)'), ('src/main.cpp', 'int CheckRange(int v, int min, int max)'),
    ('src/main.cpp', 'void UpdateButtonLabels()'), ('src/main.cpp', 'void CheckMotorOff()'), ('src/main.cpp', 'void GetBank()'),
    ('include/Utilities.h', 'void swap(uint8_t *a, uint8_t *b)'),
    ('include/Switches.h', 'uint8_t GetSwitchPosition(uint8_t ThisSwitchNumber)'), ('include/Switches.h', 'void ReadAutoAndMotorSwitch()'), ('include/Switches.h', 'void ReadSafetySwitch()'), ('include/Switches.h', 'void ReadDualRateSwitch()'),
    ('include/Motor_sign.h', 'FASTRUN void ShowMotorTimer()'), ('include/Motor_sign.h', 'void ShowMotor()'), ('include/Motor_sign.h', 'void MotorEnabledHasChanged()'),
    ('include/Trims.h', 'FLASHMEM static uint8_t TrimSlotOfChannel(uint8_t c)'), ('include/Trims.h', 'FLASHMEM static bool TrimsIntoSubtrims(int *over)'), ('include/Trims.h', 'void TrimsToSubtrim()'), ('include/Trims.h', 'int GetTrimAmount(uint8_t InputChannel)'), ('include/Trims.h', 'FLASHMEM void ResetAllTrims()'),
    ('include/Mixes.h', 'FASTRUN void MixInputs()'), ('include/DualRates.h', 'void ReadDualRatesValues()'),
    ('include/SDcard.h', 'void CheckServoSpeeds()'), ('include/SDcard.h', 'void CheckServoType()'),
    ('include/MenuOptions.h', 'void ReadMixValues()'), ('include/MenuOptions.h', 'void ReceiveLotsofData()'), ('include/MenuOptions.h', 'static uint8_t MacroValue('),
    ('include/MenuOptions.h', 'FLASHMEM void ExitMacrosView()'), ('include/MenuOptions.h', 'FLASHMEM void PopulateMacrosView()'), ('include/MenuOptions.h', 'FLASHMEM void ReadRXOptionsView()'), ('include/MenuOptions.h', 'void StartWifiScan()'),
    ('include/FlightGuard.h', 'uint8_t ScreenStatusNow()'),
]
A_MAIN = r'''
static void switchAt(uint8_t sw, int pos) { // a top switch 1-4 (pins {7,6} {5,4} {1,0} {3,2}) put in position 1, 2 or 3 (not reversed)
    static const uint8_t Pin[4][2] = {{7, 6}, {5, 4}, {1, 0}, {3, 2}};
    Switch[Pin[sw - 1][0]] = pos == 3; Switch[Pin[sw - 1][1]] = pos == 1;
}
static void resetAll() { texts.clear(); values.clear(); cmds.clear(); sounds.clear(); boxes = 0; saves = 0; memset(Switch, 0, sizeof Switch); memset(SwitchReversed, 0, sizeof SwitchReversed); memset(FrontSwitchPos, 0, sizeof FrontSwitchPos); for (int i = 0; i < 17; ++i) { ChannelOutPut[i] = i; InPutStick[i] = i; ChannelMin[i] = 1000; ChannelCentre[i] = 1500; ChannelMax[i] = 2000; } for (int i = 0; i < 4; ++i) InputTrim[i] = i; }
int main() {
    // ---------------------------------------------------------------- B31: channel i goes OUT to output ChannelOutPut[i]
    resetAll();
    for (int i = 0; i < 16; ++i) PreMixBuffer[i] = 1000 + i * 10;
    RerouteOutputs(); bool same = true; for (int i = 0; i < 16; ++i) if (SendBuffer[i] != 1000 + i * 10) same = false; CHECK(same);
    ChannelOutPut[0] = 1; ChannelOutPut[1] = 2; ChannelOutPut[2] = 0;   // a ring of three: 1 -> 2 -> 3 -> 1
    for (int i = 0; i < 16; ++i) PreMixBuffer[i] = 1000 + i * 10;
    RerouteOutputs(); CHECK(SendBuffer[1] == 1000 && SendBuffer[2] == 1010 && SendBuffer[0] == 1020 && SendBuffer[3] == 1030);
    CHECK(SourceOfOutput(1) == 0 && SourceOfOutput(2) == 1 && SourceOfOutput(0) == 2 && SourceOfOutput(5) == 5);
    CurrentView = REVERSEVIEW; UpdateButtonLabels(); CHECK(texts["ch2"] == "Aileron" && texts["ch3"] == "Elevator" && texts["ch1"] == "Throttle" && texts["ch4"] == "Rudder");   // Reverse names the channel routed there
    CurrentView = INPUTS_VIEW; UpdateButtonLabels(); CHECK(texts["ch2"] == "Elevator" && values["n4"] == 2 && values["n5"] == 3 && values["n6"] == 1);                  // Inputs: the row is the channel, Out says where it goes
    resetAll(); ChannelOutPut[0] = 1; ChannelOutPut[1] = 0;   // a swap: the same either way round
    for (int i = 0; i < 16; ++i) PreMixBuffer[i] = 1000 + i * 10;
    RerouteOutputs(); CHECK(SendBuffer[0] == 1010 && SendBuffer[1] == 1000);
    resetAll(); ChannelOutPut[3] = 200;   // a corrupt entry: the channel keeps its own output, nothing written outside
    for (int i = 0; i < 16; ++i) PreMixBuffer[i] = 1000 + i * 10;
    RerouteOutputs(); CHECK(SendBuffer[3] == 1030 && SourceOfOutput(3) == 3);
    // ---------------------------------------------------------------- B12: the start-up motor check reads the switches as in flight
    resetAll(); UseMotorKill = true; Autoswitch = 3; SafetySwitch = 0;
    switchAt(3, 3); CheckMotorOff(); CHECK(!MotorEnabled && !MotorWasEnabled);     // position 3 = OFF
    switchAt(3, 1); CheckMotorOff(); CHECK(MotorEnabled && MotorWasEnabled);       // position 1 = ON
    switchAt(3, 2); CheckMotorOff(); CHECK(MotorEnabled);                          // middle = ON (bank 4)
    SwitchReversed[2] = true; switchAt(3, 1); CheckMotorOff(); CHECK(!MotorEnabled); // reversed: what was 1 is 3
    SwitchReversed[2] = true; switchAt(3, 3); CheckMotorOff(); CHECK(MotorEnabled);
    SwitchReversed[2] = false; SafetySwitch = 4; switchAt(3, 1);
    switchAt(4, 3); CheckMotorOff(); CHECK(MotorEnabled && !SafetyON);             // safety switch at 3 = safety off
    switchAt(4, 1); CheckMotorOff(); CHECK(!MotorEnabled && SafetyON);             // any other position = safety ON: the motor cannot be on
    switchAt(4, 2); CheckMotorOff(); CHECK(!MotorEnabled && SafetyON);
    // the same answers as the flight readers give for the same switches
    for (int a = 1; a <= 3; ++a) for (int s = 1; s <= 3; ++s) for (int r = 0; r < 2; ++r) {
        SwitchReversed[2] = r; switchAt(3, a); switchAt(4, s);
        CheckMotorOff(); const bool m1 = MotorEnabled, s1 = SafetyON;
        MotorEnabled = !m1; SafetyON = !s1; ReadSafetySwitch(); ReadAutoAndMotorSwitch(); if (SafetyON) MotorEnabled = false;
        CHECK(MotorEnabled == m1 && SafetyON == s1);
    }
    // a front switch (5-8) as the motor switch: from its calibrated analogue reading
    resetAll(); Autoswitch = 5; SafetySwitch = 0; ChannelMin[4] = 100; ChannelMax[4] = 1000;
    FrontSwitchRaw[0] = 950; CheckMotorOff(); CHECK(!MotorEnabled);   // high = position 3 = OFF
    FrontSwitchRaw[0] = 150; memset(FrontSwitchPos, 0, 4); CheckMotorOff(); CHECK(MotorEnabled);
    ChannelMin[4] = 500; ChannelMax[4] = 600; memset(FrontSwitchPos, 0, 4); CheckMotorOff(); CHECK(!MotorEnabled);   // not calibrated: no position, the motor is not ON
    UseMotorKill = false; MotorEnabled = true; CheckMotorOff(); CHECK(MotorEnabled);   // no motor kill: the check does nothing
    // ---------------------------------------------------------------- B10: the Rates page's "Bank N will use rate X"
    resetAll(); UseMotorKill = true; Bank = 1; DualRatesSwitch = 1; RotorFlight_V = 0; LinkRatesToBanks = false; memset(DualRateRate, 0, sizeof DualRateRate);
    switchAt(1, 2); ReadDualRateSwitch(); CHECK(DualRateInUse == 2 && DualRateValue == Drate2);         // the switch
    DualRateRate[0] = 3; ReadDualRateSwitch(); CHECK(DualRateInUse == 3 && DualRateValue == Drate3);    // the bank's own choice beats the switch
    Bank = 2; ReadDualRateSwitch(); CHECK(DualRateInUse == 2);                                          // another bank: back to the switch
    Bank = 1; DualRateRate[0] = 200; ReadDualRateSwitch(); CHECK(DualRateInUse == 2);                   // a corrupt choice is ignored (it is an index)
    DualRateRate[0] = 4; ReadDualRateSwitch(); CHECK(DualRateInUse == 2);
    DualRatesSwitch = 0; DualRateRate[0] = 0; ReadDualRateSwitch(); CHECK(DualRateInUse == 4 && DualRateValue == 100);   // no switch, no choice: 100 %
    DualRateRate[0] = 1; ReadDualRateSwitch(); CHECK(DualRateInUse == 1 && DualRateValue == Drate1);   // no switch, a choice
    RotorFlight_V = 2; LinkRatesToBanks = true; Bank = 3; ReadDualRateSwitch(); CHECK(DualRateInUse == 3 && DualRateValue == 100);   // linked to the banks: the bank
    RotorFlight_V = 0; LinkRatesToBanks = false; Bank = 1;
    // B34 the page's channels 9-16, B10 the choice box: never out of range
    memset(ScreenData, 0, sizeof ScreenData); ScreenData[0] = 100; ScreenData[1] = 75; ScreenData[2] = 50; ScreenData[3] = 1; ScreenData[10] = 16; ScreenData[11] = 2;
    ReadDualRatesValues(); CHECK(DualRateChannels[7] == 16 && DualRateChannels[0] == 1 && DualRateRate[0] == 2);
    ScreenData[10] = 17; DualRateChannels[7] = 3; ReadDualRatesValues(); CHECK(DualRateChannels[7] == 3);   // 17 = not updated yet: nothing read
    ScreenData[10] = 9; ScreenData[11] = 200; ReadDualRatesValues(); CHECK(DualRateChannels[7] == 9 && DualRateRate[0] == 0);   // a corrupt choice = the switch
    ScreenData[11] = 3; ReadDualRatesValues(); CHECK(DualRateRate[0] == 3);
    // ---------------------------------------------------------------- B27: the countdown stops at zero and says so, once
    resetAll(); TimerDownwards = true; TimerStartTime = 300; MotorEnabled = true; LostContactFlag = false; MotorStartTime = 0; PausedSecs = 0; TimesUp = false; CountDownIndex = 0; LastSeconds = 99; CurrentView = FRONTVIEW; SpeakingClock = false;
    now = 10000; ShowMotorTimer(); CHECK(Mins == 4 && Secs == 50 && Hours == 0 && countSound(STORAGECHARGE) == 0 && !TimesUp);
    now = 295000; ShowMotorTimer(); CHECK(Mins == 0 && Secs == 5 && countSound(SIX) == 0 && countSound(TEN) == 1 && !TimesUp);   // the spoken countdown starts
    now = 300000; ShowMotorTimer(); CHECK(Secs == 0 && Mins == 0 && TimesUp && countSound(STORAGECHARGE) == 1);
    now = 301000; ShowMotorTimer(); now = 400000; ShowMotorTimer(); CHECK(countSound(STORAGECHARGE) == 1 && Secs == 0);   // said once, and never past zero
    TimesUp = false; LastSeconds = 99; sounds.clear(); SpeakingClock = true; now = 300000; ShowMotorTimer(); CHECK(TimesUp && countSound(STORAGECHARGE) == 1);   // with the clock speaking too
    TimesUp = false; sounds.clear(); TimerStartTime = 0; LastSeconds = 99; now = 3000; ShowMotorTimer(); CHECK(!TimesUp && countSound(STORAGECHARGE) == 0 && Secs == 3);   // no minutes set: it counts up
    now = 65000; ShowMotorTimer(); CHECK(Mins == 1 && Secs == 5 && !TimesUp);
    TimerDownwards = false; TimerStartTime = 300; LastSeconds = 99; now = 65000; ShowMotorTimer(); CHECK(Mins == 1 && Secs == 5 && !TimesUp);   // counting up
    // ---------------------------------------------------------------- B09: Move to subtrim applies the stick mode 2 swap, as the trims are flown
    resetAll(); confirmAnswer = true; SticksMode = 2; Bank = 1; TrimMultiplier = 5;
    for (int b = 0; b < 5; ++b) for (int c = 0; c < 17; ++c) Trims[b][c] = 80;
    for (int c = 0; c < 17; ++c) SubTrims[c] = 127;
    Trims[1][1] = 90; Trims[1][2] = 70;   // the trim that flies channel 2 (throttle) is slot 1 in mode 2, and channel 1's is slot 2
    const int flown1 = GetTrimAmount(InPutStick[1]) + (SubTrims[1] - 127) * 5, flown2 = GetTrimAmount(InPutStick[2]) + (SubTrims[2] - 127) * 5;
    TrimsToSubtrim();
    CHECK(SubTrims[2] == 137 && SubTrims[1] == 117 && SubTrims[0] == 127 && SubTrims[3] == 127);
    CHECK(GetTrimAmount(InPutStick[1]) + (SubTrims[1] - 127) * 5 == flown1 && GetTrimAmount(InPutStick[2]) + (SubTrims[2] - 127) * 5 == flown2);   // the servos do not move
    bool centred = true; for (int b = 1; b < 5; ++b) for (int c = 0; c < 4; ++c) if (Trims[b][c] != 80) centred = false; CHECK(centred && saves == 1);
    SticksMode = 1; for (int c = 0; c < 17; ++c) SubTrims[c] = 127; Trims[1][1] = 90; Trims[1][2] = 70;
    TrimsToSubtrim(); CHECK(SubTrims[1] == 137 && SubTrims[2] == 117);   // mode 1: straight across
    confirmAnswer = false; Trims[1][1] = 90; TrimsToSubtrim(); CHECK(SubTrims[1] == 137 && Trims[1][1] == 90);   // cancelled: nothing moves
    // B211 (the thirteenth review, B2): MORE THAN THE CARD KEEPS (10..244: 117 either way) IS NOT TAKEN - WHOLE, OR NOT AT ALL. It held the sum to
    // 0..255: flown until the next switch-on, then centred by the card's reader with the trims already at centre.
    {
        struct Case { int sub, trim, mult; bool taken; int made; } cases[] = {
            { 127 + 100, 80 + 17, 5, true, 244 },      // +100 and +17: 117, the most
            { 127 + 100, 80 + 18, 5, false, 0 },       // +118: one too many
            { 127 + 100, 80 + 30, 5, false, 0 },       // the review's: +100 and +30 made the byte 255
            { 127 - 100, 80 - 17, 5, true, 10 },       // -117, the most the other way
            { 127 - 100, 80 - 18, 5, false, 0 },
            { 127, 80 + 24, 25, false, 0 },            // the review's: trim step 25 - 24 clicks are 120
            { 127, 80 + 23, 25, true, 127 + 115 },     // ... and 23 are 115
            { 127 - 120, 80 + 10, 5, true, 17 },       // a sub trim that stood beyond (an older firmware's page let it): a trim that brings it INSIDE is taken
        };
        for (const Case &k : cases)
        {
            resetAll(); confirmAnswer = true; SticksMode = 1; Bank = 2; TrimMultiplier = k.mult;
            for (int b = 0; b < 5; ++b) for (int c = 0; c < 17; ++c) Trims[b][c] = 80;
            for (int c = 0; c < 17; ++c) SubTrims[c] = 127;
            SubTrims[1] = (uint8_t) k.sub; Trims[2][1] = k.trim; Trims[2][0] = 85; Trims[3][0] = 70; Trims[1][3] = 99;   // (channel 1 has a trim that fits; other banks have their own)
            int tBefore[5][17]; uint8_t sBefore[17]; memcpy(tBefore, Trims, sizeof tBefore); memcpy(sBefore, SubTrims, sizeof sBefore);
            TrimsToSubtrim();
            if (k.taken)
            {
                bool centred = true; for (int b = 1; b < 5; ++b) for (int c = 0; c < 4; ++c) if (Trims[b][c] != 80) centred = false;
                CHECK(SubTrims[1] == k.made && SubTrims[0] == 127 + k.mult && centred && saves == 1 && boxes == 1 && strstr(lastBox.c_str(), "Done.") && countSound(WHAHWHAHMSG) == 0);
            }
            else
            {   // NOTHING changed: not the channel that fits either, no trim of any bank, nothing saved - and the channel is named
                CHECK(!memcmp(tBefore, Trims, sizeof tBefore) && !memcmp(sBefore, SubTrims, sizeof sBefore) && saves == 0);
                CHECK(boxes == 1 && strstr(lastBox.c_str(), "Channel 2 cannot take") && strstr(lastBox.c_str(), "(117 is the most)") && strstr(lastBox.c_str(), "NOTHING was changed") && countSound(WHAHWHAHMSG) == 1 && countSound(BEEPCOMPLETE) == 0);
            }
        }
        // a trim AT CENTRE moves nothing: that channel's sub trim is left exactly as it is - one that stands beyond (250) is no reason to refuse the others
        resetAll(); confirmAnswer = true; SticksMode = 1; Bank = 1; TrimMultiplier = 5;
        for (int b = 0; b < 5; ++b) for (int c = 0; c < 17; ++c) Trims[b][c] = 80;
        for (int c = 0; c < 17; ++c) SubTrims[c] = 127;
        SubTrims[3] = 250; Trims[1][0] = 90; Trims[2][3] = 95;   // (the rudder's trim is at centre in THIS bank; bank 2 has one)
        TrimsToSubtrim();
        CHECK(SubTrims[3] == 250 && SubTrims[0] == 137 && Trims[2][3] == 80 && saves == 1 && strstr(lastBox.c_str(), "Done."));
        // B211 (the fourteenth review): A TRIM GOES INTO THE CHANNELS IT MOVES - every channel whose INPUT is the trim's slot (in mode 2 the slots of inputs
        // 2 and 3 change places), not "the channel of the Trim out's number". EVERY SERVO STAYS WHERE IT IS: what each channel is flown with - its trim
        // and its sub trim - is the same before and after, whatever the inputs, the Trim outs and the sticks mode.
        auto flown = [](int c) { return GetTrimAmount(InPutStick[c]) + (SubTrims[c] - 127) * 5; };
        auto fresh = [&](int mode, int bank) { resetAll(); confirmAnswer = true; SticksMode = mode; Bank = bank; TrimMultiplier = 5; savesAtBox = -1;
                                               for (int b = 0; b < 5; ++b) for (int c = 0; c < 17; ++c) Trims[b][c] = 80;
                                               for (int c = 0; c < 17; ++c) SubTrims[c] = 127; };
        // (1) his own: channel 1 the throttle stick (In 3), channel 2 the aileron stick (In 1), channel 3 the elevator stick (In 2); Trim out 1 2 3 4;
        //     the aileron trim 10 clicks up. It went into channel 1 - the THROTTLE - and channel 2 lost its trim
        fresh(1, 2); InPutStick[0] = 2; InPutStick[1] = 0; InPutStick[2] = 1; Trims[2][0] = 90;
        { int was[16]; for (int c = 0; c < 16; ++c) was[c] = flown(c);
          TrimsToSubtrim();
          bool same = true; for (int c = 0; c < 16; ++c) same &= flown(c) == was[c];
          CHECK(same && SubTrims[1] == 137 && SubTrims[0] == 127 && SubTrims[2] == 127 && Trims[2][0] == 80 && saves == 1 && strstr(lastBox.c_str(), "Done."));
          CHECK(savesAtBox == 1); }                                                          // the model is saved BEFORE the box waits (it was saved behind it)
        //     ... and what cannot take it is THAT channel: the aileron's - channel 2
        fresh(1, 2); InPutStick[0] = 2; InPutStick[1] = 0; InPutStick[2] = 1; Trims[2][0] = 90; SubTrims[1] = 127 + 110;
        TrimsToSubtrim(); CHECK(saves == 0 && SubTrims[1] == 237 && Trims[2][0] == 90 && strstr(lastBox.c_str(), "Channel 2 cannot take") && savesAtBox == 0);
        // (2) two servos on one stick (channels 1 and 5 both on the aileron stick): BOTH take the trim (the second one lost it)
        fresh(1, 3); InPutStick[4] = 0; Trims[3][0] = 72;
        { const int f0 = flown(0), f4 = flown(4); TrimsToSubtrim(); CHECK(flown(0) == f0 && flown(4) == f4 && SubTrims[0] == 119 && SubTrims[4] == 119 && Trims[3][0] == 80); }
        // (3) mode 2, one vertical lever's Trim out set to 14: the OTHER vertical lever's trim (slot 2 - the lever writes its Trim out's own slot) is moved
        //     and centred (it was neither: the move looked at slot 1, and centred that)
        fresh(2, 1); InputTrim[2] = 13; Trims[1][1] = 91; Trims[1][13] = 75; Trims[1][0] = 84; Trims[4][1] = 99; Trims[1][2] = 66;   // (slots 0, 1, 13, 3 are the levers'; slot 2 is nobody's now)
        { int was[16]; for (int c = 0; c < 16; ++c) was[c] = flown(c);
          TrimsToSubtrim();
          bool same = true; for (int c = 0; c < 16; ++c) same &= flown(c) == was[c];
          bool centred = true; for (int b = 1; b < 5; ++b) for (int s : { 0, 1, 13, 3 }) centred &= Trims[b][s] == 80;
          CHECK(same && centred && Trims[1][2] == 66 && saves == 1);                         // (the slot no lever writes: not moved, not centred - it acts as it did)
          CHECK(SubTrims[2] == 138 && SubTrims[13] == 122 && SubTrims[0] == 131 && SubTrims[1] == 127); }   // (in mode 2 slot 1 acts on the channel of input 3, slot 2 on that of input 2)
        // (4) two levers set to move the same slot: that one trim is moved once
        for (int mode = 1; mode <= 2; ++mode)
        {
            fresh(mode, 2); InputTrim[0] = 3; InputTrim[1] = 3; InputTrim[2] = 2; InputTrim[3] = 2; Trims[2][3] = 92; Trims[2][2] = 71;
            int was[16]; for (int c = 0; c < 16; ++c) was[c] = flown(c);
            TrimsToSubtrim();
            bool same = true; for (int c = 0; c < 16; ++c) same &= flown(c) == was[c];
            CHECK(same && SubTrims[3] == 139 && SubTrims[mode == 1 ? 2 : 1] == 118 && Trims[2][3] == 80 && Trims[2][2] == 80 && saves == 1);
        }
        // (5) ANY inputs, ANY Trim outs, either mode, any bank: every servo stays where it is; the levers' slots are at centre in every bank; a slot no
        //     lever writes is as it was; or - one channel cannot take it - NOTHING is changed at all
        { uint32_t s = 20261116u; auto rnd = [&](uint32_t n) { s = s * 1664525u + 1013904223u; return (s >> 8) % n; };
          int moved = 0, refused = 0, bad = 0;
          for (int trial = 0; trial < 4000; ++trial)
          {
              fresh(1 + (int) rnd(2), 1 + (int) rnd(4));
              for (int c = 0; c < 16; ++c) InPutStick[c] = (uint8_t) (rnd(4) ? c : rnd(16));                   // most channels on their own input, some anywhere
              if (rnd(3) == 0) { const int a = (int) rnd(4), b = (int) rnd(4); const uint8_t x = InPutStick[a]; InPutStick[a] = InPutStick[b]; InPutStick[b] = x; }
              for (int k = 0; k < 4; ++k) InputTrim[k] = (uint8_t) (rnd(4) ? k : rnd(16));
              for (int b = 1; b < 5; ++b) for (int c = 0; c < 16; ++c) Trims[b][c] = rnd(3) ? 80 : 40 + (int) rnd(81);
              for (int c = 0; c < 16; ++c) SubTrims[c] = (uint8_t) (rnd(5) ? 127 : 10 + rnd(235));
              int was[16], tWas[5][17]; uint8_t sWas[17]; for (int c = 0; c < 16; ++c) was[c] = flown(c);
              memcpy(tWas, Trims, sizeof tWas); memcpy(sWas, SubTrims, sizeof sWas);
              int over = -1; const bool ok = TrimsIntoSubtrims(&over);
              if (!ok) { ++refused; if (over < 1 || over > 16 || memcmp(tWas, Trims, sizeof tWas) || memcmp(sWas, SubTrims, sizeof sWas)) ++bad; continue; }
              ++moved;
              for (int c = 0; c < 16; ++c) if (flown(c) != was[c]) { ++bad; break; }
              for (int b = 1; b < 5; ++b) for (int sl = 0; sl < 16; ++sl)
              { bool lever = false; for (int k = 0; k < 4; ++k) lever |= InputTrim[k] == sl;
                if (Trims[b][sl] != (lever ? 80 : tWas[b][sl])) { ++bad; b = 5; break; } }
              for (int c = 0; c < 16; ++c) if (SubTrims[c] != sWas[c] && (SubTrims[c] < 10 || SubTrims[c] > 244)) { ++bad; break; }
          }
          printf("  move trims into subtrim, 4000 random maps of inputs, Trim outs, modes and banks: moved %d, refused %d, wrong %d\n", moved, refused, bad);
          CHECK(bad == 0 && moved > 1000 && refused > 40); }
        for (int c = 0; c < 17; ++c) InPutStick[c] = (uint8_t) c; for (int i = 0; i < 4; ++i) InputTrim[i] = i;
    }
    // B38: the trim lever map follows the stick mode
    SticksMode = 2; ResetAllTrims(); CHECK(TrimNumber[2] == TRIM3A && TrimNumber[4] == TRIM2A);
    SticksMode = 1; ResetAllTrims(); CHECK(TrimNumber[2] == TRIM2A && TrimNumber[4] == TRIM3A);
    // ---------------------------------------------------------------- B11 / B32: the Mixes page's channels and offset
    resetAll(); MixNumber = 1; memset(Mixes, 0, sizeof Mixes); memset(ScreenData, 0, sizeof ScreenData);
    ScreenData[0] = 1; ScreenData[3] = 17; ScreenData[4] = 0; ScreenData[7] = (uint16_t)(int16_t)-50; ScreenData[8] = 100;
    ReadMixValues(); CHECK(Mixes[1][M_MasterChannel] == 16 && Mixes[1][M_SlaveChannel] == 1 && Mixes[1][M_OFFSET] == 77 && Mixes[1][M_Percent] == 100);
    ScreenData[7] = (uint16_t)(int16_t)-150; ReadMixValues(); CHECK(Mixes[1][M_OFFSET] == 27);    // -100 at most
    ScreenData[7] = 150; ReadMixValues(); CHECK(Mixes[1][M_OFFSET] == 227);                       // +100 at most
    ScreenData[7] = 0; ReadMixValues(); CHECK(Mixes[1][M_OFFSET] == 127);
    // ReceiveLotsofData: the Mixes page's nine fields, the offset negative
    CurrentView = MIXESVIEW; memset(TextIn, 0, sizeof TextIn);
    { const int32_t v[9] = {1, 1, 0, 2, 3, 0, 0, -40, 80}; for (int f = 0; f < 9; ++f) memcpy(TextIn + (f + 1) * 4, &v[f], 4); const uint32_t end = 0xFFFFFFFF; memcpy(TextIn + 40, &end, 4); }
    ReceiveLotsofData(); CHECK(ScreenData[7] == (uint16_t)(int16_t)-40 && ScreenData[8] == 80 && Mixes[1][M_OFFSET] == 87 && Mixes[1][M_Percent] == 80 && Mixes[1][M_MasterChannel] == 2 && Mixes[1][M_SlaveChannel] == 3);
    CurrentView = DUALRATESVIEW; memset(ScreenData, 0, sizeof ScreenData); ReceiveLotsofData(); CHECK(ScreenData[7] == 0 && ScreenData[8] == 0);   // on any other page a negative still ends the read
    // the mixer never writes outside the channel memory
    CurrentView = FRONTVIEW; memset(Mixes, 0, sizeof Mixes); Bank = 1;
    for (int c = 0; c < 17; ++c) { InputsBuffer[c] = 1500; ChannelMin[c] = 1000; ChannelCentre[c] = 1500; ChannelMax[c] = 2000; }
    Mixes[1][M_MIX_INPUTS] = 1; Mixes[1][M_Bank] = 0; Mixes[1][M_MasterChannel] = 1; Mixes[1][M_SlaveChannel] = 17; Mixes[1][M_Percent] = 100; Mixes[1][M_OFFSET] = 127;
    InputsBuffer[0] = 2000; MixInputs(); CHECK(InputsBuffer[16] == 1500);   // slave 17 (index 16): nothing written
    Mixes[1][M_SlaveChannel] = 0; MixInputs(); CHECK(InputsBuffer[0] == 2000);  // slave 0 (index -1): nothing written
    Mixes[1][M_SlaveChannel] = 2; MixInputs(); CHECK(InputsBuffer[1] == 2000);  // a real mix still mixes (100 % of a full stick)
    // ---------------------------------------------------------------- B33: macro values kept within their ranges
    resetAll(); memset(MacrosBuffer, 7, sizeof MacrosBuffer); PreviousMacroNumber = 0; lossCounts = true; BoxesLostAtWork = BoxesLost;   // (macro 1 is the one whose values this board put into the page's boxes)
    values["Mno"] = 1; values["Tch"] = 20; values["Mch"] = 3; values["Pos"] = 250; values["Del"] = 9; values["Dur"] = 300;
    ExitMacrosView(); CHECK(MacrosBuffer[0][MACROTRIGGERCHANNEL] == 16 && MacrosBuffer[0][MACROMOVECHANNEL] == 3 && MacrosBuffer[0][MACROMOVETOPOSITION] == 180 && MacrosBuffer[0][MACROSTARTTIME] == 9 && MacrosBuffer[0][MACRODURATION] == 255 && saves == 1 && UseMacros);
    CHECK(CurrentView == RXSETUPVIEW && countCmd(pRXSetupView) == 1);
    // (B211, the eleventh review's check of every routine that asks for more than one box) A MACRO IS TAKEN WHOLE, OR NOT AT ALL: one of its five boxes with
    // no answer - each in turn - and NOTHING is taken (it was: the boxes that answered, the others as they were - a new channel with the old position),
    // nothing saved, the page not left
    for (const char *lost : { "Tch", "Mch", "Pos", "Del", "Dur", "Mno" })
    {
        resetAll(); memset(MacrosBuffer, 7, sizeof MacrosBuffer); PreviousMacroNumber = 0; UseMacros = false; CurrentView = MACROS_VIEW; BoxesLostAtWork = BoxesLost;
        values["Mno"] = 1; values["Tch"] = 2; values["Mch"] = 3; values["Pos"] = 100; values["Del"] = 4; values["Dur"] = 5; values[lost] = 65535;
        ExitMacrosView();
        bool untouched = true; for (int a = 0; a < MAXMACROS; ++a) for (int c = 0; c < BYTESPERMACRO; ++c) if (MacrosBuffer[a][c] != 7) untouched = false;
        CHECK(untouched && saves == 0 && !UseMacros && CurrentView == MACROS_VIEW && countCmd(pRXSetupView) == 0);
    }
    // ... AND ITS BOXES ARE TAKEN ONLY INTO THE MACRO WHOSE VALUES THIS BOARD PUT INTO THEM. The page's number moved by itself to 3 and its word never
    // came: the boxes are still macro 1's. OK took them into macro 3. Now nothing is taken: a sound, the page's number put back, its boxes written again
    // from what is in hand, the page not left
    resetAll(); memset(MacrosBuffer, 7, sizeof MacrosBuffer); MacrosBuffer[0][MACROMOVECHANNEL] = 5; MacrosBuffer[0][MACROMOVETOPOSITION] = 90; PreviousMacroNumber = 0; CurrentView = MACROS_VIEW; BoxesLostAtWork = BoxesLost;
    values["Mno"] = 3; values["Tch"] = 2; values["Mch"] = 3; values["Pos"] = 100; values["Del"] = 4; values["Dur"] = 5;
    ExitMacrosView();
    CHECK(MacrosBuffer[2][MACROMOVECHANNEL] == 7 && MacrosBuffer[2][MACROMOVETOPOSITION] == 7 && MacrosBuffer[0][MACROMOVECHANNEL] == 5 && MacrosBuffer[0][MACROMOVETOPOSITION] == 90 && saves == 0);
    CHECK(values["Mno"] == 1 && values["Mch"] == 5 && values["Pos"] == 90 && countSound(WHAHWHAHMSG) == 1 && CurrentView == MACROS_VIEW && channelNames == 1);
    // ... the page never filled (its first question had no answer: the boxes are the card's): OK takes nothing, and fills it now
    resetAll(); memset(MacrosBuffer, 7, sizeof MacrosBuffer); MacrosBuffer[1][MACROMOVECHANNEL] = 6; PreviousMacroNumber = 200; CurrentView = MACROS_VIEW; BoxesLostAtWork = BoxesLost; channelNames = 0;
    values["Mno"] = 2; values["Tch"] = 0; values["Mch"] = 0; values["Pos"] = 0; values["Del"] = 0; values["Dur"] = 0;
    ExitMacrosView();
    CHECK(MacrosBuffer[1][MACROMOVECHANNEL] == 6 && MacrosBuffer[1][MACROTRIGGERCHANNEL] == 7 && saves == 0 && CurrentView == MACROS_VIEW && values["Mch"] == 6 && values["Tch"] == 7 && PreviousMacroNumber == 1);
    // PopulateMacrosView (the page's number moved: the boxes into the macro before, the new macro's values into the boxes)
    resetAll(); memset(MacrosBuffer, 7, sizeof MacrosBuffer); MacrosBuffer[3][MACROMOVECHANNEL] = 9; PreviousMacroNumber = 0; BoxesLostAtWork = BoxesLost;
    values["Mno"] = 4; values["Tch"] = 2; values["Mch"] = 3; values["Pos"] = 100; values["Del"] = 4; values["Dur"] = 5;
    PopulateMacrosView();
    CHECK(MacrosBuffer[0][MACROTRIGGERCHANNEL] == 2 && MacrosBuffer[0][MACROMOVECHANNEL] == 3 && MacrosBuffer[0][MACROMOVETOPOSITION] == 100 && PreviousMacroNumber == 3 && values["Mch"] == 9 && values["Tch"] == 7);
    // ... a box with no answer (each in turn, the number's too): nothing taken, the boxes left as they are - and THE PAGE'S NUMBER PUT BACK to the macro
    // they belong to (left on the new number, OK took macro 1's boxes into macro 4)
    for (const char *lost : { "Tch", "Mch", "Pos", "Del", "Dur", "Mno" })
    {
        resetAll(); memset(MacrosBuffer, 7, sizeof MacrosBuffer); PreviousMacroNumber = 0; BoxesLostAtWork = BoxesLost;
        values["Mno"] = 4; values["Tch"] = 2; values["Mch"] = 3; values["Pos"] = 100; values["Del"] = 4; values["Dur"] = 5; values[lost] = 65535;
        PopulateMacrosView();
        bool untouched = true; for (int a = 0; a < MAXMACROS; ++a) for (int c = 0; c < BYTESPERMACRO; ++c) if (MacrosBuffer[a][c] != 7) untouched = false;
        CHECK(untouched && PreviousMacroNumber == 0 && values["Mno"] == 1);
        CHECK(strcmp(lost, "Mch") == 0 ? values["Mch"] == 65535 : values["Mch"] == 3);   // (the boxes are not written over: what he typed for macro 1 stays for the next try)
    }
    // ... a number the page cannot show (0, 9): nothing is written from, or into, a macro that is not there; the number goes back
    for (int badNo : { 0, 9 })
    {
        resetAll(); memset(MacrosBuffer, 7, sizeof MacrosBuffer); PreviousMacroNumber = 2; BoxesLostAtWork = BoxesLost;
        values["Mno"] = badNo; values["Tch"] = 2; values["Mch"] = 3; values["Pos"] = 100; values["Del"] = 4; values["Dur"] = 5;
        PopulateMacrosView(); CHECK(PreviousMacroNumber == 2 && values["Mno"] == 3 && MacrosBuffer[2][MACROMOVECHANNEL] == 3);   // (macro 3's edits were answered: taken)
    }
    lossCounts = false;
    // ---------------------------------------------------------------- B35 / B51: servo speeds and types
    for (int b = 0; b < 5; ++b) for (int c = 0; c < 17; ++c) ServoSpeed[b][c] = 60;
    ServoSpeed[1][3] = 0; ServoSpeed[2][5] = 150; CheckServoSpeeds();
    { int reset = 0, kept = 0; for (int b = 0; b < 5; ++b) for (int c = 0; c < 17; ++c) { if (ServoSpeed[b][c] == 100) ++reset; if (ServoSpeed[b][c] == 60) ++kept; } CHECK(reset == 2 && kept == 5 * 17 - 2); }
    for (int i = 0; i < 11; ++i) { ServoFrequency[i] = 50; ServoCentrePulse[i] = 1500; }
    ServoFrequency[2] = 333; ServoFrequency[6] = 200; ServoFrequency[3] = 50; ServoFrequency[9] = 50; CheckServoType(); CHECK(ServoFrequency[3] == 333 && ServoFrequency[9] == 200 && ServoFrequency[0] == 50);
    // ---------------------------------------------------------------- B04: Motor off value clamped
    resetAll(); MotorChannelZero = 90; values["n0"] = (long)(uint32_t)-150; values["n1"] = 3; values["n4"] = 0; texts["t10"] = "3.5"; texts["t12"] = "40";
    ReadRXOptionsView(); CHECK(MotorChannelZero == 0 && TimerStartTime == 0 && Max_Safe_Amps == 40 && SFV == 350 && MotorChannel == 2);
    values["n0"] = (long)(uint32_t)-67; ReadRXOptionsView(); CHECK(MotorChannelZero == 0);   // (B129: microseconds. The old units typed by habit: the low end, never full throttle)
    values["n0"] = 50; ReadRXOptionsView(); CHECK(MotorChannelZero == 0);                    // below 500: the low end
    values["n0"] = 1000; ReadRXOptionsView(); CHECK(MotorChannelZero == 45);
    values["n0"] = 2000; ReadRXOptionsView(); CHECK(MotorChannelZero == 135);
    values["n0"] = 2500; ReadRXOptionsView(); CHECK(MotorChannelZero == 180);
    // (10 Nov 2026, the code review) a missed reply keeps EVERY value as it was: the trim step (65535 drove a trimmed channel to its
    // end), the motor channel (it became channel 3), 'Stop flying volts' (0 = no low-battery warning), the amps, the timer
    values["n3"] = 5; values["n1"] = 6; values["c1"] = 1; values["c0"] = 1; values["c2"] = 0; values["n4"] = 4; values["n2"] = 3;
    texts["t10"] = "3.6"; texts["t12"] = "45"; ReadRXOptionsView();
    CHECK(TrimMultiplier == 5 && MotorChannel == 5 && CopyTrimsToAll && UseMotorKill && !TimerDownwards && TimerStartTime == 240 && RxVoltageCorrection == 3 && SFV == 360 && Max_Safe_Amps == 45);
    for (const char *box : { "n3", "n1", "c1", "c0", "c2", "n4", "n2" }) values[box] = 65535;
    texts.erase("t10"); texts.erase("t12"); ReadRXOptionsView();
    CHECK(TrimMultiplier == 5 && MotorChannel == 5 && CopyTrimsToAll && UseMotorKill && !TimerDownwards && TimerStartTime == 240 && RxVoltageCorrection == 3 && SFV == 360 && Max_Safe_Amps == 45);
    values["n3"] = 99; values["n1"] = 0; texts["t10"] = "3.5"; texts["t12"] = "40"; ReadRXOptionsView();
    CHECK(TrimMultiplier == 25 && MotorChannel == 5);                                        // (a step beyond 25 held at 25, as a load does; no channel 0: kept)
    values["n0"] = 9999; ReadRXOptionsView(); CHECK(MotorChannelZero == 180);
    MotorChannelZero = 90; values["n0"] = 65535; ReadRXOptionsView(); CHECK(MotorChannelZero == 90);   // a comms error keeps the old value
    // ---------------------------------------------------------------- B24: Scan RF refused while a model is connected
    resetAll(); CurrentMode = NORMAL; CurrentView = TXSETUPVIEW; ModelMatched = true; BoundFlag = true;
    StartWifiScan(); CHECK(boxes == 1 && CurrentMode == NORMAL && CurrentView == TXSETUPVIEW && lastBox.find("The model is connected") == 0);
    ModelMatched = false; StartWifiScan(); CHECK(boxes == 1 && CurrentMode == SCANWAVEBAND && CurrentView == SCANVIEW);
    CurrentMode = NORMAL; ModelMatched = true; BoundFlag = false;
    // ---------------------------------------------------------------- B95: the status word says binding is enabled
    MotorEnabled = false; BindingEnabled = true; CHECK((ScreenStatusNow() & 64) == 64 && (ScreenStatusNow() & 1) == 0);
    BindingEnabled = false; MotorEnabled = true; CHECK((ScreenStatusNow() & 64) == 0 && (ScreenStatusNow() & 1) == 1);
    MotorEnabled = false;
    // ---------------------------------------------------------------- B03: the motor switch seen OFF ends the silence after 'please turn it off'
    resetAll(); UseMotorKill = true; LedWasRed = true; LedWasGreen = false; Autoswitch = 1; SafetySwitch = 0; CurrentMode = NORMAL; CurrentView = FRONTVIEW; Bank = 1; PreviousBank = 1; DualRatesSwitch = 0; DualRateRate[0] = 0;
    MotorEnabled = false; MotorWasEnabled = false; SendNoData = false; SafetyON = false; SafetyWasOn = false;
    switchAt(1, 1); GetBank(); CHECK(SendNoData && !MotorEnabled && !MotorWasEnabled && countSound(PLSTURNOFF) == 1);   // switched on while not connected: told to turn it off, nothing sent
    GetBank(); CHECK(SendNoData && countSound(PLSTURNOFF) == 2);                                                             // still on: told again
    switchAt(1, 3); GetBank(); CHECK(!SendNoData && !MotorEnabled);                                                          // off: the silence ends
    GetBank(); CHECK(!SendNoData);
    switchAt(1, 1); LedWasRed = false; LedWasGreen = true; GetBank(); CHECK(MotorEnabled && !SendNoData);                    // connected: the motor may be on
    // ---------------------------------------------------------------- B211 (the thirteenth review, B3): THE MOTOR SWITCH IS NO BANK CHANGE
    // GetBank forced "PreviousBank = 254" behind the motor switch, so that the bank would be shown again: BankHasChanged then knew no bank that was
    // left - every page was treated as left for another bank, and when the switch moved the bank too, the bank really left was forgotten.
    Bank = 1; PreviousBank = 1; bankCalls = 0; GetBank(); CHECK(bankCalls == 0 && PreviousBank == 1 && Bank == 1);                                          // nothing moved: not called
    switchAt(1, 2); GetBank(); CHECK(bankCalls == 1 && bankCallWas == 1 && bankCallIs == 4 && MotorEnabled && PreviousBank == 4);   // its middle: bank 4, the motor still on - a bank change, as ever
    switchAt(1, 3); GetBank(); CHECK(bankCalls == 2 && bankCallWas == 4 && bankCallIs == 4 && !MotorEnabled && PreviousBank == 4);  // its far end: the motor off, the bank the same - SHOWN AGAIN, the bank that was is 4 (it was 254)
    GetBank(); CHECK(bankCalls == 2);
    switchAt(1, 1); Bank = 2; GetBank(); CHECK(bankCalls == 3 && bankCallWas == 4 && bankCallIs == 2 && MotorEnabled && PreviousBank == 2);   // back to its near end in one pass (the bank switch says 2): the motor on AND bank 4 left for 2 (it was: 254 left)
    switchAt(1, 3); GetBank(); CHECK(bankCalls == 4 && bankCallWas == 2 && bankCallIs == 4 && !MotorEnabled && PreviousBank == 4);            // ... and to its far end in one pass: the motor off AND bank 2 left for 4 (it was: 254 left)
    UseMotorKill = false; switchAt(1, 1); Bank = 4; GetBank(); CHECK(bankCalls == 4);                                                         // no motor switch in use: it asks for nothing
    UseMotorKill = true;
    printf("test_bugfixes A (flight): %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''

# ------------------------------------------------------------------------------------------------------------ program B: the power button
B_DEFS = r'''
#define FRONTVIEW 0
#define RXSETUPVIEW 31
#define BUTTON_SENSE_PIN 33
#define POWERONOFFDELAY2 4000
#define CLICKZERO 0
#define BEEPCOMPLETE 17
#define WHAHWHAHMSG 25
''' + SUBTRIM_MOST_LINE + r'''
#define BINDINGENABLED 98
''' + STEADY_LINE + r'''
static uint8_t PowerOffWarningSeconds = 2, AudioVolume = 50, RotorFlight_V = 0;
static uint32_t PreviousPowerOffTimer = 0, PowerCountdownShownAt = 0, ModelNumber = 1, VolumeRestoreAt = 0, CurrentWarningShownAt = 0;
static bool ButtonUpSinceBoot = false, BuddyMasterOnWireless = false, BuddyPupilOnWireless = false, SD_Card_Exists = true, BoundFlag = false, ModelMatched = false, LedWasGreen = false, TrimClicks = false, BindingEnabled = false, Force_Early_Sound = false, BatteryWarningShown = false;
static int CurrentView = FRONTVIEW;
static bool NextionGetPending = false;   // (B211: Nextion.h - a get waits for its answer)
static uint8_t ModalWaits = 0;           // (B211: Utilities.h - a question waits for its answer)
static uint8_t ModelMemoryBusy = 0;      // (B211: 1Definitions.h - a model is being read into this board's memory)
static float Battery_Amps = 0; static uint16_t Max_Safe_Amps = 0;
static char WarnNow[] = "vis Warning,1", WarnOff[] = "vis Warning,0", Warning[] = "Warning", pFrontView[] = "page FrontView";
static uint32_t now = 0; static uint32_t millis() { return now; }
static bool buttonDown = false; static int digitalRead(int) { return buttonDown ? 0 : 1; }   // active low
static int closeDowns = 0, frontViews = 0, volumeSets = 0, lastVolume = -1, bindShown = 0;
static void Close_TX_Down() { ++closeDowns; }
static void GotoFrontView() { ++frontViews; CurrentView = FRONTVIEW; }
static void UpdateModelsNameEveryWhere() {}
static void SetAudioVolume(uint8_t v) { ++volumeSets; lastVolume = v; }
static void delay(uint32_t) {}
static void ShowBindingIsEnabled() { ++bindShown; }
void CheckPowerOffButton(); void CheckWhetherToEnableBinding(); void CheckMaxCurrent(); bool PowerButtonSteadilyDown();
static void VolumeChore() { // the once-a-second chore of ManageTransmitter (main.cpp), as the source has it (the text is checked by this test too)
    if (VolumeRestoreAt && (int32_t)(millis() - VolumeRestoreAt) >= 0)
    {
        VolumeRestoreAt = 0;
        SetAudioVolume(AudioVolume);
    }
}
'''
B_LIFT = [('src/main.cpp', 'bool PowerButtonSteadilyDown()'), ('src/main.cpp', 'void CheckPowerOffButton()'), ('src/main.cpp', 'void CheckWhetherToEnableBinding()'), ('src/main.cpp', 'void CheckMaxCurrent()')]
B_MAIN = r'''
static void look(uint32_t t, bool down) { now = t; buttonDown = down; CheckPowerOffButton(); }   // ONE look at the button
static bool lastDown = false;
// B212: a press is the button DOWN FOR 50 ms, seen at three looks - the third of them at t (one low reading is no press: a spark of static)
static void at(uint32_t t, bool down) { if (down && !lastDown) { look(t - 50, true); look(t - 25, true); } lastDown = down; look(t, down); }
static void boot() { ButtonUpSinceBoot = false; lastDown = false; buttonDown = false; now = 0; PowerButtonSteadilyDown(); }   // a switch-on: nothing yet seen of the button
int main() {
    // ---------------------------------------------------------------- B01: the button released cancels the countdown and hides the box
    LedWasGreen = true; BoundFlag = true; ModelMatched = true; PowerOffWarningSeconds = 2;
    at(1000, false); CHECK(ButtonUpSinceBoot && cmds.empty());                       // up at the start: nothing happens, and a press may now switch off
    at(10000, true);  CHECK(countCmd("vis StillConnected,1") == 1 && closeDowns == 0 && texts["StillConnected"] == "TURN OFF?! 2");
    at(11000, true);  CHECK(texts["StillConnected"] == "TURN OFF?! 1" && closeDowns == 0);
    at(11500, false); CHECK(countCmd("vis StillConnected,0") == 1 && closeDowns == 0);   // let go: the box goes, nothing switched off
    at(12000, false); at(13000, false); CHECK(countCmd("vis StillConnected,0") == 1 && closeDowns == 0);   // and stays gone
    at(20000, true);  CHECK(countCmd("vis StillConnected,1") == 2 && texts["StillConnected"] == "TURN OFF?! 2");   // a new press starts the count afresh
    at(21000, true);  CHECK(texts["StillConnected"] == "TURN OFF?! 1" && closeDowns == 0);
    at(22000, true);  CHECK(texts["StillConnected"] == "TURN OFF?! 0" && closeDowns == 1);   // held through: off
    // not connected: a press switches off at once (after the first seconds)
    closeDowns = 0; LedWasGreen = false; at(30000, false); at(30100, true); CHECK(closeDowns == 1 && countCmd("vis StillConnected,1") == 2);
    // ---------------------------------------------------------------- B211: connected, on another page: the front page comes - but NOT under a
    // get that waits for its answer (this runs inside every wait, a get's own among them: the front page came up under an OK that was reading
    // its boxes, and the rest were read from the front page as 0 and saved); when the asking is over, it comes
    cmds.clear(); texts.clear(); closeDowns = 0; frontViews = 0; LedWasGreen = true; BoundFlag = true; ModelMatched = true; CurrentView = RXSETUPVIEW;
    at(200000, false); NextionGetPending = true;
    at(200100, true); CHECK(frontViews == 0 && CurrentView == RXSETUPVIEW && countCmd("vis StillConnected,1") == 1 && closeDowns == 0);   // (the countdown begins all the same)
    at(200150, true); CHECK(frontViews == 0 && CurrentView == RXSETUPVIEW);
    NextionGetPending = false; ModalWaits = 1; at(200170, true); CHECK(frontViews == 0 && CurrentView == RXSETUPVIEW);   // (nor over a question that waits: the eighth review)
    ModalWaits = 0; at(200200, true); CHECK(frontViews == 1 && CurrentView == FRONTVIEW && closeDowns == 0);
    at(200300, false); CHECK(countCmd("vis StillConnected,0") == 1);
    // ---------------------------------------------------------------- B211 (the twelfth review; the released code had it): NOT WHILE A MODEL IS BEING
    // READ INTO MEMORY. ReadOneModel's own waits come by this routine, and the button's first press SAVES "the model" - the one before, over the
    // slot being read (a list of all the models), or over the backup file (Restore). Nothing at all is done then: no save, no box, no front page,
    // no switching off; when the read is over the button is looked at again
    cmds.clear(); texts.clear(); closeDowns = 0; frontViews = 0; saves = 0; LedWasGreen = true; BoundFlag = true; ModelMatched = true; CurrentView = RXSETUPVIEW;
    at(300000, false); ModelMemoryBusy = 1;
    at(300100, true); at(300200, true); CHECK(saves == 0 && countCmd("vis StillConnected,1") == 0 && frontViews == 0 && CurrentView == RXSETUPVIEW && closeDowns == 0);
    LedWasGreen = false; at(300300, true); CHECK(saves == 0 && closeDowns == 0);                          // (not connected: no switching off either - that saves too)
    LedWasGreen = true; ModelMemoryBusy = 0; at(300400, true); CHECK(saves == 1 && countCmd("vis StillConnected,1") == 1 && frontViews == 1 && closeDowns == 0);
    at(300500, false); CHECK(countCmd("vis StillConnected,0") == 1);
    // ---------------------------------------------------------------- B95: a hold from switch-on enables binding, however long, and never switches off
    cmds.clear(); sounds.clear(); texts.clear(); closeDowns = 0; ButtonUpSinceBoot = false; BindingEnabled = false; AudioVolume = 10; VolumeRestoreAt = 0; volumeSets = 0; LedWasGreen = false; BoundFlag = false; ModelMatched = false; boot();
    at(500, true);  CHECK(!BindingEnabled && closeDowns == 0);
    at(1900, true); CHECK(!BindingEnabled);
    at(2500, true); CHECK(BindingEnabled && bindShown == 1 && countSound(BEEPCOMPLETE) == 1 && countSound(BINDINGENABLED) == 1 && countCmd("page FrontView") == 1);
    CHECK(volumeSets == 1 && lastVolume == 50 && VolumeRestoreAt == 7500);              // the announcement at half volume at least
    at(4500, true); at(6000, true); at(9000, true); CHECK(closeDowns == 0 && countSound(BINDINGENABLED) == 1);   // held past 4 s: NOT switched off, said once
    now = 7000; VolumeChore(); CHECK(volumeSets == 1); now = 7500; VolumeChore(); CHECK(volumeSets == 2 && lastVolume == 10 && VolumeRestoreAt == 0);   // the pilot's volume back 5 s later
    at(9500, false); CHECK(ButtonUpSinceBoot && closeDowns == 0);
    at(12000, true); CHECK(closeDowns == 1);                                          // let go once, a press switches off (not connected)
    // a short hold at switch-on, let go, pressed again: no binding, and no switch-off in the first 4 s
    cmds.clear(); sounds.clear(); closeDowns = 0; ButtonUpSinceBoot = false; BindingEnabled = false; bindShown = 0; boot();
    at(500, true); at(1500, false); at(3000, true); CHECK(!BindingEnabled && closeDowns == 0);
    at(3900, true); CHECK(closeDowns == 0); at(4100, true); CHECK(closeDowns == 1 && !BindingEnabled);
    // a loud transmitter keeps its volume
    sounds.clear(); closeDowns = 0; ButtonUpSinceBoot = false; BindingEnabled = false; AudioVolume = 80; volumeSets = 0; VolumeRestoreAt = 0; boot();
    at(500, true); at(2500, true); CHECK(BindingEnabled && volumeSets == 0 && VolumeRestoreAt == 0);
    // with a buddy session or no card the hold does nothing
    BindingEnabled = false; ButtonUpSinceBoot = false; boot(); BuddyPupilOnWireless = true; at(500, true); at(2500, true); CHECK(!BindingEnabled); BuddyPupilOnWireless = false;
    // ---------------------------------------------------------------- B212 (Malcolm, 23 Nov 2026: static from his nylon muff switched the
    // transmitter ON by itself): A SPARK IS NOT A PRESS. One low reading - or two, or many inside 50 ms - does nothing at all
    BuddyPupilOnWireless = false; BindingEnabled = false; boot();
    cmds.clear(); texts.clear(); sounds.clear(); closeDowns = 0; frontViews = 0; saves = 0; LedWasGreen = false; BoundFlag = false; ModelMatched = false; CurrentView = FRONTVIEW;
    look(600000, false); CHECK(ButtonUpSinceBoot);
    look(600010, true); look(600011, false); CHECK(closeDowns == 0);                                    // NOT CONNECTED: one low reading switched the transmitter off - no more
    look(601000, true); look(601001, true); look(601002, false); CHECK(closeDowns == 0);                // two readings running
    for (uint32_t t = 602000; t < 602049; ++t) look(t, true);                                           // 49 looks, 48 ms
    CHECK(closeDowns == 0); look(602049, false); CHECK(closeDowns == 0);
    look(603000, true); look(603500, false); look(604000, true); look(604500, false); look(605000, true); look(605500, false); CHECK(closeDowns == 0);   // a spark a second, each one caught: never three looks running
    look(606000, true); look(606100, true); CHECK(closeDowns == 0);                                     // looks far apart (a long wait): 100 ms but only two looks - not yet
    look(606200, true); CHECK(closeDowns == 1);                                                         // the third: a press
    closeDowns = 0; look(606300, false);
    for (uint32_t t = 607000; t < 607050; ++t) look(t, true);
    CHECK(closeDowns == 0); look(607050, true); CHECK(closeDowns == 1);                                 // down at every look for 50 ms: a press, at the 50th ms and not before
    CHECK(cmds.empty() && saves == 0 && frontViews == 0);
    // CONNECTED, on another page: a spark does not save the model, show the box or bring the front page
    cmds.clear(); texts.clear(); closeDowns = 0; frontViews = 0; saves = 0; look(608000, false); LedWasGreen = true; BoundFlag = true; ModelMatched = true; CurrentView = RXSETUPVIEW;
    look(608010, true); look(608011, false); look(608500, true); look(608501, true); look(608502, false);
    CHECK(saves == 0 && cmds.empty() && frontViews == 0 && CurrentView == RXSETUPVIEW && closeDowns == 0);
    // ... and a real press does all of it as before, the countdown needing the button held all the way (B01 above), one "up" reading ending it
    at(609000, true); CHECK(saves == 1 && countCmd("vis StillConnected,1") == 1 && frontViews == 1 && closeDowns == 0);
    at(610000, true); look(610400, false); CHECK(countCmd("vis StillConnected,0") == 1 && closeDowns == 0); lastDown = false;
    look(610401, true); look(610402, true); look(611500, false); look(612500, false); CHECK(closeDowns == 0 && countCmd("vis StillConnected,1") == 1);   // (the bounce of letting go begins no new count)
    // an "up" seen while this routine does nothing else (a model being read; its own work under way) still ends the press: it is looked at before every return
    cmds.clear(); texts.clear(); closeDowns = 0; saves = 0; LedWasGreen = false; CurrentView = FRONTVIEW;
    look(620000, false); look(620010, true); look(620020, true); ModelMemoryBusy = 1; look(620030, false); ModelMemoryBusy = 0;
    look(620070, true); look(620080, true); CHECK(closeDowns == 0);                                    // (four low looks over 70 ms - with an "up" in the middle)
    look(620100, false);
    // the clock's wrap (49.7 days) is no press and loses none
    closeDowns = 0; look(4294967200u, false); look(4294967280u, true); look(4294967290u, true); CHECK(closeDowns == 0); look(10, true); CHECK(closeDowns == 0);   // (10 ms past the wrap: 26 ms down - and before 4 s of this clock anyway)
    look(20, false);
    // ---------------------------------------------------------------- B02: the current warning is a line on the front page for six seconds, never a box
    cmds.clear(); sounds.clear(); texts.clear(); boxes = 0; LedWasGreen = true; CurrentView = FRONTVIEW; RotorFlight_V = 0; BatteryWarningShown = false; Battery_Amps = 50; Max_Safe_Amps = 40;
    now = 100000; CheckMaxCurrent(); CHECK(boxes == 0 && countCmd("vis Warning,1") == 1 && texts["Warning"] == "Current too high!" && countSound(WHAHWHAHMSG) == 1 && CurrentWarningShownAt == 100000);
    now = 103000; CheckMaxCurrent(); CHECK(countCmd("vis Warning,0") == 0 && countSound(WHAHWHAHMSG) == 1);
    now = 106100; CheckMaxCurrent(); CHECK(countCmd("vis Warning,0") == 1 && CurrentWarningShownAt == 0);
    now = 120000; CheckMaxCurrent(); CHECK(countSound(WHAHWHAHMSG) == 1 && boxes == 0);   // warned once per connection
    LedWasGreen = false; CheckMaxCurrent(); LedWasGreen = true; now = 130000; CheckMaxCurrent(); CHECK(countSound(WHAHWHAHMSG) == 2 && CurrentWarningShownAt == 130000);   // a new connection: warned again
    // a Rotorflight model: the box is not hidden at the end (the front page writes its ESC temperature into it by itself)
    cmds.clear(); RotorFlight_V = 1; now = 136100; CheckMaxCurrent(); CHECK(countCmd("vis Warning,0") == 0 && CurrentWarningShownAt == 0);
    // not on the front page: nothing is drawn, no box either; the timer still runs out
    cmds.clear(); texts.clear(); boxes = 0; LedWasGreen = false; CheckMaxCurrent(); LedWasGreen = true; CurrentView = RXSETUPVIEW; RotorFlight_V = 0; now = 140000; CheckMaxCurrent();
    CHECK(boxes == 0 && cmds.empty() && texts.count("Warning") == 0 && CurrentWarningShownAt == 140000);
    now = 146100; CheckMaxCurrent(); CHECK(CurrentWarningShownAt == 0 && cmds.empty());
    // a battery warning in the box is left alone when the current warning's six seconds end
    LedWasGreen = false; CheckMaxCurrent(); LedWasGreen = true; CurrentView = FRONTVIEW; cmds.clear(); now = 150000; CheckMaxCurrent(); BatteryWarningShown = true; now = 156100; CheckMaxCurrent(); CHECK(countCmd("vis Warning,0") == 0);
    printf("test_bugfixes B (power button): %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''

# ------------------------------------------------------------------------------------------------------------ program C: logs and files
C_DEFS = r'''
#define FILE_READ 0
#define FILE_WRITE 1
static std::map<std::string, std::string> card; static int removes = 0, renames = 0;
struct File { std::string name; bool ok = false; File() {} File(const std::string &n, bool o) : name(n), ok(o) {} size_t write(const char *d, size_t n) { if (!ok) return 0; card[name].append(d, n); return n; } int read(char *, int) { return 0; } void seek(long) {} void close() { ok = false; } operator bool() const { return ok; } };
struct Card { File open(const char *n, int mode) { if (mode == FILE_WRITE) { if (strstr(n, "NOROOM")) return File(n, false); if (!card.count(n)) card[n] = ""; return File(n, true); } return File(n, card.count(n) > 0); } bool remove(const char *n) { ++removes; return card.erase(n) > 0; }
              bool exists(const char *n) { return card.count(n) > 0; }
              bool rename(const char *a, const char *b) { ++renames; if (strstr(b, "NOROOM") || !card.count(a) || card.count(b)) return false; card[b] = card[a]; card.erase(a); return true; } } TINYCARD;
struct tmElements_t { int Day, Month, Year; } tm;
static bool clockOk = true; struct Rtc { bool read(tmElements_t &) { return clockOk; } } RTC;
static uint8_t GmonthDay = 13, Gmonth = 10, Gyear = 26; static int rtcDay = 13, rtcMonth = 10, rtcYear = 26;
static void ReadTheRTC() { GmonthDay = rtcDay; Gmonth = rtcMonth; Gyear = rtcYear; }
static char TextFileName[40] = "", LogWriteName[40] = "", SearchFile[80] = "", SingleModelFile[40] = "", MOD[10] = "", Mfiles[10] = "", TheFilesList[150][24];
static File LogFileNumber, LogWriteFile; static bool LogFileOpen = false, LogWriteOpen = false, SingleModelFlag = false, FileError = false;
static uint16_t LastFileInView = 0;
static uint8_t ExportedFileCounter = 1;   // (10 Nov 2026) the rows BuildDirectory listed: ChosenFileRow refuses any other
static std::string stamp = "12:00:00"; static void CreateTimeStamp(char *d) { strcpy(d, stamp.c_str()); }
static int delays = 0; static void DelayWithDog(uint32_t) { ++delays; }
static void CloseModelsFile() {}
static int modelsSaved = 0; static void SaveOneModel(uint32_t) { ++modelsSaved; if (SingleModelFlag) { if (strstr(SingleModelFile, "NOROOM")) { FileError = true; return; } card[std::string("/mod/") + SingleModelFile] = "model"; } }
static char toUpperCase(char c) { return (char) toupper((unsigned char) c); }
static int selectors = 0; static void BuildDirectory() {} static void LoadFileSelector() { ++selectors; }   // (B211, the eleventh review: no model is read or written for a rename - nothing here stands in for that any more)
static char pModelsView[] = "page ModelsView";
static std::string typedName; static bool nameGiven = true;
static bool GetBackupFilename(char *, char *tt1, char *, char *, char *) { if (!nameGiven) return false; strcpy(tt1, typedName.c_str()); return true; }
int InStrng(char *text1, char *text2); bool MayBeAddZero(uint8_t nn); void AddPath(char *filename); void MakeDatedLogName(char *Dest); void MakeTextFileName(); void MakeLogWriteName();
void CheckLogFileIsOpen(); void CloseLogFile(); void CloseLogWriteFile(); void WriteToLogFile(char *SomeData, uint16_t len); bool LogFilePreamble(); void LogText(char *TheText, uint16_t len, bool TimeStamp);
void OpenLogFileW(); void DeleteLogFile(); void DeleteThisLogFile(); bool WriteBackup(); void FixFileName(); void RenameFile(); void ShowFileErrorMsg();
static bool CheckFileExists(char *fl) { AddPath(fl); return card.count(SearchFile) > 0; }
'''
C_LIFT = [('src/main.cpp', 'int InStrng(char *text1, char *text2)'), ('include/Utilities.h', 'bool MayBeAddZero(uint8_t nn)'), ('include/SDFiles.h', 'void AddPath(char *filename)'),
          ('include/LogFiles.h', 'FASTRUN void MakeDatedLogName(char *Dest)'), ('include/LogFiles.h', 'FASTRUN void MakeTextFileName()'), ('include/LogFiles.h', 'FASTRUN void MakeLogWriteName()'),
          ('include/LogFiles.h', 'FASTRUN void CheckLogFileIsOpen()'), ('include/LogFiles.h', 'FASTRUN void CloseLogFile()'), ('include/LogFiles.h', 'FASTRUN void CloseLogWriteFile()'),
          ('include/LogFiles.h', 'FASTRUN void WriteToLogFile(char *SomeData, uint16_t len)'), ('include/LogFiles.h', 'FASTRUN bool LogFilePreamble()'), ('include/LogFiles.h', 'FASTRUN void LogText(char *TheText, uint16_t len, bool TimeStamp)'),
          ('include/SDFiles.h', 'FASTRUN void OpenLogFileW()'), ('include/SDFiles.h', 'FASTRUN void DeleteLogFile()'), ('include/Nextion.h', 'FLASHMEM int ChosenFileRow(const char *box)'), ('include/SDFiles.h', 'void DeleteThisLogFile()'),
          ('src/main.cpp', 'bool WriteBackup()'), ('src/main.cpp', 'void FixFileName()'), ('src/main.cpp', 'void ShowFileErrorMsg()'), ('include/SDFiles.h', 'FLASHMEM void RenameFile()')]
C_MAIN = r'''
static void logIt(const char *s) { char b[100]; strcpy(b, s); LogText(b, (uint16_t) strlen(b), true); }
int main() {
    // ---------------------------------------------------------------- B56: the logger has its own file name and handle
    char nm[40];
    clockOk = true; rtcDay = 13; rtcMonth = 10; rtcYear = 26; MakeDatedLogName(nm); CHECK(strcmp(nm, "13-10-26.LOG") == 0 || strcmp(nm, "13-10-2026.LOG") == 0);
    rtcDay = 5; rtcMonth = 3; MakeDatedLogName(nm); CHECK(strncmp(nm, "05-03-", 6) == 0);
    clockOk = false; MakeDatedLogName(nm); CHECK(strcmp(nm, "NO_CLOCK.LOG") == 0); clockOk = true; rtcDay = 13; rtcMonth = 10;
    MakeDatedLogName(nm); const std::string today = std::string("/log/") + nm;
    // the viewer is on a help text: a log line goes to today's log, never into the help file, and the viewer keeps its name
    card.clear(); strcpy(TextFileName, "FRONT.TXT"); strcpy(LogWriteName, ""); LogFileOpen = false; LogWriteOpen = false;
    logIt("Model found"); CHECK(card.count(today) == 1 && card[today].find("Model found") != std::string::npos && card.count("/help/FRONT.TXT") == 0 && strcmp(TextFileName, "FRONT.TXT") == 0 && !LogWriteOpen);
    // the viewer is on an old log: today's log still gets the line, the old one nothing
    strcpy(TextFileName, "01-10-26.LOG"); card["/log/01-10-26.LOG"] = "old";
    logIt("Model matched"); CHECK(card[today].find("Model matched") != std::string::npos && card["/log/01-10-26.LOG"] == "old");
    // nothing open: a write goes nowhere (and never into the viewer's file)
    LogWriteOpen = false; { char x[] = "stray"; WriteToLogFile(x, 5); } CHECK(card[today].find("stray") == std::string::npos && card["/log/01-10-26.LOG"] == "old");
    // a new day's name comes from the clock once the name is cleared
    strcpy(LogWriteName, ""); rtcDay = 14; MakeDatedLogName(nm); logIt("Next day"); CHECK(card.count(std::string("/log/") + nm) == 1 && card[std::string("/log/") + nm].find("Next day") != std::string::npos);
    rtcDay = 13; MakeDatedLogName(nm);
    // MakeTextFileName fills only an empty viewer name
    strcpy(TextFileName, "KEEP.LOG"); MakeTextFileName(); CHECK(strcmp(TextFileName, "KEEP.LOG") == 0);
    strcpy(TextFileName, ""); MakeTextFileName(); CHECK(std::string(TextFileName) == std::string(nm));
    // the card will not open the log: nothing is written, nothing breaks, the handle stays closed
    strcpy(LogWriteName, "NOROOM.LOG"); logIt("Lost"); CHECK(!LogWriteOpen && card.count("/log/NOROOM.LOG") == 0); strcpy(LogWriteName, "");
    // a deleted log is not the one OK opens next
    card["/log/01-10-26.LOG"] = "old"; strcpy(TheFilesList[0], "01-10-26.LOG"); values["FilesBox"] = 0; confirmAnswer = true;
    DeleteThisLogFile(); CHECK(card.count("/log/01-10-26.LOG") == 0 && strcmp(TextFileName, "") == 0 && selectors == 1);
    card["/log/02-10-26.LOG"] = "old"; strcpy(TheFilesList[0], "02-10-26.LOG"); confirmAnswer = false; DeleteThisLogFile(); CHECK(card.count("/log/02-10-26.LOG") == 1 && strcmp(TextFileName, "02-10-26.LOG") == 0);
    // (10 Nov 2026) a missed reply (65535) or a row the list does not hold: nothing is asked and nothing deleted
    confirmAnswer = true; strcpy(TextFileName, "kept.LOG");
    values["FilesBox"] = 65535; DeleteThisLogFile(); CHECK(card.count("/log/02-10-26.LOG") == 1 && strcmp(TextFileName, "kept.LOG") == 0);
    values["FilesBox"] = 1; DeleteThisLogFile(); CHECK(card.count("/log/02-10-26.LOG") == 1 && strcmp(TextFileName, "kept.LOG") == 0);
    values["FilesBox"] = 0;
    // ---------------------------------------------------------------- B21: a backup rename deletes the old file only after the new one is written
    card.clear(); cmds.clear(); FileError = false;
    strcpy(SingleModelFile, "newname"); CHECK(WriteBackup() && card.count("/mod/NEWNAME.MOD") == 1 && !FileError && !SingleModelFlag);
    strcpy(SingleModelFile, "VERYLONGNAME1"); CHECK(!WriteBackup() && card.size() == 1 && !FileError && countCmd("vis error,1") == 3);   // refused: too long for the card, said, nothing written
    strcpy(SingleModelFile, "NOROOM"); cmds.clear(); CHECK(!WriteBackup() && card.count("/mod/NOROOM.MOD") == 0 && countCmd("vis error,1") == 3);   // the card would not take it
    // RenameFile (B211, the eleventh review: THE FILE IS RENAMED ON THE CARD - it was read into this board's memory in place of the pilot's model, kept
    // there through the questions, written out under the new name and the old file removed): OLD.MOD renamed to NEW - the same bytes under the new
    // name, the old name gone, NO model read into memory and none written from it
    card.clear(); card["/mod/OLD.MOD"] = "the file's own bytes"; texts["filename"] = "OLD.MOD"; typedName = "new"; nameGiven = true; confirmAnswer = true; removes = 0; renames = 0; modelsSaved = 0; cmds.clear(); selectors = 0;
    RenameFile(); CHECK(card.count("/mod/NEW.MOD") == 1 && card["/mod/NEW.MOD"] == "the file's own bytes" && card.count("/mod/OLD.MOD") == 0 && card.size() == 1);
    CHECK(modelsSaved == 0 && renames == 1 && removes == 0 && !SingleModelFlag && !FileError && countCmd("vis error,1") == 0 && selectors == 1 && LastFileInView == 120);
    // (B211, the eighth review) the screen does not answer for the file's name: nothing is asked, nothing renamed or removed
    card.clear(); card["/mod/OLD.MOD"] = "model"; texts.erase("filename"); typedName = "new"; renames = 0; selectors = 0;
    RenameFile(); CHECK(card.size() == 1 && card.count("/mod/OLD.MOD") == 1 && renames == 0 && selectors == 0); texts["filename"] = "OLD.MOD";
    // a refused name (too long for the card): the old file stays, and the page says so
    card.clear(); card["/mod/OLD.MOD"] = "model"; typedName = "VERYLONGNAME1"; cmds.clear(); renames = 0;
    RenameFile(); CHECK(card.count("/mod/OLD.MOD") == 1 && card.size() == 1 && renames == 0 && countCmd("vis error,1") == 3 && !FileError);
    // (the twelfth review: no test held it) ... a refused name whose file EXISTS on the card (put there by a computer), "Overwrite ...?" answered Yes:
    // THAT file is not removed, nothing is renamed, and the page says so (the refusal stood in front of the rename only: the removal went ahead,
    // and its "done" let the rename through)
    // (a name too long WITH its ".MOD" stands in the models' folder; one with no ".MOD" in the card's root - AddPath: both are refused, and both files stay.
    //  The break-it round: this scene's first form put the file where no such name is looked for, and passed with the rule taken out)
    for (int which = 0; which < 2; ++which)
    {
        const char *name = which ? "VERYLONGNAME1" : "LONGERNAME.MOD", *path = which ? "/VERYLONGNAME1" : "/mod/LONGERNAME.MOD";
        card.clear(); card["/mod/OLD.MOD"] = "model"; card[path] = "another file"; typedName = name; confirmAnswer = true; cmds.clear(); renames = 0; removes = 0; lastBox.clear();
        RenameFile();
        CHECK(lastBox.find(std::string("Overwrite ") + name + "?") == 0);                    // (the scene is the one meant: the file was FOUND, and the overwrite agreed)
        CHECK(card.count("/mod/OLD.MOD") == 1 && card["/mod/OLD.MOD"] == "model" && card.count(path) == 1 && card[path] == "another file" && card.size() == 2 && renames == 0 && removes == 0 && countCmd("vis error,1") == 3);
    }
    card.clear(); card["/mod/OLD.MOD"] = "model";
    // the same name: nothing to do, nothing removed
    typedName = "OLD.MOD"; removes = 0; renames = 0; cmds.clear(); RenameFile(); CHECK(card.count("/mod/OLD.MOD") == 1 && removes == 0 && renames == 0 && countCmd("vis error,1") == 0);
    // (B211) a new name that differs only in its letters' case is the same file on the card: nothing to do - no question, nothing removed, nothing renamed
    card.clear(); card["/mod/Goblin.MOD"] = "model"; texts["filename"] = "Goblin.MOD"; typedName = "goblin"; removes = 0; renames = 0; boxes = 0;
    RenameFile(); CHECK(card.count("/mod/Goblin.MOD") == 1 && card.size() == 1 && removes == 0 && renames == 0 && boxes == 0);
    card.clear(); card["/mod/OLD.MOD"] = "model"; texts["filename"] = "OLD.MOD";
    // the new name exists and the overwrite is declined: both stay as they are
    card["/mod/NEW.MOD"] = "other"; typedName = "NEW"; confirmAnswer = false; renames = 0; removes = 0;
    RenameFile(); CHECK(card["/mod/NEW.MOD"] == "other" && card["/mod/OLD.MOD"] == "model" && renames == 0 && removes == 0 && lastBox.find("Overwrite NEW.MOD?") == 0);
    confirmAnswer = true; RenameFile(); CHECK(card["/mod/NEW.MOD"] == "model" && card.count("/mod/OLD.MOD") == 0 && card.size() == 1);   // agreed: written over, the old name gone
    // the card would not rename: the old file stays, and the page says so
    card.clear(); card["/mod/OLD.MOD"] = "model"; typedName = "NOROOM"; cmds.clear(); RenameFile(); CHECK(card.count("/mod/OLD.MOD") == 1 && card.count("/mod/NOROOM.MOD") == 0 && countCmd("vis error,1") == 3);
    // no name given: nothing changes
    nameGiven = false; renames = 0; RenameFile(); CHECK(card.count("/mod/OLD.MOD") == 1 && card.size() == 1 && renames == 0);
    printf("test_bugfixes C (logs and files): %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''

def build_and_run(name, defs, lifts, main, pre=''):
    prog = pre + COMMON + defs + ''.join(lift(rel, head) for rel, head in lifts) + main
    d = tempfile.mkdtemp(); cpp = os.path.join(d, name + '.cpp'); open(cpp, 'w').write(prog)
    r = subprocess.run(['clang++', '-std=c++14', '-Wall', '-Wno-unused-function', '-Wno-unused-variable', '-Wno-unused-but-set-variable', '-Wno-format', '-o', os.path.join(d, name), cpp], capture_output=True, text=True)
    if r.returncode:
        print('--- %s did not compile:\n%s' % (name, r.stderr[:6000])); return 1
    return subprocess.run([os.path.join(d, name)]).returncode

# ------------------------------------------------------------------------------------------------------------ the source text
def source_checks():
    n = f = 0
    def chk(ok, what):
        nonlocal n, f
        n += 1
        if not ok: f += 1; print('   FAIL (source):', what)
    m = src('src/main.cpp'); tr = src('include/transceiver.h'); lf = src('include/LogFiles.h'); lfd = src('include/LogFilesDisplay.h'); sd = src('include/SDcard.h'); mo = src('include/MenuOptions.h'); ci = src('include/ChooseImage.h')
    # B13: the ESC temperature is stored only after it has passed the check
    i = tr.find('case 24:'); seg = tr[i:i + 900]
    chk(0 < seg.find('if (!(t > -100.0f && t < 300.0f))') < seg.find('ESC_Temp = t;'), 'B13 the check comes before the store')
    chk('snprintf(ESC_Temperature, sizeof(ESC_Temperature)' in src('include/Telemetry.h') and 'sprintf(Max_Rotor_RPM,' not in src('include/Telemetry.h'), 'B13 bounded prints on the Data page')
    # B16 / B17: the calibration defaults only when a calibration starts, and nothing saved until Finish
    chk(m.count('SetDefaultValues(true)') == 1 and 'if (Calibrating)' in m and 'CurrentView == CALIBRATEVIEW)\n    {\n        UseMotorKill = false' not in m, 'B16 the calibration branch is taken only by a calibration')
    i = m.find('Look("Starting calibration")'); seg = m[i:m.find('CurrentMode = CALIBRATELIMITS', i)]
    chk('SaveTransmitterParameters' not in seg and 'SetDefaultValues(true)' in seg and 'ReduceLimits()' in seg, 'B17 nothing is saved when a calibration starts')
    i = m.find('if (CurrentView == CALIBRATEVIEW)\n            {\n                if (CurrentMode == CALIBRATELIMITS || CurrentMode == CENTRESTICKS)')
    chk(i > 0 and 'LoadAllParameters();' in m[i:i + 500] and 'CurrentMode = NORMAL;' in m[i:i + 500], 'B17 OK part way puts the card\'s values back')
    # B23: Model options' values go with Help, Model picture and Servos
    hw = m[m.index('FLASHMEM void HelpWordCame()'):]; hw = hw[:hw.index('\n}\n')]
    chk('if (CurrentView == RXSETUPVIEW1)' in hw and 0 < hw.find('if (!HelpNameFrom(helpName))\n            return;') < hw.find('ReadRXOptionsView();') < hw.find('snprintf(TextIn, 40, "HelpView:%s", helpName);') < hw.find('SendHelp();')
        and 'if (CurrentView == RXSETUPVIEW1)\n                RXOptionsViewStart();' in m and 'HelpWordCame();\n            ClearText();' in m,
        'B23 Help from Model options reads first and redraws after (B211: the help\'s name taken before the page is read - the boxes\' answers took it out of TextIn, and nothing opened)')
    chk('ReadRXOptionsView();\n        SaveOneModel(ModelNumber);' in ci and 'ReadRXOptionsView();\n        SaveOneModel(ModelNumber);' in mo, 'B23 Model picture and Servos read the page first')
    chk(mo.count('FLASHMEM void ReadRXOptionsView()') == 1 and 'void RXOptionsViewEnd()\n{' in mo and 'ReadRXOptionsView();\n    SendValue(Progress, 100);' in mo, 'B23 RXOptionsViewEnd reads through ReadRXOptionsView')
    # B26
    chk('#define LOSTCONTACTTHRESHOLD 100 ' in src('include/BuddyWireless.h'), 'B26 the buddy threshold is 100')
    # B36 / B04 on a load
    chk('Drate1 < 10' not in sd and 'Drate2 < 10' not in sd and 'Drate3 < 10' not in sd and sd.count('> 200)\n        Drate') == 3, 'B36 rates 0-9 % survive a load')
    chk('if (MotorChannelZero > 180)\n        MotorChannelZero = 0;' in sd, 'B04 a wrapped motor-off value loads as the low end')
    # B56: no write through the viewer's handle anywhere; Close_TX_Down closes the logger's
    chk('LogFileNumber.write' not in lf and 'LogFileNumber.write' not in m and 'if (!LogWriteOpen)\n        return;' in lf, 'B56 the logger writes only through its own handle')
    chk('CloseLogWriteFile();\n        strcpy(LogWriteName, "");' in m and 'strcpy(LogWriteName, ""); // B56' in m, 'B56 the power-off and a new connection use the logger\'s name')
    chk('if (InStrng((char *)".TXT", TextFileName))\n                strcpy(TextFileName, "");' in m, 'B56 the help text is let go of on the way back')
    # B57
    chk(lfd.count('MAXSEEKPOSITIONS - 1') >= 3, 'B57 the log viewer stops at the end of its table')
    # B95
    chk('if (BindingEnabled)\n        s |= 64;' in src('include/FlightGuard.h'), 'B95 status bit 64')
    chk('!ButtonUpSinceBoot && (millis() >= 2000)' in m and '(millis() > POWERONOFFDELAY2) && ButtonUpSinceBoot' in m, 'B95 the hold from switch-on')
    chk('if (VolumeRestoreAt && (int32_t)(millis() - VolumeRestoreAt) >= 0)\n        {' in m and 'VolumeRestoreAt = 0;\n            SetAudioVolume(AudioVolume);' in m, 'B95 the volume comes back in the once-a-second chores (as the test\'s copy has it)')
    # B01
    chk('if (digitalRead(BUTTON_SENSE_PIN) || CheckingPowerButton)' not in m and 'if (digitalRead(BUTTON_SENSE_PIN) && !PowerOffTimer && !PowerWarningVisible)' in m, 'B01 a release reaches the cancel branch')
    # B212: a spark is not a press
    chk('!digitalRead(BUTTON_SENSE_PIN)) && (millis() > POWERONOFFDELAY2)' not in m and 'if (SteadilyDown && (millis() > POWERONOFFDELAY2) && ButtonUpSinceBoot)' in m, 'B212 a press is the button steadily down, not one low reading')
    chk(re.search(r'const bool SteadilyDown = PowerButtonSteadilyDown\(\);[^\n]*\n\s*\n?\s*if \(CheckingPowerButton\)', m) is not None, 'B212 the button is looked at before every return of CheckPowerOffButton')
    chk(m.count('PowerButtonSteadilyDown()') == 2 and STEADY_LINE.split()[-1] == '50', 'B212 one place looks at the steady press; 50 ms')
    # B02
    chk('if (LedWasGreen)\n            return; // B02' in src('include/RF_RotorFlight.h'), 'B02 the Rotorflight menu touch is ignored in flight')
    # B05 / B06
    chk('ScreenData[MIXOUTPUT] = Mixes[MixNumber][M_MIX_OUTPUTS];' in mo and 'ScreenData[MIXOUTPUT] = Mixes[MixNumber][M_MIX_INPUTS]' not in mo, 'B05 the output flag typo')
    i = m.find('New load of mix window'); chk('ReceiveLotsofData' not in m[i:i + 300], 'B05 no read-back when the page opens')
    i = m.find('void SetDefaultValues(bool Calibrating)'); seg = m[i:i + 9000]
    chk('RotorFlight_V = 0;' in seg and 'LinkRatesToBanks = false;' in seg, 'B06 defaults clear the Rotorflight flag and the linked rates')
    # B18, B30, B37, B38, B11, B31
    chk('v = GetValue(cb0); if (v <= 3) Buddy_Low_Position = v;' in mo, 'B18 a buddy list left at 255 keeps the old value')
    chk('Push every top switch fully AWAY' in m, 'B30 the calibration asks for the top switches pushed away')
    chk('ReadSpeedsScreen(PreviousBank - 1, true);' in src('include/Switches.h') and 'GetText(change, chgs, sizeof(chgs));' in m, 'B37 the servo speed edits are fetched from the page on a bank switch')
    chk('SticksMode = wanted;\n    ResetAllTrims(); // B38' in mo and 'if (wanted == SticksMode)\n        return false;' in mo, 'B38 a stick mode change rebuilds the trim lever map (3 Dec 2026: in TakeSticksMode, with the pins)')
    chk('if (SlaveChannel < 0 || SlaveChannel >= CHANNELSUSED) break;' in src('include/Mixes.h'), 'B11 the mixer guard')
    chk('SourceOfOutput((uint8_t)ch0)' in src('include/RF_Adjust.h') and 'SourceOfOutput(i) > 3' in m, 'B31 the other users of the routing map read it the same way round')
    # B10: the per-bank rate choice is an index: 0-3 everywhere it is read
    chk('DualRateRate[Bank - 1] >= 1 && DualRateRate[Bank - 1] <= 3' in src('include/Switches.h') and 'ScreenData[11] <= 3 ? ScreenData[11] : 0' in src('include/DualRates.h') and 'if (DualRateRate[i] > 3)\n            DualRateRate[i] = 0;' in sd, 'B10 the rate choice is 0-3 wherever it is read')
    # B27: a countdown of no minutes counts up
    chk('const bool CountingDown = TimerDownwards && TimerStartTime > 0;' in src('include/Motor_sign.h') and src('include/Motor_sign.h').count('if (TimerDownwards)') == 0, 'B27 the countdown with no minutes counts up')
    # the screen's side of B95 (the sister repo, when it is where the release script expects it)
    scr = os.path.join(os.path.dirname(ROOT), 'ESP32-board2', 'board4', 'nextion-emulator')
    if os.path.isdir(scr):
        ts = open(os.path.join(scr, 'lib', 'LdrcUpdate', 'TxState.h')).read(); fl = open(os.path.join(scr, 'lib', 'LdrcFlight', 'LdrcFlight.cpp')).read()
        chk('TX_BINDING = 64' in ts and 'binding = (bits & TX_BINDING) != 0;' in ts, 'B95 the screen reads bit 64')
        chk('if (src.binding()) return "BINDING ENABLED";' in fl, 'B95 every defined front screen says BINDING ENABLED')
    # B157/B158 (30-31 Oct 2026): the comms-gap statistics keep to drop-outs of a link that was UP and SURVIVED
    tr = src('include/transceiver.h'); mc = src('src/main.cpp')
    chk('GapStartedUnlinked = !LedWasGreen;' in tr and 'if (GapStartedUnlinked)' in tr, 'B157 a gap that began with no link up is not counted')
    chk('ClearMostParameters();\n    // B158' in mc and '    GapStart = 0;\n    ThisGap = 0;\n    LedWasRed = true;' in mc, 'B158 a gap that becomes a lost link is dropped at RedLedOn, never closed by the next model')
    # B160 (31 Oct 2026): the Help button's word read in two parts opened today's log (the name was taken from a fixed place)
    nx = src('include/Nextion.h'); hp = src('include/Help.h')
    chk('bool HelpNameFrom(char *name)' in nx and 'strstr(TextIn, "HelpView")' in nx and 'if (!HelpNameFrom(name))' in hp and 'CurrentView = SavedCurrentView;' in hp, 'B160 the help name is read from after the word wherever it sits, completed if cut, and without one nothing opens')
    chk('TextIn[i + 9]' not in hp and 'TextIn[j] = 0;' in nx and '(micros() - quiet) < 200' in nx, 'B160 SendHelp reads no fixed place; GetTextIn zero-ends the text and waits 200 us for a word to finish')
    # B161 (31 Oct 2026): announcements are no longer muted while the Models page shows (a rule from the original Nextion)
    ut = src('include/Utilities.h')
    chk('CurrentView == MODELSVIEW && id != CLICKONE' not in ut and 'snprintf(cmd, sizeof(cmd), "play 0,%u,0", id)' in ut, 'B161 PlaySound plays on every page, the Models page included')
    # B162 (31 Oct 2026): the screen's codes and words carry no terminator - a press glued to a get's reply is split from it, a press during a send is kept, a help text that will not open says so
    chk("if (expected == 'q' && TextIn[0] != 'p' && k >= 9 && TextIn[k - 8] == 'q' && GluedNumberOk((const uint8_t *)TextIn + k - 8))" in nx and 'memmove(TextIn, TextIn + k - 8, 8);' in nx
        and 'return IsMarkKind(v) || v < 0x00100000UL;' in nx, 'B162 the reply collector splits a glued press from a value reply (B211: not out of a text reply come late, and only a number a box can hold)')
    chk('void GetReturnCode(char *tbox)\n{\n    CRUMB(CRUMB_RETURNCODE);' in nx and 'StashPendingEventBytes();\n}' in nx and "first == 'p' || (first == 'q' && n == 5)" in nx, 'B162 GetReturnCode keeps a press instead of draining it; a late reply is debris')
    ld = src('include/LogFilesDisplay.h')
    chk('Help text not on the card: ' in ld and 'WrapCopyRefused = true;' in ld and 'DelayWithDog(20);\n        ViewingWrappedCopy = MakeWrappedCopy();' in ld, 'B162 a help text that will not open says so (not "No log yet today"), after one more try')
    # B163 (31 Oct 2026): today's log, when a frame asks for it, records which frame from which page as its own last line; a code 18 on the Models page is ignored
    lf = src('include/LogFiles.h')
    chk('FLASHMEM void NoteLogOpener(const char *what)' in lf and 'TextInWasStashed ? "set aside" : "read"' in lf and 'LogText(line, strlen(line), true);' in lf, 'B163 the log says which frame opened it')
    chk('if (!TextFileName[0])\n        NoteLogOpener("opened");' in ld and 'if (CurrentView == MODELSVIEW)\n    {   // B163' in ld and 'NoteLogOpener("code 18 ignored");' in ld, 'B163 today\'s log notes its opener; a log-view code on the Models page is ignored')
    chk('TextInWasStashed = true; // (B163)' in nx and 'TextInWasStashed = false;' in nx, 'B163 GetButtonPress says whether the frame was set aside or read')
    chk('(uint8_t)TextIn[0] == 0x92 && CurrentView == RXSETUPVIEW)\n        return; // B164' in lf, 'B164 the Log button of Model setup is not noted in the log; anything else that opens today\'s log still is')
    # B165 (1 Nov 2026): the governor's global page reads its save back like every other Rotorflight page; the Basics page reads the features it wrote back too
    gg = src('include/RF_Governor_Global.h'); vf = src('include/RF_Verify.h'); ba = src('include/RF_Basics.h')
    chk(gg.count('RfVerifyArm(VK_GOV_CFG, GovCfgAskValues)') == 2 and 'if (RfVerifyPending())' in gg and 'AllGlobalConfigBytesReceived() && !RfVerifyPending()' in gg, 'B165 the governor global save and the kept copy are read back; a save during a read-back is refused; a differing set waits for the window')
    chk('case VK_GOV_CFG: return 24;' in vf and 'GovWritePayload[18 + i]' in vf and 'if (RfVerifyEnd(VK_GOV_CFG)) return;' in tr and 'RF_VERIFY_GOVCFG_WAIT_MS' in vf, 'B165 RF_Verify knows the 24 global bytes, their window and their window end')
    chk('case BAS_VERIFY_FEAT:' in ba and 'm != BasFeatWant' in ba and ba.count('BasVerifyDone();') == 2, 'B165 the Basics page reads the features mask back after the restart when it wrote one')
    # B167 (1 Nov 2026): "Model matched" then "Connected", said once - the connection's flag goes up before the pause
    # that keeps the packets going (SuccessfulPacket re-entered GreenLedOn, cut "Connected" and left a click for the message)
    mc = src('src/main.cpp')
    a = mc.find('LedWasGreen = true;\n        const uint8_t mm = Connect_MMmsg;')
    # (4 Dec 2026: the two announcements and the pause are AnnounceConnection's, above GreenLedOn - dev/test_connectedsay runs them; here: the order still stands)
    ac0 = mc.find('FLASHMEM __attribute__((noinline)) static void AnnounceConnection(uint8_t mm)')
    ac1 = mc.find('PlaySound(mm);', ac0)
    ac2 = mc.find('DelayWithDog(1700);', ac0)
    ac3 = mc.find('PlaySound(CONNECTEDMSG);\n}', ac0)
    ac4 = mc.find('AnnounceConnection(mm);', a)
    chk(0 < ac0 < ac1 < ac2 < ac3 < a < ac4 and 'PlaySound(Connect_MMmsg)' not in mc, 'B167 GreenLedOn raises LedWasGreen first, takes the model message once, says it, waits for it, then says Connected')
    # B168 (2 Nov 2026): the gaps the statistics leave out (safety on / receiver saving) are counted and said on the Gaps page;
    # ZeroGapStats clears the columns, the shortest and that line with the rest
    tl = src('include/Telemetry.h')
    chk('++GapsNotCountedSafety;' in tr and '++GapsNotCountedSaving;' in tr, 'B168 the two kinds of excluded gap are counted')
    chk('SendText((char *)"t26", line);' in tl and 'Not counted: %lu (safety on), %lu (receiver saving)' in tl and 'strcpy(line, " ");' in tl, 'B168 the Gaps page says how many were not counted, and why; nothing when none')
    chk('    GapsNotCountedSafety = 0;\n    GapsNotCountedSaving = 0;\n    for (int i = 0; i < 11; ++i)\n    {\n        GapSets[i] = 0;\n        GapPercentages[i] = 0;\n    }\n}' in mc and 'GapShortest = 1000; // B168' in mc, 'B168 ZeroGapStats clears the columns, the shortest and the not-counted line with the rest')
    if os.path.isdir(scr):
        p38 = open(os.path.join(scr, 'sd', 'hmi', 'pages', '38.json')).read()
        chk('"n":"t26"' in p38 and '"g":"g"' in p38.split('"n":"t26"')[1][:200], 'B168 the Gaps page has its "Not counted" line, kept across page loads')
    # B169 (2 Nov 2026): two quick taps on a backup file say when it was written; the Teensy's clock follows the clock chip, so the card dates its files
    mo = src('include/MenuOptions.h'); ut = src('include/Utilities.h')
    chk('static void BackupFileTapped(uint32_t at)' in mo and 'GetSysValue(SCREEN_X)' in mo and '(at - lastTapMs) < 1000' in mo and 'f.getModifyTime(dt)' in mo and 'MsgBox(pModelsView, msg);' in mo, 'B169 two taps on the same backup file within a second, told from the left list by where the finger lifted, open the date box')
    chk('    if (CurrentView == MODELSVIEW)\n        BackupFileTapped(at);' in mo and 'const uint32_t at = millis();' in mo, 'B169 only on the Models page; B171 the tap\'s time is when its code arrived')
    # B171 (2 Nov 2026): tch2 is a SYSTEM variable - "get tch2", not "get tch2.val" (which named a component the screen has not got, answered 0: no tap ever counted)
    nx = src('include/Nextion.h')
    chk('uint32_t GetSysValue(const char *name)' in nx and 'static uint32_t GetNumberReply(const char *CB, bool ofPage = true)' in nx and nx.count('return GetNumberReply(CB);') == 1 and nx.count('return GetNumberReply(CB, false);') == 1 and 'GetValue((char *)SCREEN_' not in mo, 'B171 a system variable is asked for by its bare name through GetSysValue (B211: as no page\'s box - GetNumberReply(CB, false)); nothing asks GetValue for one')
    chk('tap the file|\nso it is highlighted, then tap it again at once.|' in open(os.path.join(ROOT, 'Help files for SD', 'MODELS.TXT'), encoding='utf-8', errors='replace').read(), 'B171 the Models help says the second tap is on the highlighted band (the list is a wheel)')
    _help = lambda n: open(os.path.join(ROOT, 'Help files for SD', n), encoding='utf-8', errors='replace').read()
    chk('In Mode 2, do not use it' not in _help('TRIMS.TXT') and 'pass its limit (117)' in _help('TRIMS.TXT'), 'B211 the Trims help: "Move to subtrim" is right in Mode 2 since B09 (the caution described that fault), and the help says what happens at the limit')
    chk('The most is 117 either way.' in _help('SUBTRIM.TXT') and 'Check for update' in _help('SUBTRIM.TXT'), 'B211 the Subtrim help says the most a subtrim may be, and what the title\'s "run Check for update first" means')
    # B172 (2 Nov 2026): every way the front page comes up by itself is logged with the page it left; a restart by the watchdog or a fault is logged at the next start
    fg = src('include/FlightGuard.h'); lf = src('include/LogFiles.h'); ms = src('include/Motor_sign.h')
    chk('void LogFrontPageReason(const char *why, const char *brief, const char *more)' in lf and 'Front page by itself: %s (it was on page %u) B172' in lf, 'B172 the front-page-by-itself log line names the way and the page')
    chk(mc.count('LogFrontPageReason(') == 5 and 'LogFrontPageReason("the box \'The motor switch is ON\' is over", "motor box is over")' in mc and 'LogFrontPageReason("the screen showed the front page under another page\'s work, or has not got that page", "screen showed it")' in mc and 'LogFrontPageReason("the model connected", "model connected")' in mc and 'the screen restarted (rst=%d: %s)' in mc and 'LogFrontPageReason(line, "screen restart", kept)' in mc and 'LogFrontPageReason("the power button was pressed while connected", "power button")' in mc and 'LogFrontPageReason("the motor switch went on", "motor switch on")' in ms, 'B172 the six ways are logged: connected, screen restart, power button, motor switch, the motor box over, the front page under another page\'s work (B211)')
    chk('void LogRestartCause()' in fg and '(LastResetCause & 0x80) != 0' in fg and 'LastOffReason == OFF_NONE' in fg and 'LogRestartCause();' in mc and 'RightNow > 8000' in mc, 'B172 a watchdog or fault restart is logged at the next start with the breadcrumb, once the clock has been read')
    # B173 (2 Nov 2026): every start is logged with its cause - a power-on with nothing having switched it off is named as the power itself going
    # B175 (3 Nov 2026): the band scan tells the screen (status bit 128) so its own WiFi and Bluetooth are off while it counts; the counting waits for them
    chk('    if (CurrentMode == SCANWAVEBAND)\n        s |= 128;' in fg and 'TellScreen(true);     // B175' in tr and 'DelayWithDog(1500);   // ... and the counting starts once they have' in tr and 'TellScreen(true); // B175: the scan is over' in tr, 'B175 the scan says so in the status word, waits for the radios, and frees them at the end')
    # B174 (2 Nov 2026): a free model slot shows no picture - ReadOneModel's free-slot branch resets the picture's name with the model's
    chk('        strcpy(ModelName, "Not in use");\n        strcpy(ModelImageFileName, "Noimage");' in src('include/SDcard.h'), 'B174 a slot never written presents no picture, not the last model\'s')
    chk('"Started: %s (rst=0x%lX off=%u); before it: page %lu, crumb %u, %lu s after that start B173"' in fg and 'the power itself went' in fg and 'a restart into new firmware' in fg and 'return;' not in lift('include/FlightGuard.h', 'FLASHMEM void LogRestartCause()'), 'B173 every start writes one line naming the reset and what had switched it off')
    chk('Teensy3Clock.set(chip);' in ut and 'if (tm.Year >= 54)' in ut, 'B169 the Teensy clock follows a set clock chip, so the card dates its files')
    # B170 (2 Nov 2026): a model changed since its last backup shows in orange on the Models page - the content CRC and the mark
    sdc = src('include/SDcard.h'); mo = src('include/MenuOptions.h'); mc = src('src/main.cpp'); me = src('include/ModelExchange.h')
    chk('static void ModelCrcByte(uint8_t b)' in sdc and sdc.count('if (ModelCrcOn && !DoingCheckSm)') == 4 and 'ModelCrcAcc = 0xFFFFFFFF;\n    ModelCrcOn = true;' in sdc, 'B170 every byte of the checked sequence goes into the content CRC as it is written')
    chk('mk[1] = TX_EXT_MAGIC9;' in sdc and 'SDUpdate8BITS(end + i, mk[i]);' in sdc and 'SDRead8BITS(q + 1) == TX_EXT_MAGIC9' in sdc and 'ModelCrcFold(CurveStore[b][c], CURVE_STORE_MAX);' in sdc, 'B170 the mark is written after everything else and read back; the extension\'s content is folded in one canonical form')
    chk('wrote = WriteBackup();' in mc and 'MarkBackedUp = true;\n                SaveOneModel(ModelNumber);\n                MarkBackedUp = false;' in mc and 'MarkBackedUp = true; // B170: restored' in mc and 'MarkBackedUp = true; // B170: received' in me, 'B170 a backup, a restore and a received model set the mark')
    chk('if (ModelBackupCrc != 0 && ModelBackupCrc != ModelContentCrc)\n            strcat(buf, mark);' in mo and '(char)0x7F' in mo, 'B170 the Models list begins a changed model\'s name with DEL: the screen draws it in orange')
    # (10 Nov 2026, the code review) no file list is indexed by a raw screen reply: GetValue gives 65535 on a miss, the list has 150 rows
    import glob
    raw = [os.path.relpath(h, TC) for h in glob.glob(os.path.join(TC, 'include', '*.h')) + [os.path.join(TC, 'src', 'main.cpp')]
           if re.search(r'TheFilesList\[\s*GetValue\(', open(h, encoding='utf-8', errors='replace').read())
           or re.search(r'FileNumberInView\s*=\s*GetValue\(\(char \*\)"MMems"\)', open(h, encoding='utf-8', errors='replace').read())]
    chk(not raw, 'no TheFilesList[GetValue(...)] left (%s)' % ', '.join(raw))
    nx = src('include/Nextion.h')
    chk('FLASHMEM int ChosenFileRow(const char *box)' in nx and 'if (row >= ExportedFileCounter ||' in nx, 'ChosenFileRow refuses a row the list does not hold')
    chk(src('include/SDFiles.h').count('ChosenFileRow(FileBox)') == 1 and src('include/LogFilesList.h').count('ChosenFileRow(FileBox)') == 1 and 'ChosenFileRow("MMems")' in src('include/ChooseImage.h'), 'the three file-list choosers ask ChosenFileRow')
    # (10 Nov 2026, the code review, second batch)
    lf = src('include/LogFiles.h'); me = src('include/ModelExchange.h'); mo = src('include/MenuOptions.h'); te = src('include/Telemetry.h'); mc = src('src/main.cpp')
    chk(lf.count('char buf[64] = " ";') == 2 and 'snprintf(buf, sizeof(buf), "%s%s", TheText, ModelName);' in lf and 'char buf[40] = " ";\n    strcpy(buf, TheText);' not in lf, 'the connection log lines hold a 39-character name')
    chk(me.count('if (LedWasGreen) // (10 Nov 2026, the code review) the exchange takes the radio') == 2, 'no model is sent or received with a model connected')
    chk('const uint32_t Named = ModelNumber;' in mo and 'ModelNumber = Named;' in mo and 'ModelNumber = GetValue(MMems) + 1;' not in mo, 'Delete model erases the model its question named, never model 1 on a missed reply')
    chk('bool rxLow = (ModelMatched && Connected) ? CheckRXVolts() : false;' in te, 'the model battery is checked while the transmitter battery is low')
    chk('if (!NextionTextMissed && typed[0])' in mc and 'GetText(NewName, ModelName, sizeof(ModelName));' not in mc, 'a missed rename reply keeps the name')
    chk(mc.count('j < (int)sizeof(SingleModelFile) - 1') == 2 and 'j < (int)sizeof(SingleModelFile) - 1' in src('include/SDFiles.h'), 'the screen\'s file names are copied within SingleModelFile')
    chk('VersionMismatch = false;' in mc and 'ShowMismatchMsg();\n}' not in src('include/Utilities.h').split('void WarnUserOfVersionsMismatch()')[1][:400], 'the versions box once, never from the ack parser')
    # (11 Nov 2026, Malcolm) the restart in flight and the buddy box's motor switch: the hooks that the two host tests cannot reach
    mc = src('src/main.cpp'); ms = src('include/Motor_sign.h'); fg = src('include/FlightGuard.h'); bw = src('include/BuddyWireless.h')
    su = mc[mc.index('FLASHMEM void setup()'):]
    chk(su.index('CheckTheClock();') < su.index('FlightRestartCheck();') < su.index('EnsureMotorIsOff();'), 'the restart in flight is known before the start-up motor check')
    chk(su.index('FlightRestartArm();') < su.index('    RedLedOn();'), 'the arming and the motor are set before the first packet')
    chk('    if (FlightRestart)\n        return; // (11 Nov 2026) a restart in flight' in mc, 'EnsureMotorIsOff stands aside after a restart in flight')
    chk('if (LedWasRed && !BuddyPupilOnWireless && !FlightRestart)' in ms, 'the motor switch found on before a connection is not refused after a restart in flight')
    chk('if (!fresh || !SafetyIsOff() || FlightRestart)' in ms and 'FlightRestart = false; // (11 Nov 2026) the pilot has put the safety on' in ms, 'no Safety-off warning after a restart in flight; the safety on ends it')
    chk('ClockMessagePending = (ClockRecovered || ClockDead) && !FlightRestart;' in mc and '    if (FlightRestart)\n        CentreNotePending = false;' in mc, 'no start-up box after a restart in flight')
    chk('FlightStampTick();' in mc and 'bool FlightRestart = false;' in fg, 'the stamp is kept every second round')
    chk(bw.count('if (BuddyMotorIsOurs() && !MotorEnabled)') == 2 and 'if (BuddyHasAllSwitches)\n            SendBuffer[MotorChannel] = IntoHigherRes(MotorChannelZero);' in mc, 'whoever flies the motor channel, their motor switch stops it')
    chk('ClockHalted = RTC.chipPresent();' in ut and ut.index('ClockHalted = RTC.chipPresent();') < ut.index('    ClockDead = true;') and 'else if (ClockHalted) snprintf(dead' in mc and 'Please try a new one.' in mc and 'if (ClockDead)\n    {\n        if (ClockHalted)\n            ClockRam(FLIGHT_STAMP_REG, z, 6, true);' in fg, '15 Dec 2026 a clock that answers but stands still: the box asks for a new coin cell; no restart in flight is read from a clock with no time, and the stamp it cannot judge is cleared')
    chk_ = lift('include/FlightGuard.h', 'FLASHMEM void FlightRestartCheck()')
    chk('b[0] != FLIGHT_STAMP_MAGIC && b[0] != FLIGHT_STAMP_MAGIC_HELD' in chk_ and 'if (b[0] == FLIGHT_STAMP_MAGIC_HELD && (LastResetCause == 0 || (LastResetCause & 1) != 0))\n        return;' in chk_
        and chk_.index('ClockRam(FLIGHT_STAMP_REG, z, 6, true); // one look at each stamp') < chk_.index('if (LastOffReason != OFF_NONE)') < chk_.index('FLIGHT_STAMP_MAGIC_HELD && (LastResetCause') < chk_.index('FlightRestart = true;')
        and '#define FLIGHT_STAMP_MAGIC 0xF5' in fg and '#define FLIGHT_STAMP_MAGIC_HELD 0xF6' in fg,
        '15 Dec 2026 the stamp of a power-on that found the clock stopped has its own mark, and counts only at a start that is no power-on')
    tick = lift('include/FlightGuard.h', 'FLASHMEM void FlightStampTick()')
    chk('if (ClockDead && !ClockHalted)\n        return;' in tick and 'if (!RTC.read(chip))\n            return;' in tick and 'const uint32_t now = (uint32_t)makeTime(chip);' in tick and 'Teensy3Clock' not in tick
        and tick.index('if (!RTC.read(chip))') < tick.index('if (FlightChipLooked && gone > 5000)') < tick.index('const bool counts = fwd && went >= 1 && went >= whole && went <= whole + 1;') < tick.index('if (!counts)') < tick.index('if (now < 1704067200UL)') < tick.index('ClockRam(FLIGHT_STAMP_REG, b, 6, true)')
        and '(uint8_t)(ClockHalted ? FLIGHT_STAMP_MAGIC_HELD : FLIGHT_STAMP_MAGIC), (uint8_t)now,' in tick and 'RTC.read(tm)' not in tick,
        '15 Dec 2026 the flight stamp carries the clock chip\'s own seconds (not the Teensy\'s clock), a chip stopped at power-on is stamped once it has a time, a silent one is left alone')
    print('test_bugfixes source checks: %d checks, %d failures' % (n, f))
    return 1 if f else 0

rc = 0
rc |= build_and_run('flight', A_DEFS, A_LIFT, A_MAIN)
rc |= build_and_run('power', B_DEFS, B_LIFT, B_MAIN)
rc |= build_and_run('files', C_DEFS, C_LIFT, C_MAIN, pre='#define OWN_SAVE_ONE_MODEL\n')
rc |= source_checks()
sys.exit(rc)
