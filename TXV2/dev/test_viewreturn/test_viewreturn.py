#!/usr/bin/env python3
"""Host test of B216 (Malcolm, 13 Dec 2026): "many OKs return to just one screen even if invoked from elsewhere ... make all (or as many as
possible) OKs return to the screen that called them"; "I suggest OK behaves like 'return' in C. Always to the caller. Maybe our return address
needs pushing onto a stack."

include/ViewReturn.h keeps the page that opened a page on a small stack (ViewCallPush), and the page's OK goes back there (ViewReturnFrom,
ViewReturnTo); the front page empties the stack. The first pages: the picture chooser, Batteries, Servo types, Model options, Model IDs,
Models, Buddy, Pong, GPS, the ID check report.

LIFTED AND RUN ON THE MAC, over stand-ins that write down every call in its order: ALL of ViewReturn.h; ChooseImage.h StartChooseImage,
EndChooseImage; MenuOptions.h GotoModelsView, GotoModelsViewAsked, ModelViewEnd, SaveSwitches, StartTXSetupView, StartBuddyView, EndBuddyView,
RXOptionsViewStart, RXOptionsViewEnd, StartServosTypeView, EndServoTypeView; Model_IDs.h CheckAllModelIds, StartModelIDView, EndModelIDView;
ZPong.h StartPong; main.cpp GotoGPSView and the two words' own lines out of ButtonWasPressed ("MainSetup", "DataEnd").
 1. the stack: on, off, full (the oldest goes), emptied, an opener that is not listed, an opener already there, something that is not the page's;
 2. the front page empties it;
 3. every changed OK, opened from each page that can open it: it ends on that page - and EVERYTHING THE OK DID BEFORE IS STILL DONE, IN ITS
    ORDER: the calls written down are those of the same OK with nobody to go back to, with the way back in the front page's place;
 4. every changed OK with nobody to go back to: its calls are, word for word, what the code before B216 did (OLD, below - written down from
    the commit before this work; `--old <that commit's TransmitterCode>` lifts the old routines and compares again);
 5. the sources.
   python3 dev/test_viewreturn/test_viewreturn.py [--old <TransmitterCode folder of the commit before>] [--show]"""
import os, re, subprocess, sys, tempfile
sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TC = os.path.join(ROOT, 'TransmitterCode')
ARGS = sys.argv[1:]
OLD_TC = ARGS[ARGS.index('--old') + 1] if '--old' in ARGS else None
SHOW = '--show' in ARGS

def release(t):
    """The text as a RELEASE compiles it: the test builds' lines (#ifdef ELRS_TEST ... [#else ...] #endif) taken out."""
    out, state = [], []
    for l in t.split('\n'):
        s = l.strip()
        if s.startswith('#ifdef ELRS_TEST'): state.append('test'); continue
        if s.startswith('#else') and state: state[-1] = 'rel'; continue
        if s.startswith('#endif') and state: state.pop(); continue
        if not (state and state[-1] == 'test'): out.append(l)
    return '\n'.join(out)
def src(tc, rel): return release(open(os.path.join(tc, rel), encoding='utf-8', errors='replace').read())
def lift(text, pattern, what=None):
    m = re.search(pattern, text)
    if not m: raise SystemExit('FAIL: cannot lift ' + (what or pattern))
    i = m.start(); j = text.index('{', m.end() - 1); d = 0
    for k in range(j, len(text)):
        if text[k] == '{': d += 1
        elif text[k] == '}':
            d -= 1
            if d == 0: return text[i:k + 1].lstrip('\n') + '\n'
    raise SystemExit('unbalanced: ' + pattern)
def fn(text, ret, name): return lift(text, r'\n(?:FLASHMEM\s+)?' + ret + r'\s+' + name + r'\([^)]*\)[^{;]*\{', name)
def between(text, a, b, what):
    i = text.find(a)
    j = text.find(b, i + 1) if i >= 0 else -1
    if i < 0 or j < 0: raise SystemExit('FAIL: cannot lift ' + what)
    return text[i:j]
DEFS = src(TC, 'include/1Definitions.h')
def define(n):
    m = re.search(r'^#define %s[ \t]+\S+' % n, DEFS, re.M)
    if not m: raise SystemExit('no #define ' + n)
    return m.group(0) + '\n'
VIEWS = ('FRONTVIEW', 'MODELSVIEW', 'CALIBRATEVIEW', 'TXSETUPVIEW', 'DATAVIEW', 'SWITCHES_VIEW', 'HELP_VIEW', 'BUDDYVIEW', 'RXSETUPVIEW1', 'GPSVIEW',
         'RXSETUPVIEW', 'RENAMEMODELVIEW', 'PONGVIEW', 'IDCHECKVIEW', 'SERVOTYPESVIEW', 'CHOOSEIMAGEVIEW', 'MODELIDVIEW',
         'ROTORFLIGHTVIEW', 'LOGVIEW', 'LOGFILESLISTVIEW', 'MSP_ENABLE_TELEMETRY',   # (the second batch's routines of ViewReturn.h: dev/test_viewreturn/test_viewreturn_rf.py runs them)
         'NORMAL', 'CALIBRATELIMITS', 'CENTRESTICKS', 'LISTENMODE', 'PONGMODE', 'SERVO_FREQUENCIES', 'SERVO_PULSE_WIDTHS', 'MAXMODELNUMBER', 'MAXBUFFERSIZE')

VR = src(TC, 'include/ViewReturn.h')
VR_BODY = between(VR, '#define VIEW_CALL_DEPTH', '\n#endif', 'ViewReturn.h')

def pieces(tc):
    """The routines of one tree (this one, or the commit before)."""
    menu, ids, img, pong, main = (src(tc, p) for p in ('include/MenuOptions.h', 'include/Model_IDs.h', 'include/ChooseImage.h', 'include/ZPong.h', 'src/main.cpp'))
    out = [fn(menu, 'void', 'StartTXSetupView'), fn(menu, 'void', 'GotoModelsView'), fn(menu, 'void', 'RXOptionsViewStart'), 'static void VR_FORWARD();\n']
    out += ['__VIEWRETURN__']   # (ViewReturn.h itself, behind the three routines it draws a page with)
    out += [fn(menu, 'void', n) for n in ('GotoModelsViewAsked', 'ModelViewEnd', 'SaveSwitches', 'StartBuddyView', 'EndBuddyView', 'RXOptionsViewEnd', 'StartServosTypeView', 'EndServoTypeView')]
    out += [fn(ids, 'void', n) for n in ('CheckAllModelIds', 'StartModelIDView', 'EndModelIDView')]
    out += [fn(img, 'void', n) for n in ('StartChooseImage', 'EndChooseImage')]
    out += [fn(pong, 'void', 'StartPong'), fn(main, 'void', 'GotoGPSView')]
    out += ['static void WordMainSetup()\n{\n    char SetupView[] = "MainSetup";\n' + between(main, '        if (InStrng(SetupView, TextIn) > 0)', '        if (InStrng(Mark, TextIn) > 0)', 'the word "MainSetup"') + '}\n']
    out += ['static void WordDataEnd()\n{\n    char DataEnd[] = "DataEnd";\n' + between(main, '        if (InStrng(DataEnd, TextIn) > 0)', '        if (InStrng(DataView_Clear, TextIn) > 0)', 'the word "DataEnd"') + '}\n']
    return ''.join(out)

HEAD = r'''
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <map>
#define FLASHMEM
#define FASTRUN
#define PROGMEM
#define DMAMEM
#define KEEP_WHOLE(id, thing)
''' + ''.join(define(v) for v in VIEWS) + r'''
#define MNOTE_MAX 160
#define PACEMAKER 2
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
// ---- every call written down, in its order
static std::vector<std::string> ev;
static void EV(const std::string &s) { ev.push_back(s); }
static std::string Trace(size_t from = 0, size_t to = (size_t)-1) { std::string t; for (size_t i = from; i < ev.size() && i < to; ++i) { if (!t.empty()) t += "; "; t += ev[i]; } return t; }
// ---- the transmitter's state
static uint8_t CurrentView = FRONTVIEW, CurrentMode = NORMAL, PupilIsAlive = 7, MasterIsAlive = 7;
static uint32_t ModelNumber = 3, PreviousModelNumber = 3, LastTimeRead = 99, LastShowTime = 99;
#ifndef BUDDY_OFF
#define BUDDY_OFF 0
#endif
static uint8_t BuddyState = BUDDY_OFF; // (17 Dec 2026: EndBuddyView - Master off, the pupil is no longer flying)
static bool BuddyPupilOnWireless = false, BuddyMasterOnWireless = false, WirelessBuddy = false, LedWasGreen = false, GPS_RX_FIX = true, ModelMatched = false, BoundFlag = false;
static bool CentreNotePending = false, ModelMatchFailed = true, BankSoundHeld = false, QuestionOvertaken = false;
static uint8_t Buddy_Low_Position = 0, Buddy_Mid_Position = 1, Buddy_Hi_Position = 2, PreviousBank = 1;
namespace FHSS_data { static int PaceMaker = 0; }
static char TextIn[600], ModelName[40] = "Goblin", ModelImageFileName[16] = "Goblin", ModelNote[MNOTE_MAX + 1] = "", MOD[8], Mfiles[8];
static char pRXSetupView[] = "page RXSetupView", pTXSetupView[] = "page TXSetupView", pDataView[] = "page DataView", pFrontView[] = "page FrontView";
static char pModelsView[] = "page ModelsView", pBuddyView[] = "page BuddyView", pPongView[] = "page PongView", pRXSetup1[] = "page RXOptionsView";
static bool CopyTrimsToAll = false, UseMotorKill = false, TimerDownwards = false, SixBanks = false;
static uint8_t TrimMultiplier = 5, MotorChannel = 2;
static float StopFlyingVoltsPerCell = 3.5f;
static short RxVoltageCorrection = 0;
static uint16_t TimerStartTime = 300, Max_Safe_Amps = 100, ServoFrequency[11] = {50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50}, ServoCentrePulse[11] = {1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500};
static char ChannelNames[16][12];
static union { uint64_t Val64; } ModelsMacUnionSaved;
#ifdef OLD_TREE
static uint8_t ChooseImageCaller = RXSETUPVIEW1;   // (the chooser's own variable of the commit before, as that commit starts it)
#endif
// ---- the stand-ins: each writes its name down; the few that answer are set by the scene
static bool confirmAnswer = true, lostABox = false;
static uint32_t boxAnswer = 1;
static std::map<std::string, uint32_t> box;   // a box's own answer (else boxAnswer)
static void SendCommand(char *c) { EV(std::string("cmd ") + c); }
static void SendValue(char *n, int v) { EV(std::string("val ") + n + "=" + std::to_string(v)); }
static void SendText(char *n, char *t) { EV(std::string("txt ") + n); }
static void SendOtherText(char *n, char *t) { EV("SendOtherText"); }
static uint32_t GetValue(char *n) { EV(std::string("get ") + n); return box.count(n) ? box[n] : boxAnswer; }
static bool WorkLostABox() { return lostABox; }
static int InStrng(char *a, char *b) { const char *p = strstr(b, a); return p ? (int)(p - b) + 1 : 0; }
static bool logMustWait = false;   // (the model may fly: a line for the log is kept for later)
static bool LogMustWait() { return logMustWait; }
static void LogText(char *t, uint16_t, bool) { EV(std::string("log ") + t); }
static void DeferLogText(const char *t, bool) { EV(std::string("kept ") + t); }
static void ClearText() { EV("ClearText"); }
static void UpdateModelsNameEveryWhere() { EV("UpdateModelsNameEveryWhere"); }
static void ForceDataRedisplay() { EV("ForceDataRedisplay"); }
static bool ReadOneModel(uint32_t n) { EV("ReadOneModel " + std::to_string(n)); return true; }
static void SaveOneModel(uint32_t n) { EV("SaveOneModel " + std::to_string(n)); }
static void SaveAllParameters() { EV("SaveAllParameters"); }
static void SaveTransmitterParameters() { EV("SaveTransmitterParameters"); }
static void LoadAllParameters() { EV("LoadAllParameters"); }
static void DelayWithDog(uint32_t ms) { EV("DelayWithDog " + std::to_string(ms)); }
static void StartBuddyListen() { EV("StartBuddyListen"); CurrentMode = LISTENMODE; }
static void RationaliseBuddy() { EV("RationaliseBuddy"); PupilIsAlive = MasterIsAlive = 0; CurrentMode = BuddyPupilOnWireless ? LISTENMODE : NORMAL; }
static void MsgBox(char *page, char *) { EV(std::string("MsgBox ") + page); }
static bool GetConfirmation(char *page, char *) { EV(std::string("GetConfirmation ") + page); return confirmAnswer; }
static void CheckModelImageFileName() { EV("CheckModelImageFileName"); }
static void ShowModelImage() { EV("ShowModelImage"); }
static void BuildDirectory() { EV("BuildDirectory"); }
static void LoadFileSelector() { EV("LoadFileSelector"); }
static void ShowFileNumber() { EV("ShowFileNumber"); }
static void LoadModelSelector() { EV("LoadModelSelector"); }
static void MNoteLoad() { EV("MNoteLoad"); }
static int MotorOffMicros() { return 1000; }
static void ReadRXOptionsView() { EV("ReadRXOptionsView"); }
static void GetBank() { EV("GetBank"); }
static void SendInitialSetupParams() { EV("SendInitialSetupParams"); }
static void AddParameterstoQueue(uint8_t id) { EV("AddParameterstoQueue " + std::to_string(id)); }
static void SetDefaultValues() { EV("SetDefaultValues"); }
static void BlueLedOn() { EV("BlueLedOn"); }
static void RedLedOn() { EV("RedLedOn"); }
static void CalibrationOkShade(bool w) { EV(w ? "CalibrationOkShade 1" : "CalibrationOkShade 0"); }
static void CalibrationPutBack() { EV("CalibrationPutBack"); }
static void DisplayStoredID() { EV("DisplayStoredID"); }
static void DisplayCurrentID() { EV("DisplayCurrentID"); }
static void DisplayTransmitterID() { EV("DisplayTransmitterID"); }
// (the second batch's routines of ViewReturn.h are lifted with the rest: what they call - test_viewreturn_rf.py runs them)
static char TextFileName[40] = "", pLogView[] = "page LogView";
static uint8_t SavedCurrentView = FRONTVIEW;
static void PipeOff() { EV("PipeOff"); }
static bool BlockBankChanges = false, Reading_PIDS_Now = false, Reading_PIDS_Advanced_Now = false, Reading_RATES_Now = false, Reading_RATES_Advanced_Now = false, Reading_GOV_Now = false, Reading_GOV_Config_Now = false;
static bool RfSaveHoldsBank() { return false; } static bool RfVerifyPending() { return false; }
static void LogVIEWNew() { EV("LogVIEWNew"); }
// THE FRONT PAGE: the stand-in does of the real routine what matters here - the view, and the stack emptied (the sources, below, hold the real
// routine to that line, in front of everything else). In the code before B216 there was no stack to empty.
static void ViewCallClear();
void ViewCallPush(uint8_t page, uint8_t caller);
static bool ModelsPageRefused() { return false; }   // (the refusal while the model may fly: dev/test_modelsarmed)
static int frontCalls = 0;
static void GotoFrontView()
{
    EV("GotoFrontView"); ++frontCalls;
#ifndef OLD_TREE
    ViewCallClear();
#endif
    CurrentView = FRONTVIEW;
}
'''

TAIL = r'''
static void VR_FORWARD() {}
#ifdef OLD_TREE
#define F48 GotoFrontView
static void Push(uint8_t, uint8_t) {}
#else
#define F48 FrontViewOrCaller
static void Push(uint8_t page, uint8_t caller) { ViewCallPush(page, caller); }
#endif
static void Fresh(uint8_t view)
{
    ev.clear(); frontCalls = 0; CurrentView = view; CurrentMode = NORMAL; confirmAnswer = true; lostABox = false; boxAnswer = 1; box.clear(); LedWasGreen = false; GPS_RX_FIX = true;
    ModelMatched = BoundFlag = false; BuddyPupilOnWireless = BuddyMasterOnWireless = false; ModelNumber = PreviousModelNumber = 3; CentreNotePending = false;
    ModelMatchFailed = true; PupilIsAlive = MasterIsAlive = 7; LastTimeRead = LastShowTime = 99; TextIn[0] = 0; Buddy_Mid_Position = 1; logMustWait = false;
#ifndef OLD_TREE
    ViewCallClear();
#endif
}
static void T(const char *scene) { printf("T|%s|%s\n", scene, Trace().c_str()); }
static void ServoWord() { memset(TextIn, 0, sizeof(TextIn)); strcpy(TextIn + 4, "n0 n8 "); }   // the page's list of what was changed: channel 1's two boxes

// ============ 4. EVERY CHANGED OK WITH NOBODY TO GO BACK TO (the page's view set by hand, nothing on the stack): the calls, for OLD
static void OldScenes()
{
    Fresh(CHOOSEIMAGEVIEW); EndChooseImage(); T("chooser");
    Fresh(TXSETUPVIEW); strcpy(TextIn, "MainSetup"); WordMainSetup(); T("batteries from Transmitter setup"); CHECK(CurrentView == TXSETUPVIEW);
    Fresh(CALIBRATEVIEW); strcpy(TextIn, "MainSetup"); WordMainSetup(); T("calibration's OK"); CHECK(CurrentView == TXSETUPVIEW);
    Fresh(CALIBRATEVIEW); CurrentMode = CALIBRATELIMITS; strcpy(TextIn, "MainSetup"); WordMainSetup(); T("calibration's OK part way"); CHECK(CurrentView == CALIBRATEVIEW);
    Fresh(SERVOTYPESVIEW); ServoWord(); boxAnswer = 333; EndServoTypeView(); T("servo types"); CHECK(CurrentView == FRONTVIEW);
    Fresh(SERVOTYPESVIEW); ServoWord(); lostABox = true; EndServoTypeView(); T("servo types, a box lost"); CHECK(CurrentView == SERVOTYPESVIEW);
    Fresh(RXSETUPVIEW1); RXOptionsViewEnd(); T("model options"); CHECK(CurrentView == FRONTVIEW);
    Fresh(MODELIDVIEW); EndModelIDView(); T("model ids"); CHECK(CurrentView == FRONTVIEW);
    Fresh(MODELSVIEW); ModelViewEnd(); T("models, the same model"); CHECK(CurrentView == FRONTVIEW && !ModelMatchFailed && !CentreNotePending);
    Fresh(MODELSVIEW); ModelNumber = 5; ModelViewEnd(); T("models, another model chosen"); CHECK(CurrentView == FRONTVIEW && !ModelMatchFailed && CentreNotePending && ModelNumber == 5);
    Fresh(MODELSVIEW); ModelNumber = 5; confirmAnswer = false; ModelViewEnd(); T("models, another model refused"); CHECK(CurrentView == FRONTVIEW && !ModelMatchFailed && !CentreNotePending && ModelNumber == 3);
    Fresh(BUDDYVIEW); EndBuddyView(); T("buddy"); CHECK(CurrentView == FRONTVIEW);
    Fresh(BUDDYVIEW); BuddyState = 2; box["BuddyM"] = 0; EndBuddyView(); CHECK(BuddyState == BUDDY_OFF);              // Master unticked with the switch held: nobody flies but the sticks here
    Fresh(BUDDYVIEW); BuddyState = 2; box["BuddyM"] = 1; confirmAnswer = true; EndBuddyView(); CHECK(BuddyState == 2); BuddyState = BUDDY_OFF; // ... still ticked: as it was
    Fresh(BUDDYVIEW); boxAnswer = 0; box["BuddyM"] = 1; confirmAnswer = false; EndBuddyView(); T("buddy, the question refused"); CHECK(CurrentView == BUDDYVIEW);
    Fresh(PONGVIEW); CurrentMode = PONGMODE; F48(); T("pong"); CHECK(CurrentView == FRONTVIEW);
    Fresh(RXSETUPVIEW); F48(); T("the Model menu's OK"); CHECK(CurrentView == FRONTVIEW);
    Fresh(TXSETUPVIEW); F48(); T("Transmitter setup's OK"); CHECK(CurrentView == FRONTVIEW);
    Fresh(GPSVIEW); strcpy(TextIn, "DataEnd"); WordDataEnd(); T("gps"); CHECK(CurrentView == RXSETUPVIEW);
    Fresh(DATAVIEW); strcpy(TextIn, "DataEnd"); WordDataEnd(); T("telemetry's OK"); CHECK(CurrentView == RXSETUPVIEW);
    Fresh(IDCHECKVIEW); StartModelIDView(); T("the id report's OK"); CHECK(CurrentView == MODELIDVIEW);
}
#ifndef OLD_TREE
static bool StackIs(std::initializer_list<uint8_t> want)
{
    if (ViewCallCount != want.size()) return false;
    size_t i = 0; for (uint8_t w : want) if (ViewCallStack[i++] != w) return false;
    return true;
}
// One OK, twice: with nobody to go back to (the calls before B216), and opened from `caller`. The calls of the second are those of the first with
// `back` - the way back's own calls - in the place of "GotoFrontView": everything before it and everything behind it, in the same order.
template <class Open, class Ok>
static void BackScene(int line, uint8_t page, uint8_t caller, Open open, Ok ok, const char *back, uint8_t endView)
{
    Fresh(page); open(false); ev.clear(); ok();
    std::vector<std::string> old = ev;
    size_t f = 0; while (f < old.size() && old[f] != "GotoFrontView") ++f;
    Fresh(caller); open(true);
    const bool pushed = ViewCallCount == 1 && ViewCallStack[0] == caller && CurrentView == page;
    ev.clear(); ok();
    std::string want;
    for (size_t i = 0; i < old.size(); ++i) { if (!want.empty()) want += "; "; want += (i == f) ? back : old[i]; }
    const bool good = pushed && f < old.size() && Trace() == want && CurrentView == endView && ViewCallCount == 0 && frontCalls == 0;
    ++checks;
    if (!good) { ++fails; printf("FAIL (scene at line %d): opened %d, front page found in the old calls %d, view %u (want %u), stack %u, front pages %d\n   got : %s\n   want: %s\n",
                                 line, pushed, f < old.size(), (unsigned)CurrentView, (unsigned)endView, (unsigned)ViewCallCount, frontCalls, Trace().c_str(), want.c_str()); }
}
#define MENU_BACK "cmd page RXSetupView; UpdateModelsNameEveryWhere"
#define TX_BACK "cmd page TXSetupView; UpdateModelsNameEveryWhere; ClearText"
static std::string LogBack(unsigned page, unsigned caller) { return "; log OK page " + std::to_string(page) + ": back to page " + std::to_string(caller) + " B216"; }

static void NewScenes()
{
    // ============ 1. THE STACK
    ViewCallClear(); CHECK(ViewCallCount == 0);
    CHECK(ViewCallPop(RXSETUPVIEW1, 77) == 77);                                              // nothing there: the fallback
    ViewCallPush(RXSETUPVIEW1, RXSETUPVIEW); CHECK(StackIs({RXSETUPVIEW}));
    ViewCallPush(SERVOTYPESVIEW, RXSETUPVIEW1); CHECK(StackIs({RXSETUPVIEW, RXSETUPVIEW1}));
    CHECK(ViewCallPop(SERVOTYPESVIEW, 77) == RXSETUPVIEW1 && StackIs({RXSETUPVIEW}));
    CHECK(ViewCallPop(RXSETUPVIEW1, 77) == RXSETUPVIEW && ViewCallCount == 0);
    CHECK(ViewCallPop(RXSETUPVIEW1, 77) == 77);
    // an opener that is not listed is no call: nothing goes on (Help's way back, a page of its own, the page itself, the front page for a page it cannot open)
    for (unsigned page = 0; page < 256; ++page) for (unsigned from = 0; from < 256; ++from) {
        ViewCallClear(); ViewCallPush(page, from);
        bool listed = false; for (const auto &c : ViewCallers) listed |= (c[0] == page && c[1] == from);
        if (ViewCallCount != (listed ? 1 : 0) || ViewMayOpen(page, from) != listed) { CHECK(!"only a listed opener goes on the stack"); break; }
    }
    ++checks;
    ViewCallClear(); ViewCallPush(RXSETUPVIEW1, RXSETUPVIEW1); ViewCallPush(RXSETUPVIEW1, HELP_VIEW); ViewCallPush(RXSETUPVIEW1, CHOOSEIMAGEVIEW); ViewCallPush(RXSETUPVIEW1, SERVOTYPESVIEW);
    ViewCallPush(MODELSVIEW, RENAMEMODELVIEW); ViewCallPush(MODELSVIEW, CHOOSEIMAGEVIEW); ViewCallPush(MODELIDVIEW, IDCHECKVIEW); ViewCallPush(PONGVIEW, PONGVIEW); CHECK(ViewCallCount == 0);
    // no page is its own opener, and every opener is a page ViewReturnTo draws - or Model IDs, which the report's OK draws itself (StartModelIDView)
    for (const auto &c : ViewCallers) {
        CHECK(c[0] != c[1]);
        CHECK(c[1] == FRONTVIEW || c[1] == RXSETUPVIEW || c[1] == TXSETUPVIEW || c[1] == RXSETUPVIEW1 || c[1] == MODELSVIEW || c[1] == DATAVIEW || (c[1] == MODELIDVIEW && c[0] == IDCHECKVIEW));
    }
    // full: seven different openers, room for six - the oldest goes, the newest six stand in their order
    ViewCallClear();
    ViewCallPush(CHOOSEIMAGEVIEW, FRONTVIEW); ViewCallPush(MODELSVIEW, RXSETUPVIEW); ViewCallPush(CHOOSEIMAGEVIEW, MODELSVIEW); ViewCallPush(CHOOSEIMAGEVIEW, RXSETUPVIEW1);
    ViewCallPush(BUDDYVIEW, TXSETUPVIEW); ViewCallPush(IDCHECKVIEW, MODELIDVIEW);
    CHECK(StackIs({FRONTVIEW, RXSETUPVIEW, MODELSVIEW, RXSETUPVIEW1, TXSETUPVIEW, MODELIDVIEW}));
    ViewCallPush(GPSVIEW, DATAVIEW);
    CHECK(VIEW_CALL_DEPTH == 6 && StackIs({RXSETUPVIEW, MODELSVIEW, RXSETUPVIEW1, TXSETUPVIEW, MODELIDVIEW, DATAVIEW}));
    for (int i = 0; i < 50; ++i) { ViewCallPush(GPSVIEW, DATAVIEW); ViewCallPush(BUDDYVIEW, TXSETUPVIEW); ViewCallPush(MODELSVIEW, RXSETUPVIEW); }
    CHECK(ViewCallCount <= VIEW_CALL_DEPTH);
    // an opener already there takes its place again: what stood above it (left without its OK) goes
    ViewCallClear(); ViewCallPush(MODELSVIEW, RXSETUPVIEW); ViewCallPush(CHOOSEIMAGEVIEW, MODELSVIEW); ViewCallPush(GPSVIEW, DATAVIEW);
    ViewCallPush(RXSETUPVIEW1, RXSETUPVIEW); CHECK(StackIs({RXSETUPVIEW}));
    ViewCallPush(CHOOSEIMAGEVIEW, MODELSVIEW); ViewCallPush(CHOOSEIMAGEVIEW, MODELSVIEW); CHECK(StackIs({RXSETUPVIEW, MODELSVIEW}));
    // what stands on top cannot have opened the page: the fallback, and ALL of the stack goes
    ViewCallClear(); ViewCallPush(MODELSVIEW, RXSETUPVIEW); ViewCallPush(GPSVIEW, DATAVIEW);
    CHECK(ViewCallPop(BUDDYVIEW, 77) == 77 && ViewCallCount == 0);
    // ViewReturnTo: a page it does not know - nothing sent, nothing changed, false
    for (unsigned v = 0; v < 256; ++v) {
        if (v == FRONTVIEW || v == RXSETUPVIEW || v == TXSETUPVIEW || v == RXSETUPVIEW1 || v == MODELSVIEW || v == DATAVIEW) continue;
        Fresh(HELP_VIEW); if (ViewReturnTo(v) || !ev.empty() || CurrentView != HELP_VIEW) { CHECK(!"ViewReturnTo: an unknown page does nothing"); break; }
    }
    ++checks;
    // ... and the six it knows: the page's own routine, the view; THE MODEL MENU WITHOUT A SAVE
    Fresh(HELP_VIEW); CHECK(ViewReturnTo(RXSETUPVIEW) && CurrentView == RXSETUPVIEW && LastTimeRead == 0 && Trace() == MENU_BACK);
    Fresh(HELP_VIEW); CHECK(ViewReturnTo(TXSETUPVIEW) && CurrentView == TXSETUPVIEW && Trace() == TX_BACK);
    Fresh(HELP_VIEW); CHECK(ViewReturnTo(DATAVIEW) && CurrentView == DATAVIEW && LastShowTime == 0 && Trace() == "ForceDataRedisplay; cmd page DataView");
    Fresh(HELP_VIEW); CHECK(ViewReturnTo(FRONTVIEW) && CurrentView == FRONTVIEW && Trace() == "GotoFrontView");
    Fresh(HELP_VIEW); CHECK(ViewReturnTo(RXSETUPVIEW1) && CurrentView == RXSETUPVIEW1 && ev.size() > 5 && ev[0] == "CheckModelImageFileName" && ev[1] == "cmd page RXOptionsView" && ViewCallCount == 0);
    Fresh(HELP_VIEW); CHECK(ViewReturnTo(MODELSVIEW) && CurrentView == MODELSVIEW && ev.size() > 3 && ev[1] == "cmd page ModelsView");
    Fresh(HELP_VIEW); ModelMatched = BoundFlag = true; confirmAnswer = false; CHECK(!ViewReturnTo(MODELSVIEW) && CurrentView == HELP_VIEW && Trace() == "GetConfirmation page RXSetupView");
    for (unsigned v : {FRONTVIEW, RXSETUPVIEW, TXSETUPVIEW, RXSETUPVIEW1, MODELSVIEW, DATAVIEW}) {
        Fresh(HELP_VIEW); ViewReturnTo(v);
        for (auto &e : ev) CHECK(e.rfind("Save", 0) != 0 && e.rfind("get ", 0) != 0 && e.rfind("MsgBox", 0) != 0 && e.rfind("DelayWithDog", 0) != 0 && e.rfind("ReadOneModel", 0) != 0);
    }

    // ============ 2. THE FRONT PAGE EMPTIES IT
    ViewCallPush(MODELSVIEW, RXSETUPVIEW); ViewCallPush(CHOOSEIMAGEVIEW, MODELSVIEW); CHECK(ViewCallCount == 2);
    GotoFrontView(); CHECK(ViewCallCount == 0);
    // a page left by the front page (the motor switched on, the screen's restart), and opened again from elsewhere: nothing stale
    Fresh(RXSETUPVIEW); RXOptionsViewStart(); CHECK(StackIs({RXSETUPVIEW})); GotoFrontView(); CHECK(ViewCallCount == 0);
    CurrentView = RXSETUPVIEW1; ev.clear(); RXOptionsViewEnd(); CHECK(CurrentView == FRONTVIEW);   // (Model options there with nobody on the stack: the front page, as before)

    // ============ 3. EVERY CHANGED OK, OPENED FROM EACH PAGE THAT CAN OPEN IT
    // Servo types (from Model options): back to Model options, drawn afresh
    {
        Fresh(HELP_VIEW); RXOptionsViewStart(); const std::string options = Trace();   // (Model options drawn, no call: what the way back must be)
        const std::string back = options + LogBack(SERVOTYPESVIEW, RXSETUPVIEW1);
        BackScene(__LINE__, SERVOTYPESVIEW, RXSETUPVIEW1, [](bool o) { if (o) StartServosTypeView(); ServoWord(); boxAnswer = 333; }, [] { EndServoTypeView(); }, back.c_str(), RXSETUPVIEW1);
        // ... what was typed on Model options went with us: read and saved BEFORE the page was left
        Fresh(RXSETUPVIEW1); StartServosTypeView(); CHECK(ev.size() > 3 && ev[0] == "ReadRXOptionsView" && ev[1] == "SaveOneModel 3" && ev[2] == "cmd page ServosTypeView" && CurrentView == SERVOTYPESVIEW && StackIs({RXSETUPVIEW1}));
        // ... a box with no answer: nothing saved, the page not left, the way back still there for the next press
        ServoWord(); lostABox = true; ev.clear(); EndServoTypeView();
        CHECK(CurrentView == SERVOTYPESVIEW && StackIs({RXSETUPVIEW1}) && Trace().find("SaveOneModel") == std::string::npos && Trace().find("page") == std::string::npos);
        lostABox = false; ServoWord(); ev.clear(); EndServoTypeView(); CHECK(CurrentView == RXSETUPVIEW1 && ViewCallCount == 0);
        // ... the whole road: Model menu > Model options > Servo types > OK > OK ends on the Model menu
        Fresh(RXSETUPVIEW); RXOptionsViewStart(); StartServosTypeView(); CHECK(StackIs({RXSETUPVIEW, RXSETUPVIEW1}));
        ServoWord(); EndServoTypeView(); CHECK(CurrentView == RXSETUPVIEW1 && StackIs({RXSETUPVIEW}));
        RXOptionsViewEnd(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0 && frontCalls == 0);
    }
    // Model options (from the Model menu): the Model menu; the wait and the receiver's settings still behind it
    {
        const std::string back = std::string(MENU_BACK) + LogBack(RXSETUPVIEW1, RXSETUPVIEW);
        BackScene(__LINE__, RXSETUPVIEW1, RXSETUPVIEW, [](bool o) { if (o) RXOptionsViewStart(); }, [] { RXOptionsViewEnd(); }, back.c_str(), RXSETUPVIEW);
        Fresh(RXSETUPVIEW); RXOptionsViewStart(); ev.clear(); RXOptionsViewEnd();
        CHECK(ev.size() > 4 && ev[0] == "ReadRXOptionsView" && ev[ev.size() - 2] == "DelayWithDog 200" && ev.back() == "SendInitialSetupParams" && Trace().find("GetBank; SaveOneModel 3") != std::string::npos);
        // drawn again while it shows (Help's way back) and from its own pages: no second call
        Fresh(RXSETUPVIEW); RXOptionsViewStart(); RXOptionsViewStart(); CHECK(StackIs({RXSETUPVIEW}));
        CurrentView = HELP_VIEW; RXOptionsViewStart(); CurrentView = CHOOSEIMAGEVIEW; RXOptionsViewStart(); CHECK(StackIs({RXSETUPVIEW}));
    }
    // Model IDs (from the Model menu)
    {
        const std::string back = std::string(MENU_BACK) + LogBack(MODELIDVIEW, RXSETUPVIEW);
        BackScene(__LINE__, MODELIDVIEW, RXSETUPVIEW, [](bool o) { if (o) StartModelIDView(); }, [] { EndModelIDView(); }, back.c_str(), RXSETUPVIEW);
    }
    // Models (from the Model menu), the model the one it was
    {
        const std::string back = std::string(MENU_BACK) + LogBack(MODELSVIEW, RXSETUPVIEW);
        BackScene(__LINE__, MODELSVIEW, RXSETUPVIEW, [](bool o) { if (o) GotoModelsViewAsked(); }, [] { ModelViewEnd(); }, back.c_str(), RXSETUPVIEW);
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); ev.clear(); ModelViewEnd();
        CHECK(ev[0] == "SaveAllParameters" && !ModelMatchFailed && !CentreNotePending);
        // ANOTHER MODEL CHOSEN AND CONFIRMED: the front page, as ever (the centre note waits for that page) - and nothing left on the stack
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); CHECK(StackIs({RXSETUPVIEW}) && PreviousModelNumber == 3);
        ModelNumber = 5; ev.clear(); ModelViewEnd();
        CHECK(Trace() == "GetConfirmation page ModelsView; SaveAllParameters; GotoFrontView" && CurrentView == FRONTVIEW && CentreNotePending && !ModelMatchFailed && ModelNumber == 5 && ViewCallCount == 0);
        // another model chosen and REFUSED: the old one read back, and the Model menu (the model is the one it was)
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); ModelNumber = 5; confirmAnswer = false; ev.clear(); ModelViewEnd();
        CHECK(Trace() == "GetConfirmation page ModelsView; ReadOneModel 3; SaveAllParameters; " MENU_BACK + LogBack(MODELSVIEW, RXSETUPVIEW));
        CHECK(CurrentView == RXSETUPVIEW && !CentreNotePending && !ModelMatchFailed && ModelNumber == 3 && ViewCallCount == 0);
        // the page NOT opened ("Open Models anyway?" answered No): nothing goes on the stack
        Fresh(RXSETUPVIEW); ModelMatched = BoundFlag = true; confirmAnswer = false; GotoModelsViewAsked(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0);
        // the page's own returns to itself (a new name) are no call
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); CurrentView = RENAMEMODELVIEW; GotoModelsView(); CHECK(CurrentView == MODELSVIEW && StackIs({RXSETUPVIEW}));
    }
    // Buddy (from Transmitter setup)
    {
        const std::string back = std::string(TX_BACK) + LogBack(BUDDYVIEW, TXSETUPVIEW);
        BackScene(__LINE__, BUDDYVIEW, TXSETUPVIEW, [](bool o) { if (o) StartBuddyView(); }, [] { EndBuddyView(); }, back.c_str(), TXSETUPVIEW);
        // ... a pupil switched on: RationaliseBuddy (the real one starts the listening) BEFORE the page; the mode stays the pupil's on Transmitter setup
        Fresh(TXSETUPVIEW); StartBuddyView(); box["BuddyM"] = 0; ev.clear(); EndBuddyView();   // (the page's boxes: pupil on, master off)
        const std::string t = Trace();
        CHECK(t.find("SaveAllParameters; UpdateModelsNameEveryWhere; RationaliseBuddy; cmd page TXSetupView") != std::string::npos && CurrentMode == LISTENMODE && PupilIsAlive == 0 && MasterIsAlive == 0 && CurrentView == TXSETUPVIEW);
        // ... its question refused: the page not left, nothing saved, the way back still there
        Fresh(TXSETUPVIEW); StartBuddyView(); boxAnswer = 0; box["BuddyM"] = 1; confirmAnswer = false; ev.clear(); EndBuddyView();
        CHECK(CurrentView == BUDDYVIEW && StackIs({TXSETUPVIEW}) && Trace().find("SaveAllParameters") == std::string::npos);
    }
    // Pong (from Transmitter setup; its OK is function 48 - the two menus' OK too)
    {
        Fresh(TXSETUPVIEW); StartPong(); CHECK(CurrentView == PONGVIEW && CurrentMode == PONGMODE && StackIs({TXSETUPVIEW}) && Trace() == "cmd page PongView; SetDefaultValues; BlueLedOn; cmd pong=start");
        ev.clear(); FrontViewOrCaller();
        CHECK(Trace() == "ReadOneModel 3; " TX_BACK "; log Pong OK: model read back B216");   // THE MODEL READ BACK, before the page and its names
        CHECK(CurrentView == TXSETUPVIEW && CurrentMode == NORMAL && PupilIsAlive == 0 && MasterIsAlive == 0 && ViewCallCount == 0 && frontCalls == 0);
        // ... a wireless pupil listens again (as the front page had it)
        Fresh(TXSETUPVIEW); StartPong(); BuddyPupilOnWireless = true; ev.clear(); FrontViewOrCaller();
        CHECK(Trace() == "ReadOneModel 3; " TX_BACK "; StartBuddyListen; log Pong OK: model read back B216" && CurrentMode == LISTENMODE);
        // ... Help's way back starts Pong again while its view stands: no second call
        Fresh(TXSETUPVIEW); StartPong(); StartPong(); CHECK(StackIs({TXSETUPVIEW}));
        // ... refused (a model connected): the box, the front page, nothing on the stack
        Fresh(TXSETUPVIEW); LedWasGreen = true; StartPong(); CHECK(CurrentView == FRONTVIEW && ViewCallCount == 0 && Trace() == "MsgBox page FrontView; GotoFrontView");
        // ... THE TWO MENUS' OK IS THE FRONT PAGE, whatever stands on the stack - and only Pong's own view takes the way back
        for (unsigned v = 0; v < 256; ++v) {
            if (v == PONGVIEW) continue;
            Fresh(v); ViewCallPush(PONGVIEW, TXSETUPVIEW); FrontViewOrCaller();
            if (Trace() != "GotoFrontView" || CurrentView != FRONTVIEW || ViewCallCount != 0) { CHECK(!"function 48 on any page but Pong: the front page alone"); break; }
        }
        ++checks;
        // ... Pong with something on the stack that is not its own: the front page (which reads the model back itself: main.cpp, the sources below)
        Fresh(PONGVIEW); CurrentMode = PONGMODE; ViewCallPush(GPSVIEW, DATAVIEW); FrontViewOrCaller(); CHECK(Trace() == "GotoFrontView" && ViewCallCount == 0);
    }
    // GPS (from Telemetry; its OK is the word "DataEnd" - Telemetry's OK too)
    {
        Fresh(DATAVIEW); GotoGPSView(); CHECK(CurrentView == GPSVIEW && StackIs({DATAVIEW}) && Trace() == "cmd page GPSView");
        strcpy(TextIn, "DataEnd"); ev.clear(); WordDataEnd();
        CHECK(Trace() == "ForceDataRedisplay; cmd page DataView" + LogBack(GPSVIEW, DATAVIEW) + "; ClearText" && CurrentView == DATAVIEW && LastShowTime == 0 && ViewCallCount == 0);
        // ... and Telemetry's own OK then goes to the Model menu, as ever
        ev.clear(); WordDataEnd(); CHECK(Trace() == "cmd page RXSetupView; UpdateModelsNameEveryWhere; ClearText" && CurrentView == RXSETUPVIEW);
        // ... Telemetry's OK does not look at the stack (a GPS page left by its own "Telemetry ..." button leaves its opener there)
        Fresh(DATAVIEW); GotoGPSView(); CurrentView = DATAVIEW; strcpy(TextIn, "DataEnd"); ev.clear(); WordDataEnd(); CHECK(CurrentView == RXSETUPVIEW && Trace() == "cmd page RXSetupView; UpdateModelsNameEveryWhere; ClearText");
        GotoGPSView(); CHECK(StackIs({DATAVIEW}));   // (... and the next opening finds it and takes its place: one, not two)
        // ... no fix, and "Continue without GPS fix?" answered No: not opened, nothing on the stack
        Fresh(DATAVIEW); GPS_RX_FIX = false; confirmAnswer = false; GotoGPSView(); CHECK(CurrentView == DATAVIEW && ViewCallCount == 0);
    }
    // Batteries (the word "MainSetup"; the page keeps its opener's view): from the Model menu - saved, and the Model menu
    {
        Fresh(RXSETUPVIEW); strcpy(TextIn, "MainSetup"); WordMainSetup();
        CHECK(Trace() == "ClearText; SaveAllParameters; log Batteries OK: Model menu B216; " MENU_BACK && CurrentView == RXSETUPVIEW && LastTimeRead == 0);
        // (from Transmitter setup, and the calibration page's OK: OLD, below - word for word what they were)
        for (unsigned v = 0; v < 256; ++v) { Fresh(v); if (ViewBatteriesBack() != (v == RXSETUPVIEW) || (v != RXSETUPVIEW && !ev.empty())) { CHECK(!"ViewBatteriesBack: only for the Model menu's view, else nothing done"); break; } }
        ++checks;
        // Help on Batteries: its page stays; every other page named for the Model menu's view gets the Model menu's page, as before
        Fresh(RXSETUPVIEW); ViewHelpBackModelMenu("page TypeView"); CHECK(ev.empty());
        for (const char *p : {"page RXSetupView", "page ServosTypeView", "page RatesTypeView", "page TypeView2", "page ", "TypeView", ""}) { Fresh(RXSETUPVIEW); ViewHelpBackModelMenu(p); CHECK(Trace() == "cmd page RXSetupView"); }
    }
    // The picture chooser: from the front page, the Models page, Model options
    {
        Fresh(FRONTVIEW); StartChooseImage(); CHECK(CurrentView == CHOOSEIMAGEVIEW && StackIs({FRONTVIEW}) && ev[0] == "log Picture chooser opened from page 0 B216");
        ev.clear(); EndChooseImage(); CHECK(Trace() == "SaveOneModel 3; log Picture chooser ends (page 52): back to page 0 B216; GotoFrontView" && CurrentView == FRONTVIEW);
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); StartChooseImage(); CHECK(StackIs({RXSETUPVIEW, MODELSVIEW}));
        StartChooseImage(); CHECK(StackIs({RXSETUPVIEW, MODELSVIEW}));   // (Help's way back: the page asked for again while it shows)
        ev.clear(); EndChooseImage(); CHECK(CurrentView == MODELSVIEW && StackIs({RXSETUPVIEW}) && ev[0] == "SaveOneModel 3" && ev[1] == "log Picture chooser ends (page 52): back to page 5 B216" && ev[3] == "cmd page ModelsView");
        ev.clear(); ModelViewEnd(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0);   // ... and the Models page's OK still knows the Model menu
        // ... the Models page not opened again ("Open Models anyway?" No): Model options, as before - whose OK then goes to the Model menu
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); StartChooseImage(); ModelMatched = BoundFlag = true; confirmAnswer = false; ev.clear(); EndChooseImage();
        CHECK(CurrentView == RXSETUPVIEW1 && StackIs({RXSETUPVIEW})); RXOptionsViewEnd(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0);
        Fresh(RXSETUPVIEW); RXOptionsViewStart(); ev.clear(); StartChooseImage();
        CHECK(StackIs({RXSETUPVIEW, RXSETUPVIEW1}) && ev[1] == "ReadRXOptionsView" && ev[2] == "SaveOneModel 3");   // (what was typed goes with us, as before)
        ev.clear(); EndChooseImage(); CHECK(CurrentView == RXSETUPVIEW1 && StackIs({RXSETUPVIEW}) && ev[1] == "log Picture chooser ends (page 52): back to page 28 B216");
        // ... its end's code on a page that is not the chooser (a late press): the stack is not touched, Model options as before
        Fresh(HELP_VIEW); ViewCallPush(CHOOSEIMAGEVIEW, MODELSVIEW); EndChooseImage(); CHECK(CurrentView == RXSETUPVIEW1 && StackIs({MODELSVIEW}));
    }
    // The ID check report: from the Models page - back to it; from Model IDs - Model IDs, as before
    {
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); CheckAllModelIds(); CHECK(CurrentView == IDCHECKVIEW && StackIs({RXSETUPVIEW, MODELSVIEW}) && ModelNumber == 3);
        ev.clear(); StartModelIDView();   // (the report's OK)
        CHECK(CurrentView == MODELSVIEW && StackIs({RXSETUPVIEW}) && ev[1] == "cmd page ModelsView" && ev.back() == "log OK page 38: back to page 5 B216" && Trace().find("IDsStartView") == std::string::npos);
        ev.clear(); ModelViewEnd(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0);
        // ... the Models page not opened again (a model connected, "No"): Model IDs, as before - and ITS OK then goes to the Model menu
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); CheckAllModelIds(); ModelMatched = BoundFlag = true; confirmAnswer = false; ev.clear(); StartModelIDView();
        CHECK(CurrentView == MODELIDVIEW && StackIs({RXSETUPVIEW}) && Trace().find("cmd page IDsStartView") != std::string::npos && Trace().find("log OK page 38 (from 5): old way B216") != std::string::npos);
        EndModelIDView(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0);
        // from Model IDs
        Fresh(RXSETUPVIEW); StartModelIDView(); CHECK(StackIs({RXSETUPVIEW})); CheckAllModelIds(); CHECK(StackIs({RXSETUPVIEW, MODELIDVIEW}));
        ev.clear(); StartModelIDView(); CHECK(CurrentView == MODELIDVIEW && StackIs({RXSETUPVIEW}) && Trace().find("cmd page IDsStartView") != std::string::npos);
        EndModelIDView(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0 && frontCalls == 0);
    }
    // The longest road: Model menu > Models > picture > back > report > back > OK: the Model menu, the front page never shown, nothing left
    {
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); StartChooseImage(); EndChooseImage(); CheckAllModelIds(); StartModelIDView(); CHECK(CurrentView == MODELSVIEW);
        ModelViewEnd(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0 && frontCalls == 0);
    }
    // WHILE THE MODEL MAY FLY (the GPS page's OK is pressed in the air) a line for the log is KEPT, not written: no write to the card. And every line of
    // this file's fits the 36 places a kept line has - with the largest page numbers there are.
    {
        Fresh(DATAVIEW); GotoGPSView(); strcpy(TextIn, "DataEnd"); logMustWait = true; ev.clear(); WordDataEnd();
        CHECK(Trace() == "ForceDataRedisplay; cmd page DataView; kept OK page 30: back to page 9 B216; ClearText" && CurrentView == DATAVIEW);
        Fresh(RXSETUPVIEW); strcpy(TextIn, "MainSetup"); logMustWait = true; WordMainSetup(); CHECK(Trace().find("; kept Batteries OK: Model menu B216; ") != std::string::npos && Trace().find("log ") == std::string::npos);
        Fresh(TXSETUPVIEW); StartPong(); logMustWait = true; ev.clear(); FrontViewOrCaller(); CHECK(ev.back() == "kept Pong OK: model read back B216" && Trace().find("log ") == std::string::npos);
        Fresh(RXSETUPVIEW); GotoModelsViewAsked(); CheckAllModelIds(); ModelMatched = BoundFlag = true; confirmAnswer = false; logMustWait = true; ev.clear(); StartModelIDView();
        CHECK(Trace().find("kept OK page 38 (from 5): old way B216") != std::string::npos && Trace().find("log ") == std::string::npos);
        logMustWait = false;
        char l[64];
        snprintf(l, sizeof(l), "OK page %u: back to page %u B216", 255u, 255u); CHECK(strlen(l) <= 36);
        snprintf(l, sizeof(l), "OK page %u (from %u): old way B216", 255u, 255u); CHECK(strlen(l) <= 36);
    }
    // The Switches page's Save: the view is Transmitter setup's with its page (it stayed the Switches page's)
    Fresh(SWITCHES_VIEW); SaveSwitches(); CHECK(CurrentView == TXSETUPVIEW && Trace() == "SaveTransmitterParameters; DelayWithDog 100; cmd page TXSetupView");
}
#endif
int main()
{
    OldScenes();
#ifndef OLD_TREE
    NewScenes();
#endif
    printf("test_viewreturn (run): %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''

# 4. WHAT EVERY CHANGED OK DID BEFORE B216, nobody to go back to - written down from commit bf49a29 (the one before this work), by this test's --old
MENU = 'cmd page RXSetupView; UpdateModelsNameEveryWhere'
OPTIONS_DRAWN = ('CheckModelImageFileName; cmd page RXOptionsView; val c1=0; val n3=5; txt t10; val n0=1000; val n1=3; val c0=0; val n2=0; val c2=0; val c3=0; cmd click c2,0; '
                 'val n4=5; val sw0=1; txt t12; MNoteLoad; txt Note; ShowModelImage; UpdateModelsNameEveryWhere')
SERVO_READ = ('cmd vis Progress,1; get n0; get n8; ' + '; '.join('val Progress=%d' % ((i + 1) * 9) for i in range(11)) + '; val Progress=100; cmd vis Progress,0; SaveOneModel 3; txt change; '
              'AddParameterstoQueue %s; AddParameterstoQueue %s; txt change')
OLD = {
    'chooser': 'SaveOneModel 3; log Picture chooser ends (page 52): back to page 28 B216; ' + OPTIONS_DRAWN,
    'batteries from Transmitter setup': 'ClearText; SaveAllParameters; cmd page TXSetupView; ClearText; UpdateModelsNameEveryWhere',
    "calibration's OK": 'ClearText; ReadOneModel 3; SaveAllParameters; cmd page TXSetupView; ClearText; UpdateModelsNameEveryWhere',
    "calibration's OK part way": 'ClearText; CalibrationOkShade 1',
    'servo types': None,   # (filled in below: the two parameters' numbers are 1Definitions.h's)
    'servo types, a box lost': 'cmd vis Progress,1; get n0; get n8; ' + '; '.join('val Progress=%d' % ((i + 1) * 9) for i in range(11)) + '; cmd vis Progress,0',
    'model options': 'ReadRXOptionsView; val Progress=100; GetBank; SaveOneModel 3; txt change; UpdateModelsNameEveryWhere; GotoFrontView; DelayWithDog 200; SendInitialSetupParams',
    'model ids': 'GotoFrontView',
    'models, the same model': 'SaveAllParameters; GotoFrontView',
    'models, another model chosen': 'GetConfirmation page ModelsView; SaveAllParameters; GotoFrontView',
    'models, another model refused': 'GetConfirmation page ModelsView; ReadOneModel 3; SaveAllParameters; GotoFrontView',
    'buddy': 'get BuddyP; get BuddyM; get cb0; get cb1; get cb2; SaveAllParameters; UpdateModelsNameEveryWhere; RationaliseBuddy; GotoFrontView',
    'buddy, the question refused': 'get BuddyP; get BuddyM; get cb0; get cb1; get cb2; GetConfirmation page BuddyView',
    'pong': 'GotoFrontView',
    "the Model menu's OK": 'GotoFrontView',
    "Transmitter setup's OK": 'GotoFrontView',
    'gps': MENU + '; ClearText',
    "telemetry's OK": MENU + '; ClearText',
    "the id report's OK": 'cmd page IDsStartView; txt t1; DisplayStoredID; DisplayCurrentID; DisplayTransmitterID',
}
def num(n): return re.search(r'^#define %s[ \t]+(\d+)' % n, DEFS, re.M).group(1)
OLD['servo types'] = SERVO_READ % (num('SERVO_FREQUENCIES'), num('SERVO_PULSE_WIDTHS')) + '; GotoFrontView'

def build_and_run(tc, old):
    prog = HEAD + pieces(tc).replace('__VIEWRETURN__', VR_BODY) + TAIL
    d = tempfile.mkdtemp()
    open(os.path.join(d, 't.cpp'), 'w').write(prog)
    r = subprocess.run(['c++', '-std=c++17', '-Wall', '-Wno-unused-function', '-Wno-unused-variable', '-Wno-unused-but-set-variable', '-Wno-unused-parameter', '-Wno-format-security',
                        '-fsanitize=address,undefined'] + (['-DOLD_TREE'] if old else []) + ['-o', os.path.join(d, 't'), os.path.join(d, 't.cpp')], capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[:6000]); print('FAIL: the lifted code does not compile (%s) - %s' % ('the old tree' if old else 'this tree', os.path.join(d, 't.cpp'))); sys.exit(1)
    r = subprocess.run([os.path.join(d, 't')], capture_output=True, text=True)
    traces = {}
    for l in r.stdout.split('\n'):
        if l.startswith('T|'):
            _, scene, t = l.split('|', 2); traces[scene] = t
            if SHOW: print('  %s%s: %s' % ('(old) ' if old else '', scene, t))
        elif l: print(l)
    if r.stderr.strip(): print(r.stderr[:3000])
    return r.returncode == 0 and not r.stderr.strip(), traces

bad = []
ok, new = build_and_run(TC, False)
if not ok: bad.append('the run')
for scene, want in OLD.items():
    if new.get(scene) != want: bad.append('nobody to go back to, "%s": the calls are not those of before B216\n   now : %s\n   then: %s' % (scene, new.get(scene), want))
for scene in new:
    if scene not in OLD: bad.append('a scene with no record of what it did before: ' + scene)
if OLD_TC:
    ok2, was = build_and_run(OLD_TC, True)
    if not ok2: bad.append('the old tree\'s run')
    for scene, want in OLD.items():
        if was.get(scene) != want: bad.append('the OLD tree, "%s": its calls are not the ones written down here\n   old tree: %s\n   written : %s' % (scene, was.get(scene), want))
    print('test_viewreturn (--old): %d scenes of the old tree compared with what is written down' % len(was))

# ============ 5. THE SOURCES
def blank(t):
    """Comments and the insides of strings blanked (lengths kept)."""
    out, i, n = list(t), 0, len(t)
    while i < n:
        if t.startswith('//', i):
            j = t.find('\n', i); j = n if j < 0 else j
            for k in range(i, j): out[k] = ' '
            i = j
        elif t.startswith('/*', i):
            j = t.find('*/', i + 2); j = n if j < 0 else j + 2
            for k in range(i, j):
                if out[k] != '\n': out[k] = ' '
            i = j
        elif t[i] == '"':
            j = i + 1
            while j < n and t[j] != '"':
                j += 2 if t[j] == '\\' else 1
            for k in range(i + 1, min(j, n)): out[k] = ' '
            i = j + 1
        elif t[i] == "'":
            j = i + 1
            while j < n and t[j] != "'":
                j += 2 if t[j] == '\\' else 1
            i = j + 1
        else: i += 1
    return ''.join(out)
def check(ok, what):
    if not ok: bad.append(what)
RAW = {p: open(os.path.join(TC, p), encoding='utf-8', errors='replace').read() for p in ('include/ViewReturn.h', 'include/MenuOptions.h', 'include/Model_IDs.h', 'include/ChooseImage.h', 'include/ZPong.h', 'src/main.cpp')}
vr, main = RAW['include/ViewReturn.h'], RAW['src/main.cpp']
vrb = blank(vr)
# every routine of ViewReturn.h is in flash; its list too; nine bytes of the fast memory and no more (the second batch: Help's two notes; the log's name in the slow memory)
heads = re.findall(r'^(\w[^\n;{}=]*\([^;{}]*\))\s*(?://[^\n]*)?\n\{', vrb, re.M)
check(len(heads) == 16 and all(h.startswith('FLASHMEM ') for h in heads), 'ViewReturn.h: sixteen routines, every one FLASHMEM (found %r)' % heads)
check(re.search(r'static const uint8_t ViewCallers\[\]\[2\] PROGMEM', vrb) is not None, 'ViewReturn.h: the list of who opens whom is const and in flash (PROGMEM)')
statics = [l for l in vrb.split('\n') if re.match(r'\s*static\b', l) and 'PROGMEM' not in l]
check(sorted(s.strip() for s in statics) == ['static bool ViewHelpOnLog = false;', 'static uint8_t ViewCallCount = 0;', 'static uint8_t ViewCallStack[VIEW_CALL_DEPTH];', 'static uint8_t ViewHelpCaller = VIEW_NO_CALLER;'],
      'ViewReturn.h: its only fast memory is the stack, its count and Help\'s two notes (found %r)' % statics)
check(len(re.findall(r'^DMAMEM\b', vrb, re.M)) == 1 and re.search(r'^DMAMEM static char ViewHelpLogName\[40\];', vrb, re.M) is not None, 'ViewReturn.h: the log\'s name Help keeps is in the slow memory (DMAMEM), and nothing else is')
vrc = re.sub(r'//[^\n]*', '', vr[vr.find('#define VIEW_CALL_DEPTH'):])   # (its code without the comments)
check(len(re.findall(r'"[^"\n]*"', vrc)) == len(re.findall(r'PROGMEM = "[^"\n]*"', vrc)) == 10, 'ViewReturn.h: every text of its own is in flash (PROGMEM): the fast memory has no room for them')
# nothing in it waits, asks, reads a box or saves - but Batteries' OK, which saves what that OK has always saved
check(re.search(r'\b(MsgBox|GetConfirmation|GetYesOrNo|DelayWithDog|delay|GetValue|GetText|SaveOneModel|SaveTransmitterParameters|while)\b', vrb) is None, 'ViewReturn.h: no box, no question, no wait, no box read, no model saved')
check(vrb.count('SaveAllParameters()') == 1 and 'SaveAllParameters()' in fn(src(TC, 'include/ViewReturn.h'), 'bool', 'ViewBatteriesBack'), 'ViewReturn.h: the one save is the Batteries page\'s OK\'s own')
texts = re.findall(r'PROGMEM = "([^"\n]*B216)"', vr)
check(len(texts) == 7 and all(len(t.replace('%u', '255')) <= 36 for t in texts), 'ViewReturn.h: its seven lines for the log fit a kept line\'s 36 places (%r)' % texts)
check(len(re.findall(r'\bLogText\s*\(', vrb)) == 1 and len(re.findall(r'\bDeferLogText\s*\(', vrb)) == 1 and re.search(r'if \(LogMustWait\(\)\)\s*DeferLogText\(line, true\);\s*else\s*LogText\(line, strlen\(line\), true\);', vrb) is not None,
      'ViewReturn.h: every line for the log goes through ViewLog, which keeps it while the model may fly')
check('StartModelSetup' not in vrb, 'ViewReturn.h: the Model menu is not drawn by StartModelSetup (which saves the model)')
check('ELRS' not in vr.upper().replace('#IFDEF ELRS_TEST', ''), 'ViewReturn.h does not name the test builds\' link')
# the front page empties the stack, before anything else it does
gf = main[main.find('\nvoid GotoFrontView()\n{'):][:400]
check(re.search(r'void GotoFrontView\(\)\n\{\n    char FrontView_Connected\[\] = "Connected";\n    ViewCallClear\(\);', gf) is not None, 'main.cpp GotoFrontView: ViewCallClear() is its first act')
gfw = lift(blank(main), r'\nvoid GotoFrontView\(\)\s*\{')
check('if (CurrentView == PONGVIEW)\n        ReadOneModel(ModelNumber);' in gfw and 'if (CurrentMode != LISTENMODE)\n        CurrentMode = NORMAL;' in gfw and re.search(r'if \(BuddyPupilOnWireless\)\n    \{\n        if \(!WasBuddyPupilOnWireless\)\n            PupilBegins\(\);[^\n]*\n        StartBuddyListen\(\);\n    \}', gfw)
      and gfw.index('PupilIsAlive = 0;') < gfw.index('ReadOneModel(ModelNumber);') < gfw.index('CurrentMode = NORMAL;') < gfw.index('SendCommand(pFrontView);') < gfw.index('StartBuddyListen();'),
      'main.cpp GotoFrontView: what it does for Pong, in the order FrontViewOrCaller copies (the counts, the model read back, the mode, the page, a pupil\'s listening)')
# function 48, and the header in its place
m = re.search(r'void\s*\(\s*\*\s*NumberedFunctions\s*\[\s*LASTFUNCTION\s*\]\s*\)\s*\(\s*\)\s*\{(.*?)\};', blank(main), re.S)
entries = [e.strip() for e in m.group(1).split(',')] if m else []
check(len(entries) > 48 and entries[48] == 'FrontViewOrCaller' and entries.count('FrontViewOrCaller') == 1 and 'GotoFrontView' not in entries, 'main.cpp: function 48 is FrontViewOrCaller, once; GotoFrontView itself is in the list no more')
incs = re.findall(r'^#include "([^"]+)"', main, re.M)
check('ViewReturn.h' in incs and all(incs.index('ViewReturn.h') < incs.index(h) for h in ('ZPong.h', 'MenuOptions.h', 'ChooseImage.h', 'Model_IDs.h')), 'main.cpp: ViewReturn.h comes before every page that uses it')
# who calls what: each opener and each OK once, where it belongs
ALL = {p: blank(t) for p, t in RAW.items()}
def calls(rx): return sorted((p, len(re.findall(rx, t))) for p, t in ALL.items() if p != 'include/ViewReturn.h' and re.search(rx, t))
check(calls(r'\bViewCallPush\s*\(') == [('include/ChooseImage.h', 1), ('include/MenuOptions.h', 4), ('include/Model_IDs.h', 2), ('include/ZPong.h', 1), ('src/main.cpp', 1)], 'the openers: nine places say a page is opened (%r)' % calls(r'\bViewCallPush\s*\('))
check(calls(r'\bViewReturnFrom\s*\(') == [('include/MenuOptions.h', 4), ('include/Model_IDs.h', 2)], 'the OKs that go back by ViewReturnFrom: six places (%r)' % calls(r'\bViewReturnFrom\s*\('))
check(calls(r'\bViewCallPop\s*\(') == [('include/ChooseImage.h', 1)] and calls(r'\bViewReturnTo\s*\(') == [('include/ChooseImage.h', 1)], 'ViewCallPop and ViewReturnTo outside ViewReturn.h: the picture chooser\'s end alone')
check(calls(r'\bViewCallClear\s*\(') == [('src/main.cpp', 1)], 'ViewCallClear: the front page alone')
check(calls(r'\bViewBatteriesBack\s*\(') == [('src/main.cpp', 1)] and calls(r'\bViewGpsBack\s*\(') == [('src/main.cpp', 1)] and calls(r'\bViewHelpBackModelMenu\s*\(') == [('src/main.cpp', 1)], 'main.cpp: the three words\' ways back, once each')
# each page says ITS OWN number where it opens and where its OK goes back
PAIRS = [('include/MenuOptions.h', 'void', 'StartBuddyView', 'ViewCallPush(BUDDYVIEW, CurrentView)'), ('include/MenuOptions.h', 'void', 'EndBuddyView', 'ViewReturnFrom(BUDDYVIEW)'),
         ('include/MenuOptions.h', 'void', 'RXOptionsViewStart', 'ViewCallPush(RXSETUPVIEW1, CurrentView)'), ('include/MenuOptions.h', 'void', 'RXOptionsViewEnd', 'ViewReturnFrom(RXSETUPVIEW1)'),
         ('include/MenuOptions.h', 'void', 'StartServosTypeView', 'ViewCallPush(SERVOTYPESVIEW, CurrentView)'), ('include/MenuOptions.h', 'void', 'EndServoTypeView', 'ViewReturnFrom(SERVOTYPESVIEW)'),
         ('include/MenuOptions.h', 'void', 'GotoModelsViewAsked', 'ViewCallPush(MODELSVIEW, from)'), ('include/MenuOptions.h', 'void', 'ModelViewEnd', 'ViewReturnFrom(MODELSVIEW)'),
         ('include/Model_IDs.h', 'void', 'CheckAllModelIds', 'ViewCallPush(IDCHECKVIEW, CurrentView)'), ('include/Model_IDs.h', 'void', 'StartModelIDView', 'ViewReturnFrom(IDCHECKVIEW)'),
         ('include/Model_IDs.h', 'void', 'StartModelIDView', 'ViewCallPush(MODELIDVIEW, CurrentView)'), ('include/Model_IDs.h', 'void', 'EndModelIDView', 'ViewReturnFrom(MODELIDVIEW)'),
         ('include/ChooseImage.h', 'void', 'StartChooseImage', 'ViewCallPush(CHOOSEIMAGEVIEW, CurrentView)'), ('include/ChooseImage.h', 'void', 'EndChooseImage', 'ViewCallPop(CHOOSEIMAGEVIEW, RXSETUPVIEW1)'),
         ('include/ZPong.h', 'void', 'StartPong', 'ViewCallPush(PONGVIEW, CurrentView)'), ('src/main.cpp', 'void', 'GotoGPSView', 'ViewCallPush(GPSVIEW, CurrentView)')]
for p, ret, name, text in PAIRS:
    check(text in blank(fn(RAW[p], ret, name)), '%s %s: %s' % (p, name, text))
# an opener is put on the stack BEFORE the page's own view is set, and only where the page does open
def order(p, name, *texts):
    body = blank(fn(RAW[p], 'void', name)); at = [body.find(t) for t in texts]
    check(all(a >= 0 for a in at) and at == sorted(at), '%s %s: in this order - %s' % (p, name, ' ... '.join(texts)))
order('include/ZPong.h', 'StartPong', 'if (LedWasGreen)', 'return;', 'ViewCallPush(PONGVIEW, CurrentView)', 'SetDefaultValues();', 'CurrentView = PONGVIEW;')
order('src/main.cpp', 'GotoGPSView', 'GetConfirmation(', 'return;', 'ViewCallPush(GPSVIEW, CurrentView)', 'CurrentView = GPSVIEW;')
order('include/Model_IDs.h', 'CheckAllModelIds', 'ViewCallPush(IDCHECKVIEW, CurrentView)', 'CurrentView = IDCHECKVIEW;')
order('include/MenuOptions.h', 'StartServosTypeView', 'ReadRXOptionsView();', 'SaveOneModel(ModelNumber);', 'ViewCallPush(SERVOTYPESVIEW, CurrentView)', 'CurrentView = SERVOTYPESVIEW;')
order('include/MenuOptions.h', 'RXOptionsViewStart', 'ViewCallPush(RXSETUPVIEW1, CurrentView)', 'CurrentView = RXSETUPVIEW1;')
order('include/MenuOptions.h', 'StartBuddyView', 'ViewCallPush(BUDDYVIEW, CurrentView)', 'CurrentView = BUDDYVIEW;')
order('include/MenuOptions.h', 'GotoModelsViewAsked', 'if (ModelsPageRefused())', 'const uint8_t from = CurrentView;', 'GotoModelsView();', 'if (CurrentView == MODELSVIEW)', 'ViewCallPush(MODELSVIEW, from)')
# an OK goes back only when all its own work is done: the way back is its last act but what always stood behind the front page
order('include/MenuOptions.h', 'EndServoTypeView', 'if (WorkLostABox())', 'return;', 'SaveOneModel(ModelNumber);', 'AddParameterstoQueue(SERVO_PULSE_WIDTHS);', 'if (!ViewReturnFrom(SERVOTYPESVIEW))', 'GotoFrontView();')
order('include/MenuOptions.h', 'RXOptionsViewEnd', 'ReadRXOptionsView();', 'GetBank();', 'SaveOneModel(ModelNumber);', 'if (!ViewReturnFrom(RXSETUPVIEW1))', 'GotoFrontView();', 'DelayWithDog(200);', 'SendInitialSetupParams();')
order('include/MenuOptions.h', 'EndBuddyView', 'return;', 'SaveAllParameters();', 'RationaliseBuddy();', 'if (!ViewReturnFrom(BUDDYVIEW))', 'GotoFrontView();')
order('include/MenuOptions.h', 'ModelViewEnd', 'CentreNotePending = true;', 'SaveAllParameters();', 'if (PreviousModelNumber != ModelNumber || !ViewReturnFrom(MODELSVIEW))', 'GotoFrontView();', 'ModelMatchFailed = false;')
check('static uint8_t ChooseImageCaller' not in RAW['include/ChooseImage.h'], 'ChooseImage.h: the chooser keeps no opener of its own any more')
# the words in ButtonWasPressed
w = blank(between(main, '        if (InStrng(SetupView, TextIn) > 0)', '        if (InStrng(Mark, TextIn) > 0)', 'the word "MainSetup"'))
check(re.search(r'\{[^\n]*\n\s*ClearText\(\);\n\s*if \(ViewBatteriesBack\(\)\)\n\s*return;', w) is not None, 'main.cpp "MainSetup": ViewBatteriesBack is asked first, behind ClearText alone')
w = blank(between(main, '        if (InStrng(DataEnd, TextIn) > 0)', '        if (InStrng(DataView_Clear, TextIn) > 0)', 'the word "DataEnd"'))
check(re.search(r'\{[^\n]*\n\s*if \(ViewGpsBack\(\)\)\n\s*return;', w) is not None, 'main.cpp "DataEnd": ViewGpsBack is asked first')
check(re.search(r'if \(CurrentView == RXSETUPVIEW\)\n\s*\{\n\s*ViewHelpBackModelMenu\(WhichPage\);[^\n]*\n\s*return;', blank(main)) is not None, 'main.cpp "GOTO:" (Help\'s way back): the Model menu\'s view goes through ViewHelpBackModelMenu')
sw = blank(fn(RAW['include/MenuOptions.h'], 'void', 'SaveSwitches'))
check(sw.find('SendCommand(pTXSetupView);') < sw.find('CurrentView = TXSETUPVIEW;') and sw.find('SendCommand(pTXSetupView);') > 0, 'MenuOptions.h SaveSwitches: the view is set with the page')
# the screen's pages (when its project stands beside this one): who sends what, as this work took it
PAGES = os.path.join(os.path.dirname(ROOT), 'ESP32-board2', 'board4', 'nextion-emulator', 'sd', 'hmi', 'pages')
if os.path.isdir(PAGES):
    def page(n): return open(os.path.join(PAGES, '%d.json' % n), encoding='utf-8', errors='replace').read()
    senders = lambda word: sorted(int(f[:-5]) for f in os.listdir(PAGES) if re.fullmatch(r'\d+\.json', f) and word in page(int(f[:-5])))
    check(senders('print \\"MainSetup\\"') == [22, 51], 'the screen: "MainSetup" is printed by the calibration page (22) and Batteries (51) alone (%r)' % senders('print \\"MainSetup\\"'))
    check(senders('print \\"DataEnd\\"') == [30, 52], 'the screen: "DataEnd" is printed by Telemetry (30) and GPS (52) alone')
    check(senders('print \\"TypeView\\"') == [4, 33], 'the screen: Batteries is opened from the Model menu (4) and Transmitter setup (33) alone')
    check(senders('va0.val=128+48') == [4, 33, 45], 'the screen: function 48 is the OK of the Model menu (4), Transmitter setup (33) and Pong (45) alone (%r)' % senders('va0.val=128+48'))
    check(senders('va0.val=128+38') == [4], 'the screen: Model options is opened from the Model menu (4) alone')
    check(senders('va0.val=128+11') == [33] and senders('va0.val=128+69') == [33] and senders('va0.val=128+49') == [30], 'the screen: Buddy and Pong from Transmitter setup (33), GPS from Telemetry (30)')
    check(senders('va0.val=10<<8') == [9] and senders('va0.val=59<<8') == [4, 46] and senders('va0.val=128+63') == [3, 15], 'the screen: Servo types from Model options (9); Model IDs from the Model menu (4) and the report\'s OK (46); the report from Model IDs (3) and Models (15)')
    check(senders('va0.val=44<<8') == [9, 13, 15] and 'LogView.return.txt=\\"TypeView\\"' in page(51), 'the screen: the picture chooser from Model options (9), the front page (13), Models (15); Batteries\' Help comes back to "TypeView"')
else:
    print('(the screen project is not beside this one: its page files were not looked at)')

for b in bad: print('FAIL:', b)
print('test_viewreturn: %s' % ('ALL GOOD' if not bad else '%d FAILURES' % len(bad)))
sys.exit(1 if bad else 0)
