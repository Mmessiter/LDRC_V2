// *************************************** LOGFILES.h  *****************************************

// This is the code to write log data to a logfile

#include <Arduino.h>
#include "1Definitions.h"
#ifndef LOGFILES_H
#define LOGFILES_H

/******************************************************************************************************************************/
void LogAverageFrameRate()
{
    char TheText[] = "Average frame rate: ";
    char buf[40] = " ";
    char NB[10];
    char fps[] = " fps";
    Str(NB, AverageFrameRate, 0);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, fps);
    LogText(buf, strlen(buf), false);
}

/******************************************************************************************************************************/
// This function logs the number of minutes the motor has been running

void LogTimer(uint32_t Mins)
{
    char TheText[] = "Motor running for ";
    char buf[40] = " ";
    char NB[10];
    Str(NB, Mins, 0);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, " minute");
    if (Mins > 1)
        strcat(buf, "s");
    LogText(buf, strlen(buf), true);
    LogRXVoltsPerCell();
}
// ******************************************************************************************************************************/
// This function logs the RPM of the rotor if it is greater than 0
void LogRPM(uint32_t RPM)
{
    if ((RPM) && (RPM < 60000)) // no rpm might give 0xffff
    {
        char TheText[] = "Head speed: ";
        char buf[40] = " ";
        char NB[10];
        Str(NB, RPM, 0);
        strcpy(buf, TheText);
        strcat(buf, NB);
        strcat(buf, " RPM");
        LogText(buf, strlen(buf), false);
    }
}
/************************************************************************************************************/
FASTRUN void CreateTimeStamp(char *DateAndTime)
{
    char NB[10];
    char zero[] = "0";
    char Colon[] = "."; // a dot!
    char null[] = "";

    if (RTC.read(tm))
    {
        strcpy(DateAndTime, null);
        if (MayBeAddZero(tm.Hour + DeltaGMT))
            strcat(DateAndTime, zero);
        strcat(DateAndTime, Str(NB, tm.Hour + DeltaGMT, 0));
        strcat(DateAndTime, Colon);
        if (MayBeAddZero(tm.Minute))
            strcat(DateAndTime, zero);
        strcat(DateAndTime, Str(NB, tm.Minute, 0));
        strcat(DateAndTime, Colon);
        if (MayBeAddZero(tm.Second))
            strcat(DateAndTime, zero);
        strcat(DateAndTime, Str(NB, tm.Second, 0));
    }
    else
    {
        strcpy(DateAndTime, "NO_CLOCK");
    }
}
/************************************************************************************************************/
FASTRUN void MakeDatedLogName(char *Dest) // B56: today's log name, e.g. 13-10-2026.LOG, into Dest
{
    char NB[10];
    char dash[] = "-";
    if (RTC.read(tm))
    {
        ReadTheRTC();
        if (MayBeAddZero(GmonthDay))
        {
            strcpy(Dest, "0");
            strcat(Dest, Str(NB, GmonthDay, 0));
        }
        else
        {
            strcpy(Dest, Str(NB, GmonthDay, 0));
        }
        strcat(Dest, dash);
        if (MayBeAddZero(Gmonth))
            strcat(Dest, "0");
        strcat(Dest, Str(NB, Gmonth, 0));
        strcat(Dest, dash);
        strcat(Dest, Str(NB, Gyear, 0));
        strcat(Dest, ".LOG");
    }
    else
    {
        strcpy(Dest, "NO_CLOCK.LOG");
    }
}

FASTRUN void MakeTextFileName() // the viewer's name, when none was chosen: today's log
{
    if (strlen(TextFileName) > 0)
        return; // Already done
    MakeDatedLogName(TextFileName);
}
/************************************************************************************************************/
FASTRUN void MakeLogWriteName() // B56: the logger's own name
{
    if (strlen(LogWriteName) > 0)
        return;
    MakeDatedLogName(LogWriteName);
}

/************************************************************************************************************/

FASTRUN void LogRXsTotalTimes()
{
    // This function logs time spent with RX1 and RX2 in Minutes and seconds
    // It uses RX1TotalTime and RX2TotalTime which are in seconds even when over 60

    char TheText[] = "RX1 use: ";
    char buf[40] = " ";
    char NB[10];
    char colon[] = " minutes and ";
    char secs[] = " seconds";
    uint16_t RX1Mins = RX1TotalTime / 60;
    uint8_t RX1Secs = RX1TotalTime % 60;
    uint16_t RX2Mins = RX2TotalTime / 60;
    uint8_t RX2Secs = RX2TotalTime % 60;
    // Now RX1
    Str(NB, RX1Mins, 0);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, colon);
    Str(NB, RX1Secs, 0);
    strcat(buf, NB);
    strcat(buf, secs);
    LogText(buf, strlen(buf), false);
    // Now RX2
    strcpy(buf, "RX2 use: ");
    Str(NB, RX2Mins, 0);
    strcat(buf, NB);
    strcat(buf, colon);
    Str(NB, RX2Secs, 0);
    strcat(buf, NB);
    strcat(buf, secs);
    LogText(buf, strlen(buf), false);
}

// ************************************************************************
FASTRUN void CheckLogFileIsOpen()
{
    if (!LogWriteOpen)
    {
        MakeLogWriteName(); // Create a "today" filename (B56: the logger's own, never the viewer's)
        OpenLogFileW();     // Open file for writing
    }
}

/************************************************************************************************************/
FASTRUN void DeleteLogFile1()
{
    char LogTeXt1[] = "LogText";
    char BlankText[] = " ";
    CloseLogWriteFile(); // B56
    MakeTextFileName();
    DeleteLogFile();
    SendText1(LogTeXt1, BlankText);
}

/************************************************************************************************************/

FASTRUN void CloseLogFile() // the viewer's handle
{
    if (LogFileOpen)
        LogFileNumber.close();
    LogFileOpen = false;
}
/************************************************************************************************************/
FASTRUN void CloseLogWriteFile() // B56: the logger's handle
{
    if (LogWriteOpen)
        LogWriteFile.close();
    LogWriteOpen = false;
}
/************************************************************************************************************/
FASTRUN void WriteToLogFile(char *SomeData, uint16_t len)
{
    if (!LogWriteOpen)
        return; // B56: the logger writes only through its own handle (a help text or a chosen log in the viewer never receives a line)
    LogWriteFile.write(SomeData, len);
}
// ************************************************************************
/**
 * @brief Checks if the current time stamp is different from the last time stamp and logs the time stamp to a file.
 *
 * @return true if the time stamp is different and successfully logged, false otherwise.
 */
FASTRUN bool LogFilePreamble()
{
    char dbuf[22];
    char Divider[] = " - ";
    static char LastTimeStamp[20];
    CreateTimeStamp(dbuf); // Put time stamp into buffer
    if (strcmp(dbuf, LastTimeStamp) == 0)
        return false; // Don't log the same time twice
    strcpy(LastTimeStamp, dbuf);
    WriteToLogFile(dbuf, strlen(dbuf)); // Add time stamp 9 bytes long
    WriteToLogFile(Divider, strlen(Divider));
    return true;
}

// ************************************************************************
/**
 * @brief Logs the given text to a file.
 *
 * This function logs the provided text to a file. It checks if the text is the same as the last logged text and avoids logging it again.
 * The function also supports adding a timestamp to the log entry.
 *
 * @param TheText The text to be logged.
 * @param len The length of the text.
 * @param TimeStamp Flag indicating whether to add a new timestamp to the log entry.
 */
FASTRUN void LogText(char *TheText, uint16_t len, bool TimeStamp)

{
    CRUMB(CRUMB_LOG);
    char crlf[] = {'|', 13, 10, 0};
    char Tab[] = "               - ";
    static char LastText[100];
    if (!len)
        return;
    if (strcmp(TheText, LastText) == 0)
        return; // Don't log the same thing twice
    CheckLogFileIsOpen();
    if (TimeStamp)
    {
        if (!LogFilePreamble())
            WriteToLogFile(Tab, strlen(Tab));
    }
    else
    {
        WriteToLogFile(Tab, strlen(Tab));
    }
    WriteToLogFile(TheText, len);
    WriteToLogFile(crlf, strlen(crlf));
    CloseLogWriteFile(); // B56
    strcpy(TheText, "");
}

// ************************************************************************
// B163 (Malcolm, 31 Oct 2026, the yellow transmitter: the Models page's Help still opened TODAY'S LOG after B162, title
// 31-10-26.LOG): no path from that button to the log is in sight (the Help word opens only a whole NAME.TXT since B160;
// today's log is asked for by code 18, the Log button of Model setup alone, or a file list). So the log itself records
// what asked for it: the page, the frame (16 bytes, hex) and whether the frame was read from the port or set aside.
FLASHMEM void NoteLogOpener(const char *what)
{
    char line[128];
    if (strcmp(what, "opened") == 0 && (uint8_t)TextIn[0] == 0x92 && CurrentView == RXSETUPVIEW)
        return; // B164: the Log button of Model setup (code 18, page 31) is the ordinary way in - Malcolm's own presses filled the log with these lines (31 Oct 2026, 19:46: "I hit log not help")
    char hex[52];
    uint8_t n = 0;
    for (uint8_t i = 0; i < 16; ++i)
    {
        snprintf(hex + n, 4, "%02X ", (uint8_t)TextIn[i]);
        n += 3;
    }
    hex[n] = 0;
    snprintf(line, sizeof(line), "Log view %s on page %u by the frame %s(%s) B163", what, (unsigned)CurrentView, hex, TextInWasStashed ? "set aside" : "read");
    LogText(line, strlen(line), true);
}

// ************************************************************************
FASTRUN void LogMinGap()
{
    char TheText[] = "Minimum logged gap: ";
    char buf[45] = " ";
    char NB[] = "    ";
    char ms[] = " ms";

    Str(NB, MinimumGap, 0);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, ms);
    LogText(buf, strlen(buf), false);
}
// ************************************************************************
// (27 Nov 2026) THE NAME OF THE MODEL THAT CONNECTED, kept for its "Disconnected from" line: another memory loaded while a model is still
// connected put the NEW memory's name on the old model's disconnection ("Disconnected from RAW420 Mehul" for B Thundr1). The log only.
static char LoggedModelName[sizeof(ModelName)] = "";
FASTRUN void LogConnection()
{
    char TheText[] = "Connected to ";
    char buf[64] = " "; // (10 Nov 2026: was 40 - "Connected to " and a 30-character name ran past it, at every connection)
    snprintf(buf, sizeof(buf), "%s%s", TheText, ModelName);
    LogText(buf, strlen(buf), true);
    strncpy(LoggedModelName, ModelName, sizeof(LoggedModelName) - 1);
    LoggedModelName[sizeof(LoggedModelName) - 1] = 0;
    LogMinGap();
    LogRXVoltsPerCell();
    LogTXVoltsPerCell();
    LogTimeSinceBoot();
}

// ************************************************************************

void MMLog(char *TheText)
{ // Model Memory Log called from below. B73: with the ID heard and the ID stored, so a "NOT found" can be read afterwards
    char buf[110];
    snprintf(buf, sizeof(buf), "%s%s (heard %08lX%08lX, stored %08lX%08lX)", TheText, ModelName,
             (unsigned long)ModelsMacUnion.Val32[1], (unsigned long)ModelsMacUnion.Val32[0], (unsigned long)ModelsMacUnionSaved.Val32[1], (unsigned long)ModelsMacUnionSaved.Val32[0]);
    LogText(buf, strlen(buf), false);
}
// ************************************************************************

FASTRUN void LogModelMatched() // Model Memory Log
{
    char TheText[] = "Model memory matched: ";
    MMLog(TheText);
}
// ************************************************************************
FASTRUN void LogModelFound() // Model Memory Log
{
    char TheText[] = "Model memory found: ";
    MMLog(TheText);
}
// ************************************************************************

FASTRUN void LogModelNotFound() // Model Memory Log
{
    char TheText[] = "Model memory NOT found: ";
    MMLog(TheText);
}
// ************************************************************************
// B211 (the thirteenth review): WHAT THIS WORK SAYS OF THE SCREEN WHILE THE MODEL MAY FLY HAS A BUDGET. Such a line is kept for a quiet moment
// (DeferLogText, below: 24 places for everything the transmitter keeps - and when they are full it writes them all at once, in the air: B47's "one
// stall instead of twenty-four"). A screen that starts again and again, or a wire gone bad, says a line every few seconds: the store full, the card
// written in flight, time after time. So between two quiet moments SCREEN_NOTES_MOST of these notes are kept, and SCREEN_REASONS_MOST of the reasons
// the front page came up by itself (the screen's restart among them - the lines that matter most have places of their own); the rest are counted,
// and the count is said when the kept lines are written (FlushDeferredLog). Fourteen at most - and with the six a test build's module may keep
// beside them, twenty: these alone never fill the store.
#define SCREEN_NOTES_MOST 8
#define SCREEN_REASONS_MOST 6
static uint8_t ScreenNotesKept = 0, ScreenReasonsKept = 0;
static uint16_t ScreenNotesNotKept = 0;
static char DeferredLast[48]; // (DeferLogText's, below: the text kept last - "not the same thing twice")
FLASHMEM void KeepScreenNote(const char *line, bool reason) // line: 36 places are kept (DeferLogText)
{
    if (!strcmp(line, DeferredLast))
        return; // the same line as the one kept last is not kept twice (DeferLogText) - AND TAKES NO PLACE HERE: eight times "No page marker from the
                // screen" (kept once) used the budget up, and the note that mattered behind them found no room
    uint8_t &kept = reason ? ScreenReasonsKept : ScreenNotesKept;
    if (kept < (reason ? SCREEN_REASONS_MOST : SCREEN_NOTES_MOST))
    {
        ++kept;
        DeferLogText(line, true);
    }
    else if (ScreenNotesNotKept < 65535)
        ++ScreenNotesNotKept;
}
FLASHMEM void KeepScreenReason(const char *line, const char *more) // a reason the front page came up by itself: its line - and the second line some have
{
    if (more && ScreenReasonsKept + 2 > SCREEN_REASONS_MOST)
    { // (the fourteenth review) THE TWO LINES TOGETHER, OR NEITHER: with five reasons kept, the first took the last place and the second - the one
      // that says the restart's CAUSE - found none: the half that says nothing was on the card. Both are counted "not kept" instead.
        ScreenNotesNotKept = (uint16_t)(ScreenNotesNotKept > 65533 ? 65535 : ScreenNotesNotKept + 2);
        return;
    }
    KeepScreenNote(line, true);
    if (more)
        KeepScreenNote(more, true);
}
FLASHMEM static void ScreenNotesFlushed() // from FlushDeferredLog, the log's file open: the count of what found no place, and the budget begins again
{
    if (ScreenNotesNotKept)
    {
        char line[96], crlf[] = {'|', 13, 10, 0};
        snprintf(line, sizeof(line), "               - %u more notes about the screen were not kept B211", (unsigned)ScreenNotesNotKept);
        WriteToLogFile(line, strlen(line));
        WriteToLogFile(crlf, strlen(crlf));
    }
    ScreenNotesKept = ScreenReasonsKept = 0;
    ScreenNotesNotKept = 0;
}
// B211 (the fourteenth review; the released code had it): THE SCREEN'S OWN LINES WAIT FOR A QUIET MOMENT TOO. "LDRCLOG ..." - what the screen was
// doing before its watchdog restart, said at its next start in parts 300 ms apart - and its panic handler's words went to the card AT ONCE: an
// open-write-close a part, tens of milliseconds with no packet each, whatever flew. A screen that starts again IN FLIGHT is exactly when they come.
// While the model may fly they are held here - WHOLE (they are what the log is read for afterwards: the kept lines' 36 places would cut them),
// with their time - and written with the kept lines (FlushDeferredLog); what finds no place is counted, and the count said.
#define SCREEN_LINES_MOST 28 // (the seventeenth review: 28, it was 16 - TWO restarts of the screen in one flight, now that the writing a full store forces leaves these lines be;
                             //  the fifteenth review: one restart of the screen in flight can say fourteen - the other core's line, four of the panic handler's,
                             //  the record in five parts of two lines less one; with twelve places the two not held were the record's END, its last commands)
DMAMEM static char ScreenLinesHeld[SCREEN_LINES_MOST][224];
static uint8_t ScreenLinesHeldN = 0;
static uint16_t ScreenLinesNotHeld = 0;
FLASHMEM static void ScreenLineOut(char *line, int n) // a line of the screen's for the log (LogScreenLine, ScreenDyingWords): at once - or held, while the model may fly
{
    if (!LogMustWait())
    {
        LogText(line, (uint16_t)n, true);
        return;
    }
    if (ScreenLinesHeldN >= SCREEN_LINES_MOST)
    {
        if (ScreenLinesNotHeld < 65535)
            ++ScreenLinesNotHeld;
        return;
    }
    char s[22];
    CreateTimeStamp(s);
    snprintf(ScreenLinesHeld[ScreenLinesHeldN++], sizeof(ScreenLinesHeld[0]), "%s - %s", s, line);
}
FLASHMEM __attribute__((noinline)) static void ScreenLinesFlushed() // from FlushDeferredLog, the log's file open: the held lines, in their order, and the count of
{                                                                // what found no place (noinline: its one caller is in the fast memory - this is not)
    char crlf[] = {'|', 13, 10, 0};
    for (uint8_t i = 0; i < ScreenLinesHeldN; ++i)
    {
        WriteToLogFile(ScreenLinesHeld[i], strlen(ScreenLinesHeld[i]));
        WriteToLogFile(crlf, strlen(crlf));
    }
    if (ScreenLinesNotHeld)
    {
        char line[96];
        snprintf(line, sizeof(line), "               - %u more lines of the screen's own were not kept B211", (unsigned)ScreenLinesNotHeld);
        WriteToLogFile(line, strlen(line));
        WriteToLogFile(crlf, strlen(crlf));
    }
    ScreenLinesHeldN = 0;
    ScreenLinesNotHeld = 0;
}
// B172 (Malcolm, 2 Nov 2026: "several times when playing around on the models screen, it spontaneously returned to the front
// screen rather to my surprise. I wonder what is doing this?"): every way the front page comes up BY ITSELF writes a line that
// says which it was, and the page it left - the model connected (BindNow), the motor switch went on (Motor_sign.h), the screen
// restarted and said "FrontView" (B92), the power button was pressed while connected (CheckPowerOffButton). Straight to LogText,
// as B163's lines are: a few lines a session at most, on the ground. A restart of this board itself comes up on the front page
// too: that is said at the next start (LogRestartCause, FlightGuard.h).
// brief: the reason in 17 letters at most, for the line that is kept while the model may fly; more: a second such line (36 places), or none.
FLASHMEM void LogFrontPageReason(const char *why, const char *brief, const char *more)
{
    char line[220]; // (B211: was 120 - the screen's restart with its reason is longer, and lost its end: the page it was on)
    FrontReasonLogged = true; // B177: GotoFrontView writes no second line
    if (LogMustWait())
    { // B211 (the twelfth review; the released code had it): the model may fly - "the motor switch went on" is said with it on. No card write now
      // (B47: tens of milliseconds with no packet): kept for a quiet moment, and short.
      // (The thirteenth review: that short line was "Front page: " and the reason's first 24 letters - and the screen's restart, whose reason begins
      //  with 22 letters that say nothing, read "the screen restarted (rs" for every cause: its number, its meaning and the page were cut, and the
      //  second restart of a flight, the same text again, was not kept at all. Every caller brings its reason in 17 letters now, the page that was
      //  left is said in front of it, and the restart keeps a second line of its own: dev/test_stalepress holds each of them whole.)
        snprintf(line, sizeof(line), "Page %u -> front: %.17s", (unsigned)CurrentView, brief);
        KeepScreenReason(line, more); // (the two together, or neither: above)
        return;
    }
    snprintf(line, sizeof(line), "Front page by itself: %s (it was on page %u) B172", why, (unsigned)CurrentView);
    LogText(line, strlen(line), true);
}
// B177: a frame of the screen's that was not obeyed - a split tail, a late reply, a burst that never completed (Nextion.h):
// its first bytes and the page. One line in two seconds at most.
FLASHMEM void LogGhostFrame(const char *why, const uint8_t *f, uint16_t n)
{
    static uint32_t last = 0;
    if (last && (millis() - last) < 2000)
        return;
    last = millis();
    char line[120];
    if (LogMustWait())
    { // B211 (the twelfth review; the released code had it): a cut line's tail on a field screen is such a frame - a card write from the main loop, in
      // the air. Kept for a quiet moment, and short: why, and its first four bytes
        // (the thirteenth review: nine letters made "an unframed word" and "an unframed code" one and the same - fourteen now, without the "an ")
        int p = snprintf(line, sizeof(line), "Dropped (%.14s)", strncmp(why, "an ", 3) ? why : why + 3);
        for (uint16_t i = 0; i < n && i < 4; ++i)
            p += snprintf(line + p, sizeof(line) - p, " %02X", (unsigned)f[i]);
        KeepScreenNote(line, false);
        return;
    }
    int p = snprintf(line, sizeof(line), "Screen frame dropped (%s):", why);
    for (uint16_t i = 0; i < n && i < 8 && p < (int)sizeof(line) - 24; ++i)
        p += snprintf(line + p, sizeof(line) - p, " %02X", (unsigned)f[i]);
    snprintf(line + p, sizeof(line) - p, " (page %u) B177", (unsigned)CurrentView);
    LogText(line, strlen(line), true);
}
// B211 (Nextion.h: a press belongs to the page it was made on): a press that was not obeyed because its page had gone -
// counted, and said in the log, once in two seconds at most. While the model may fly the line is kept for a quiet moment
// (and short: a kept line has 36 places). (What is let go between the two markers - a page's own print as it comes up - is
// not said here: Nextion.h DropUnconfirmedPress counts it.)
uint16_t StalePressCount = 0;
FLASHMEM void NoteStalePress(const uint8_t *f, uint16_t n)
{
    const bool word = n && f[0] >= 0x20 && f[0] < 0x7F;
    if (!word && (n < 4 || !(f[0] >= 0x80 || f[1] || f[2])))
        return; // (code 0 - the screen's empty burst - or a frame cut short: nothing was pressed)
    if (StalePressCount < 65535)
        ++StalePressCount;
    static uint32_t last = 0;
    if (last && (millis() - last) < 2000)
        return;
    last = millis();
    char what[24], line[110];
    if (word)
    {
        uint16_t i = 0;
        for (; i < n && i < 18 && f[i] >= 0x20 && f[i] < 0x7F; ++i)
            what[i] = (char)f[i];
        what[i] = 0;
    }
    else
        snprintf(what, sizeof(what), "%02X %02X %02X %02X", (unsigned)f[0], (unsigned)f[1], (unsigned)f[2], (unsigned)f[3]);
    if (LogMustWait())
    {
        snprintf(line, sizeof(line), "Old press dropped: %.17s", what);
        KeepScreenNote(line, false);
        return;
    }
    snprintf(line, sizeof(line), "Screen press not obeyed (its page had gone): %s (page %u) B211", what, (unsigned)CurrentView);
    LogText(line, strlen(line), true);
}
// B211: a page command went out while a box's answer was awaited (nothing of this board's should do that now): said, once in
// ten seconds at most - the box named is "not answered" to the page that asked.
FLASHMEM void NotePageChangedUnderGet(const char *cmd)
{
    static uint32_t last = 0;
    if (last && (millis() - last) < 10000)
        return;
    last = millis();
    char line[140];
    if (LogMustWait())
    {
        snprintf(line, sizeof(line), "Page changed under %.17s", cmd);
        KeepScreenNote(line, false);
        return;
    }
    snprintf(line, sizeof(line), "The page was changed while the screen was asked '%.40s': its answer was not used B211", cmd);
    LogText(line, strlen(line), true);
}
// B211: the screen was showing another page than this board's (its own keyboard, mostly: a number box touched while a page's OK
// or Save was reading the boxes) when it answered for a box: said, once in a minute at most - that box and the rest of the
// press's work have "no answer".
// (unsaid: the screen did not say which page it was showing - the answer to the "sendme" asked with the box never came.)
FLASHMEM void NoteBoxOffPage(const char *cmd, bool unsaid)
{
    static uint32_t last = 0;
    if (last && (millis() - last) < 60000)
        return;
    last = millis();
    char line[140];
    if (LogMustWait())
    {
        snprintf(line, sizeof(line), unsaid ? "Page not said at %.19s" : "Other page shown at %.16s", cmd);
        KeepScreenNote(line, false);
        return;
    }
    if (unsaid)
        snprintf(line, sizeof(line), "The screen did not say which page it showed when asked '%.40s': not used B211", cmd);
    else
        snprintf(line, sizeof(line), "The screen was showing another page (its keyboard?) when asked '%.40s': not used B211", cmd);
    LogText(line, strlen(line), true);
}
// B211 (the eighth review, 15 Nov 2026): A BUTTON'S WORK ASKED FOR A BOX THAT HAD NO ANSWER (Nextion.h, NO ANSWER IS NOT A
// NUMBER): the setting behind that box - and behind every box asked for after it - stayed as it was. The pilot hears it and
// the log says which box. Once for each such work (a question box inside it tells for itself).
FLASHMEM void NoteBoxesLost()
{
    static uint32_t told = 0;
    if (told == BoxesLost)
        return;
    told = BoxesLost;
    PlaySound(WHAHWHAHMSG);
    char line[200];
    if (LogMustWait())
    {
        snprintf(line, sizeof(line), BoxLostNoNumber ? "Box holds no number: %.15s" : "Box unanswered: %.15s", BoxLostName);
        KeepScreenNote(line, false);
        return;
    }
    // (the tenth review: the line named the LAST box counted - one that was never asked - and said "from there on" of pages that take all or nothing)
    // (the twelfth review: "No answer from the screen for box X" was said also of a box that was never ASKED - the screen owed an answer, its page had
    //  gone, a question waited. The line says what is known: the box has no answer, asked or not)
    // (the thirteenth review: ... and of a box that DID answer, with a text that is no number - Nextion.h TextMustBeNumber)
    if (BoxLostNoNumber)
        snprintf(line, sizeof(line), "Box '%.20s' holds a text that is no number (%lu boxes not taken from there on): the page was NOT taken as it stood - please type it again B211", BoxLostName,
                 (unsigned long)(BoxesLost - BoxesLostAtWork));
    else
        snprintf(line, sizeof(line), "Box '%.20s' has no answer from the screen, or could not be asked (%lu such from there on): the page was NOT taken as it stood - please look at it again B211", BoxLostName,
                 (unsigned long)(BoxesLost - BoxesLostAtWork));
    LogText(line, strlen(line), true);
}
// B211: a question box was closed unanswered ("No") because another page was put up over it from inside its own wait (0),
// because the screen had started again under it (1), or because the screen had stopped answering (2) (Utilities.h GetYesOrNo)
FLASHMEM void NoteQuestionClosed(uint8_t why)
{
    if (LogMustWait())
    {
        KeepScreenNote(why == 1 ? "Question closed: screen restart" : why == 2 ? "Question closed: screen silent" : "Question closed: page gone", false);
        return;
    }
    char line[120]; // (the ninth review: a copy of its own - LogText empties what it is given, and given the words themselves it wrote each line ONCE)
    strlcpy(line, why == 1   ? "A question box was closed as 'No': the screen had restarted and no longer showed it B211"
                  : why == 2 ? "A question box was closed as 'No': the screen had stopped answering (the switches are read again) B211"
                             : "A question box was closed as 'No': another page had been put up over it B211",
            sizeof(line));
    LogText(line, strlen(line), true);
}
// B211 (the ninth review; Nextion.h, A WORD WITH NO END MAY NOT BE OVER): a text box's answer came right behind a bare word of the
// screen's that had no end, and was not believed - it may have been that word's second half. Said once in ten seconds at most.
FLASHMEM void NoteTextDoubted(const char *cmd)
{
    static uint32_t last = 0;
    if (last && (millis() - last) < 10000)
        return;
    last = millis();
    char line[150];
    if (LogMustWait())
    {
        snprintf(line, sizeof(line), "Text not believed: %.17s", cmd);
        KeepScreenNote(line, false);
        return;
    }
    snprintf(line, sizeof(line), "The screen's answer to '%.40s' came behind a word of its own that had no end: not used B211", cmd);
    LogText(line, strlen(line), true);
}
FLASHMEM void NoteNoScreenMark() // B211: a page command's marker never came (lost on the wire; or a screen that says none): said once in a minute at most
{
    static uint32_t last = 0;
    if (last && (millis() - last) < 60000)
        return;
    last = millis();
    if (LogMustWait())
    {
        KeepScreenNote("No page marker from the screen", false);
        return;
    }
    char line[] = "The screen did not confirm a page change (its marker never came) B211";
    LogText(line, strlen(line), true);
}
// B198 (Malcolm, 8 Nov 2026, the screen's interrupt watchdog twice on the way back to the front page, no core dump): a line
// from the screen for this log - "LDRCLOG <text>" (screen 1.11.188): what it was doing before a watchdog restart (its own
// copy goes at power-off; this log stays), its heap check's verdict. Eight a second at most; a long one in two lines.
FLASHMEM void LogScreenLine(const char *t)
{
    static uint32_t lastMs = 0;
    static uint8_t burst = 0;
    const int p = InStrng((char *)"LDRCLOG ", (char *)t);
    if (p <= 0)
        return;
    if (millis() - lastMs > 1000)
        burst = 0;
    lastMs = millis();
    if (++burst > 8)
        return;
    const char *s = t + p - 1 + 8;
    for (int part = 0; part < 2 && *s; ++part)
    {
        char line[200];
        int n = snprintf(line, sizeof(line), part ? "Screen (cont): " : "Screen: ");
        while (*s && n < 180)
        {
            const char c = *s++;
            line[n++] = (c >= 32 && c < 127) ? c : ' ';
        }
        line[n] = 0;
        ScreenLineOut(line, n); // (B211: at once on the ground; held for a quiet moment while the model may fly)
    }
}
// B198: the screen's panic handler writes on this wire - "Guru Meditation Error: Core  1 panic'ed (Interrupt wdt timeout on
// CPU1)", the registers ("PC      : 0x..."), "Backtrace: ..." - and the heap's "CORRUPT HEAP: Bad head at ..." comes the same
// way. They arrived as an unframed word and were dropped. The lines that matter are kept now (six at most). True = it was that.
FLASHMEM bool ScreenDyingWords(const char *t)
{
    static const char *const marks[] = {"Guru Meditation", "CORRUPT HEAP", "Backtrace:", "register dump", "Core dump", "core dump"};
    bool any = false;
    for (const char *k : marks)
        if (InStrng((char *)k, (char *)t) > 0)
        {
            any = true;
            break;
        }
    if (!any)
        return false;
    static const char *const keep[] = {"Guru Meditation", "CORRUPT HEAP", "Backtrace:", "PC      :", "Core dump", "core dump", "wdt timeout", "EXCVADDR"};
    int lines = 0;
    const char *s = t;
    while (*s && lines < 6)
    {
        char line[200];
        int n = snprintf(line, sizeof(line), "Screen said: ");
        while (*s && *s != '\r' && *s != '\n')
        {
            if (n < 190)
                line[n++] = (*s >= 32 && *s < 127) ? *s : ' ';
            ++s;
        }
        while (*s == '\r' || *s == '\n')
            ++s;
        line[n] = 0;
        bool want = false;
        for (const char *k : keep)
            if (strstr(line, k))
            {
                want = true;
                break;
            }
        if (!want)
            continue;
        ScreenLineOut(line, n); // (B211: at once on the ground; held for a quiet moment while the model may fly)
        ++lines;
    }
    return true;
}
// B177: what the Sounds page's OK did (MenuOptions.h EndAudioVisualView), with the page it was on
FLASHMEM void LogSoundsLine(const char *what)
{
    char line[160];
    snprintf(line, sizeof(line), "%s (page %u) B177", what, (unsigned)CurrentView);
    LogText(line, strlen(line), true);
}
// B179: the screen knocked for the file link and was answered with the link kept shut (LinkMode.h): the page and the reason.
// One line in ten seconds at most (the screen knocks again every 1.5 s while it waits).
FLASHMEM void LogLinkRefused(const char *why)
{
    static uint32_t last = 0;
    if (last && (millis() - last) < 10000)
        return;
    last = millis();
    char line[160];
    snprintf(line, sizeof(line), "Link knock refused (page %u): %s B179", (unsigned)CurrentView, why);
    LogText(line, strlen(line), true);
}
// ************************************************************************

float GetOverallSuccessRate()
{
    if (!TotalPacketsAttempted)
        TotalPacketsAttempted = 1;
    return (float)((float)RXSuccessfulPackets * (float)100) / ((float)(TotalPacketsAttempted)); // Avoid division by zero
}

// ************************************************************************

void LogTXVoltsPerCell()
{
    char TheText[] = "TX Volts per cell: ";
    char buf[40] = " ";
    char NB[10];
    if (TXVoltsTotal < 0.1)
        return;
    dtostrf(TXVoltsTotal, 2, 2, NB);
    strcpy(buf, TheText);
    strcat(buf, NB);
    LogText(buf, strlen(buf), false);
}
// ************************************************************************

void LogRXVoltsPerCell()
{
    char TheText[] = "RX Volts per cell: ";
    char buf[40] = " ";
    char NB[10];
    if (RXVoltsPerCell < 2)
        return; // No point in logging if not connected
    dtostrf(RXVoltsPerCell, 2, 2, NB);
    strcpy(buf, TheText);
    strcat(buf, NB);
    LogText(buf, strlen(buf), false);
}
// ************************************************************************
void LogStopFlyingMsg()
{
    char TheText[] = "'Stop flying' warning issued!";
    LogText(TheText, strlen(TheText), true);
}
// ************************************************************************

FASTRUN void LogEndLine()
{
    char sp[] = "(End of this flight log.)";
    LogText(sp, strlen(sp), false);
}
// ************************************************************************
void LogAllGPSMaxs()
{
    char buf[160];
    char NB[16]; // Allow a bit more room for safety

    // Max Distance GPS
    strcpy(buf, "Max distance from mark: ");
    dtostrf(GPS_RX_MaxDistance, 2, 2, NB);
    strcat(buf, NB);
    strcat(buf, " yards");
    LogText(buf, strlen(buf), false);

    // Max Altitude
    strcpy(buf, "Max altitude (from GPS): ");
    dtostrf(GPS_RX_Maxaltitude, 2, 2, NB);
    strcat(buf, NB);
    strcat(buf, " feet");
    LogText(buf, strlen(buf), false);

    // Max Speed
    strcpy(buf, "Max Speed: ");
    dtostrf(GPS_RX_MaxSpeed, 2, 2, NB);
    strcat(buf, NB);
    strcat(buf, " MPH");
    LogText(buf, strlen(buf), false);

    // Satellites
    strcpy(buf, "Number of satellites: ");
    Str(NB, GPS_RX_Satellites, 0);
    strcat(buf, NB);
    LogText(buf, strlen(buf), false);
}
// ************************************************************************
void LogMotorOnDuration()
{
    char TheText[] = "Motor was on for ";
    char buf[80] = " ";
    char NB[10];
    Str(NB, MotorOnSeconds / 60, 0);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, " minutes and ");
    Str(NB, MotorOnSeconds % 60, 0);
    strcat(buf, NB);
    strcat(buf, " seconds");
    LogText(buf, strlen(buf), false);
}
// ************************************************************************
void Log_RXMAXModelAltitude()
{
    char TheText[] = "Max (Baro) Model Altitude: ";
    char buf[60] = " ";
    strcpy(buf, TheText);
    strcat(buf, Maxaltitude);
    LogText(buf, strlen(buf), false);
}
// ************************************************************************
void LogMaxAmpsUsed()
{
    if (!Max_Battery_Amps)
        return;
    char TheText[] = "Max Current: ";
    char buf[60] = " ";
    char NB[10];
    dtostrf(Max_Battery_Amps, 2, 2, NB);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, " Amps");
    LogText(buf, strlen(buf), false);
}
// ************************************************************************
void LogMaxESC_Temp()
{
    if (!Max_ESC_Temp)
        return;
    char TheText[] = "Max ESC Temp: ";
    char buf[60] = " ";
    char NB[10];
    dtostrf(Max_ESC_Temp, 2, 2, NB);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, " C.");
    LogText(buf, strlen(buf), false);
}
// ************************************************************************
void LogMaxRPM()
{
    if (!Max_RotorRPM)
        return;
    char TheText[] = "Max Head speed: ";
    char buf[60] = " ";
    char NB[10];
    Str(NB, Max_RotorRPM, 0);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, " RPM");
    LogText(buf, strlen(buf), false);
}
// ************************************************************************
void LogTotalMahUsed()
{
    if (!Battery_mAh)
        return;
    char TheText[] = "Total mAh used: ";
    char buf[60] = " ";
    char NB[10];
    dtostrf(Battery_mAh, 2, 2, NB);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, " mAh");
    LogText(buf, strlen(buf), false);
}
// Rx_type ************************************************************************
void LogRx_type()
{
    char TheText[] = "Receiver type: ";
    char buf[60] = " ";
    strcpy(buf, TheText);
    strcat(buf, Rx_type[Receiver_type]);
    LogText(buf, strlen(buf), false);
}
// ************************************************************************
#ifdef ELRS_TEST
// (7 Dec 2026, his word "Yes do 1-5") THE SUMMARY OF AN ELRS MODEL'S CONNECTION, in LDRC's order: the receiver by its name; LDRC's link lines
// (RX swaps, both receivers' times, the gaps, the unacknowledged packets - all 0 under ELRS) left out; the ELRS link's own figures in their
// place; the volts per cell as last kept and the lowest kept (ElrsCrsf.h: the end's falling reading is not kept).
__attribute__((noinline)) FLASHMEM static void LogElrsLine(uint8_t which)
{
    char buf[90];
    if (ElrsSummaryText(which, buf, sizeof(buf)))
        LogText(buf, strlen(buf), false);
}
__attribute__((noinline)) FLASHMEM static void LogElrsSummary()
{
    LogConnectedDuration();
    LogMotorOnDuration();
    LogElrsLine(ELRS_SUM_RECEIVER);
    LogMaxAmpsUsed();
    LogMaxESC_Temp();
    LogMaxRPM();
    LogTotalMahUsed();
    if (RXMAXModelAltitude > 0)
        Log_RXMAXModelAltitude();
    if (GPS_RX_FIX)
        LogAllGPSMaxs();
    LogElrsLine(ELRS_SUM_PACKETS);
    LogElrsLine(ELRS_SUM_QUALITY);
    LogElrsLine(ELRS_SUM_POWER);
    LogElrsLine(ELRS_SUM_VOLTS);
    LogTXVoltsPerCell();
    LogTimeSinceBoot();
    LogEndLine();
}
#endif
// ************************************************************************
/**
 * @brief Logs the disconnection event.
 *
 * This function logs the disconnection and various statistics related to the session.
 */
FASTRUN void LogDisConnection()
{
    FlushDeferredLog(); // B47: any motor lines not yet written
    char buf[64] = " "; // (10 Nov 2026: was 40 - "Disconnected from " and a 22-character name ran past it, at every loss)
    char TheText[] = "Disconnected from ";
    snprintf(buf, sizeof(buf), "%s%s", TheText, LoggedModelName[0] ? LoggedModelName : ModelName); // (27 Nov 2026: the model that connected, not the memory loaded since)
    LogText(buf, strlen(buf), true);
    LoggedModelName[0] = 0;
#ifdef ELRS_TEST
    if (ElrsSummaryTake())
    {
        LogElrsSummary(); // (7 Dec 2026) an ELRS model's connection: its own summary, none of LDRC's link lines
        return;
    }
#endif

    LogConnectedDuration();
    LogMotorOnDuration();
    LogRx_type();
    LogMaxAmpsUsed();
    LogMaxESC_Temp();
    LogMaxRPM();
    LogTotalMahUsed();
    LogTotalRXSwaps();
    LogRXsTotalTimes();
    if (RXMAXModelAltitude > 0)
        Log_RXMAXModelAltitude();
    if (GPS_RX_FIX)
        LogAllGPSMaxs();
    LogLongestGap();
    LogAverageGap();
    LogAverageFrameRate();
    LogTotalLostPackets();
    // LogTotalGoodPackets(); // not very interesting
    // LogTotalRXGoodPackets();// not very interesting
    // LogTotalPacketsAttempted();// not very interesting
    LogRXVoltsPerCell();
    LogTXVoltsPerCell();
    // LogOverallSuccessRate(); // not very interesting
    LogTimeSinceBoot();
    LogEndLine();
}
// ************************************************************************
FASTRUN void LogNewBank()
{

    if (!BoundFlag || !ModelMatched)
        return; // Don't log bank changes if not bound or model not matched

    char Ltext[50];
    char bk[] = "Bank";
    char thetext[40];

    strcpy(Ltext, BankNames[BanksInUse[Bank - 1]]); // Get the bank name text
    if (!InStrng(bk, Ltext))                        // If not already there, add the bank number
    {
        char colon[] = " (Bank ";
        char rhb[] = ")";
        char NB[5];
        strcat(Ltext, colon);
        Str(NB, Bank, 0);
        strcpy(thetext, Ltext);
        strcat(thetext, NB);
        strcat(thetext, rhb);
    }
    else
    {
        strcpy(thetext, Ltext);
    }
    DeferLogText(thetext, true); // B48: in the air, the bank changes with the motor switch too: kept for a quiet moment
}

// ************************************************************************
// B47/B48 (Malcolm, 7 Oct 2026: "when I turn the motor on or off, there is a momentary, huge drop in the frame rate ...
// this should occur when safety is turned on and off rather than motor"): a log line is an open-write-close of the file
// on the card, tens of milliseconds in which no packet goes out. The motor goes on and off with the model in the air
// (an autorotation is a motor-off), the motor switch also moves the bank (to 4 and back), the receiver swaps its
// radios and the link has its gaps in the air; the safety changes on the ground. So those lines are kept here with
// their time, in order, and written when the safety next changes, when the model disconnects, at power-off, or when
// this runs out of room (24 lines).
static char DeferredLog[24][48];
static uint8_t DeferredLogN = 0;
static bool DeferredFullOnly = false; // (the sixteenth review) THE WRITING FORCED BY A FULL STORE - in the air - IS THE 24 SHORT LINES ONLY, as it was before B211 (1.2 kB).
                                      // It wrote the held lines of the screen's with them: up to sixteen of 223 places - 3.8 kB in one stall, measured, where it had been 0.5.
                                      // Those wait for the quiet moment they were held for (the safety's change, the disconnect, power-off).
FASTRUN void FlushDeferredLog()
{
    if (!DeferredLogN && !ScreenLinesHeldN && !ScreenLinesNotHeld)
        return;
    char crlf[] = {'|', 13, 10, 0};
    CheckLogFileIsOpen();
    for (uint8_t i = 0; i < DeferredLogN; ++i)
    {
        WriteToLogFile(DeferredLog[i], strlen(DeferredLog[i]));
        WriteToLogFile(crlf, strlen(crlf));
    }
    DeferredLogN = 0;
    DeferredLast[0] = 0;  // B211 (the fourteenth review): "not the same thing twice" ends with the writing - the same note in the NEXT flight is a new event
                          // (it was never kept again, hours later, and not counted)
    if (!DeferredFullOnly)
        ScreenLinesFlushed(); // B211: the screen's own lines that were held while the model might fly (above, at ScreenLineOut)
    ScreenNotesFlushed(); // B211: the screen's notes that found no place are counted here, and their budget begins again (above, at KeepScreenNote)
    CloseLogWriteFile(); // B56
}
FASTRUN void DeferLogText(const char *text, bool stamp) // as LogText, but for later: the same line, the same "not the same thing twice"
{
    if (!text || !*text)
        return;
    if (strcmp(text, DeferredLast) == 0)
        return;
    if (DeferredLogN >= 24)
    {
        DeferredFullOnly = true;
        FlushDeferredLog(); // (full: one stall instead of twenty-four)
        DeferredFullOnly = false;
    }
    strlcpy(DeferredLast, text, sizeof(DeferredLast)); // (behind that writing, which forgets the line kept last)
    char *line = DeferredLog[DeferredLogN];
    if (stamp)
    {
        char s[22];
        CreateTimeStamp(s);
        snprintf(line, sizeof(DeferredLog[0]), "%s - %s", s, text);
    }
    else
        snprintf(line, sizeof(DeferredLog[0]), "               - %s", text);
    ++DeferredLogN;
}
FASTRUN void LogMotor(bool On)
{
    DeferLogText(On ? "Motor On" : "Motor Off", true);
}

// ************************************************************************
FASTRUN void LogSafety()
{
    FlushDeferredLog(); // B47: the motor lines kept since the last change, first, in their order
    char thetext[12] = "Safety Off";
    if (SafetyON)
        strcpy(thetext, "Safety On");
    LogText(thetext, 10, true);
}
// ************************************************************************

FASTRUN void LogThisRX()
{
    char Ltext[] = "RX: ";
    char thetext[10];
    strcpy(thetext, Ltext);
    strcat(thetext, ThisRadio);
    DeferLogText(thetext, true); // B48: a swap of radios is in the air
}

// ************************************************************************
FASTRUN void LogLowBattery()
{ // Not yet implemented
    char TheText[] = "Low battery";
    LogText(TheText, strlen(TheText), true);
}
// ************************************************************************
void Log_GPS_RX_Altitude()
{
    char TheText[] = "GPS Altitude: ";
    char buf[60] = " ";
    char NB[10];
    dtostrf(GPS_RX_Altitude, 2, 2, NB);
    strcpy(buf, TheText);
    strcat(buf, NB);
    DeferLogText(buf, false); // B48: with the gap line
}
// ************************************************************************
void Log_GPS_RX_DistanceTo()
{
    char TheText[] = "GPS Distance: ";
    char buf[60] = " ";
    char NB[10];
    dtostrf(GPS_RX_DistanceTo, 2, 2, NB);
    strcpy(buf, TheText);
    strcat(buf, NB);
    DeferLogText(buf, false); // B48: with the gap line
}
// ************************************************************************

FASTRUN void LogThisGap()
{
    char Ltext[] = "Gap: ";
    char NB[5];
    char thetext[10];
if (CurrentView >= PIDVIEW)
        return; // Don't log gaps when in PID views since they are not real gaps but just the result of not processing packets in time
    if (ThisGap > 1000)
        return;
    Str(NB, ThisGap, 0);
    strcpy(thetext, Ltext);
    strcat(thetext, NB);
    DeferLogText(thetext, true); // B48: a gap is in the air, and the line that recorded it used to be the next gap
    if (GPS_RX_FIX)
    {
        Log_GPS_RX_Altitude();
        Log_GPS_RX_DistanceTo();
    }
}
// ************************************************************************
FASTRUN void LogLongestGap()
{
    char thetext[50];
    char ms[] = " ms";
    snprintf(thetext, 45, "Longest gap: %lu", (unsigned long)GapLongest);
    strcat(thetext, ms);
    LogText(thetext, strlen(thetext), false);
}
// ************************************************************************
FASTRUN void LogAverageGap()
{
    char thetext[50];
    char ms[] = " ms";
    snprintf(thetext, 45, "Average gap: %lu", (unsigned long)GapAverage);
    strcat(thetext, ms);
    LogText(thetext, strlen(thetext), false);
}
// ************************************************************************
FASTRUN void LogBuddyChange()
{
    char OnText[] = "Buddy ON";
    char OffText[] = "Buddy OFF";
    char NudgeText[] = "Buddy Nudge";
    if (BuddyState == BUDDY_ON)
        LogText(OnText, strlen(OnText), true);
    if (BuddyState == BUDDY_OFF)
        LogText(OffText, strlen(OffText), true);
    if (BuddyState == BUDDY_NUDGE)
        LogText(NudgeText, strlen(NudgeText), true);
}
// ************************************************************************
void LogTotalLostPackets()
{
    char thetext[50];
    snprintf(thetext, 45, "Unacknowledged data packets:  %lu", (unsigned long)TotalLostPackets); // these are the packets that were not acknowledged
    LogText(thetext, strlen(thetext), false);
}
// ************************************************************************

void LogTotalGoodPackets()
{
    char thetext[56];
    snprintf(thetext, 55, "Acknowledgements received: %lu", (unsigned long)TotalGoodPackets); // TotalGoodPackets are the acknowledged packets
    LogText(thetext, strlen(thetext), false);
}

// ************************************************************************

void LogTotalRXGoodPackets()
{
    char thetext[56];
    snprintf(thetext, 55, "Data packets received at RX: %lu", (unsigned long)RXSuccessfulPackets); // RXSuccessfulPackets are the good packets counted at RX
    LogText(thetext, strlen(thetext), false);
}
// ************************************************************************
void LogTotalPacketsAttempted()
{
    char thetext[56];
    snprintf(thetext, 55, "Total packets attempted: %lu", (unsigned long)TotalPacketsAttempted); // TotalPacketsAttempted are the packets sent
    LogText(thetext, strlen(thetext), false);
}
// ************************************************************************

void LogOverallSuccessRate()
{
    char thetext[50];
    float r = GetOverallSuccessRate();
    if (r > 100)
        r = 100;
    snprintf(thetext, 45, "Success rate: %.2f%%", r); // 2 decimal places are enough
    LogText(thetext, strlen(thetext), false);
}
// ************************************************************************

// FASTRUN void LogPowerOn()
// {
//     char Ltext[] = "Power ON";
//     char sp[] = "*******************************************";
//     LogText(sp, strlen(sp), false);
//     LogText(Ltext, strlen(Ltext), true);
//     CheckTXVolts();
//     LogTXVoltsPerCell();
// }

// ************************************************************************

// FASTRUN void LogPowerOff()
// {
//     char Ltext[] = "Power OFF";
//     char sp[] = "*******************************************";
//     LogText(Ltext, strlen(Ltext), true);
//     LogText(sp, strlen(sp), false);
// }

// ************************************************************************

void LogNewRateInUse()
{

    char TheText[] = "Rate: ";
    char buf[40] = " ";
    char NB[10];
    if (DualRateInUse > 3)
        return;
    Str(NB, DualRateInUse, 0);
    strcpy(buf, TheText);
    strcat(buf, NB);
    LogText(buf, strlen(buf), true);
}

// ************************************************************************

// FASTRUN void LogThisModel()
// {
//     char Ltext[] = "Model loaded: ";
//     char thetext[75];
//     strcpy(thetext, Ltext);
//     strcat(thetext, ModelName);
//     LogText(thetext, strlen(Ltext) + strlen(ModelName), false);
// }

// ************************************************************************
void LogTouched()
{ // not used yet
}
// ************************************************************************

/******************************************************************************************************************************/
void LogEND()
{ // close log screen
    char pDataView[] = "page DataView";
    CurrentView = DATAVIEW;
    LastShowTime = 0;
    ForceDataRedisplay();
    SendCommand(pDataView);
}

/******************************************************************************************************************************/

void LogTotalRXSwaps()
{
    char TheText[] = "RX swaps: ";
    char buf[40] = " ";
    char NB[10];
    Str(NB, RadioSwaps, 0);
    strcpy(buf, TheText);
    strcat(buf, NB);
    LogText(buf, strlen(buf), false);
}

/******************************************************************************************************************************/

void LogTimeSince(char *TheText, uint32_t Time)
{

    char buf[90] = " ";
    char NB[20];
    // how many minutes and seconds since Time

    Str(NB, Time / 60000, 0);
    strcpy(buf, TheText);
    strcat(buf, NB);
    strcat(buf, " minute");
    if ((Time / 60000 > 1) || (Time / 60000 == 0))
        strcat(buf, "s");
    strcat(buf, " and ");
    Str(NB, (Time % 60000) / 1000, 0);
    strcat(buf, NB);
    strcat(buf, " second");
    if ((Time % 60000) / 1000 > 1)
        strcat(buf, "s");
    LogText(buf, strlen(buf), false);
}
/******************************************************************************************************************************/
void LogTimeSinceBoot()
{
    char TheText[] = "Time since boot: ";
    LogTimeSince(TheText, millis()); // how many minutes and seconds since boot
}
/******************************************************************************************************************************/
void LogConnectedDuration()
{
    uint32_t Duration = millis() - LedGreenMoment;
    char TheText[] = "Time connected: ";
    LogTimeSince(TheText, Duration); // how many minutes and seconds since connection
}
/*********************************************************************************************************************************/

#endif