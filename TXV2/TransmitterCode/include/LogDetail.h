// *************************************** LogDetail.h  *****************************************
// B216 (Malcolm, 14 Dec 2026: "The log files are full of data which is very useful for your code analysis and debugging. But this data is less
// useful to users. So let's put in a switch which offers a choice between simple flight information, and full debug information.")
//  - THE FILE ON THE CARD IS NOT CHANGED: every line is written as before, and the workshop door reads all of them. The choice is only WHAT THE
//    LOG PAGE SHOWS: the viewer's wrapped copy (/WRAP.TMP, LogFilesDisplay.h MakeWrappedCopy) leaves the workshop's lines out when "simple" is chosen.
//  - The choice is the button at the page's top left ("Show all" / "Show less": what a press does), on a log only - never on a help text.
//  - It is kept in the Teensy's EEPROM (one byte), written only with no model connected (as the transmitter's name: a write can hold the loop for
//    some milliseconds); chosen with a model connected, it holds until switch-off and is written at the log page's next opening without one.
//  - It flies nothing: no part of the model's record, of the transmitter block, or of ControlFingerprint().
#ifndef LOGDETAIL_H
#define LOGDETAIL_H
#include <Arduino.h>

// LOGDETAIL-LOGIC-BEGIN (dev/test_logdetail)
#define LOGDETAIL_ADDR 4250 // (4200 to 4204: FlightGuard.h, the module's driver, SdHealth.h; 4210 to 4242: the transmitter's name; the Teensy 4.1 has 4284 bytes)
#define LOGDETAIL_ALL 0xD7  // this byte = show all; anything else (an erased FF too) = the simple log

static bool LogDetailStarts(const char *s, uint16_t n, const char *w)
{
    const uint16_t l = (uint16_t)strlen(w);
    return n >= l && memcmp(s, w, l) == 0;
}
// One entry of the log (the text between two '|', as the file has it): is it a line for the workshop only?
// The entry may begin with CR LF, then "hh.mm.ss - " or spaces and "- " (a line under the one before).
FLASHMEM bool LogLineIsWorkshop(const char *e, uint16_t n)
{
    while (n && (uint8_t)*e <= 32) // CR, LF, the indent
        ++e, --n;
    if (n >= 11 && e[2] == '.' && e[5] == '.' && e[8] == ' ' && e[9] == '-' && e[10] == ' ')
        e += 11, n -= 11; // the time
    else if (n >= 2 && e[0] == '-' && e[1] == ' ')
        e += 2, n -= 2; // a line under the one before
    while (n && (uint8_t)e[n - 1] <= 32)
        --n;
    if (!n)
        return false;
#ifdef ELRS_TEST // (only a build with the module's driver writes these)
    if (LogDetailStarts(e, n, "ELRS: "))
    { // the module's story is the workshop's - but not what it SHOUTS (THROTTLE HELD, NO MODULE, NOT CALLED CONNECTED ...): those are for the pilot
        const bool shouted = n >= 8 && e[6] >= 'A' && e[6] <= 'Z' && e[7] >= 'A' && e[7] <= 'Z';
        return !shouted || LogDetailStarts(e, n, "ELRS: LINK UP") || LogDetailStarts(e, n, "ELRS: AMS");
    }
#endif
    if (LogDetailStarts(e, n, "Screen") || LogDetailStarts(e, n, "The screen was") || LogDetailStarts(e, n, "Started: ") ||
        LogDetailStarts(e, n, "Front page ") || LogDetailStarts(e, n, "Transmitter: "))
        return true;
    if (LogDetailStarts(e, n, "Connected to ") || LogDetailStarts(e, n, "Disconnected from ") || LogDetailStarts(e, n, "Model memory "))
        return false; // (a model's name may end as a build mark does: "B52")
    // a line that ends with its build mark (" B216", " B73"): a note for the workshop
    uint16_t d = 0;
    while (d < n && e[n - 1 - d] >= '0' && e[n - 1 - d] <= '9')
        ++d;
    return (d == 2 || d == 3) && n >= d + 3 && e[n - 1 - d] == 'B' && e[n - 2 - d] == ' ';
}
// LOGDETAIL-LOGIC-END

bool LogShowAll = false;            // the choice in use
static bool LogDetailRead = false;  // ... read from the EEPROM once
static bool LogDetailOwed = false;  // ... chosen with a model connected: not yet written
#endif
