// *************************************** LOGFILESDISPLAY.h  *****************************************

// This is the code for the LOG FILES DISPLAY screen AND the help screens.
// It reads the log file a screenful at a time and displays it on the Nextion screen.
// It also allows scrolling up and down the entire log file by reading only the needed bit of it and displaying it.
// The text files it reads have CR LFs that we ignore here, and we use | as line ending marker.
// Word wrap is done ONCE, up front, into a pre-wrapped temp file (/WRAP.TMP) when a file is
// opened for viewing — so the display/scroll path only ever splits on '|' and line numbering
// is identical no matter which window reads a line. (Wrapping during display made line counts
// depend on where the read-buffer boundary fell, which corrupted the seek-position map.)

#include <Arduino.h>
#include "1Definitions.h"
#ifndef LOGFILESDISPLAY_H
#define LOGFILESDISPLAY_H
#include "LogDetail.h" // B216: the simple log - which lines are the workshop's, and the choice
/******************************************************************************************************************************/
// Later, might put these into definitions.h ( ... Much later!)
#define READBUFFERSIZE (1024 + 512) // (EDIT THESE NUMBERS WITH GREAT CAUTION!!!!)
#define BUFFEREDLINES 10            // (EDIT THESE NUMBERS WITH GREAT CAUTION!!!!)
#define MXLINES BUFFEREDLINES * 4   // (EDIT THESE NUMBERS WITH GREAT CAUTION!!!!)
#define SCROLLTRIGGER 0.75          // (EDIT THESE NUMBERS WITH GREAT CAUTION!!!!)
#define MXLINELENGTH 110            // (EDIT THIS NUMBER WITH GREAT CAUTION!!!!) This is the number of characters that can fit on a line. It is not exact as it depends on the characters, but it's a good starting point. Too high and it will cause problems with word wrap, too low and it will cause too much scrolling.
#define WRAPPOINT 65                // where to word-wrap
#define MAXSEEKPOSITIONS 5000       // hope it's enough
#define FONTPOINTS 24               // 24 point font at Nextion
#define GOING_NOWHERE 0
#define GOING_UP 1
#define GOING_DOWN 2

char LogLines[MXLINES + 1][MXLINELENGTH + 1];
DMAMEM uint32_t SeekPosition[MAXSEEKPOSITIONS]; // B149: in RAM2 (20 kB out of RAM1). RAM2 is not zeroed at start: LogVIEWNew clears it before every use
int16_t StartReadLine = 0;
uint32_t ThisSeekPosition = 0;
uint16_t FinalReadStartLine = 0xFFFF;
int LastShownLines = 0;                             // how many lines the current window displays (set by ShowLogFileNew)
int LogViewHeight = 14 * FONTPOINTS;                // visible height of the LogText box in px: page 44's box is 348 px
                                                    // with a 6 px border each side, 336 = 14 lines (B125: it was 240,
                                                    // and the first Bottom of a session scrolled 96 px past the text).
                                                    // Learned exactly from the HMI's own report on the first scroll
                                                    // (content − Max_Y). Needed so Bottom can scroll to the true
                                                    // bottom of the final window: val_y = content − height.
uint32_t ViewFileSize = 0;                          // B125: the size of the file the viewer reads (the wrapped copy)

// B125 (19 Oct 2026, Malcolm from the field: "when I scrolled to the end by hitting the end button, I could not scroll up
// with my finger any more. It was stuck"). The window that holds the end of the file was whatever was left when a read
// reached the end: Bottom's stride left today's log with eight lines, which fit the box. A box whose text fits cannot be
// scrolled, the screen reports no movement, and the lines before were never asked for. So the last window is widened
// backwards while the read buffer still holds everything to its end and the window still has room for the lines: as
// full as any other window, and it scrolls. Every line before it has its place in SeekPosition by now (the windows
// that found the end overlap). Returns the lines of the window now at StartReadLine.
FLASHMEM uint16_t WidenFinalWindow(uint16_t L) // L: the lines the window at StartReadLine (the one that reached the end) showed
{
    const uint32_t total = (uint32_t)StartReadLine + L;
    int start = StartReadLine;
    while (start > 0 && total - (uint32_t)(start - 1) <= MXLINES - 1 && ViewFileSize - SeekPosition[start - 1] < READBUFFERSIZE)
        --start;
    if (start == StartReadLine)
        return L;
    StartReadLine = start;
    return ReadAFewLines(); // (this read reaches the end too: FinalReadStartLine moves with it)
}

// ******************************************************************************************************************************/
FLASHMEM void TopOfLogFileNEW()
{
    char LogTeXt_val_y[] = "LogText.val_y";
    StartReadLine = 0;
    ShowLogFileNew(ReadAFewLines());
    SendOtherValue(LogTeXt_val_y, 0);
    Previous_Current_Y = 0;
}
/******************************************************************************************************************************/
/**
 * This function scrolls to the bottom of the log file and displays the most recent log entries.
 * Fixed 2026-07-02: it used to walk the file in 10-line steps (re-reading every byte ~4 times — slow),
 * and it never reset the screen's val_y scroll offset — the old offset applied to the new (short)
 * final window left the view blank or garbled. Now: one near-window stride per read to find the end,
 * then display the final window and scroll to its true bottom (content height − visible box height).
 */
FLASHMEM void BottomOfLogFileNEW()
{
    char LogTeXt_val_y[] = "LogText.val_y";
    while (FinalReadStartLine == 0xFFFF) // end of file not discovered yet — walk forward to find it
    {
        uint16_t L = ReadAFewLines();  // reads at StartReadLine; sets FinalReadStartLine when a
                                       // window holds BOTH the end of the file AND all its lines
        if (FinalReadStartLine != 0xFFFF)
            break;
        if (L < 2)                     // safety: cannot make progress (shouldn't happen)
            break;
        if (StartReadLine + (L - 1) >= MAXSEEKPOSITIONS - 1)
            break;                     // B57: the table's end: Bottom stops here on a log of more than 5000 lines
        StartReadLine += (L - 1);      // stride almost a whole window — every line's seek position
                                       // in this window was stored, so the next start is always valid
    }
    if (FinalReadStartLine != 0xFFFF)
        StartReadLine = FinalReadStartLine; // the window that contains the end of the file
    uint16_t L = ReadAFewLines();
    if (FinalReadStartLine == StartReadLine)
        L = WidenFinalWindow(L); // B125: as full a window as the buffer allows, so that a finger can scroll it
    ShowLogFileNew(L);
    int y = (int)L * FONTPOINTS - LogViewHeight; // scroll to the BOTTOM of that window
    if (y < 0)
        y = 0;
    SendOtherValue(LogTeXt_val_y, y);
    Previous_Current_Y = y;
}

// ************************************************************************
// This function reads more of the log file automatically and scroll up or as needed. IT WORKS !!!!!
FLASHMEM void LogReleasedNEW()
{
    uint8_t Direction = GOING_NOWHERE;
    char Current_Y_Nextion_Label[] = "LogText.val_y";
    int Current_Y = GetIntFromTextIn(4); // Get the current scroll position every time
    Max_Y = GetIntFromTextIn(8);         // Get the maximum scroll position every time (it changes per window)

    // Learn the LogText box's exact visible height from the HMI's own numbers:
    // content height (lines x font) minus its reported maximum scroll. This is
    // what lets the End button land exactly on the last line.
    if (Max_Y > 0 && LastShownLines > 0)
    {
        int h = LastShownLines * FONTPOINTS - Max_Y;
        if (h > 0)
            LogViewHeight = h;
    }

    if (Current_Y > Previous_Current_Y)
        Direction = GOING_DOWN;
    if (Current_Y < Previous_Current_Y)
        Direction = GOING_UP;
    if (Current_Y == Previous_Current_Y)
        return;

    if (Direction == GOING_DOWN)
    {
        if (Current_Y > (Max_Y * SCROLLTRIGGER))
        {
            // Decide the step FIRST and clamp it to the final window. The old
            // code advanced StartReadLine before checking and bailed out
            // without undoing it — so the last window could never be shown,
            // and every further attempt corrupted the position by +10 lines,
            // which is why scrolling UP after reaching the bottom jumped to
            // the wrong place (those seek positions were never stored).
            int next = StartReadLine + BUFFEREDLINES;
            if (FinalReadStartLine != 0xFFFF && next > (int)FinalReadStartLine)
                next = FinalReadStartLine;
            if (next > MAXSEEKPOSITIONS - 1)
                next = MAXSEEKPOSITIONS - 1; // B57: never past the table
            if (next == StartReadLine) // already showing the final window — nothing to fetch
            {
                Previous_Current_Y = Current_Y;
                return;
            }
            const int from = StartReadLine;
            StartReadLine = next;
            uint16_t L = ReadAFewLines();
            if (FinalReadStartLine == StartReadLine)
                L = WidenFinalWindow(L); // B125: the end reached by scrolling: the same full last window as Bottom shows
            Current_Y -= (StartReadLine - from) * FONTPOINTS; // exact pixels for the lines removed at the top
            if (Current_Y < 0)
                Current_Y = 0;
            ShowLogFileNew(L);
            SendOtherValue(Current_Y_Nextion_Label, Current_Y);
            Previous_Current_Y = Current_Y;
            return;
        }
    }
    if (Direction == GOING_UP)
    {
        if (Current_Y < (Max_Y * (1 - SCROLLTRIGGER)))
        {
            if (!StartReadLine)
            {
                Previous_Current_Y = Current_Y;
                return;
            }
            int prev = StartReadLine;
            StartReadLine -= BUFFEREDLINES;
            if (StartReadLine < 0)
                StartReadLine = 0;
            Current_Y += (prev - StartReadLine) * FONTPOINTS; // exact pixels for the lines added at the top
            uint16_t L = ReadAFewLines();
            const int most = (int)L * FONTPOINTS - LogViewHeight; // B125: the screen's own limit for this window (lines of a
            if (Current_Y > most)                                 // hundred characters make a window barely taller than the box)
                Current_Y = most > 0 ? most : 0;
            ShowLogFileNew(L);
            SendOtherValue(Current_Y_Nextion_Label, Current_Y);
            Previous_Current_Y = Current_Y;
            return;
        }
    }
    Previous_Current_Y = Current_Y;
}
/****************************************************************************************************************************/
FLASHMEM void ShowLogFileNew(uint16_t LinesCounter)
{
    char TheText[MAXFILELEN + 10]; // MAX = 5K or so
    char LogTeXt1[] = "LogText";
    char t0[] = "t0";
    char buf[40] = " ";
    uint8_t i = 0;
    char b15OFF[] = "vis b15,0";
    char b15ON[] = "vis b15,1";
    char log[] = ".LOG";

    strcpy(buf, "");
    while (TextFileName[i] > 0)
    {
        buf[i] = TextFileName[i];
        if (buf[10] == '-')
            buf[10] = '/';
        ++i;
        buf[i] = 0;
    }
    if (ReadingaFile)
        SendText(t0, TextFileName);
    ReadingaFile = false;

    if (!InStrng(log, TextFileName))
    {
        SendCommand(b15OFF);
    }
    else
    {
        SendCommand(b15ON);
        SendText(t0, TextFileName);
    }

    strcpy(TheText, "");
    for (uint16_t i = 0; i < LinesCounter; ++i)
    {
        strcat(TheText, LogLines[i]);
        strcat(TheText, "\r\n");
    }
    SendText1(LogTeXt1, TheText); // Send it to the screen
    LastShownLines = LinesCounter; // remembered so the HMI's Max_Y report can teach us the box's visible height
    DelayWithDog(50);
}

/******************************************************************************************************************/
// if there is still room in the array, this function stores the file pointer so scrolling up is possible

FLASHMEM void StoreThisNewSeekPosition(uint16_t ThisPosition, uint32_t ThisValue)
{
    if (ThisPosition < MAXSEEKPOSITIONS)
        SeekPosition[ThisPosition] = ThisValue;
}

// ****************************************************************************************
FLASHMEM bool WrapNow(uint16_t ColumnIndex, uint8_t LastChar)
{
    if (ColumnIndex >= WRAPPOINT)
    {
        if (LastChar == 32) // if last char is a space, we can wrap now
            return true;
        if (LastChar == '-') // if last char is a hyphen, we can wrap now
            return true;
        if (LastChar == '.') // if last char is a period, we can wrap now
            return true;
        if (LastChar == '=') // if last char is an equals sign, we can wrap now
            return true;
        if (LastChar == ',') // if last char is a comma, we can wrap now
            return true;
    }
    return false;
}
/******************************************************************************************************************/
// PRE-WRAP (Malcolm's idea, 2026-07-02): word-wrapping DURING display was the
// last source of scrolling bugs — a long line cut by a read-buffer boundary
// wraps differently depending on which window read it, so the line-number ->
// seek-position map disagreed between windows and scrolling wrapped files
// sometimes jumped or garbled. Instead we now wrap ONCE, sequentially, with
// full context, into a temporary file on the SD card where EVERY display line
// ends with '|'. The display/scroll path then only ever splits on '|' — line
// numbering is stable forever. Log files (short lines) pass through unchanged.

char WrappedFileName[] = "/WRAP.TMP";
static bool WrapCopyRefused = false; // B162: MakeWrappedCopy found the text but the card would not take /WRAP.TMP (as against the text not found)
bool ViewingWrappedCopy = false;

// B216 (LogDetail.h): THE SIMPLE LOG. Is the file the viewer is about to copy a log, and is the simple log chosen?
FLASHMEM bool LogDetailIsALog()
{
    return InStrng((char *)".LOG", TextFileName) > 0;
}
FLASHMEM void LogDetailLoad()
{
    if (LogDetailRead)
        return;
    LogDetailRead = true;
    LogShowAll = EEPROM.read(LOGDETAIL_ADDR) == LOGDETAIL_ALL;
}
FLASHMEM bool LogDetailApplies()
{
    LogDetailLoad();
    return !LogShowAll && LogDetailIsALog();
}

FLASHMEM bool MakeWrappedCopy()
{
    char in[512];
    char out[1024];
    uint16_t col = 0;
    uint16_t oi = 0;
    int n;
    static char entry[400]; // B216: the simple log's one entry in hand (static: not the stack's)
    uint16_t en = 0;
    bool passing = false;   // B216: an entry longer than the hold is shown whole: its rest passes straight through

    ViewFileSize = 0;
    WrapCopyRefused = false;
    const bool simple = LogDetailApplies(); // B216 (LogDetail.h): a log, and the simple log chosen - the workshop's entries are left out of the copy
    File src = OpenTextFileForReading(); // the real file (TextFileName, with its /help/ or /log/ path)
    if (!src)
    {
        LogFileOpen = false;
        return false;
    }
    SD.remove(WrappedFileName);          // FILE_WRITE appends, so start from nothing (TINYCARD alias is defined in SDFiles.h, included after this file)
    File dst = SD.open(WrappedFileName, FILE_WRITE);
    if (!dst)
    {
        src.close();
        LogFileOpen = false;
        WrapCopyRefused = true;
        return false;
    }
    // One character into the copy (B216: the loop's own lines as they always were, in one place - the simple log puts a held entry through them too)
    auto put = [&](char c)
    {
        if (c == '|')
        {
            out[oi++] = '|';
            col = 0;
        }
        else if ((uint8_t)c >= 32) // CR/LFs dropped, exactly as the display always did
        {
            if (c == '"')
                c = '\''; // Nextion txt="..." has NO escape for an embedded double quote —
                          // it terminates the command string and the display REJECTS the
                          // whole update. FRONT.TXT ("STOP FLYING!") and BUDDY.TXT contain
                          // one, which made every window past it appear frozen: scrolling
                          // "stopped" and the Bottom button "did nothing" on exactly those
                          // two files. Swap for an apostrophe in the display copy.
            out[oi++] = c;
            ++col;
            if (WrapNow(col, (uint8_t)c) || col >= MXLINELENGTH - 2) // same wrap rules as before
            {
                out[oi++] = '|';
                col = 0;
            }
        }
        if (oi >= sizeof(out) - 4)
        {
            dst.write(out, oi);
            ViewFileSize += oi;
            oi = 0;
        }
    };
    while ((n = src.read(in, sizeof(in))) > 0)
    {
        for (int i = 0; i < n; ++i)
        {
            const char c = in[i];
            if (!simple || passing)
            {
                put(c);
                if (c == '|')
                    passing = false;
            }
            else if (c == '|')
            { // the end of an entry: now it can be said whose it is
                if (!LogLineIsWorkshop(entry, en))
                {
                    for (uint16_t k = 0; k < en; ++k)
                        put(entry[k]);
                    put('|');
                }
                en = 0;
            }
            else if (en < sizeof(entry))
                entry[en++] = c;
            else
            { // longer than the hold (no line of the log is): shown
                for (uint16_t k = 0; k < en; ++k)
                    put(entry[k]);
                en = 0;
                put(c);
                passing = true;
            }
        }
        KickTheDog(); // big file: keep the watchdog fed while we copy
    }
    if (simple && !passing && en && !LogLineIsWorkshop(entry, en))
        for (uint16_t k = 0; k < en; ++k) // the file's last entry had no '|' behind it
            put(entry[k]);
    if (oi)
    {
        dst.write(out, oi);
        ViewFileSize += oi;
    }
    dst.close();
    src.close();
    LogFileOpen = false;
    return true;
}

// Open whichever file the viewer should actually read: the pre-wrapped copy
// when one was made, else the original.
FLASHMEM File OpenViewFile()
{
    if (ViewingWrappedCopy)
    {
        File f = SD.open(WrappedFileName, FILE_READ);
        if (f)
            LogFileOpen = true;
        return f;
    }
    return OpenTextFileForReading();
}

/******************************************************************************************************************/
// This function reads the log file buffer and builds an array of lines.
// It also stores the seek positions so scrolling up is possible.

// Set when a buffer held MORE lines than the window can show (MXLINES). Vital
// distinction: reaching end-of-FILE in the buffer is NOT the final window if
// the window itself overflowed — lines beyond the cap still need windows of
// their own. Ignoring this made short-line files (e.g. the front-screen help,
// >40 wrapped lines in under one read buffer) truncate at 40 lines with the
// tail unreachable — the "can't scroll to the end on SOME help files" bug.
bool WindowOverflowed = false;

FLASHMEM uint16_t BuildLinesArray(char *ReadBuffer, uint16_t BytesRead, uint32_t StartSeekPosition)
{
    uint16_t LinesCounter = 0;
    uint32_t BufferIndex = 0;
    uint16_t ColumnIndex = 0;

    WindowOverflowed = false;
    for (int i = 0; i < MXLINES; ++i)
        for (int j = 0; j < MXLINELENGTH; ++j)
            LogLines[i][j] = 0;
    StoreThisNewSeekPosition((LinesCounter + StartReadLine), StartSeekPosition);
    while (BufferIndex < BytesRead)
    {
        while (BufferIndex < BytesRead && ReadBuffer[BufferIndex] == '|') // skip the | and zero the column
        {
            ++BufferIndex;
            ColumnIndex = 0;
            if (LinesCounter < MXLINES - 1)
            {
                ++LinesCounter;
                StoreThisNewSeekPosition(LinesCounter + StartReadLine, StartSeekPosition + BufferIndex);
            }
            else
            {
                // Window full. STOP consuming — the old code kept going and
                // mangled the last row with the rest of the buffer. All
                // MXLINES lines are complete and intact; the remainder gets
                // its own window(s) when the user scrolls on.
                WindowOverflowed = true;
                return MXLINES;
            }
        }
        if (BufferIndex < BytesRead && ReadBuffer[BufferIndex] >= 32)
        {
            // No word-wrap decisions here any more: the file we're reading is
            // PRE-WRAPPED (every display line already ends with '|'), which is
            // what makes line numbering stable across windows. The only guard
            // left is the hard row limit, in case of a corrupt/foreign file.
            if (ColumnIndex < MXLINELENGTH - 1)
            {
                LogLines[LinesCounter][ColumnIndex] = ReadBuffer[BufferIndex]; // get one character
                ++ColumnIndex;
                LogLines[LinesCounter][ColumnIndex] = 0;
            }
        }
        ++BufferIndex;
    }
    if (LogLines[LinesCounter][0]) // count the in-progress final line so the file's true last line displays
        ++LinesCounter;
    return LinesCounter;
}
/******************************************************************************************************************************/

FLASHMEM uint16_t ReadAFewLines()
{
    char ReadBuffer[READBUFFERSIZE + 50]; // a bit of extra just in case

    if (StartReadLine >= MAXSEEKPOSITIONS - 1)
        StartReadLine = MAXSEEKPOSITIONS - 1; // B57: the table of line starts ends here - a bigger log stops at its end instead of reading past the table
    if (!StartReadLine)
    {
        ThisSeekPosition = 0; // if at top of file
    }
    else
    {
        ThisSeekPosition = SeekPosition[StartReadLine]; // else get the seek position
    }
    if (!LogFileOpen)
    {
        LogFileNumber = OpenViewFile(); // if not open, open it (the pre-wrapped copy when one exists)
    }
    LogFileNumber.seek(ThisSeekPosition);                     // seek to the position
    int GotBytes = LogFileNumber.read(ReadBuffer, READBUFFERSIZE); // read in the buffer
    if (GotBytes < 0)
        GotBytes = 0; // a failed read returns -1; as a uint16_t that became 65535 "bytes" of stack garbage
    uint16_t BytesRead = (uint16_t)GotBytes;

    if (BytesRead < READBUFFERSIZE) // if we read less than the buffer size, we are at the end of the file
    {
        CloseLogFile(); // (re-opened on demand by the next read)
    }
    ReadBuffer[BytesRead] = 0; // null-terminate AFTER the data. Terminating at [BytesRead - 1] chopped the
                               // file's final byte — usually the last '|' — which made the last log line
                               // vanish; and with a 0-byte read it wrote one byte BEFORE the buffer.
    uint16_t Lines = BuildLinesArray(ReadBuffer, BytesRead, ThisSeekPosition);
    // This window is the FINAL one only if the buffer held the end of the file
    // AND every line of the buffer fitted into the window. An overflowed window
    // still has lines beyond its cap — declaring it final made those lines
    // unreachable (the front-screen-help "can't scroll to the end" bug).
    if (BytesRead < READBUFFERSIZE && !WindowOverflowed)
        FinalReadStartLine = StartReadLine;
    return Lines;
}
/******************************************************************************************************************************/

FLASHMEM void StartLogFileView() // This is the entry point
{
    if (CurrentView == MODELSVIEW)
    {   // B163: the Models page has no Log button - a code 18 there is a frame misread, noted in the log and not obeyed
        NoteLogOpener("code 18 ignored");
        return;
    }
    ViewCallPush(LOGVIEW, CurrentView); // B216 (Malcolm, 13 Dec 2026: OK goes back to the page that called): the Model menu's Log button - the log's OK goes back there (ViewReturn.h)
    strcpy(TextFileName, "");
    LogVIEWNew();
}
/******************************************************************************************************************************/

// B216 (LogDetail.h): the button at the log page's top left. It says what a press does. A page file without the button takes no harm from these lines.
static bool LogDetailRedraw = false;
FLASHMEM void LogDetailSave()
{
    if (SticksModeMustStay())
    { // a model is connected: the EEPROM is not written now (a write can hold the loop) - at the page's next opening without one
        LogDetailOwed = true;
        return;
    }
    LogDetailOwed = false;
    const uint8_t want = LogShowAll ? LOGDETAIL_ALL : 0;
    if (EEPROM.read(LOGDETAIL_ADDR) != want)
        EEPROM.write(LOGDETAIL_ADDR, want);
}
FLASHMEM void LogDetailButton()
{
    LogDetailLoad();
    if (LogDetailOwed)
        LogDetailSave();
    if (!LogDetailIsALog())
    {
        SendCommand((char *)"vis bMode,0");
        return;
    }
    SendText((char *)"bMode", (char *)(LogShowAll ? "Show less" : "Show all"));
    SendCommand((char *)"vis bMode,1");
}
FLASHMEM void LogDetailToggle() // button code 14: the log page's "Show all" / "Show less"
{
    if (CurrentView != LOGVIEW || !LogDetailIsALog())
        return; // (a late press, or a help text on the page)
    if (LogMustWait())
        return; // the model may fly (the motor switch is on, or it has none and is connected): the copy is not made again now - the card's work holds the loop
    LogDetailLoad();
    LogShowAll = !LogShowAll;
    LogDetailSave();
    LogDetailRedraw = true;
    LogVIEWNew(); // the same file again, from its top, the other way
}
FLASHMEM void LogVIEWNew() // Start log screen
{
    char Current_Y_Nextion_Label[] = "LogText.val_y"; // the Y position of the log text on the Nextion screen
    char fnf[] = "File not found: ";
    char LogText[] = "LogText"; // the label on the Nextion screen
    char fbuffer[60];
    char nolog[] = "No log yet today.\r\nA log begins when a model connects."; // B159: said instead of "File not found: /log/..." when today's log was asked for and there is none
    const bool chosen = ReadingaFile;                                         // (a file picked from the list, as against today's log)

    const bool again = LogDetailRedraw; // B216 (LogDetail.h): the page is up and stays - only its text is made again, the other way
    LogDetailRedraw = false;
    if (!TextFileName[0])
        NoteLogOpener("opened"); // B163: today's log, asked for by a frame: which, and from which page - the log's own last line
    if (!again)
        SendCommand(pLogView); // Show the right view
    FinalReadStartLine = 0xFFFF;
    CurrentView = LOGVIEW;
    ClearFilesList();
    MakeTextFileName();
    LogDetailButton(); // B216: "Show all" / "Show less" on a log; no button on a help text
    CloseLogFile();
    for (uint16_t i = 0; i < MAXSEEKPOSITIONS; ++i)
        SeekPosition[i] = 0; // clear all seekpositions
    StartReadLine = 0;
    ViewingWrappedCopy = MakeWrappedCopy(); // pre-wrap into /WRAP.TMP — display then only splits on '|'
    if (!ViewingWrappedCopy)
    {   // B162: once more before giving up - a card busy for a moment
        DelayWithDog(20);
        ViewingWrappedCopy = MakeWrappedCopy();
    }
    if (ViewingWrappedCopy)
        LogFileNumber = OpenViewFile();
    if (ViewingWrappedCopy && LogFileNumber)
    {
        ShowLogFileNew(ReadAFewLines()); // builds the lines array and uses it to display the log file
    }
    else
    {
        LogFileOpen = false;
        ShowLogFileNew(6);
        if (WrapCopyRefused)
            SendText(LogText, (char *)"The card would not take a file.\r\nPlease press the button again."); // B162
        else if (InStrng((char *)".TXT", TextFileName))
        {   // B162: a help text (SendHelp) that is not on the card says so - "No log yet today" was said here (B159), which
            // read as the log opening in place of the help
            strcpy(fbuffer, "Help text not on the card: ");
            strcat(fbuffer, TextFileName);
            SendText(LogText, fbuffer);
        }
        else if (!chosen)
            SendText(LogText, nolog); // B159
        else
        {
            strcpy(fbuffer, fnf);
            strcat(fbuffer, TextFileName);
            SendText(LogText, fbuffer);
        }
    }
    if (ViewingWrappedCopy && ViewFileSize == 0 && LogDetailApplies())
        SendText(LogText, (char *)"No flight in this log yet.\r\n'Show all' shows every line."); // B216: a log of the workshop's lines only
    CloseLogFile();
    SendOtherValue(Current_Y_Nextion_Label, 0);
    Previous_Current_Y = 0; // fresh file starts at the top — stale value here made the
                            // first scroll gesture's direction detection wrong
}
#endif