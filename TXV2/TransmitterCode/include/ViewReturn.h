// *************************************** ViewReturn.h  *****************************************
// B216 (Malcolm, 13 Dec 2026: "many OKs return to just one screen even if invoked from elsewhere ... make all (or as many as possible) OKs return
// to the screen that called them"; "I suggest OK behaves like 'return' in C. Always to the caller. Maybe our return address needs pushing onto
// a stack."): A PAGE'S OK GOES BACK TO THE PAGE THAT OPENED IT.
//
// A page that is OPENED says so (ViewCallPush: the page, and the page showing until now), and the opener's view goes onto a small stack. The page's OK
// takes it off again (ViewReturnFrom) and draws that page by its own existing start routine (ViewReturnTo). When the stack has nothing for the page,
// the OK does EXACTLY what it did before B216 - every changed exit keeps its old line for that.
//
// What keeps it safe:
//  - ONE LIST SAYS WHO MAY OPEN WHOM (ViewCallers, below). Only a listed opener is put on the stack, and only a listed opener is gone back to: a page's
//    start routine that is run again for another reason (Help's way back, a page of its own coming back to it, a box's way back) is no call, and
//    pushes nothing; and whatever were left on the stack, a page can only ever go back to a page that can open it.
//  - THE FRONT PAGE EMPTIES THE STACK (GotoFrontView, main.cpp). Every way out of a page that is not its OK and ends on the front page - the screen's
//    restart, the motor switched on, a refusal - leaves nothing behind. (At power-up the stack is empty, and the front page comes first.)
//  - An opener found on the stack already takes its place there again: what stood above it was left without its OK, and goes.
//  - Something on the stack that is NOT a listed opener of the page whose OK was pressed: the stack is not this page's - all of it goes, and the OK does
//    what it did before.
//  - The stack and the ways back read no box, ask no question, do not wait, and save no model. (Two OKs do here what they always did before they
//    leave: Batteries' saves - ViewBatteriesBack; Pong's reads the model back into memory, as the front page did for it - FrontViewOrCaller.)
//    Seven bytes of memory; the list and the words are in flash.
//  - Its lines for the log are short (36 places) and WAIT WHILE THE MODEL MAY FLY, as every note does (ViewLog; FlightGuard.h LogMustWait): the
//    GPS page's OK is pressed in the air.
//
// NOT on the stack (the page's own view already says who opened it): Batteries (TypeView) - it keeps its opener's view while it shows, so its OK
// simply asks (ViewBatteriesBack, below).
//
// THE SECOND BATCH (the same day): the Rotorflight menu opened from the Model menu (ViewRfMenuOpens, ViewRfMenuBack - what the front page did for the
// Rotorflight pages on the way is done there, in its order); today's log (ViewViewerOk); and Help, which goes back to the page that asked for it
// after its "Files" list too, and from the log (ViewHelpAsked, ViewViewerOk, ViewViewerToItself). The pages BEHIND the Rotorflight menu keep their
// own way back (RF_Tools.h RfHomeBack): this stack is not asked there.

#include <Arduino.h>
#include "1Definitions.h"

#ifndef VIEWRETURN_H
#define VIEWRETURN_H

#define VIEW_CALL_DEPTH 6   // more than the pages can nest today (Model menu > Models > the IDs report is three)
#define VIEW_NO_CALLER 0xFF // no view has this number

static uint8_t ViewCallStack[VIEW_CALL_DEPTH];
static uint8_t ViewCallCount = 0;
static uint8_t ViewHelpCaller = VIEW_NO_CALLER; // the page Help was last asked on (ViewHelpAsked)
static bool ViewHelpOnLog = false;              // ... it was the viewer, showing a log: Help's OK shows that log again
DMAMEM static char ViewHelpLogName[40];         // ... and which log (the slow memory; read only behind ViewHelpOnLog)
static const char ViewLogWord[] PROGMEM = ".LOG"; // a log's name has it; a help text's has not (main.cpp asked the same of the viewer's file)

// WHO MAY OPEN WHOM: {the page, a page it is opened from}. (In flash.)
static const uint8_t ViewCallers[][2] PROGMEM = {
    {CHOOSEIMAGEVIEW, FRONTVIEW},     // the picture chooser: a tap on the front page's picture ...
    {CHOOSEIMAGEVIEW, MODELSVIEW},    // ... on the Models page's ...
    {CHOOSEIMAGEVIEW, RXSETUPVIEW1},  // ... or from Model options
    {SERVOTYPESVIEW, RXSETUPVIEW1},   // Servo types: from Model options
    {RXSETUPVIEW1, RXSETUPVIEW},      // Model options: from the Model menu
    {MODELIDVIEW, RXSETUPVIEW},       // Model IDs: from the Model menu
    {MODELSVIEW, RXSETUPVIEW},        // Models: from the Model menu
    {IDCHECKVIEW, MODELSVIEW},        // the ID check report: from the Models page ...
    {IDCHECKVIEW, MODELIDVIEW},       // ... or from Model IDs
    {BUDDYVIEW, TXSETUPVIEW},         // Buddy: from Transmitter setup
    {PONGVIEW, TXSETUPVIEW},          // Pong: from Transmitter setup
    {GPSVIEW, DATAVIEW},              // GPS: from Telemetry
    {ROTORFLIGHTVIEW, RXSETUPVIEW},   // the Rotorflight menu: from the Model menu (from the front page its OK goes to the front page, as ever)
    {LOGVIEW, RXSETUPVIEW},           // today's log: from the Model menu
};

// *********************************************************************************************************************************/
FLASHMEM bool ViewMayOpen(uint8_t page, uint8_t caller)
{
    for (const auto &c : ViewCallers)
        if (c[0] == page && c[1] == caller)
            return true;
    return false;
}
// *********************************************************************************************************************************/
FLASHMEM void ViewCallClear() // the front page shows: nobody is waiting to be gone back to
{
    ViewCallCount = 0;
}
// *********************************************************************************************************************************/
// The page is being opened, and `caller` is the page that showed until now. Kept only when the list says that page opens this one.
FLASHMEM void ViewCallPush(uint8_t page, uint8_t caller)
{
    if (!ViewMayOpen(page, caller))
        return; // (the page drawn again from Help, from a page of its own, from itself: no call)
    for (uint8_t i = 0; i < ViewCallCount; ++i)
        if (ViewCallStack[i] == caller)
        { // the opener stands there already: what is above it was left without its OK
            ViewCallCount = i;
            break;
        }
    if (ViewCallCount >= VIEW_CALL_DEPTH)
    { // (full: the oldest goes)
        memmove(ViewCallStack, ViewCallStack + 1, VIEW_CALL_DEPTH - 1);
        ViewCallCount = VIEW_CALL_DEPTH - 1;
    }
    ViewCallStack[ViewCallCount++] = caller;
}
// *********************************************************************************************************************************/
// The page's OK: the page that opened it, taken off the stack - or `fallback` when there is none, or when what stands there cannot have opened it.
FLASHMEM uint8_t ViewCallPop(uint8_t page, uint8_t fallback)
{
    if (!ViewCallCount)
        return fallback;
    const uint8_t caller = ViewCallStack[--ViewCallCount];
    if (ViewMayOpen(page, caller))
        return caller;
    ViewCallCount = 0; // not this page's: nothing of it is trusted
    return fallback;
}
// *********************************************************************************************************************************/
// The opener's page drawn again, by the routine that page is drawn with everywhere else. False: a page not known here, or one that did not open
// (the Models page asks "Open Models anyway?" while a model is connected) - whoever asked then does what it did before B216.
// THE MODEL MENU IS DRAWN WITHOUT A SAVE: StartModelSetup (main.cpp) saves the model in memory, and a way back must never write what the page that
// is left did not itself save (Pong plays with an emptied memory). These are the lines the Telemetry page's OK has always gone back with.
FLASHMEM bool ViewReturnTo(uint8_t view)
{
    switch (view)
    {
    case FRONTVIEW:
        GotoFrontView();
        return true;
    case RXSETUPVIEW: // the Model menu
        SendCommand(pRXSetupView);
        CurrentView = RXSETUPVIEW;
        UpdateModelsNameEveryWhere();
        LastTimeRead = 0;
        return true;
    case TXSETUPVIEW: // Transmitter setup
        StartTXSetupView();
        return true;
    case RXSETUPVIEW1: // Model options, from memory (whoever left it for another page read its boxes first)
        RXOptionsViewStart();
        return true;
    case MODELSVIEW:
        GotoModelsView();
        return CurrentView == MODELSVIEW;
    case DATAVIEW: // Telemetry: as its own button's word draws it (main.cpp "DataView")
        CurrentView = DATAVIEW;
        LastShowTime = 0;
        ForceDataRedisplay();
        SendCommand(pDataView);
        return true;
    default:
        return false;
    }
}
// *********************************************************************************************************************************/
// A line for the log: written now on the ground, kept for a quiet moment while the model may fly (a write to the card is tens of milliseconds
// with no packet - LogFiles.h DeferLogText keeps 36 places of a line).
FLASHMEM void ViewLog(char *line)
{
    if (LogMustWait())
        DeferLogText(line, true);
    else
        LogText(line, strlen(line), true);
}
// *********************************************************************************************************************************/
// A page's OK, when everything the OK has to do is done: back to the page that opened it. False: nobody to go back to (or the page did not open) -
// the OK goes on as before B216. A line for the log whenever something was on the stack.
FLASHMEM bool ViewReturnFrom(uint8_t page)
{
    const uint8_t caller = ViewCallPop(page, VIEW_NO_CALLER);
    if (caller == VIEW_NO_CALLER)
        return false;
    const bool back = ViewReturnTo(caller);
    static const char wBack[] PROGMEM = "OK page %u: back to page %u B216"; // (the words in flash: the fast memory has no room to spare for them)
    static const char wOld[] PROGMEM = "OK page %u (from %u): old way B216";
    char l[40];
    snprintf(l, sizeof(l), back ? wBack : wOld, (unsigned)page, (unsigned)caller);
    ViewLog(l);
    return back;
}
// *********************************************************************************************************************************/
// BATTERIES (the page TypeView, opened by the word "TypeView" from the Model menu and from Transmitter setup). The page has never had a view of
// its own: CurrentView stays its opener's while it shows. Its OK (the word "MainSetup", main.cpp - the calibration page's OK too, whose view is its
// own) always drew Transmitter setup. True: it was opened from the Model menu - everything is saved, as that OK has always saved it and before
// anything else, and the Model menu is back. False: nothing was done, and the OK goes on as before B216.
FLASHMEM bool ViewBatteriesBack()
{
    if (CurrentView != RXSETUPVIEW)
        return false;
    SaveAllParameters();
    static const char w[] PROGMEM = "Batteries OK: Model menu B216";
    char l[40];
    strlcpy(l, w, sizeof(l));
    ViewLog(l);
    return ViewReturnTo(RXSETUPVIEW);
}
// *********************************************************************************************************************************/
// THE GPS PAGE'S OK is the word "DataEnd" (main.cpp), which is the Telemetry page's OK too and draws the Model menu. True: the word came from
// the GPS page and Telemetry, which opened it, is back. False: nothing was done - the Model menu, as before B216.
FLASHMEM bool ViewGpsBack()
{
    if (CurrentView != GPSVIEW || !ViewReturnFrom(GPSVIEW))
        return false;
    ClearText();
    return true;
}
// *********************************************************************************************************************************/
// HELP ON BATTERIES, opened from the Model menu, came back to the Model menu (main.cpp "GOTO:": the view is the Model menu's, and for that view the
// Model menu's page was sent behind the help's own way back - `page`, sent already). Now: when the page Help goes back to is Batteries, it stays
// (as it does when Transmitter setup opened it); for every other page the Model menu's page is sent, as it always was.
FLASHMEM void ViewHelpBackModelMenu(const char *page)
{
    static const char w[] PROGMEM = "page TypeView"; // (the whole command: "page ServosTypeView" is another page)
    if (strcmp(page, w) != 0)
        SendCommand(pRXSetupView);
}
// *********************************************************************************************************************************/
// FUNCTION 48 (main.cpp's short list): the OK of the Model menu and of Transmitter setup - the front page, as ever - AND OF PONG, which was opened
// from Transmitter setup and went to the front page too. Pong goes back to Transmitter setup now. What the front page did for Pong on the way is
// done here, in its order (GotoFrontView, main.cpp): the two buddy counts; THE MODEL READ BACK INTO MEMORY (Pong plays with an emptied one); the
// normal mode again (Pong's own sends nothing); and a wireless pupil listens again. Nobody to go back to: the front page, exactly as before.
FLASHMEM void FrontViewOrCaller()
{
    if (CurrentView == PONGVIEW && ViewCallPop(PONGVIEW, VIEW_NO_CALLER) == TXSETUPVIEW)
    {
        PupilIsAlive = 0;
        MasterIsAlive = 0;
        ReadOneModel(ModelNumber);
        CurrentMode = NORMAL;
        ViewReturnTo(TXSETUPVIEW);
        if (BuddyPupilOnWireless)
            StartBuddyListen();
        static const char w[] PROGMEM = "Pong OK: model read back B216";
        char l[40];
        strlcpy(l, w, sizeof(l));
        ViewLog(l);
        return;
    }
    GotoFrontView();
}
// *********************************************************************************************************************************/
// THE ROTORFLIGHT MENU (RF_RotorFlight.h RotorFlightStart, where the menu is about to be drawn - behind its refusal and behind the Rotorflight
// pages' own way back). RotorFlightStart is also the way back of every page behind the menu: only the Model menu's view is a listed opener, so
// only a true opening from there goes on the stack. Opened from the front page nobody is waiting: the stack is emptied (it is empty there already).
FLASHMEM void ViewRfMenuOpens()
{
    if (CurrentView == FRONTVIEW)
        ViewCallClear();
    else
        ViewCallPush(ROTORFLIGHTVIEW, CurrentView);
}
// *********************************************************************************************************************************/
// THE ROTORFLIGHT MENU'S OK (RotorFlightEnd) always went to the front page. True: the Model menu opened it, and the Model menu is back. WHAT THE
// FRONT PAGE DID FOR THE ROTORFLIGHT PAGES ON THE WAY IS DONE HERE, IN ITS ORDER (GotoFrontView, main.cpp): the screen lets go of the receiver's
// Bluetooth (PipeOff - the Model menu joins again by itself within a second, Parameters.h PipeTick, exactly as it does when it is opened from the
// front page); the receiver's telemetry is enabled again; the normal mode. The rest of GotoFrontView draws the front page, or is another page's
// (the buddy counts, Pong's model, a scan, a stick calibration). False: nothing was done - the front page, as before B216.
// NOT WHILE ANYTHING HOLDS THE BANK SWITCH: a page's read still open, a save being checked or read back (OK on a page and OK on the menu inside
// a few seconds). What holds it is let go by the page's own end, or - left stale - by the five-second net of Switches.h ReadBankSwitch, and that
// net never runs out on a page that keeps the Bluetooth pipe, as the Model menu does (its ask is renewed through the queue the net watches): the
// bank switch would stay dead there. Then the menu's OK is the front page, exactly as it was.
FLASHMEM bool ViewRfMenuBack()
{
    if (CurrentView != ROTORFLIGHTVIEW || ViewCallPop(ROTORFLIGHTVIEW, VIEW_NO_CALLER) != RXSETUPVIEW)
        return false;
    if (BlockBankChanges || RfSaveHoldsBank() || RfVerifyPending() || Reading_PIDS_Now || Reading_PIDS_Advanced_Now || Reading_RATES_Now || Reading_RATES_Advanced_Now || Reading_GOV_Now || Reading_GOV_Config_Now)
    {
        static const char h[] PROGMEM = "Rotorflight OK: bank held B216";
        char l[40];
        strlcpy(l, h, sizeof(l));
        ViewLog(l);
        return false;
    }
    PipeOff();
    AddParameterstoQueue(MSP_ENABLE_TELEMETRY);
    if (CurrentMode != LISTENMODE)
        CurrentMode = NORMAL;
    ViewReturnTo(RXSETUPVIEW);
    static const char w[] PROGMEM = "Rotorflight OK: Model menu B216";
    char l[40];
    strlcpy(l, w, sizeof(l));
    ViewLog(l);
    return true;
}
// *********************************************************************************************************************************/
// HELP'S WORD HAS COME (main.cpp HelpWordCame) on the page whose view is CurrentView. Kept here because the "Files" list of the help viewer writes
// its own view over SavedCurrentView (LogFilesList.h, "to stop it going round for ever"), and Help's OK then ended on the front page.
// Help asked on the viewer itself: showing a LOG - that log is noted, to be shown again; showing a help text - what was noted stays.
FLASHMEM void ViewHelpAsked()
{
    ViewHelpCaller = CurrentView;
    if (CurrentView != LOGVIEW)
        ViewHelpOnLog = false;
    else if (InStrng((char *)ViewLogWord, TextFileName))
    {
        ViewHelpOnLog = true;
        strlcpy(ViewHelpLogName, TextFileName, sizeof(ViewHelpLogName));
    }
}
// *********************************************************************************************************************************/
// THE VIEWER'S OK (the word "GOTO:" and the page the screen names, main.cpp): `page` is the page command built from it, sent behind this.
//  - A LOG closes (it was these three lines in main.cpp: Telemetry, always). Opened from the Model menu - its Log button - it goes back to the
//    Model menu, by the lines Help's way back to that menu has always used; opened any other way: Telemetry, as before.
//  - A HELP TEXT closes. Asked on the viewer while it showed a log: the viewer's page (ViewViewerToItself then shows the log again). After the
//    "Files" list, when Help was asked on a page of its own (not the viewer, not the list): that page's view again - the page word is that page's
//    still, the screen has kept it. In every other case nothing is changed here: the front page, as before, and no going round.
//  - Help asked on Model IDs: that page names the Model menu as its way back (the screen's page file), and the Model menu was drawn under the
//    view of Model IDs. Its own page is named here.
FLASHMEM void ViewViewerOk(char *page)
{
    if (InStrng((char *)ViewLogWord, TextFileName))
    {
        ViewHelpOnLog = false;
        ViewHelpCaller = VIEW_NO_CALLER;
        if (ViewCallPop(LOGVIEW, VIEW_NO_CALLER) == RXSETUPVIEW)
        {
            CurrentView = RXSETUPVIEW;
            SavedCurrentView = RXSETUPVIEW;
            strcpy(page, pRXSetupView);
            static const char w[] PROGMEM = "Log OK: Model menu B216";
            char l[40];
            strlcpy(l, w, sizeof(l));
            ViewLog(l);
            return;
        }
        CurrentView = DATAVIEW;
        SavedCurrentView = DATAVIEW;
        strcpy(page, pDataView);
        return;
    }
    if (ViewHelpOnLog)
    {
        SavedCurrentView = LOGVIEW;
        strcpy(page, pLogView);
        return;
    }
    if (SavedCurrentView == LOGVIEW && ViewHelpCaller != VIEW_NO_CALLER && ViewHelpCaller != LOGVIEW && ViewHelpCaller != LOGFILESLISTVIEW && ViewHelpCaller != HELP_VIEW)
        SavedCurrentView = ViewHelpCaller;
    ViewHelpCaller = VIEW_NO_CALLER;
    static const char ids[] PROGMEM = "page IDsStartView";
    if (SavedCurrentView == MODELIDVIEW)
        strcpy(page, ids);
}
// *********************************************************************************************************************************/
// "GOTO:" WITH THE VIEWER'S OWN VIEW TO GO BACK TO (main.cpp: "otherwise it goes round for ever"): the front page, as ever - but Help asked on a
// log shows that log again (once: the note is taken away here, and the log's own OK then leaves by ViewViewerOk's first case).
FLASHMEM void ViewViewerToItself()
{
    if (!ViewHelpOnLog)
    {
        GotoFrontView();
        return;
    }
    ViewHelpOnLog = false;
    strlcpy(TextFileName, ViewHelpLogName, sizeof(TextFileName));
    LogVIEWNew();
}

#endif
