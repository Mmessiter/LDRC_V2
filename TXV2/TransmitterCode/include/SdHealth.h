// ********************** SdHealth.h ***********************************************
// ClaudeFix-8-12-2026 (Blue, 8 Dec 2026: after a calibration the transmitter went very slow, every model memory read "gone", and a few
// minutes later it stood still with a blue LED and a dead power button - the back had to come off. The day's log on the card has not one
// line from that whole time. After off-and-on: all normal, every model there.)
//
// WHAT THE CODE SAYS HAPPENED (the card's driver, SdFat's SdioTeensy.cpp, read beside this work):
//  - A card that stops answering costs ONE SECOND at every try (the driver waits that long for it, at every sector), and nothing here
//    ever asked the driver whether it had failed: a byte that could not be read came back as 255 ("Not in use" for a model), a line for
//    the log was dropped without a word, and the next try waited its second again. Two tries with no kick of the watchdog between them
//    and the watchdog restarts the chip - which does NOT take the power off the card.
//  - At a start the card was begun BEFORE the watchdog ran, and the driver's read of a sector has a wait with no end in it (the built-in
//    slot runs in FIFO mode: "while (0 == (SDHC_PRSSTAT & SDHC_PRSSTAT_BREN)) {}"). A card that stops in the middle of a sector there
//    holds the start for ever: blue LED (setup's first line), the screen at brightness 1, no power button, no watchdog.
//
// WHAT THIS FILE DOES:
//  1. THE CARD'S HEALTH, IN ONE PLACE. The driver keeps the code of its last error. SdCardBad() looks at it; the first time it is no longer
//     what it was when the card started, the card is taken as GONE FOR THIS SESSION (SdFault): the files' handles are let go without a
//     word to the card, the card's volume is let go (every open, exists, remove, mkdir and rename anywhere in the firmware then says
//     "no" at once, with no wait), and the models file's byte routines do nothing. Nothing is written and nothing is read until the
//     transmitter is switched off and on - which is what takes the power off the card. The radio, the switches and the power button go on.
//  2. A MODEL THAT WAS NOT READ IS NEVER SAVED (ModelNotLoaded): set when a calibration takes the model out of memory, and when a read
//     of a model fails for want of the card; cleared by a read that worked. SaveOneModel refuses while it is set.
//  3. A MARK THAT OUTLIVES A RESTART OF THE CHIP (not the power): the core's own six "breadcrumbs" in the top of RAM2 (CrashReport.h,
//     0x2027FFC0 - the one place the chip's ROM and the core both leave alone through a reset). It says "the card's start-up is under
//     way" and "the power button's switch-off is under way". A start that finds the first leaves the card alone (the watchdog, started
//     before the card now, has just ended a start that hung in it); a start that finds the second switches off.
//  4. WHAT THE CARD DID IS SAID IN THE NEXT SESSION'S LOG (two bytes of the chip's EEPROM): a session whose card stopped cannot write it.

#ifndef SD_HEALTH_H
#define SD_HEALTH_H

#include <Arduino.h>
#include <EEPROM.h>
#include <SD.h>
#include "1Definitions.h"

#define SDFAULT_NONE 0
#define SDFAULT_STARTUP 1 // the last start stopped in the card's start-up (the watchdog ended it): this start left the card alone
#define SDFAULT_SESSION 2 // the card's driver reported an error in this session
#define SDFAULT_TEST 3    // a test build said so (-DLDRC_TEST_SD_DIES)

void SdFaultBox();         // main.cpp: the box that says what to do, once
void SdLogAtStart();       // main.cpp
void CalibrationKeep();    // Switches.h
void CalibrationPutBack(); // Switches.h
void CalibrationSwitchesFinish();
bool CalibrationMayReload();  // main.cpp
void CalibrationNotReadBack(char *note, size_t n);
void CalibrationAbandon(); // main.cpp
void CalibrationOkShade(bool waiting); // main.cpp
void CalibrationSwitchesSeen();
extern bool CalibrationOpen; // Switches.h

bool SdFault = false;         // the card is not used any more in this session
uint8_t SdFaultWhy = SDFAULT_NONE;
uint8_t SdFaultCode = 0;      // the driver's error code when it was found (SdFat's SD_CARD_ERROR_...)
bool ModelNotLoaded = false;  // the model in memory is not the card's (taken out for a calibration, or its read failed): never saved
static uint8_t SdBaselineCode = 0; // the driver's error code after a start that worked (its question about high speed may leave one)
static bool SdFaultNoted = false;  // ... written to the EEPROM for the next session's log

#define SD_FAULT_EEPROM_WHY 4203  // (FlightGuard.h OFF_REASON_ADDR is 4200; 4201 IS KEPT BY A TEST BUILD'S MODULE DRIVER, as FlightGuard.h says there - second review, 8 Dec 2026:
#define SD_FAULT_EEPROM_CODE 4204 //  these two stood on 4201 and 4202, and the next start's log line would have taken that mark down. The Teensy 4.1 has 4284 bytes.)

// ---------------------------------------------------------------------------------------------------------------
// THE MARK (3. above). One of the core's breadcrumbs: a key in the upper three bytes, the stage in the lowest.
#define BOOTMARK_SLOT 6
#define BOOTMARK_KEY 0x5DB00700u
#define BOOT_STAGE_CLEAN 0
#define BOOT_STAGE_SD 0x5D  // the card's start-up, or the first read of the models file, is under way
#define BOOT_STAGE_OFF 0x0F // Close_TX_Down is under way
uint8_t BootStageFound = BOOT_STAGE_CLEAN; // what the start before this one left (the same power)

// (The core's own routines for this row are CrashReport.breadcrumb and .checksum - NOT used: naming the CrashReport object links its printed
//  report into the firmware, 3 kB of RAM1 for its words and a float printer in the fast memory. The row's form and its sum are the core's.)
#define BC_ROW ((volatile struct crashreport_breadcrumbs_struct *)0x2027FFC0)
FLASHMEM __attribute__((noinline)) static uint32_t BcSum()
{
    volatile const uint16_t *p = (volatile const uint16_t *)BC_ROW;
    uint32_t a = 1, b = 0;
    for (uint8_t i = 0; i < 14; ++i) // (28 bytes: the bit mask and the six values)
    {
        a += *p++;
        b += a;
    }
    return (a & 65535u) | ((b & 65535u) << 16);
}
FLASHMEM __attribute__((noinline)) static void BcSeal() // the row's sum, and the row out of the cache into the memory itself (what outlives the restart)
{
    BC_ROW->checksum = BcSum();
    arm_dcache_flush((void *)BC_ROW, sizeof(struct crashreport_breadcrumbs_struct));
}
FLASHMEM __attribute__((noinline)) static void BcWrite(uint8_t slot, uint32_t value) // slot 1..6
{
    BC_ROW->value[slot - 1] = value;
    BC_ROW->bitmask |= (1u << (slot - 1));
    BcSeal();
}
FLASHMEM __attribute__((noinline)) void BootMarkSet(uint8_t stage)
{
    __disable_irq(); // (the stall watch's timer writes the same row)
    BcWrite(BOOTMARK_SLOT, BOOTMARK_KEY | stage);
    __enable_irq();
}
FLASHMEM __attribute__((noinline)) uint8_t BootMarkGet()
{
    volatile struct crashreport_breadcrumbs_struct *bc = (struct crashreport_breadcrumbs_struct *)0x2027FFC0;
    if (bc->checksum != BcSum())
    { // after a power-on the row holds whatever the memory woke up with: made empty, so that the mark's own sum is over known words
        bc->bitmask = 0;
        for (uint8_t i = 0; i < 6; ++i)
            bc->value[i] = 0;
        BcSeal();
        return BOOT_STAGE_CLEAN;
    }
    if (!(bc->bitmask & (1u << (BOOTMARK_SLOT - 1))))
        return BOOT_STAGE_CLEAN;
    const uint32_t v = bc->value[BOOTMARK_SLOT - 1];
    if ((v & 0xFFFFFF00u) != BOOTMARK_KEY)
        return BOOT_STAGE_CLEAN;
    return (uint8_t)v;
}
// setup(), first: what the start before left. THE POWER BUTTON'S SWITCH-OFF THAT A RESTART CUT SHORT IS FINISHED HERE: the power-off pin
// is held for three seconds at least and for as long as the button is down (letting go takes the power away). A transmitter that is
// still alive after that is fed from somewhere the pin cannot reach (a USB lead on the bench): it starts as usual.
void StallWatchIsr();
extern bool StallFound;
extern uint8_t StallFoundCrumb;
extern uint32_t StallFoundUpMs, StallFoundView;
FLASHMEM void BootMarkAtStart()
{
    BootStageFound = BootMarkGet();
    {   // where the start before this one stood still, if it did (the stall watch, below): read, and taken away
        volatile struct crashreport_breadcrumbs_struct *bc = (struct crashreport_breadcrumbs_struct *)0x2027FFC0;
        if ((bc->bitmask & 7u) == 7u && (bc->value[0] & 0xFFFFFF00u) == 0x57A11000u)
        {
            StallFound = true;
            StallFoundCrumb = (uint8_t)bc->value[0];
            StallFoundUpMs = bc->value[1];
            StallFoundView = bc->value[2];
        }
        bc->bitmask &= ~7u;
        BcSeal();
    }
    BootMarkSet(BOOT_STAGE_CLEAN);
    if (BootStageFound == BOOT_STAGE_OFF && (SRC_SRSR & 1))
        BootStageFound = BOOT_STAGE_CLEAN; // (second review, 8 Dec 2026) THE POWER HAS BEEN OFF since that mark was made (the chip's own record: a power-on, read
                                           // before ReadWhyOff clears it): the switch-off was finished. Memory can keep its contents through a short off-and-on - the
                                           // transmitter must never answer a switch-on by switching off.
    if (BootStageFound != BOOT_STAGE_OFF)
        return;
    pinMode(BUTTON_SENSE_PIN, INPUT_PULLUP);
    analogWrite(BLUELED, 0);
    const uint32_t t0 = millis();
    while ((millis() - t0) < 3000 || !digitalRead(BUTTON_SENSE_PIN))
        digitalWrite(POWER_OFF_PIN, HIGH);
    digitalWrite(POWER_OFF_PIN, LOW);
    BootStageFound = BOOT_STAGE_CLEAN;
}

// ---------------------------------------------------------------------------------------------------------------
// THE CARD'S HEALTH (1. above)
FLASHMEM __attribute__((noinline)) void SdFailNow(uint8_t why)
{
    if (SdFault)
        return;
    SdFault = true;
    SdFaultWhy = why;
    SdFaultCode = (why == SDFAULT_SESSION) ? SD.sdfs.sdErrorCode() : 0;
    ModelsFileOpen = false; // the handles are let go WITHOUT a close: a close writes, and every write to this card waits its second
    LogWriteOpen = false;
    LogFileOpen = false;
    static_cast<FsVolume &>(SD.sdfs).end(); // the volume is let go (not the driver): from here every path on the card is "not there", at once
}
// true: the card is not to be used. Cheap: two bytes looked at. Called before and after the work on the models file, where a file
// is opened, and once a second (SdHealthTick) - so a fault found by ANY user of the card is known within a second.
FLASHMEM __attribute__((noinline)) bool SdCardBad()
{
    if (SdFault)
        return true;
    if (!SD_Card_Exists)
        return false; // (no card at the start: as it always was - nothing on it is asked for by name of a volume that never began)
    if (SD.sdfs.sdErrorCode() != SdBaselineCode)
        SdFailNow(SDFAULT_SESSION);
    return SdFault;
}
FLASHMEM void SdStartedWell() // CheckSDCard: the card has begun
{
    SdBaselineCode = SD.sdfs.sdErrorCode();
}
// The once-a-second round (main.cpp ManageTransmitter). The fault is said on the front page's warning box while no model is connected
// (connected, the box belongs to the flight: the battery, the ESC, the safety), every four seconds so that it comes back after whatever
// else used the box; and noted for the next session's log when no packet can be held up by the chip's EEPROM.
FLASHMEM __attribute__((noinline)) void SdHealthTick()
{
#ifdef LDRC_TEST_SD_DIES // TEST BUILDS ONLY: the card "stops" a minute after the start, without a hand on it (the words are what dev/release_v1b.py refuses to publish)
    {
        static const char mark[] = "LDRC TEST BUILD: SD dies";
        volatile const char *keep = mark;
        if (millis() > 60000 && *keep)
            SdFailNow(SDFAULT_TEST);
    }
#endif
    static uint8_t round = 0;
    if (!SdCardBad())
        return;
    if (!SdFaultNoted && !(BoundFlag && ModelMatched))
    {
        SdFaultNoted = true;
        if (EEPROM.read(SD_FAULT_EEPROM_WHY) != SdFaultWhy)
            EEPROM.write(SD_FAULT_EEPROM_WHY, SdFaultWhy);
        if (EEPROM.read(SD_FAULT_EEPROM_CODE) != SdFaultCode)
            EEPROM.write(SD_FAULT_EEPROM_CODE, SdFaultCode);
    }
    if (CurrentView == FRONTVIEW && !LedWasGreen && !BatteryWarningShown && !CurrentWarningShownAt && !SafetyOffWarning && (round++ & 3) == 0)
    {
        SendCommand(WarnNow);
        SendText(Warning, (char *)"SD card error!");
    }
}
// At a start whose card works: what the card did in the session before, into the log (once), with the first second's other start lines.
FLASHMEM void SdLogLastSession()
{
    const uint8_t why = EEPROM.read(SD_FAULT_EEPROM_WHY);
    if (why == SDFAULT_NONE || why > SDFAULT_TEST)
        return; // (an EEPROM never written reads 255)
    if (SdFault || !SD_Card_Exists)
        return; // (no card to write on: kept for a start that has one)
    char line[150];
    const unsigned code = EEPROM.read(SD_FAULT_EEPROM_CODE);
    snprintf(line, sizeof(line), why == SDFAULT_STARTUP ? "SD CARD: a start before this one stopped in the card's start-up and the next left the card alone (sdfix)"
                                 : why == SDFAULT_TEST  ? "SD CARD: a test build said the card had stopped (sdfix)"
                                                        : "SD CARD: it stopped answering in a session before this one (driver error 0x%02X): nothing was read or saved from then on (sdfix)",
             code);
    EEPROM.write(SD_FAULT_EEPROM_WHY, SDFAULT_NONE);
    LogText(line, (uint16_t)strlen(line), true);
}
// T6: a fault of the chip itself (the core keeps its record in the top of RAM2 through the restart it makes) into the log at the next
// start - one line, from the record itself: where the code was, and the fault registers. (The core's printed report is not used: see
// BC_ROW above. The record is valid by the core's own rule - its length and its CRC - and is emptied here once it is on the card.)
FLASHMEM void SdLogCrashReport()
{
    if (SdFault || !SD_Card_Exists)
        return; // (kept for as long as the power stays; no card to write on now)
    struct arm_fault_info_struct *info = (struct arm_fault_info_struct *)0x2027FF80;
    if (info->len != sizeof(*info) / 4)
        return;
    uint32_t crc = 0xFFFFFFFF;
    for (const uint32_t *d = (const uint32_t *)info, *end = d + (sizeof(*info) / 4 - 1); d < end; ++d)
    {
        crc ^= *d;
        for (uint8_t i = 0; i < 32; ++i)
            crc = (crc >> 1) ^ ((crc & 1) * 0xEDB88320u);
    }
    if (crc != info->crc)
        return;
    char line[170];
    snprintf(line, sizeof(line), "THE CHIP FAULTED before this start: code at 0x%08lX, CFSR 0x%lX, HFSR 0x%lX, fault addresses 0x%08lX 0x%08lX, %lu s after that start (sdfix)",
             (unsigned long)info->ret, (unsigned long)info->cfsr, (unsigned long)info->hfsr, (unsigned long)info->mmfar, (unsigned long)info->bfar, (unsigned long)info->time);
    info->len = 0;
    info->crc = 0;
    arm_dcache_flush((void *)info, sizeof(*info));
    LogText(line, (uint16_t)strlen(line), true);
}
// T6 (8 Dec 2026, 17:25: "Started: the watchdog reset it ... crumb 0, 0 s" - the breadcrumb said nothing, as at every start in the logs):
// THE BREADCRUMB IS COPIED TO ITS KEEPING PLACE BY KickTheDog ITSELF (1Definitions.h CrumbKick: when one crumb has been seen by kicks two
// seconds apart). A place that hangs WITHOUT kicking - the only kind the watchdog ends - is never copied: the kicks have stopped. So a
// timer looks four times a second whether KickTheDog has been called since its last look; after six looks without (1.5 s: the watchdog
// bites between 1.5 and 2.5 s after the last call) it writes where the code is - the crumb, the uptime, the page - into three more of the
// core's breadcrumbs, and takes them away again should the kicks come back. The next start reads them (BootMarkAtStart) and says them in
// the log. Nothing is added to any path that flies: one count in KickTheDog, a few instructions four times a second.
#define STALL_KEY 0x57A11000u
volatile uint32_t KickCalls = 0; // (Utilities.h KickTheDog counts its calls)
IntervalTimer StallTimer;        // (begun in setup: main.cpp)
static volatile bool StallNoted = false;
bool StallFound = false; // the start before this one (the same power) stood still: where
uint8_t StallFoundCrumb = 0;
uint32_t StallFoundUpMs = 0, StallFoundView = 0;
FLASHMEM static void StallForget() // (interrupts off, or from the timer)
{
    BC_ROW->bitmask &= ~7u;
    BcSeal();
}
FLASHMEM void StallWatchIsr()
{
    static uint32_t seen = 0;
    static uint8_t same = 0;
    const uint32_t k = KickCalls;
    if (k != seen)
    {
        seen = k;
        same = 0;
        if (StallNoted)
        { // the kicks are back: it was a long job, not the end
            StallNoted = false;
            StallForget();
        }
        return;
    }
    if (same < 255 && ++same == 6)
    {
        BcWrite(1, STALL_KEY | CrumbNow);
        BcWrite(2, millis());
        BcWrite(3, CrumbViewNow);
        StallNoted = true;
    }
}
FLASHMEM void SdLogStall()
{
    if (!StallFound || SdFault || !SD_Card_Exists)
        return;
    StallFound = false;
    char line[150];
    snprintf(line, sizeof(line), "Before this start the main loop stood still (no kick of the watchdog for 1.5 s): crumb %u, page %lu, %lu s after that start (sdfix)",
             (unsigned)StallFoundCrumb, (unsigned long)StallFoundView, (unsigned long)(StallFoundUpMs / 1000));
    LogText(line, (uint16_t)strlen(line), true);
}

// ---------------------------------------------------------------------------------------------------------------
// The whole record of a model read ONCE before any of it is taken into memory (SDcard.h ReadOneModel): a card that stops in the
// middle of a model would leave half of it in memory - under the pilot's model's name - to be flown. Six sectors, a few milliseconds.
// true: go on. (The models file not open: true - ReadOneModel says "File error?" itself, as it always did. A backup file shorter than a
// record: true - its end is not a fault.)
FLASHMEM __attribute__((noinline)) bool SdModelRecordReadable(uint32_t address)
{
    if (SdCardBad())
        return false;
    if (!ModelsFileOpen)
        return true;
    uint8_t chunk[512];
    if (ModelsFileNumber.seek(address))
        for (uint8_t i = 0; i < MODELSIZE / sizeof(chunk); ++i)
            if ((size_t)ModelsFileNumber.read(chunk, sizeof(chunk)) != sizeof(chunk))
                break; // (the file's end, or the card: the driver's code says which)
    return !SdCardBad();
}

#endif // SD_HEALTH_H
