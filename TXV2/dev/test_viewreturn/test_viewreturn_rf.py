#!/usr/bin/env python3
"""Host test of B216's SECOND BATCH (Malcolm, 13 Dec 2026: "OK behaves like 'return' in C. Always to the caller."), beside test_viewreturn.py:
 - the Rotorflight menu opened from the Model menu: its OK goes back there (ViewReturn.h ViewRfMenuOpens, ViewRfMenuBack) - and what the front
   page did for the Rotorflight pages on the way is still done, in its order (the pipe let go, the telemetry enabled, the normal mode);
 - Calibrate level and First-time basics opened from the Rotorflight Settings page: OK goes back to the Settings page (RF_Tools.h RfFromSettings,
   RfHomeBack) - their own OKs ("Save now?", the waits, RfMenuFromPage) untouched, the guide's and the check's way back as it was;
 - today's log, opened from the Model menu: its OK goes back there (ViewViewerOk);
 - Help goes back to the page that asked for it after its "Files" list too, and from a log (ViewHelpAsked, ViewViewerOk, ViewViewerToItself);
 - three side faults: the Rotorflight refusal box asked on the front page; "Continue without GPS fix?" answered No; Help on Model IDs.

LIFTED AND RUN ON THE MAC, over stand-ins that write down every call in its order: ALL of ViewReturn.h and of RF_SaveNow.h; RF_RotorFlight.h
RotorFlightStart, StartRFSettingsView, RotorFlightEnd, EndRFSettingsView; RF_Tools.h's way back (RfShowHome, RfFromSettings, RfSettingsBack,
RfHomeBack, RfBackHome, RfOpenPage, RfOpenFrom); RF_FcSetup.h StartCalibrateView, EndCalibrateView; RF_Basics.h StartBasicsView, EndBasicsView;
main.cpp HelpWordCame, GotoGPSView and the word "GOTO:" out of ButtonWasPressed; Help.h SendHelp; LogFilesList.h StartLogFilesListScreen,
EndLogFilesListScreen, LoadNewLogFile; LogFilesDisplay.h StartLogFileView. The screen's own part of Help is played as its page files have it:
a Help button names its page ("LogView.return.txt") and the viewer's OK sends "GOTO:" and that name.
 1. every changed exit, from each opener: where OK lands, and what it calls, in its order;
 2. nobody to go back to (nothing noted, or an opener that is not listed): the calls are, word for word, those of the commit before this work
    (OLD, below; `--old <that commit's TransmitterCode>` lifts the old routines and compares again);
 3. the sources.
   python3 dev/test_viewreturn/test_viewreturn_rf.py [--old <TransmitterCode folder of the commit before>] [--tree <TransmitterCode to test>] [--show]"""
import os, re, subprocess, sys, tempfile
sys.dont_write_bytecode = True
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ARGS = sys.argv[1:]
TC = ARGS[ARGS.index('--tree') + 1] if '--tree' in ARGS else os.path.join(ROOT, 'TransmitterCode')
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
def fn(text, ret, name): return lift(text, r'\n(?:FLASHMEM\s+)?(?:static\s+)?' + ret + r'\s+' + name + r'\([^)]*\)[ \t]*(?://[^\n]*)?\s*\{', name)
def has(text, name): return re.search(r'\n(?:FLASHMEM\s+)?(?:static\s+)?\w+\s+' + name + r'\(', text) is not None
def between(text, a, b, what):
    i = text.find(a)
    j = text.find(b, i + 1) if i >= 0 else -1
    if i < 0 or j < 0: raise SystemExit('FAIL: cannot lift ' + what)
    return text[i:j]
DEFS = src(TC, 'include/1Definitions.h')
VIEW_DEFINES = ''.join(m.group(0) + '\n' for m in re.finditer(r'^#define (\w*VIEW\w*)[ \t]+\d+', DEFS, re.M))
def define(n):
    m = re.search(r'^#define %s[ \t]+\S+' % n, DEFS, re.M)
    if not m: raise SystemExit('no #define ' + n)
    return m.group(0) + '\n'

def pieces(tc):
    """The routines of one tree (this one, or the commit before)."""
    vr = src(tc, 'include/ViewReturn.h'); main = src(tc, 'src/main.cpp'); rf = src(tc, 'include/RF_RotorFlight.h'); tools = src(tc, 'include/RF_Tools.h')
    fc = src(tc, 'include/RF_FcSetup.h'); bas = src(tc, 'include/RF_Basics.h'); sav = src(tc, 'include/RF_SaveNow.h'); chk = src(tc, 'include/RF_Check.h')
    lst = src(tc, 'include/LogFilesList.h'); dsp = src(tc, 'include/LogFilesDisplay.h'); hlp = src(tc, 'include/Help.h')
    out = [between(vr, '#define VIEW_CALL_DEPTH', '\n#endif', 'ViewReturn.h')]
    out += [between(sav, '#define RF_SAVENOW_H', '\n#endif', 'RF_SaveNow.h')]
    out += [re.search(r'enum \{ RFO_NONE = 0,[^}]*\};', chk).group(0) + '\nvoid StartCalibrateView(); void StartBasicsView(); void RotorFlightStart();\n']
    out += [between(tools, 'static uint8_t RfHome[2];', 'FLASHMEM static void ToolsShow()', "RF_Tools.h's own memory")]
    out += [fn(rf, 'void', 'StartRFSettingsView'), fn(tools, 'void', 'RfShowHome')]
    out += [fn(tools, r'\w+', n) for n in ('RfFromSettings', 'RfSettingsBack') if has(tools, n)]
    out += [fn(tools, 'bool', 'RfHomeBack'), fn(tools, 'void', 'RfBackHome'), fn(tools, 'void', 'RfOpenPage'), fn(tools, 'void', 'RfOpenFrom')]
    out += [fn(rf, 'void', 'RotorFlightStart'), fn(rf, 'void', 'RotorFlightEnd'), fn(rf, 'void', 'EndRFSettingsView')]
    out += ['void EndCalibrateView();\n', fn(fc, 'void', 'StartCalibrateView'), re.search(r'FLASHMEM static void CalSaveNow\(\)[^\n]*\n', fc).group(0), fn(fc, 'void', 'EndCalibrateView')]
    out += ['void EndBasicsView();\n', fn(bas, 'void', 'StartBasicsView'), re.search(r'FLASHMEM static void BasSaveNow\(\)[^\n]*\n', bas).group(0), fn(bas, 'void', 'EndBasicsView')]
    out += [fn(hlp, 'void', 'SendHelp'), fn(main, 'void', 'HelpWordCame'), fn(main, 'void', 'GotoGPSView')]
    out += [fn(lst, 'void', 'StartLogFilesListScreen'), fn(lst, 'void', 'EndLogFilesListScreen'), fn(lst, 'void', 'LoadNewLogFile'), fn(dsp, 'void', 'StartLogFileView')]
    out += ['static void WordGoto()\n{\n    char GOTO[] = "GOTO:";\n    char LOG[] = ".LOG";\n    char WhichPage[] = "page                                 ";\n    int i = 0;\n    (void)LOG;\n'
            + between(main, '        if (InStrng(GOTO, TextIn) > 0)', '        if (InStrng(Exrite, TextIn) > 0)', 'the word "GOTO:"') + '}\n']
    return ''.join(out)

RFO_STARTS = ('StartBatteryView', 'StartBlackboxView', 'StartJobsView', 'StartFilterView', 'DirStart', 'StartRescueView', 'StartServoView', 'StartTravelView', 'Start_RF_Governor',
              'Start_Gov_Global', 'StartRFRatesView', 'StartBeeperView', 'CheckStart', 'StartBackupView')
QUIET = ('SubTrimPageBack', 'DisplayCurveAndServoPos', 'UpdateSwitchesView', 'UpdateOneSwitchView', 'StartReverseView', 'StartPong', 'ShowMixValues', 'Force_ReDisplay', 'ShowServoPos',
         'ShowPIDBank', 'ShowRatesBank', 'ShowPIDAdvancedBank', 'ShowRatesAdvancedBank', 'ShowGOVBank', 'ShowGOV_Global_Bank', 'RfToolsRedraw', 'ClearText', 'UpdateModelsNameEveryWhere',
         'ForceDataRedisplay', 'SaveAllParameters', 'StartTXSetupView', 'ZeroGapStats', 'UndoNewVisit', 'ShowPipeState', 'ShowRFBank', 'ShowRFRate', 'BakOfferEdits', 'ToolsShowAgain',
         'CalHead', 'CalShow', 'CalShowLevel', 'CalGather', 'SaveLevelTrims', 'BasPageHead', 'BasRead', 'BasShow', 'BasGather', 'SaveBasics', 'EscCalStop', 'RfGatherStart', 'ReadRXOptionsView',
         'BuildDirectory', 'LoadFileSelector', 'StartBuddyListen', 'StartBasics3View', 'EndBasics3View')

HEAD = r'''
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#define FLASHMEM
#define FASTRUN
#define PROGMEM
#define DMAMEM
''' + VIEW_DEFINES + ''.join(define(v) for v in ('NORMAL', 'LISTENMODE', 'PONGMODE', 'MSP_INHIBIT_TELEMETRY', 'MSP_ENABLE_TELEMETRY')) + r'''
#define WHAHWHAHMSG 77
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
// ---- every call written down, in its order
static std::vector<std::string> ev;
static void EV(const std::string &s) { ev.push_back(s); }
static std::string Trace() { std::string t; for (size_t i = 0; i < ev.size(); ++i) { if (!t.empty()) t += "; "; t += ev[i]; } return t; }
static bool Has(const char *w) { return Trace().find(w) != std::string::npos; }
// ---- the transmitter's state
static int CurrentView = FRONTVIEW;
static uint8_t CurrentMode = NORMAL, PupilIsAlive = 7, MasterIsAlive = 7, SavedCurrentView = FRONTVIEW, PipeState = 0, RotorFlight_V = 2, ArmingChannel = 5, RfLeaveView = 0;
static uint8_t MixNumber = 1, LastMixNumber = 1, LastConnectionQuality = 9;
static uint32_t ModelNumber = 3, LastTimeRead = 99, LastShowTime = 99, BoxesLost = 0, CalReq = 0;
static bool BuddyPupilOnWireless = false, LedWasGreen = false, GPS_RX_FIX = true, ModelMatched = false, BoundFlag = false, MotorEnabled = false, QuestionOvertaken = false, QuestionClosedItself = false;
static bool RfLeaveAfterSave = false, RfHomeNotRead = false, LinkRatesToBanks = true, HelpTookRead = false, ForceVoltDisplay = false, ReadingaFile = false;
static bool Reading_PIDS_Now = false, Reading_RATES_Now = false, Reading_RATES_Advanced_Now = false, Reading_PIDS_Advanced_Now = false, Reading_GOV_Now = false, Reading_GOV_Config_Now = false;
static bool CalHave = true, Cal_Was_Edited = false, CalLevelKnown = true, Bas_Was_Edited = false, BasHave = true;
static void (*RfLeaveFn)() = nullptr;
static float GearRatio = 10.3f, RotorFlight_Version = 0, RFVersions[3] = {0, 2.2f, 2.3f};
enum { CAL_IDLE = 0, CAL_READ, CAL_ATT, CAL_CAL, CAL_CAL_WAIT, CAL_CAL_STORE, CAL_CAL_ATT, CAL_WRITE, CAL_STORE, CAL_VERIFY };
enum { BAS_IDLE = 0, BAS_READ_MIX };
static int CalStep = CAL_IDLE, BasStep = BAS_IDLE;
static char TextIn[600], ModelName[40] = "Goblin", TextFileName[40] = "", MOD[8], Mfiles[20], TheFilesList[150][24];
static char pRXSetupView[] = "page RXSetupView", pDataView[] = "page DataView", pFrontView[] = "page FrontView", pLogView[] = "page LogView";
static char CopyToAllBanks[] = "CopyAll", ModelsView_ModelNumber[] = "ModelNumber", MixesView_MixNumber[] = "MixNumber";
// ---- the stand-ins: each writes its name down; the few that answer are set by the scene
static bool confirmAnswer = true, saveAnswer = true, gatherAnswer = true, lostABox = false, fieldsMissed = false, logMustWait = false, safetyDefined = true, safetyOff = false, rxHasPipe = true;
static bool fsRefused = false, needsModel = false, pageJob = false, portsNeedModel = false, mayFly = false, saveLands = true;
static int fileRow = 0;
#define Q(n) static void n() { EV(#n); }
''' + ''.join('Q(%s) ' % n for n in QUIET) + r'''
static void SendCommand(char *c) { EV(std::string("cmd ") + c); }
static void SendValue(char *n, int v) { EV(std::string("val ") + n + "=" + std::to_string(v)); }
static void SendText(char *n, char *) { EV(std::string("txt ") + n); }
static int InStrng(char *a, char *b) { const char *p = strstr(b, a); return p ? (int)(p - b) + 1 : 0; }
static bool LogMustWait() { return logMustWait; }
static void LogText(char *t, uint16_t, bool) { EV(std::string("log ") + t); }
static void DeferLogText(const char *t, bool) { EV(std::string("kept ") + t); }
static bool ReadOneModel(uint32_t n) { EV("ReadOneModel " + std::to_string(n)); return true; }
static void DelayWithDog(uint32_t ms) { EV("DelayWithDog " + std::to_string(ms)); }
static void PlaySound(int) { EV("PlaySound"); }
static void MsgBox(char *page, char *) { EV(std::string("MsgBox ") + page); RfLeaveAfterSave = false; }
static bool GetConfirmation(char *page, char *) { EV(std::string("GetConfirmation ") + page); return confirmAnswer; }
static bool GetSaveOrDiscard(char *page, char *) { EV(std::string("GetSaveOrDiscard ") + page); return saveAnswer; }
static void AddParameterstoQueue(uint8_t id) { EV("AddParameterstoQueue " + std::to_string(id)); }
static void PipeOff() { EV("PipeOff"); PipeState = 0; }
static void PipeOn() { EV("PipeOn"); }
static bool RxHasPipe() { return rxHasPipe; }
static bool SafetyIsDefined() { return safetyDefined; }
static bool SafetyIsOff() { return safetyOff; }
static bool RFSettingsGather() { EV("RFSettingsGather"); return gatherAnswer; }
static bool FsEntryRefused() { return fsRefused; }
static void FsBusy(const char *) { EV("FsBusy"); }
static uint32_t MspAsk(int f, void *, int) { EV("MspAsk " + std::to_string(f)); return 1; }
static bool WorkLostABox() { return lostABox; }
static bool RfFieldsMissed(const char *) { return fieldsMissed; }
static const char *BasPageWord() { return "page BasicsView"; }
static bool BasPortsNeedModel(char *, size_t) { return portsNeedModel; }
static bool RfNeedsModel(char *, size_t) { return needsModel; }
static bool ModelSeemsArmed(char *, size_t) { return false; }
static bool RfPipeBlocked(char *, size_t) { return false; }
static bool RfMayFly() { return mayFly; }
static void RfSayQuietly(const char *) { EV("RfSayQuietly"); }
static bool RfPageJobRuns() { return pageJob; }
static bool saveHoldsBank = false, verifyPending = false, BlockBankChanges = false; static bool RfSaveHoldsBank() { return saveHoldsBank; } static bool RfVerifyPending() { return verifyPending; }
static bool HelpNameFrom(char *name) { const char *at = strstr(TextIn, "HelpView:"); if (!at || !at[9]) return false; strncpy(name, at + 9, 15); name[15] = 0; return true; }
static void NoteLogOpener(const char *w) { EV(std::string("NoteLogOpener ") + w); }
static int ChosenFileRow(char *) { return fileRow; }
// the pages the way back draws, and the ones the guide and the check open: each puts its page up
static void GuideShowAgain(bool tick) { EV(tick ? "GuideShowAgain ticked" : "GuideShowAgain not ticked"); CurrentView = GUIDEVIEW; }
static void CheckShowAgain(bool again) { EV(again ? "CheckShowAgain again" : "CheckShowAgain not again"); CurrentView = CHECKVIEW; }
#define S(n) static void n() { EV(#n); CurrentView = 200; }
''' + ''.join('S(%s) ' % n for n in RFO_STARTS) + r'''
static void RXOptionsViewStart() { EV("RXOptionsViewStart"); CurrentView = RXSETUPVIEW1; }
static void GotoModelsView() { EV("GotoModelsView"); CurrentView = MODELSVIEW; }
static void StartChooseImage() { EV("StartChooseImage"); }
// the viewer (LogFilesDisplay.h LogVIEWNew): its page, its view, and today's log when no file is named (LogFiles.h MakeTextFileName)
static void LogVIEWNew() { if (!TextFileName[0]) strcpy(TextFileName, "/log/13-12-26.LOG"); EV(std::string("LogVIEWNew ") + TextFileName); ReadingaFile = false; CurrentView = LOGVIEW; }
// THE FRONT PAGE: the stand-in does of the real routine what matters here - the view, and the stack emptied. (What the real one does for the
// Rotorflight pages - the pipe, the telemetry, the mode - and in which order: the sources, below.)
static void ViewCallClear();
static int frontCalls = 0;
static void GotoFrontView() { EV("GotoFrontView"); ++frontCalls; ViewCallClear(); CurrentView = FRONTVIEW; }
'''

TAIL = r'''
// ---- the screen's own part of Help, as its page files have it
static std::string screenReturn;
static void HelpPress(const char *page, const char *text) { screenReturn = page; snprintf(TextIn, sizeof(TextIn), "HelpView:%s", text); HelpWordCame(); }
static void ViewerOk() { snprintf(TextIn, sizeof(TextIn), "GOTO:%s", screenReturn.c_str()); WordGoto(); }
static void SaveLandsNow() { if (RfLeaveFn && RfLeaveAfterSave) { Cal_Was_Edited = Bas_Was_Edited = false; RfSavedThenLeave(CurrentView); } }   // (a page's save has worked: its poll says so)
static void OpenCal() { StartCalibrateView(); if (CurrentView == LEVELVIEW && CalStep == CAL_READ) CalStep = CAL_ATT; }   // (... and its read has come: OK waits for that)
static void OpenFrom(uint8_t from, uint8_t id) { RfOpenFrom(from, id); if (CurrentView == LEVELVIEW && CalStep == CAL_READ) CalStep = CAL_ATT; }
static void Fresh(int view)
{
    ev.clear(); frontCalls = 0; CurrentView = view; CurrentMode = NORMAL; saveHoldsBank = verifyPending = BlockBankChanges = false;
    Reading_PIDS_Now = Reading_RATES_Now = Reading_RATES_Advanced_Now = Reading_PIDS_Advanced_Now = Reading_GOV_Now = Reading_GOV_Config_Now = false; confirmAnswer = saveAnswer = gatherAnswer = true; lostABox = fieldsMissed = logMustWait = false;
    safetyDefined = true; safetyOff = false; rxHasPipe = true; fsRefused = needsModel = pageJob = portsNeedModel = mayFly = false; LedWasGreen = false; GPS_RX_FIX = true; MotorEnabled = false;
    ModelMatched = BoundFlag = false; PipeState = 0; QuestionOvertaken = QuestionClosedItself = false; RfLeaveAfterSave = false; RfLeaveFn = nullptr; RfHomeNotRead = false;
    Cal_Was_Edited = Bas_Was_Edited = false; CalHave = BasHave = true; CalStep = CAL_IDLE; BasStep = BAS_IDLE; HelpTookRead = false; TextIn[0] = 0; TextFileName[0] = 0; SavedCurrentView = FRONTVIEW;
    LastTimeRead = LastShowTime = 99; ReadingaFile = false; fileRow = 0; strcpy(TheFilesList[0], "11-12-26.LOG"); strcpy(TheFilesList[1], "MODELS.TXT"); screenReturn = "FrontView";
    RfHomeN = 0; RfOpening = false; ViewCallClear();
#ifndef OLD_TREE
    ViewHelpCaller = VIEW_NO_CALLER; ViewHelpOnLog = false;
#endif
}
static void T(const char *scene) { printf("T|%s|view %d: %s\n", scene, CurrentView, Trace().c_str()); }

// ============ 2. NOBODY TO GO BACK TO: the calls, for OLD (the same scenes run on the commit before by --old)
static void OldScenes()
{
    // the Rotorflight menu: opened from the front page; its OK there; its OK with the view set by hand; its OK's code on another page (a late press)
    Fresh(FRONTVIEW); RotorFlightStart(); T("rf menu opens from the front page");
    ev.clear(); RotorFlightEnd(); T("rf menu's OK, opened from the front page");
    Fresh(ROTORFLIGHTVIEW); RotorFlightEnd(); T("rf menu's OK, nothing noted");
    Fresh(PIDVIEW); RotorFlightEnd(); T("rf menu's OK code on another page");
    Fresh(RXSETUPVIEW); RotorFlightStart(); T("rf menu opens from the Model menu");
    Fresh(RXSETUPVIEW); ModelMatched = BoundFlag = true; PipeState = 2; rxHasPipe = true; RotorFlightStart(); T("rf menu opens from the Model menu, the pipe joined");
    Fresh(PIDVIEW); RotorFlightStart(); T("rf menu from a page behind it");
    // the refusal: on the Model menu and on a page behind the menu (the front page's: NewScenes - it is changed); with the model connected nothing
    Fresh(RXSETUPVIEW); MotorEnabled = true; RotorFlightStart(); T("rf refused on the Model menu");
    Fresh(PIDVIEW); safetyOff = true; RotorFlightStart(); T("rf refused on a page behind the menu");
    Fresh(FRONTVIEW); MotorEnabled = true; LedWasGreen = true; RotorFlightStart(); T("rf refused while connected");
    // Calibrate level: its view by hand (nothing noted) - no edits; edits and Discard; edits and Save (the save lands, the page closes); busy
    Fresh(LEVELVIEW); EndCalibrateView(); T("calibrate OK");
    Fresh(LEVELVIEW); Cal_Was_Edited = true; saveAnswer = false; EndCalibrateView(); T("calibrate OK, Discard");
    Fresh(LEVELVIEW); Cal_Was_Edited = true; EndCalibrateView(); SaveLandsNow(); T("calibrate OK, Save");
    Fresh(LEVELVIEW); CalStep = CAL_CAL; EndCalibrateView(); T("calibrate OK while it calibrates");
    Fresh(LEVELVIEW); Cal_Was_Edited = true; lostABox = true; EndCalibrateView(); T("calibrate OK, a box lost");
    Fresh(LEVELVIEW); MotorEnabled = true; EndCalibrateView(); T("calibrate OK, the menu refused");
    // ... opened from the guide and from the check: back there
    Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_CALIBRATE); T("calibrate opens from the guide");
    ev.clear(); EndCalibrateView(); T("calibrate OK, from the guide");
    Fresh(CHECKVIEW); OpenFrom(CHECKVIEW, RFO_CALIBRATE); ev.clear(); EndCalibrateView(); T("calibrate OK, from the check");
    Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_CHECK); CurrentView = CHECKVIEW; OpenFrom(CHECKVIEW, RFO_CALIBRATE); ev.clear(); EndCalibrateView(); T("calibrate OK, from the check from the guide");
    Fresh(GUIDEVIEW); fsRefused = true; OpenFrom(GUIDEVIEW, RFO_CALIBRATE); T("calibrate refused, from the guide");
    // ... its opening from the Settings page (what is sent, and the gather first)
    Fresh(RFSETUPVIEW); OpenCal(); T("calibrate opens from Settings");
    Fresh(RFSETUPVIEW); gatherAnswer = false; OpenCal(); T("calibrate from Settings, a box lost");
    // First-time basics: the same
    Fresh(BASICSVIEW); EndBasicsView(); T("basics OK");
    Fresh(BASICS2VIEW); Bas_Was_Edited = true; saveAnswer = false; EndBasicsView(); T("basics OK, Discard");
    Fresh(BASICSVIEW); Bas_Was_Edited = true; EndBasicsView(); SaveLandsNow(); T("basics OK, Save");
    Fresh(BASICSVIEW); BasHave = false; EndBasicsView(); T("basics OK, not read");
    Fresh(BASICSVIEW); Bas_Was_Edited = true; fieldsMissed = true; EndBasicsView(); T("basics OK, a box lost");
    Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_BASICS); T("basics opens from the guide");
    ev.clear(); EndBasicsView(); T("basics OK, from the guide");
    Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_BASICS); BasHave = false; ev.clear(); EndBasicsView(); T("basics OK, from the guide, not read");
    Fresh(CHECKVIEW); OpenFrom(CHECKVIEW, RFO_BASICS); ev.clear(); EndBasicsView(); T("basics OK, from the check");
    Fresh(RFSETUPVIEW); StartBasicsView(); T("basics opens from Settings");
    Fresh(RFSETUPVIEW); needsModel = true; StartBasicsView(); T("basics refused, from Settings");
    // a page's read failed (RF_SaveNow.h RfLeaveNotRead), nothing noted
    Fresh(BASICSVIEW); { char m[] = "x"; RfLeaveNotRead(m); } T("basics not read: left");
    // the Settings page's own OK
    Fresh(RFSETUPVIEW); EndRFSettingsView(); T("settings OK");
    // a page of the guide's own (RfBackHome) and a page the guide opened that is not Calibrate or Basics
    Fresh(CHECKVIEW); RfBackHome(); T("a tool's OK, nothing noted");
    Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_GOVERNOR); CurrentView = RFGOVERNORVIEW_PROFILE; ev.clear(); RotorFlightStart(); T("the governor's OK, from the guide");
    // the viewer's OK: a log opened by hand (nothing noted); Help in the plain case from several pages
    Fresh(LOGVIEW); strcpy(TextFileName, "/log/13-12-26.LOG"); screenReturn = "FrontView"; ViewerOk(); T("a log's OK, nothing noted");
    Fresh(DATAVIEW); StartLogFileView(); T("the log opened from another page");
    ViewerOk(); T("a log's OK, opened from another page");
    Fresh(MODELSVIEW); StartLogFileView(); T("the log's code on the Models page");
    Fresh(RXSETUPVIEW); StartLogFileView(); T("the log opens from the Model menu");
    for (int v : {RXSETUPVIEW, RXSETUPVIEW1, TXSETUPVIEW, PIDVIEW, DATAVIEW, FRONTVIEW, ROTORFLIGHTVIEW, RFSETUPVIEW, GUIDEVIEW, MODELSVIEW, IDCHECKVIEW, 200}) {
        Fresh(v); if (v == PIDVIEW) Reading_PIDS_Now = true;
        HelpPress("ThePage", "X.TXT"); Reading_PIDS_Now = false; ViewerOk();
        char n[40]; snprintf(n, sizeof(n), "help, plain, from view %d", v); T(n);
    }
    Fresh(RXSETUPVIEW); HelpPress("TypeView", "LIPO.TXT"); ViewerOk(); T("help on Batteries from the Model menu");
    Fresh(RXSETUPVIEW); strcpy(TextIn, "HelpView:"); HelpWordCame(); T("help with no name");
    Fresh(PIDVIEW); pageJob = true; HelpPress("PIDView", "PID.TXT"); T("help while a page's job runs");
    // Help's own help (asked on the viewer showing a help text), and the list's help: as ever
    Fresh(TXSETUPVIEW); HelpPress("TXSetupView", "TXSETUP.TXT"); HelpPress("FrontView", "LOG.TXT"); ViewerOk(); T("help, then the viewer's own help");
    Fresh(TXSETUPVIEW); HelpPress("TXSetupView", "TXSETUP.TXT"); StartLogFilesListScreen(); HelpPress("LogFiles", "LOGFILES.TXT"); ViewerOk(); T("help, Files, the list's help");
    // the Files list itself
    Fresh(TXSETUPVIEW); HelpPress("TXSetupView", "TXSETUP.TXT"); ev.clear(); StartLogFilesListScreen(); T("help, Files");
    Fresh(LOGVIEW); strcpy(TextFileName, "/log/13-12-26.LOG"); LedWasGreen = true; StartLogFilesListScreen(); T("Files with the model connected");
    // GPS with a fix (the first batch's)
    Fresh(DATAVIEW); GotoGPSView(); T("gps opens");
}
#ifndef OLD_TREE
static bool StackIs(std::initializer_list<uint8_t> want)
{
    if (ViewCallCount != want.size()) return false;
    size_t i = 0; for (uint8_t w : want) if (ViewCallStack[i++] != w) return false;
    return true;
}
static bool HomeIs(std::initializer_list<uint8_t> want)
{
    if (RfHomeN != want.size()) return false;
    size_t i = 0; for (uint8_t w : want) if (RfHome[i++] != w) return false;
    return true;
}
#define MENU_BACK "cmd page RXSetupView; UpdateModelsNameEveryWhere"
#define SETTINGS_DRAWN "cmd page RFSetupView; txt t11; txt Ratio; txt Arming; val sw0=1; txt t5; ShowRFBank; ShowRFRate"
#define RF_MENU_DRAWN "cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate"

static void NewScenes()
{
    // ============ D. THE ROTORFLIGHT MENU
    {
        // opened from the Model menu: noted; its OK - the gaps cleared, THE PIPE LET GO, THE TELEMETRY ENABLED, the Model menu - in that order, no front page
        Fresh(RXSETUPVIEW); RotorFlightStart(); CHECK(CurrentView == ROTORFLIGHTVIEW && StackIs({RXSETUPVIEW}));
        ev.clear(); RotorFlightEnd();
        CHECK(Trace() == "ZeroGapStats; PipeOff; AddParameterstoQueue 26; " MENU_BACK "; log Rotorflight OK: Model menu B216");
        CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0 && frontCalls == 0 && LastTimeRead == 0 && CurrentMode == NORMAL);
        // ... the pipe joined: let go (the stand-in's state, as the real PipeOff leaves it)
        Fresh(RXSETUPVIEW); ModelMatched = BoundFlag = true; PipeState = 2; RotorFlightStart(); CHECK(PipeState == 2); RotorFlightEnd(); CHECK(PipeState == 0 && CurrentView == RXSETUPVIEW);
        // ... a mode left standing by a page behind the menu: the normal mode, as the front page made it; a pupil's listening stays
        Fresh(RXSETUPVIEW); RotorFlightStart(); CurrentMode = PONGMODE; RotorFlightEnd(); CHECK(CurrentMode == NORMAL);
        Fresh(RXSETUPVIEW); RotorFlightStart(); CurrentMode = LISTENMODE; RotorFlightEnd(); CHECK(CurrentMode == LISTENMODE && CurrentView == RXSETUPVIEW);
        // WHILE ANYTHING HOLDS THE BANK SWITCH (a read's flag up, a save checked or read back, the block itself): THE FRONT PAGE, word for word as it was
        // (the five-second net that lets a stale block go never runs out on a page that keeps the pipe) - one line for the log, the note used up
        { bool *holds[] = {&BlockBankChanges, &saveHoldsBank, &verifyPending, &Reading_PIDS_Now, &Reading_PIDS_Advanced_Now, &Reading_RATES_Now, &Reading_RATES_Advanced_Now, &Reading_GOV_Now, &Reading_GOV_Config_Now};
          for (bool *h : holds) { Fresh(RXSETUPVIEW); ModelMatched = BoundFlag = true; PipeState = 2; RotorFlightStart(); *h = true; ev.clear(); RotorFlightEnd();
              CHECK(Trace() == "ZeroGapStats; log Rotorflight OK: bank held B216; GotoFrontView" && CurrentView == FRONTVIEW && ViewCallCount == 0 && frontCalls == 1 && *h); *h = false; } }
        // opened from the front page: nothing noted (and anything left on the stack goes); OK = the front page (OLD, above, word for word)
        Fresh(FRONTVIEW); ViewCallPush(RXSETUPVIEW1, RXSETUPVIEW); RotorFlightStart(); CHECK(CurrentView == ROTORFLIGHTVIEW && ViewCallCount == 0);
        ev.clear(); RotorFlightEnd(); CHECK(Trace() == "ZeroGapStats; GotoFrontView" && CurrentView == FRONTVIEW);
        // THE PAGES BEHIND THE MENU COME BACK BY RotorFlightStart TOO: no second note, and the first stays - Model menu > Rotorflight > PIDs > OK > OK
        Fresh(RXSETUPVIEW); RotorFlightStart();
        for (int v : {PIDVIEW, RATESVIEW_RF, RFSETUPVIEW, RFGOVERNORVIEW_PROFILE, TOOLSVIEW, LEVELVIEW, ROTORFLIGHTVIEW}) { CurrentView = v; RotorFlightStart(); CHECK(CurrentView == ROTORFLIGHTVIEW && StackIs({RXSETUPVIEW})); }
        RotorFlightEnd(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0 && frontCalls == 0);
        // ... and from the front page: Rotorflight > PIDs > OK > OK is the front page
        Fresh(FRONTVIEW); RotorFlightStart(); CurrentView = PIDVIEW; RotorFlightStart(); CHECK(ViewCallCount == 0); RotorFlightEnd(); CHECK(CurrentView == FRONTVIEW);
        // the menu NOT opened (refused): nothing noted
        Fresh(RXSETUPVIEW); MotorEnabled = true; RotorFlightStart(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0);
        Fresh(RXSETUPVIEW); safetyOff = true; LedWasGreen = true; RotorFlightStart(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0 && ev.empty());
        // the Model menu left by the front page between (the screen's restart): nothing stale
        Fresh(RXSETUPVIEW); RotorFlightStart(); GotoFrontView(); CurrentView = ROTORFLIGHTVIEW; ev.clear(); RotorFlightEnd(); CHECK(Trace() == "ZeroGapStats; GotoFrontView");
        // the OK's code on any page but the menu (a late press): the front page alone, whatever is noted
        for (int v = 0; v < 256; ++v) {
            if (v == ROTORFLIGHTVIEW) continue;
            Fresh(v); ViewCallPush(ROTORFLIGHTVIEW, RXSETUPVIEW); RotorFlightEnd();
            if (Trace() != "ZeroGapStats; GotoFrontView" || CurrentView != FRONTVIEW || ViewCallCount != 0) { CHECK(!"the menu's OK code on another page: the front page alone"); break; }
        }
        ++checks;
        // something on the stack that cannot have opened the menu: the front page, and all of it goes
        Fresh(ROTORFLIGHTVIEW); ViewCallPush(GPSVIEW, DATAVIEW); RotorFlightEnd(); CHECK(Trace() == "ZeroGapStats; GotoFrontView" && ViewCallCount == 0);
        // only the Model menu's view opens it for the stack
        for (int v = 0; v < 256; ++v) { ViewCallClear(); CurrentView = v; ViewRfMenuOpens(); if (ViewCallCount != (v == RXSETUPVIEW ? 1 : 0)) { CHECK(!"ViewRfMenuOpens: the Model menu's view alone"); break; } }
        ++checks;
        // the model may fly (the menu itself does not open then - but a line for the log is never written to the card in the air)
        Fresh(RXSETUPVIEW); RotorFlightStart(); logMustWait = true; ev.clear(); RotorFlightEnd(); CHECK(ev.back() == "kept Rotorflight OK: Model menu B216" && !Has("log "));
        // THE REFUSAL ASKED ON THE FRONT PAGE: the box goes back to the front page, drawn again as that page is (it went to the Model menu's page)
        Fresh(FRONTVIEW); MotorEnabled = true; RotorFlightStart(); CHECK(Trace() == "MsgBox page FrontView; GotoFrontView" && CurrentView == FRONTVIEW);
        Fresh(FRONTVIEW); safetyOff = true; RotorFlightStart(); CHECK(Trace() == "MsgBox page FrontView; GotoFrontView" && CurrentView == FRONTVIEW);
        // ... a page that came over the box: not drawn over
        Fresh(FRONTVIEW); MotorEnabled = true; QuestionOvertaken = true; RotorFlightStart(); CHECK(Trace() == "MsgBox page FrontView" && frontCalls == 0);
    }
    // ============ E. CALIBRATE LEVEL, OPENED FROM THE SETTINGS PAGE
    {
        const std::string back = std::string(SETTINGS_DRAWN) + "; log OK page " + std::to_string(LEVELVIEW) + ": back to Settings B216";
        // what the Settings page's own button draws - the way back must be exactly that
        Fresh(ROTORFLIGHTVIEW); StartRFSettingsView(); CHECK(Trace() == SETTINGS_DRAWN && CurrentView == RFSETUPVIEW);
        // opened: the gather FIRST (the Settings page's boxes taken and saved), then the note, then the page
        Fresh(RFSETUPVIEW); OpenCal(); CHECK(ev[0] == "RFSettingsGather" && ev[1] == "cmd page LevelView" && CurrentView == LEVELVIEW && HomeIs({RFSETUPVIEW}));
        // OK, no edits
        ev.clear(); EndCalibrateView(); CHECK(Trace() == "UndoNewVisit; " + back && CurrentView == RFSETUPVIEW && RfHomeN == 0 && CalStep == CAL_IDLE);
        // ... and the Settings page's own OK then goes to the menu, as ever
        ev.clear(); EndRFSettingsView(); CHECK(Trace() == "RFSettingsGather; UndoNewVisit; " RF_MENU_DRAWN && CurrentView == ROTORFLIGHTVIEW);
        // OK with edits, Discard: the question, then back
        Fresh(RFSETUPVIEW); OpenCal(); Cal_Was_Edited = true; saveAnswer = false; ev.clear(); EndCalibrateView();
        CHECK(Trace() == "CalGather; GetSaveOrDiscard page LevelView; UndoNewVisit; " + back && CurrentView == RFSETUPVIEW && !Cal_Was_Edited);
        // OK with edits, Save: the save runs and THE PAGE STAYS until it has worked - only then back
        Fresh(RFSETUPVIEW); OpenCal(); Cal_Was_Edited = true; ev.clear(); EndCalibrateView();
        CHECK(Trace() == "CalGather; GetSaveOrDiscard page LevelView; CalHead; CalShow; SaveLevelTrims" && CurrentView == LEVELVIEW && HomeIs({RFSETUPVIEW}) && RfLeaveAfterSave);
        ev.clear(); SaveLandsNow(); CHECK(Trace() == "UndoNewVisit; " + back && CurrentView == RFSETUPVIEW && RfHomeN == 0);
        // ... a question that closed itself: nothing saved, nothing thrown away, the page stays, the way back still there
        Fresh(RFSETUPVIEW); OpenCal(); Cal_Was_Edited = true; saveAnswer = false; QuestionClosedItself = true; ev.clear(); EndCalibrateView();
        CHECK(CurrentView == LEVELVIEW && HomeIs({RFSETUPVIEW}) && Cal_Was_Edited && !Has("page RFSetupView"));
        // its read is still out: OK waits
        Fresh(RFSETUPVIEW); StartCalibrateView(); CHECK(CalStep == CAL_READ); ev.clear(); EndCalibrateView(); CHECK(ev.empty() && CurrentView == LEVELVIEW && HomeIs({RFSETUPVIEW}));
        // a calibration or a save runs: OK waits (nothing done), the way back still there; a box lost: the same
        Fresh(RFSETUPVIEW); OpenCal(); CalStep = CAL_WRITE; ev.clear(); EndCalibrateView(); CHECK(ev.empty() && CurrentView == LEVELVIEW && HomeIs({RFSETUPVIEW}));
        CalStep = CAL_IDLE; Cal_Was_Edited = true; lostABox = true; EndCalibrateView(); CHECK(CurrentView == LEVELVIEW && HomeIs({RFSETUPVIEW}) && !Has("GetSaveOrDiscard"));
        // the menu's refusal (the motor on, the safety off) stands in front of the way back: the page stays, the note stays
        Fresh(RFSETUPVIEW); OpenCal(); MotorEnabled = true; LedWasGreen = true; ev.clear(); EndCalibrateView(); CHECK(ev.empty() && CurrentView == LEVELVIEW && HomeIs({RFSETUPVIEW}));
        MotorEnabled = false; EndCalibrateView(); CHECK(CurrentView == RFSETUPVIEW && RfHomeN == 0);
        // NOT opened: nothing noted - the Settings page's gather lost a box; the page's own refusal
        Fresh(RFSETUPVIEW); gatherAnswer = false; OpenCal(); CHECK(CurrentView == RFSETUPVIEW && RfHomeN == 0);
        Fresh(RFSETUPVIEW); fsRefused = true; OpenCal(); CHECK(CurrentView == RFSETUPVIEW && RfHomeN == 0 && ev.empty());
        // opened from the guide, from the check: THEIR way back, as before (OLD holds the calls), and nothing of the Settings page's
        Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_CALIBRATE); CHECK(HomeIs({GUIDEVIEW})); EndCalibrateView(); CHECK(CurrentView == GUIDEVIEW && !Has("RFSetupView"));
        Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_CHECK); CurrentView = CHECKVIEW; OpenFrom(CHECKVIEW, RFO_CALIBRATE); CHECK(HomeIs({GUIDEVIEW, CHECKVIEW}));
        EndCalibrateView(); CHECK(CurrentView == CHECKVIEW && HomeIs({GUIDEVIEW}) && !Has("RFSetupView"));
        // the guide's two places taken (the guide, the check), the Settings page between: no room - nothing noted, the check's way back as before
        Fresh(RFSETUPVIEW); RfHome[0] = GUIDEVIEW; RfHome[1] = CHECKVIEW; RfHomeN = 2; OpenCal(); CHECK(HomeIs({GUIDEVIEW, CHECKVIEW}));
        ev.clear(); EndCalibrateView(); CHECK(CurrentView == CHECKVIEW && Trace() == "UndoNewVisit; CheckShowAgain again");
        // the Settings page opened from the guide (RFO_SETTINGS), Calibrate from there: Calibrate > Settings > the guide
        Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_SETTINGS); CHECK(CurrentView == RFSETUPVIEW && HomeIs({GUIDEVIEW})); OpenCal(); CHECK(HomeIs({GUIDEVIEW, RFSETUPVIEW}));
        EndCalibrateView(); CHECK(CurrentView == RFSETUPVIEW && HomeIs({GUIDEVIEW})); ev.clear(); EndRFSettingsView(); CHECK(CurrentView == GUIDEVIEW && Trace() == "RFSettingsGather; UndoNewVisit; GuideShowAgain ticked");
        // A NOTE LEFT UNDER ANOTHER PAGE (the page was left some other way) is let go: that page's OK goes to the menu, as before - for every view
        for (int v = 1; v < 256; ++v) {
            const bool its = v == LEVELVIEW || v == BASICSVIEW || v == BASICS2VIEW || v == PORTSVIEW || v == ESCCALVIEW, fresh = v == RXSETUPVIEW || v == ROTORFLIGHTVIEW || v == TOOLSVIEW;
            Fresh(v); RfHome[0] = RFSETUPVIEW; RfHomeN = 1; RotorFlightStart();
            if (RfHomeN != 0 || CurrentView != (its ? RFSETUPVIEW : ROTORFLIGHTVIEW) || Has("page RFSetupView") != its || (!its && Trace() != "UndoNewVisit; " RF_MENU_DRAWN)) { printf("view %d\n", v); CHECK(!"a note of the Settings page under a page that is not its own"); break; }
            (void)fresh;
        }
        ++checks;
        // ... with the guide beneath it: the guide's way back, as before
        Fresh(PIDVIEW); RfHome[0] = GUIDEVIEW; RfHome[1] = RFSETUPVIEW; RfHomeN = 2; RotorFlightStart(); CHECK(CurrentView == GUIDEVIEW && RfHomeN == 0 && Trace() == "UndoNewVisit; GuideShowAgain ticked");
        // ... and a tool's own OK finds it: Guide & checks, as with nothing noted
        Fresh(CHECKVIEW); RfHome[0] = RFSETUPVIEW; RfHomeN = 1; RfBackHome(); CHECK(Trace() == "ToolsShowAgain" && RfHomeN == 0);
        // only the Settings page's own view notes it, and never during an opening by the guide
        for (int v = 0; v < 256; ++v) { Fresh(v); RfFromSettings(); if (RfHomeN != (v == RFSETUPVIEW ? 1 : 0)) { CHECK(!"RfFromSettings: the Settings page's view alone"); break; } }
        ++checks;
        Fresh(RFSETUPVIEW); RfOpening = true; RfFromSettings(); CHECK(RfHomeN == 0); RfOpening = false;
        // the model may fly: the line is kept
        Fresh(RFSETUPVIEW); OpenCal(); logMustWait = true; ev.clear(); EndCalibrateView(); CHECK(Has("kept OK page 74: back to Settings B216") && !Has("log "));
        char l[64]; snprintf(l, sizeof(l), "OK page %u: back to Settings B216", 255u); CHECK(strlen(l) <= 36);
    }
    // ============ F. FIRST-TIME BASICS, OPENED FROM THE SETTINGS PAGE
    {
        auto back = [](int page) { return std::string("UndoNewVisit; " SETTINGS_DRAWN "; log OK page ") + std::to_string(page) + ": back to Settings B216"; };
        Fresh(RFSETUPVIEW); StartBasicsView(); CHECK(ev[0] == "RFSettingsGather" && ev[1] == "cmd page BasicsView" && CurrentView == BASICSVIEW && HomeIs({RFSETUPVIEW}));
        ev.clear(); EndBasicsView(); CHECK(Trace() == "EscCalStop; " + back(BASICSVIEW) && CurrentView == RFSETUPVIEW && RfHomeN == 0 && !RfHomeNotRead);
        // from each of its four pages
        for (int v : {BASICS2VIEW, PORTSVIEW, ESCCALVIEW}) { Fresh(RFSETUPVIEW); StartBasicsView(); CurrentView = v; ev.clear(); EndBasicsView(); CHECK(Trace() == "EscCalStop; " + back(v) && CurrentView == RFSETUPVIEW); }
        // edits: Discard; Save (the page stays until the save has worked)
        Fresh(RFSETUPVIEW); StartBasicsView(); Bas_Was_Edited = true; saveAnswer = false; ev.clear(); EndBasicsView();
        CHECK(Trace() == "EscCalStop; RfGatherStart; BasGather; GetSaveOrDiscard page BasicsView; " + back(BASICSVIEW) && CurrentView == RFSETUPVIEW);
        Fresh(RFSETUPVIEW); StartBasicsView(); Bas_Was_Edited = true; ev.clear(); EndBasicsView();
        CHECK(Trace() == "EscCalStop; RfGatherStart; BasGather; GetSaveOrDiscard page BasicsView; BasPageHead; BasShow; SaveBasics" && CurrentView == BASICSVIEW && HomeIs({RFSETUPVIEW}));
        ev.clear(); SaveLandsNow(); CHECK(Trace() == "EscCalStop; " + back(BASICSVIEW) && CurrentView == RFSETUPVIEW && RfHomeN == 0);
        // a box lost: the page not left, the way back still there
        Fresh(RFSETUPVIEW); StartBasicsView(); Bas_Was_Edited = true; fieldsMissed = true; EndBasicsView(); CHECK(CurrentView == BASICSVIEW && HomeIs({RFSETUPVIEW}));
        // the page could not be read: back to the Settings page all the same (nothing to tick there), the flag down again behind it
        Fresh(RFSETUPVIEW); StartBasicsView(); BasHave = false; EndBasicsView(); CHECK(CurrentView == RFSETUPVIEW && !RfHomeNotRead);
        // ... its read failed (RfLeaveNotRead): the box, then the Settings page - "left"
        Fresh(RFSETUPVIEW); StartBasicsView(); ev.clear(); { char m[] = "x"; CHECK(RfLeaveNotRead(m)); } CHECK(Trace() == "MsgBox page RFView; " + back(BASICSVIEW) && CurrentView == RFSETUPVIEW);
        // NOT opened (its refusal, the gather): nothing noted
        Fresh(RFSETUPVIEW); needsModel = true; StartBasicsView(); CHECK(CurrentView == RFSETUPVIEW && RfHomeN == 0);
        Fresh(RFSETUPVIEW); gatherAnswer = false; StartBasicsView(); CHECK(CurrentView == RFSETUPVIEW && RfHomeN == 0);
        // from the guide: the guide, ticked - and NOT ticked when the page could not be read (the seventeenth review's rule stands)
        Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_BASICS); ev.clear(); EndBasicsView(); CHECK(Trace() == "EscCalStop; UndoNewVisit; GuideShowAgain ticked");
        Fresh(GUIDEVIEW); OpenFrom(GUIDEVIEW, RFO_BASICS); BasHave = false; ev.clear(); EndBasicsView(); CHECK(Trace() == "EscCalStop; UndoNewVisit; GuideShowAgain not ticked");
        // Settings > Basics > back > Calibrate > back > OK: the menu, nothing left
        Fresh(RFSETUPVIEW); StartBasicsView(); EndBasicsView(); OpenCal(); EndCalibrateView(); CHECK(CurrentView == RFSETUPVIEW && RfHomeN == 0); EndRFSettingsView(); CHECK(CurrentView == ROTORFLIGHTVIEW);
    }
    // ============ THE WHOLE ROAD: Model menu > Rotorflight > Settings > Calibrate > OK > OK > OK: the Model menu, the front page never shown
    {
        Fresh(RXSETUPVIEW); RotorFlightStart(); StartRFSettingsView(); OpenCal(); CHECK(StackIs({RXSETUPVIEW}) && HomeIs({RFSETUPVIEW}));
        EndCalibrateView(); CHECK(CurrentView == RFSETUPVIEW); EndRFSettingsView(); CHECK(CurrentView == ROTORFLIGHTVIEW && StackIs({RXSETUPVIEW}) && RfHomeN == 0);
        RotorFlightEnd(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0 && frontCalls == 0);
    }
    // ============ TODAY'S LOG, FROM THE MODEL MENU
    {
        Fresh(RXSETUPVIEW); StartLogFileView(); CHECK(CurrentView == LOGVIEW && StackIs({RXSETUPVIEW}) && Trace() == "LogVIEWNew /log/13-12-26.LOG");
        ev.clear(); ViewerOk();   // (the screen names whatever page a Help button last named: "FrontView" here)
        CHECK(Trace() == "log Log OK: Model menu B216; cmd page RXSetupView; cmd page RXSetupView" && CurrentView == RXSETUPVIEW && SavedCurrentView == RXSETUPVIEW && ViewCallCount == 0 && frontCalls == 0);
        // ... the same lines Help's way back to the Model menu has always used (but for the log's line)
        Fresh(RXSETUPVIEW); HelpPress("RXSetupView", "RXSETUP.TXT"); ev.clear(); ViewerOk(); CHECK(Trace() == "cmd page RXSetupView; cmd page RXSetupView" && CurrentView == RXSETUPVIEW);
        // another day's log picked from Files: its OK goes to the Model menu too
        Fresh(RXSETUPVIEW); StartLogFileView(); StartLogFilesListScreen(); CHECK(CurrentView == LOGFILESLISTVIEW && StackIs({RXSETUPVIEW})); LoadNewLogFile(); CHECK(!strcmp(TextFileName, "11-12-26.LOG"));
        ViewerOk(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0);
        // in the air (the Log button works with the model connected): the line kept
        Fresh(RXSETUPVIEW); StartLogFileView(); logMustWait = true; ev.clear(); ViewerOk(); CHECK(Has("kept Log OK: Model menu B216") && !Has("log "));
        // the code on the Models page: not obeyed, nothing noted
        Fresh(MODELSVIEW); StartLogFileView(); CHECK(CurrentView == MODELSVIEW && ViewCallCount == 0);
        // HELP ASKED ON THE LOG: its OK shows the log again (it went to the front page) - and the log's OK then still knows the Model menu
        Fresh(RXSETUPVIEW); StartLogFileView(); HelpPress("FrontView", "LOG.TXT"); CHECK(CurrentView == LOGVIEW && !strcmp(TextFileName, "LOG.TXT") && StackIs({RXSETUPVIEW}));
        ev.clear(); ViewerOk(); CHECK(Trace() == "cmd page LogView; LogVIEWNew /log/13-12-26.LOG; ClearText" && CurrentView == LOGVIEW && frontCalls == 0 && StackIs({RXSETUPVIEW}));
        ev.clear(); ViewerOk(); CHECK(CurrentView == RXSETUPVIEW && ViewCallCount == 0 && frontCalls == 0);
        // ... the log of ANOTHER day: that one again
        Fresh(RXSETUPVIEW); StartLogFileView(); StartLogFilesListScreen(); LoadNewLogFile(); HelpPress("FrontView", "LOG.TXT"); ev.clear(); ViewerOk(); CHECK(Has("LogVIEWNew 11-12-26.LOG") && CurrentView == LOGVIEW);
        // ... Help on the log, then its Files (help texts), another text, OK: the log again; OK: the Model menu. NO GOING ROUND: every OK ends somewhere new
        Fresh(RXSETUPVIEW); StartLogFileView(); HelpPress("FrontView", "LOG.TXT"); StartLogFilesListScreen(); fileRow = 1; LoadNewLogFile(); CHECK(!strcmp(TextFileName, "MODELS.TXT"));
        ViewerOk(); CHECK(CurrentView == LOGVIEW && !strcmp(TextFileName, "/log/13-12-26.LOG")); ViewerOk(); CHECK(CurrentView == RXSETUPVIEW);
        // ... Help on the log, and Help again on the help text: one OK - the log; the next - out
        Fresh(RXSETUPVIEW); StartLogFileView(); HelpPress("FrontView", "LOG.TXT"); HelpPress("FrontView", "LOG.TXT"); ViewerOk(); CHECK(CurrentView == LOGVIEW && !strcmp(TextFileName, "/log/13-12-26.LOG"));
        ViewerOk(); CHECK(CurrentView == RXSETUPVIEW);
        // ... Help on the log, and the viewer left by the front page (the screen's restart): the next Help, on another page, goes back to THAT page
        Fresh(RXSETUPVIEW); StartLogFileView(); HelpPress("FrontView", "LOG.TXT"); GotoFrontView(); CurrentView = TXSETUPVIEW; HelpPress("TXSetupView", "TXSETUP.TXT"); ev.clear(); ViewerOk();
        CHECK(CurrentView == TXSETUPVIEW && ev[0] == "cmd page TXSetupView" && !Has("LogVIEWNew"));
        // ... Help on the log whose word came with no name (nothing opens): the log's own OK leaves, and leaves no note behind
        Fresh(RXSETUPVIEW); StartLogFileView(); strcpy(TextIn, "HelpView:"); HelpWordCame(); CHECK(CurrentView == LOGVIEW && ViewHelpOnLog); ViewerOk();
        CHECK(CurrentView == RXSETUPVIEW && !ViewHelpOnLog && ViewHelpCaller == VIEW_NO_CALLER);
        // a log with nothing noted (opened by a misread code from another page): Telemetry, as before (OLD)
    }
    // ============ H. HELP, THEN "FILES", THEN OK, OK: THE PAGE THAT ASKED (it was the front page)
    {
        for (int v : {TXSETUPVIEW, PIDVIEW, MODELSVIEW, DATAVIEW, ROTORFLIGHTVIEW, RFSETUPVIEW, GUIDEVIEW, RXSETUPVIEW1}) {
            // the plain way back from this page - what the way back behind Files must be, word for word
            Fresh(v); HelpPress("ThePage", "X.TXT"); ev.clear(); ViewerOk(); const std::string plain = Trace();
            Fresh(v); HelpPress("ThePage", "X.TXT"); StartLogFilesListScreen(); CHECK(SavedCurrentView == LOGVIEW);   // (the list's own line, untouched)
            EndLogFilesListScreen(); ev.clear(); ViewerOk();
            CHECK(Trace() == plain && CurrentView == v && frontCalls == 0);
            // ... another help text picked from the list first
            Fresh(v); HelpPress("ThePage", "X.TXT"); StartLogFilesListScreen(); fileRow = 1; LoadNewLogFile(); ev.clear(); ViewerOk(); CHECK(Trace() == plain && CurrentView == v);
        }
        // the Model menu and the front page too
        Fresh(RXSETUPVIEW); HelpPress("RXSetupView", "RXSETUP.TXT"); StartLogFilesListScreen(); EndLogFilesListScreen(); ViewerOk(); CHECK(CurrentView == RXSETUPVIEW && frontCalls == 0);
        Fresh(FRONTVIEW); HelpPress("FrontView", "FRONT.TXT"); StartLogFilesListScreen(); EndLogFilesListScreen(); ev.clear(); ViewerOk(); CHECK(CurrentView == FRONTVIEW && Has("GotoFrontView"));
        // a read was open when Help was asked: read again behind Files too
        Fresh(PIDVIEW); Reading_PIDS_Now = true; HelpPress("PIDView", "PID.TXT"); Reading_PIDS_Now = false; StartLogFilesListScreen(); EndLogFilesListScreen(); ev.clear(); ViewerOk(); CHECK(Has("ShowPIDBank") && CurrentView == PIDVIEW);
        // NO GOING ROUND: the note is used once. The list's own help, the viewer's own help: the front page, as ever (OLD has the calls)
        Fresh(TXSETUPVIEW); HelpPress("TXSetupView", "TXSETUP.TXT"); StartLogFilesListScreen(); EndLogFilesListScreen(); ViewerOk(); CHECK(CurrentView == TXSETUPVIEW && ViewHelpCaller == VIEW_NO_CALLER);
        Fresh(TXSETUPVIEW); HelpPress("TXSetupView", "TXSETUP.TXT"); HelpPress("FrontView", "LOG.TXT"); ViewerOk(); CHECK(CurrentView == FRONTVIEW);
        Fresh(TXSETUPVIEW); HelpPress("TXSetupView", "TXSETUP.TXT"); StartLogFilesListScreen(); EndLogFilesListScreen(); HelpPress("FrontView", "LOG.TXT"); ViewerOk(); CHECK(CurrentView == FRONTVIEW);
        // a help closed the plain way leaves nothing behind for a LATER viewer: a log picked from Files with an old note standing - Telemetry or the Model menu, never the old page
        Fresh(TXSETUPVIEW); HelpPress("TXSetupView", "TXSETUP.TXT"); ViewerOk(); CurrentView = RXSETUPVIEW; StartLogFileView(); StartLogFilesListScreen(); LoadNewLogFile(); ViewerOk(); CHECK(CurrentView == RXSETUPVIEW);
        // every view: Help > Files > OK > OK never ends on the viewer or the list, and ends on the page that asked or on the front page
        for (int v = 1; v < 256; ++v) {
            if (v == LOGVIEW || v == LOGFILESLISTVIEW || v == HELP_VIEW) continue;
            Fresh(v); HelpPress("ThePage", "X.TXT"); if (CurrentView != LOGVIEW) continue;
            StartLogFilesListScreen(); EndLogFilesListScreen(); ViewerOk();
            if (CurrentView != v && CurrentView != FRONTVIEW && !(v == RXSETUPVIEW1)) { printf("view %d -> %d\n", v, CurrentView); CHECK(!"Help > Files > OK > OK: the page that asked"); break; }
        }
        ++checks;
    }
    // ============ HELP ON MODEL IDS: its own page (the screen names the Model menu's)
    {
        Fresh(MODELIDVIEW); HelpPress("RXSetupView", "IDS.TXT"); ev.clear(); ViewerOk(); CHECK(Trace() == "cmd page IDsStartView; ClearText" && CurrentView == MODELIDVIEW);
        Fresh(MODELIDVIEW); HelpPress("RXSetupView", "IDS.TXT"); StartLogFilesListScreen(); EndLogFilesListScreen(); ev.clear(); ViewerOk(); CHECK(Trace() == "cmd page IDsStartView; ClearText" && CurrentView == MODELIDVIEW);
        // every other view keeps the page the screen names
        for (int v : {RXSETUPVIEW, TXSETUPVIEW, IDCHECKVIEW, PIDVIEW}) { Fresh(v); HelpPress("ThePage", "X.TXT"); ev.clear(); ViewerOk(); CHECK(ev[0] == "cmd page ThePage"); }
    }
    // ============ "CONTINUE WITHOUT GPS FIX?" ANSWERED NO: Telemetry again (it showed the Model menu's page under Telemetry's view)
    {
        Fresh(DATAVIEW); GPS_RX_FIX = false; confirmAnswer = false; GotoGPSView();
        CHECK(Trace() == "GetConfirmation page DataView; ForceDataRedisplay" && CurrentView == DATAVIEW && LastShowTime == 0 && ViewCallCount == 0);
        // Yes: the GPS page, noted (the question's page goes back first, as any question's does)
        Fresh(DATAVIEW); GPS_RX_FIX = false; GotoGPSView(); CHECK(Trace() == "GetConfirmation page DataView; cmd page GPSView" && CurrentView == GPSVIEW && StackIs({DATAVIEW}));
        // asked from any other view (a late press): the Model menu's page, as before, nothing drawn
        Fresh(TXSETUPVIEW); GPS_RX_FIX = false; confirmAnswer = false; GotoGPSView(); CHECK(Trace() == "GetConfirmation page RXSetupView" && CurrentView == TXSETUPVIEW);
    }
}
#endif
int main()
{
    OldScenes();
#ifndef OLD_TREE
    NewScenes();
#endif
    printf("test_viewreturn_rf (run): %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''

def build_and_run(tc, old):
    prog = HEAD + pieces(tc) + TAIL
    d = tempfile.mkdtemp()
    open(os.path.join(d, 't.cpp'), 'w').write(prog)
    r = subprocess.run(['c++', '-std=c++17', '-Wall', '-Wno-unused-function', '-Wno-unused-variable', '-Wno-unused-but-set-variable', '-Wno-unused-parameter', '-Wno-format-security', '-Wno-writable-strings',
                        '-fsanitize=address,undefined'] + (['-DOLD_TREE'] if old else []) + ['-o', os.path.join(d, 't'), os.path.join(d, 't.cpp')], capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[:6000]); print('FAIL: the lifted code does not compile (%s) - %s' % ('the old tree' if old else 'this tree', os.path.join(d, 't.cpp'))); sys.exit(1)
    r = subprocess.run([os.path.join(d, 't')], capture_output=True, text=True)
    traces = {}
    for l in r.stdout.split('\n'):
        if l.startswith('T|'):
            _, scene, t = l.split('|', 2); traces[scene] = t
            if SHOW: print('  %s%r: %r,' % ('(old) ' if old else '', scene, t))
        elif l: print(l)
    if r.stderr.strip(): print(r.stderr[:3000])
    return r.returncode == 0 and not r.stderr.strip(), traces

# 2. WHAT EVERY ONE OF THESE DID BEFORE THIS WORK - written down from commit c74200d (the first batch) by this test's --old --show
OLD = {
    'rf menu opens from the front page': 'view 47: UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    "rf menu's OK, opened from the front page": 'view 0: ZeroGapStats; GotoFrontView',
    "rf menu's OK, nothing noted": 'view 0: ZeroGapStats; GotoFrontView',
    "rf menu's OK code on another page": 'view 0: ZeroGapStats; GotoFrontView',
    'rf menu opens from the Model menu': 'view 47: UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'rf menu opens from the Model menu, the pipe joined': 'view 47: UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate; BakOfferEdits',
    'rf menu from a page behind it': 'view 47: UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'rf refused on the Model menu': 'view 31: MsgBox page RXSetupView',
    'rf refused on a page behind the menu': 'view 45: MsgBox page RXSetupView',
    'rf refused while connected': 'view 0: ',
    'calibrate OK': 'view 47: UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'calibrate OK, Discard': 'view 47: CalGather; GetSaveOrDiscard page LevelView; UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'calibrate OK, Save': 'view 47: CalGather; GetSaveOrDiscard page LevelView; CalHead; CalShow; SaveLevelTrims; UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'calibrate OK while it calibrates': 'view 74: ',
    'calibrate OK, a box lost': 'view 74: CalGather',
    'calibrate OK, the menu refused': 'view 74: MsgBox page RXSetupView',
    'calibrate opens from the guide': 'view 74: cmd page LevelView; CalHead; CalShowLevel; FsBusy; MspAsk 240',
    'calibrate OK, from the guide': 'view 89: UndoNewVisit; GuideShowAgain ticked',
    'calibrate OK, from the check': 'view 86: UndoNewVisit; CheckShowAgain again',
    'calibrate OK, from the check from the guide': 'view 86: UndoNewVisit; CheckShowAgain again',
    'calibrate refused, from the guide': 'view 89: GuideShowAgain not ticked',
    'calibrate opens from Settings': 'view 74: RFSettingsGather; cmd page LevelView; CalHead; CalShowLevel; FsBusy; MspAsk 240',
    'calibrate from Settings, a box lost': 'view 61: RFSettingsGather',
    'basics OK': 'view 47: EscCalStop; UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'basics OK, Discard': 'view 47: EscCalStop; RfGatherStart; BasGather; GetSaveOrDiscard page BasicsView; UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'basics OK, Save': 'view 47: EscCalStop; RfGatherStart; BasGather; GetSaveOrDiscard page BasicsView; BasPageHead; BasShow; SaveBasics; EscCalStop; UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'basics OK, not read': 'view 47: EscCalStop; UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'basics OK, a box lost': 'view 77: EscCalStop; RfGatherStart; BasGather',
    'basics opens from the guide': 'view 77: cmd page BasicsView; BasPageHead; BasRead',
    'basics OK, from the guide': 'view 89: EscCalStop; UndoNewVisit; GuideShowAgain ticked',
    'basics OK, from the guide, not read': 'view 89: EscCalStop; UndoNewVisit; GuideShowAgain not ticked',
    'basics OK, from the check': 'view 86: EscCalStop; UndoNewVisit; CheckShowAgain again',
    'basics opens from Settings': 'view 77: RFSettingsGather; cmd page BasicsView; BasPageHead; BasRead',
    'basics refused, from Settings': 'view 61: PlaySound; MsgBox page RFSetupView',
    'basics not read: left': 'view 47: MsgBox page RFView; UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    'settings OK': 'view 47: RFSettingsGather; UndoNewVisit; cmd page RFView; PipeOn; ShowPipeState; AddParameterstoQueue 25; txt t11; ShowRFBank; ShowRFRate',
    "a tool's OK, nothing noted": 'view 86: ToolsShowAgain',
    "the governor's OK, from the guide": 'view 89: UndoNewVisit; GuideShowAgain ticked',
    "a log's OK, nothing noted": 'view 9: cmd page DataView; ForceDataRedisplay; ClearText',
    'the log opened from another page': 'view 23: LogVIEWNew /log/13-12-26.LOG',
    "a log's OK, opened from another page": 'view 9: LogVIEWNew /log/13-12-26.LOG; cmd page DataView; ForceDataRedisplay; ClearText',
    "the log's code on the Models page": 'view 5: NoteLogOpener code 18 ignored',
    'the log opens from the Model menu': 'view 23: LogVIEWNew /log/13-12-26.LOG',
    'help, plain, from view 31': 'view 31: LogVIEWNew X.TXT; cmd page ThePage; cmd page RXSetupView',
    'help, plain, from view 28': 'view 28: ReadRXOptionsView; LogVIEWNew X.TXT; cmd page ThePage; RXOptionsViewStart; ClearText',
    'help, plain, from view 7': 'view 7: LogVIEWNew X.TXT; cmd page ThePage; ClearText',
    'help, plain, from view 45': 'view 45: LogVIEWNew X.TXT; cmd page ThePage; ShowPIDBank; ClearText',
    'help, plain, from view 9': 'view 9: LogVIEWNew X.TXT; cmd page ThePage; ForceDataRedisplay; ClearText',
    'help, plain, from view 0': 'view 0: LogVIEWNew X.TXT; cmd page ThePage; Force_ReDisplay; ShowServoPos; GotoFrontView; GotoFrontView; ClearText',
    'help, plain, from view 47': 'view 47: LogVIEWNew X.TXT; cmd page ThePage; ClearText',
    'help, plain, from view 61': 'view 61: LogVIEWNew X.TXT; cmd page ThePage; ClearText',
    'help, plain, from view 89': 'view 89: LogVIEWNew X.TXT; cmd page ThePage; RfToolsRedraw; ClearText',
    'help, plain, from view 5': 'view 5: LogVIEWNew X.TXT; cmd page ThePage; val ModelNumber=3; ClearText',
    'help, plain, from view 38': 'view 38: LogVIEWNew X.TXT; cmd page ThePage; ClearText',
    'help, plain, from view 200': 'view 0: LogVIEWNew X.TXT; cmd page ThePage; GotoFrontView; ClearText',
    'help on Batteries from the Model menu': 'view 31: LogVIEWNew LIPO.TXT; cmd page TypeView',
    'help with no name': 'view 31: ',
    "help while a page's job runs": 'view 45: PlaySound',
    "help, then the viewer's own help": 'view 0: LogVIEWNew TXSETUP.TXT; LogVIEWNew LOG.TXT; cmd page FrontView; GotoFrontView; GotoFrontView; ClearText',
    "help, Files, the list's help": 'view 42: LogVIEWNew TXSETUP.TXT; cmd page LogFiles; DelayWithDog 70; cmd vis b15,0; cmd vis b1,0; cmd vis b2,0; txt t0; BuildDirectory; LoadFileSelector; LogVIEWNew LOGFILES.TXT; cmd page LogFiles; ClearText',
    'help, Files': 'view 42: cmd page LogFiles; DelayWithDog 70; cmd vis b15,0; cmd vis b1,0; cmd vis b2,0; txt t0; BuildDirectory; LoadFileSelector',
    'Files with the model connected': 'view 23: MsgBox page LogView',
    'gps opens': 'view 30: cmd page GPSView',
}

bad = []
ok, new = build_and_run(TC, False)
if not ok: bad.append('the run')
for scene, want in OLD.items():
    if new.get(scene) != want: bad.append('nobody to go back to, "%s": the calls are not those of before this work\n   now : %s\n   then: %s' % (scene, new.get(scene), want))
for scene in new:
    if scene not in OLD: bad.append('a scene with no record of what it did before: ' + scene)
if OLD_TC:
    ok2, was = build_and_run(OLD_TC, True)
    if not ok2: bad.append('the old tree\'s run')
    for scene, want in OLD.items():
        if was.get(scene) != want: bad.append('the OLD tree, "%s": its calls are not the ones written down here\n   old tree: %s\n   written : %s' % (scene, was.get(scene), want))
    print('test_viewreturn_rf (--old): %d scenes of the old tree compared with what is written down' % len(was))

# ============ 3. THE SOURCES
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
FILES = ('include/ViewReturn.h', 'include/RF_RotorFlight.h', 'include/RF_Tools.h', 'include/RF_FcSetup.h', 'include/RF_Basics.h', 'include/RF_SaveNow.h', 'include/LogFilesList.h',
         'include/LogFilesDisplay.h', 'include/Help.h', 'include/RF_Governor_Global.h', 'include/RF_Governor_Profile.h', 'include/RF_PID_Advanced.h', 'include/RF_Rates_Advanced.h',
         'include/RF_PIDs.h', 'include/RF_Rates.h', 'include/1Definitions.h', 'src/main.cpp')
RAW = {p: open(os.path.join(TC, p), encoding='utf-8', errors='replace').read() for p in FILES}
B = {p: blank(t) for p, t in RAW.items()}
def order(p, ret, name, *texts):
    body = blank(fn(RAW[p], ret, name)); at = []; pos = 0
    for x in texts:
        k = body.find(x, pos); at.append(k); pos = k + 1 if k >= 0 else pos
    check(all(a >= 0 for a in at), '%s %s: in this order - %s (found at %r)' % (p, name, ' ... '.join(texts), at))
def calls(rx, but=()): return sorted((p, len(re.findall(rx, x))) for p, x in B.items() if p not in but and re.search(rx, x))
# THE FRONT PAGE'S OWN ORDER for the Rotorflight pages, and the Rotorflight menu's way back to the Model menu in the same order
gf = lift(B['src/main.cpp'], r'\nvoid GotoFrontView\(\)\s*\{')
at = [gf.find(x) for x in ('PipeOff();', 'AddParameterstoQueue(MSP_ENABLE_TELEMETRY);', 'if (CurrentMode != LISTENMODE)\n        CurrentMode = NORMAL;', 'SendCommand(pFrontView);')]
check(all(a > 0 for a in at) and at == sorted(at), 'main.cpp GotoFrontView: the pipe let go, the telemetry enabled, the normal mode, the page - in that order (%r)' % at)
order('include/ViewReturn.h', 'bool', 'ViewRfMenuBack', 'if (CurrentView != ROTORFLIGHTVIEW || ViewCallPop(ROTORFLIGHTVIEW, VIEW_NO_CALLER) != RXSETUPVIEW)', 'return false;',
      'if (BlockBankChanges || RfSaveHoldsBank() || RfVerifyPending() || Reading_PIDS_Now || Reading_PIDS_Advanced_Now || Reading_RATES_Now || Reading_RATES_Advanced_Now || Reading_GOV_Now || Reading_GOV_Config_Now)', 'ViewLog(l);', 'return false;', 'PipeOff();',
      'AddParameterstoQueue(MSP_ENABLE_TELEMETRY);', 'if (CurrentMode != LISTENMODE)', 'CurrentMode = NORMAL;', 'ViewReturnTo(RXSETUPVIEW);', 'ViewLog(l);', 'return true;')
flags = sorted(set(re.findall(r'^bool (Reading_\w+_Now) = false;', open(os.path.join(TC, 'include/1Definitions.h'), encoding='utf-8', errors='replace').read(), re.M)))
check(len(flags) == 6 and all(re.search(r'\b%s\b' % f, blank(fn(RAW['include/ViewReturn.h'], 'bool', 'ViewRfMenuBack'))) for f in flags), 'ViewReturn.h ViewRfMenuBack: every one of the six reading flags of 1Definitions.h is asked (%r)' % flags)
# everything else GotoFrontView does that is not drawing its own page belongs to another page: nothing of it is a Rotorflight page's
for word in ('DoScanEnd', 'ReadOneModel', 'CalibrationAbandon', 'StartBuddyListen'):
    check(not any(re.search(r'\b%s\s*\(' % word, B[p]) for p in FILES if p.startswith('include/RF_')), 'no Rotorflight page calls %s: the front page does that for another page' % word)
# the menu: noted where it is about to be drawn - behind the refusal, behind the pages' own way back; its OK
order('include/RF_RotorFlight.h', 'void', 'RotorFlightStart', 'if (MotorEnabled || (SafetyIsDefined() && SafetyIsOff()))', 'if (LedWasGreen)', 'return;', 'MsgBox(front ? pFrontView : pRXSetupView,',
      'if (front && CurrentView == FRONTVIEW && !QuestionOvertaken)', 'GotoFrontView();', 'return;', 'UndoNewVisit();', 'if (RfHomeBack()) return;', 'ViewRfMenuOpens();', 'SendCommand(', 'CurrentView = ROTORFLIGHTVIEW;')
order('include/RF_RotorFlight.h', 'void', 'RotorFlightEnd', 'ZeroGapStats();', 'if (ViewRfMenuBack())', 'return;', 'GotoFrontView();')
check(calls(r'\bViewRfMenuOpens\s*\(', ('include/ViewReturn.h',)) == [('include/RF_RotorFlight.h', 1)] and calls(r'\bViewRfMenuBack\s*\(', ('include/ViewReturn.h',)) == [('include/RF_RotorFlight.h', 1)], 'ViewRfMenuOpens and ViewRfMenuBack: RF_RotorFlight.h, once each')
# Calibrate and First-time basics: the note where the page is about to open (every refusal and the Settings page's gather behind it) - and THEIR OKs AS THEY WERE
order('include/RF_FcSetup.h', 'void', 'StartCalibrateView', 'if (FsEntryRefused()) return;', 'if (CurrentView == RFSETUPVIEW && !RFSettingsGather()) return;', 'RfFromSettings();', 'SendCommand(', 'CurrentView = LEVELVIEW;')
order('include/RF_Basics.h', 'void', 'StartBasicsView', 'MsgBox(', 'return;', 'if (CurrentView == RFSETUPVIEW && !RFSettingsGather()) return;', 'RfFromSettings();', 'SendCommand(', 'CurrentView = BASICSVIEW;')
check(calls(r'\bRfFromSettings\s*\(', ('include/RF_Tools.h', 'include/1Definitions.h')) == [('include/RF_Basics.h', 1), ('include/RF_FcSetup.h', 1)], 'RfFromSettings: Calibrate\'s and First-time basics\' openings alone (%r)' % calls(r'\bRfFromSettings\s*\(', ('include/RF_Tools.h', 'include/1Definitions.h')))
tools = RAW['include/RF_Tools.h']
check(all(fn(tools, r'\w+', n).startswith('FLASHMEM ') for n in ('RfFromSettings', 'RfSettingsBack', 'RfHomeBack')), 'RF_Tools.h: the new routines are in flash')
order('include/RF_Tools.h', 'bool', 'RfHomeBack', 'if (RfOpening) return true;', 'if (!RfHomeN) return false;', '{ RfHomeN = 0; return false; }', 'if (RfHome[RfHomeN - 1] == RFSETUPVIEW)', 'if (RfSettingsBack()) return true;',
      'if (!RfHomeN) return false;', 'RfShowHome(RfHome[--RfHomeN], !RfHomeNotRead);', 'return true;')
order('include/RF_Tools.h', 'bool', 'RfSettingsBack', '--RfHomeN;', 'if (CurrentView != LEVELVIEW && CurrentView != BASICSVIEW && CurrentView != BASICS2VIEW && CurrentView != PORTSVIEW && CurrentView != ESCCALVIEW) return false;',
      'StartRFSettingsView();', 'ViewLog(l);', 'return true;')
check(re.search(r'\b(MsgBox|GetConfirmation|GetYesOrNo|DelayWithDog|GetValue|GetText|SaveOneModel|MspAsk|AddParameterstoQueue)\b', blank(fn(tools, 'bool', 'RfSettingsBack') + fn(tools, 'void', 'RfFromSettings'))) is None,
      'RF_Tools.h: the Settings page\'s way back asks nothing, waits for nothing, saves nothing, and asks the flight controller nothing')
check('static uint8_t RfHome[2];' in tools and re.search(r'if \(id == RFO_NONE \|\| RfHomeN >= 2\) return;', tools) is not None, 'RF_Tools.h: the way back keeps its two places')
# THE PAGES THAT READ THE FLIGHT CONTROLLER AS THEY ARE DRAWN are no way back (left as they were): no note is made for them, and their OKs go to RotorFlightStart alone
rsb = blank(fn(tools, r'\w+', 'RfShowHome') + fn(tools, 'bool', 'RfSettingsBack'))
check(not re.search(r'\b(Start_RF_Governor|StartPIDView|StartRFRatesView|ShowPIDBank|ShowRatesBank|ShowGOVBank)\b', rsb), 'RF_Tools.h: no way back draws a page that starts a read (the Governor, the PIDs, the Rates)')
for p, name in (('include/RF_Governor_Global.h', 'End_Gov_Global'), ('include/RF_PID_Advanced.h', 'EndPIDsAdvancedView'), ('include/RF_Rates_Advanced.h', 'EndRatesAdvancedView'), ('include/RF_FcSetup.h', 'EndCalibrateView'),
                ('include/RF_Basics.h', 'EndBasicsView'), ('include/RF_Governor_Profile.h', 'End_RF_Governor'), ('include/RF_PIDs.h', 'EndPIDView')):
    check(not re.search(r'\b(View\w+|RfFromSettings|RfHome\w*)\b', blank(fn(RAW[p], 'void', name))), '%s %s: the page\'s OK is not touched by this work' % (p, name))
# Help and the viewer
order('src/main.cpp', 'void', 'HelpWordCame', 'if (RfPageJobRuns())', 'return;', 'ViewHelpAsked();', 'SavedCurrentView = CurrentView;', 'CurrentView = HELP_VIEW;', 'SendHelp();')
g = blank(between(RAW['src/main.cpp'], '        if (InStrng(GOTO, TextIn) > 0)', '        if (InStrng(Exrite, TextIn) > 0)', 'the word "GOTO:"'))
at = [g.find(x) for x in ('WhichPage[i] = 0;', 'ViewViewerOk(WhichPage);', 'SendCommand(WhichPage);', 'CurrentView = SavedCurrentView;', 'if (CurrentView == LOGVIEW)', 'ViewViewerToItself();', 'if (CurrentView == RXSETUPVIEW)', 'ViewHelpBackModelMenu(WhichPage);', 'if (CurrentView > 0 && CurrentView < 90)')]
check(all(a > 0 for a in at) and at == sorted(at), 'main.cpp "GOTO:": ViewViewerOk in front of the page command, ViewViewerToItself for the viewer\'s own view (%r)' % at)
check(g.count('GotoFrontView();') == 2 and 'DATAVIEW;' not in g.replace('if (CurrentView == DATAVIEW)', ''), 'main.cpp "GOTO:": the log\'s three lines are ViewViewerOk\'s now; the front page for the front page\'s view and for a view not known')
check(calls(r'\bViewViewerOk\s*\(', ('include/ViewReturn.h',)) == [('src/main.cpp', 1)] and calls(r'\bViewViewerToItself\s*\(', ('include/ViewReturn.h',)) == [('src/main.cpp', 1)] and calls(r'\bViewHelpAsked\s*\(', ('include/ViewReturn.h',)) == [('src/main.cpp', 1)], 'main.cpp: ViewViewerOk, ViewViewerToItself, ViewHelpAsked - once each')
check('    SavedCurrentView = LOGVIEW; // to stop it going round for ever!\n' in RAW['include/LogFilesList.h'], 'LogFilesList.h: the list\'s own line stands as it was')
order('include/LogFilesDisplay.h', 'void', 'StartLogFileView', 'if (CurrentView == MODELSVIEW)', 'return;', 'ViewCallPush(LOGVIEW, CurrentView);', 'LogVIEWNew();')
vvo = blank(fn(RAW['include/ViewReturn.h'], 'void', 'ViewViewerOk'))
check(re.search(r'if \(SavedCurrentView == LOGVIEW && ViewHelpCaller != VIEW_NO_CALLER && ViewHelpCaller != LOGVIEW && ViewHelpCaller != LOGFILESLISTVIEW && ViewHelpCaller != HELP_VIEW\)\s*SavedCurrentView = ViewHelpCaller;\s*ViewHelpCaller = VIEW_NO_CALLER;', vvo) is not None,
      'ViewReturn.h ViewViewerOk: behind "Files" the page that asked - never the viewer or the list - and the note is used once')
order('include/ViewReturn.h', 'void', 'ViewViewerToItself', 'if (!ViewHelpOnLog)', 'GotoFrontView();', 'return;', 'ViewHelpOnLog = false;', 'LogVIEWNew();')
# the GPS question
order('src/main.cpp', 'void', 'GotoGPSView', 'if (!GetConfirmation(CurrentView == DATAVIEW ? pDataView : pRXSetupView, NoFixMsg))', 'if (CurrentView == DATAVIEW)', 'ForceDataRedisplay();', 'return;', 'ViewCallPush(GPSVIEW, CurrentView);', 'CurrentView = GPSVIEW;')
check(fn(RAW['src/main.cpp'], 'void', 'GotoGPSView').startswith('FLASHMEM '), 'main.cpp GotoGPSView is in flash')
# no box compared with "!= 1", no new waiting box, in what this work wrote
for p in ('include/ViewReturn.h', 'include/RF_Tools.h'):
    check(not re.search(r'!=\s*1\b', B[p]), p + ': no answer is compared with "!= 1"')
# WITH THE COMMIT BEFORE (--old): the pages' OKs and RF_SaveNow.h byte for byte; the release branches of the test builds' sections byte for byte; no new line names the test builds' link
if OLD_TC:
    def raw_old(p): return open(os.path.join(OLD_TC, p), encoding='utf-8', errors='replace').read()
    for p, name in (('include/RF_Governor_Global.h', 'End_Gov_Global'), ('include/RF_PID_Advanced.h', 'EndPIDsAdvancedView'), ('include/RF_Rates_Advanced.h', 'EndRatesAdvancedView'), ('include/RF_FcSetup.h', 'EndCalibrateView'),
                    ('include/RF_Basics.h', 'EndBasicsView'), ('include/RF_Governor_Profile.h', 'End_RF_Governor'), ('include/RF_PIDs.h', 'EndPIDView'), ('include/RF_RotorFlight.h', 'EndRFSettingsView'),
                    ('include/RF_RotorFlight.h', 'StartRFSettingsView'), ('include/RF_RotorFlight.h', 'RFSettingsGather'), ('include/RF_Tools.h', 'RfOpenFrom'), ('include/RF_Tools.h', 'RfBackHome'), ('include/RF_Tools.h', 'RfShowHome'),
                    ('include/LogFilesList.h', 'StartLogFilesListScreen'), ('include/Help.h', 'SendHelp')):
        check(fn(RAW[p], r'\w+', name) == fn(raw_old(p), r'\w+', name), '%s %s: byte for byte the commit before' % (p, name))
    for p in ('include/RF_SaveNow.h', 'include/RF_Governor_Global.h', 'include/RF_Governor_Profile.h', 'include/RF_PID_Advanced.h', 'include/RF_Rates_Advanced.h', 'include/RF_PIDs.h', 'include/RF_Rates.h', 'include/LogFilesList.h', 'include/Help.h'):
        check(RAW[p] == raw_old(p), p + ': byte for byte the commit before')
    def else_branches(t):
        out, state, cur = [], [], None
        for l in t.split('\n'):
            s = l.strip()
            if s.startswith('#if'): state.append('test' if s.startswith('#ifdef ELRS_TEST') else 'other')
            elif s.startswith('#else') and state and state[-1] == 'test': state[-1] = 'rel'; cur = []
            elif s.startswith('#endif') and state:
                if state.pop() == 'rel': out.append('\n'.join(cur)); cur = None
            elif cur is not None and state and state[-1] == 'rel': cur.append(l)
        return out
    import difflib
    for p in FILES:
        o = raw_old(p)
        check(else_branches(RAW[p]) == else_branches(o), p + ': the release branches (#else) of the test builds\' sections are byte for byte the commit before')
        added = [l[2:] for l in difflib.ndiff(o.split('\n'), RAW[p].split('\n')) if l.startswith('+ ')]
        check(not any('ELRS' in l.upper() for l in added), p + ': no new line names the test builds\' link')
# the screen's pages (when its project stands beside this one): who sends what, as this work took it
PAGES = os.path.join(os.path.dirname(ROOT), 'ESP32-board2', 'board4', 'nextion-emulator', 'sd', 'hmi', 'pages')
if os.path.isdir(PAGES):
    def page(n): return open(os.path.join(PAGES, '%d.json' % n), encoding='utf-8', errors='replace').read()
    senders = lambda word: sorted(int(f[:-5]) for f in os.listdir(PAGES) if re.fullmatch(r'\d+\.json', f) and word in page(int(f[:-5])))
    check(senders('va0.val=26<<8') == [4, 13] and senders('va0.val=27<<8') == [8], 'the screen: the Rotorflight menu from the Model menu (4) and the front page (13); its OK is function 27, the menu\'s (8) alone (%r %r)' % (senders('va0.val=26<<8'), senders('va0.val=27<<8')))
    check(senders('va0.val=170<<8') == [61] and senders('va0.val=183<<8') == [61], 'the screen: Calibrate and First-time basics are the Settings page\'s (61) buttons alone')
    check(senders('va0.val=128+18') == [4] and senders('va0.val=128+17') == [44], 'the screen: the Log button is the Model menu\'s (4) alone; "Files" is the viewer\'s (44)')
    check('print \\"GOTO:\\"\\nprint return.txt' in page(44) and 'LogView.return.txt=\\"FrontView\\"' in page(44), 'the screen: the viewer\'s OK sends "GOTO:" and the page a Help button named; its own Help names the front page')
    check('LogView.return.txt=\\"RXSetupView\\"' in page(3) and 'LogView.return.txt=\\"LogFiles\\"' in page(19), 'the screen: Model IDs\' Help names the Model menu\'s page; the list\'s Help names the list')
else:
    print('(the screen project is not beside this one: its page files were not looked at)')

for b in bad: print('FAIL:', b)
print('test_viewreturn_rf: %s' % ('ALL GOOD' if not bad else '%d FAILURES' % len(bad)))
sys.exit(1 if bad else 0)
