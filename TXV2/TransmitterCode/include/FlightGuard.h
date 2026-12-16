// V1B: two things the screen is told, so that nothing it does can ever cost a model.
// (Malcolm, 29-9-2026: "Priority One is no interruption to control when flying! That is - ZERO crashes! This extends
//  to preserving parameters so that a control works as set rather than backwards.")
//
// 1. WHAT THE TRANSMITTER IS DOING - TellScreen()
//    Once a second, and at once when it changes, the screen is told whether the motor is enabled, whether the safety
//    is off, and whether a model is connected. Until now the screen read this off the front page's "Motor is ON"
//    text, so it only learned of a change while the front page was showing: with another page up, its WiFi stayed
//    on in flight.
//
//    THE RULE FOR THE SCREEN'S RADIOS (Malcolm, 29-9-2026): "Motor ON to kill wifi only if no safety switch was
//    defined. If safety switch is defined then safety off should kill wifi and ble irrespective of motor status."
//    It is decided HERE (RadiosMustBeOff) and sent as one bit, so that the screen never has to know the rule: a
//    rule that changes, changes in this file. The same rule decides whether the file link may open, and the screen
//    offers no update while it holds, nor while a model is connected or was a minute ago.
//
// 2. HOW THIS FIRMWARE READS THE PILOT'S SETTINGS - ControlFingerprint()
//    One number made of everything that decides what the sticks and switches do to the servos, AS THIS FIRMWARE HAS
//    IT IN MEMORY after reading models.dat: end points and curves, mixes, trims, sub-trims, the reversed channels,
//    which stick and which output is which, rates and expo, failsafe, the motor and arming channels, servo pulses,
//    the sticks' calibration, the sticks mode and which switch does what. The screen compares the number given by
//    the firmware that WAS running with the number given by the firmware it has just installed. If they differ, the
//    new firmware reads the pilot's settings differently - a servo reversed, a mix gone, a switch on another
//    channel - and it is not kept: the previous firmware is put back, and the screen says why.
//
//    The values are fed one by one, in a fixed order, each as a 32-bit number: the fingerprint does not depend on
//    how the variables are laid out in memory, only on what they hold. The order below is version 1 and must NEVER
//    change. A firmware that reads MORE settings adds them to a version 2 and says so (the screen compares only
//    fingerprints of the same version, and says when it could not compare) - OR, better, folds them in at the end
//    only when they are in use (B34), so that a setup an earlier firmware could hold still gives version 1's number
//    and the update IS compared. Never put a new setting inside the sequence, and never widen a loop in it.
#ifndef FLIGHT_GUARD_H
#define FLIGHT_GUARD_H

#include <Arduino.h>
#include <EEPROM.h>
#include "1Definitions.h"
#include "LdrcLink.h"

// ---------------------------------------------------------------------------------------------------------------
// 3. WHY THE TRANSMITTER WENT OFF, LAST TIME - NoteWhyOff() / ReadWhyOff()
//    On 30-9-2026 the transmitter switched itself off twice while idle, long before its inactivity time was up,
//    and nothing said why. Now every way out writes one byte to the chip's EEPROM first (the power button, the
//    inactivity power-off, a restart after a restore, a firmware swap), and at the next start that byte is read
//    and cleared. The chip's own record of what reset it (SRC_SRSR: power-on, watchdog, software) is read too.
//    Both go out with the hello (off=, rst=): "off=0 rst=0x1" after an unexplained switch-off means that NONE of
//    the firmware's ways out was taken - the power itself went.
#define OFF_REASON_ADDR 4200 // (the Teensy 4.1 has 4284 bytes; one other byte is kept there, 4201, by a test build's module driver)
// (the reasons OFF_... and the prototype of NoteWhyOff() are in 1Definitions.h: transceiver.h needs them before this file)
uint8_t LastOffReason = OFF_NONE;
uint32_t LastResetCause = 0;
void NoteWhyOff(uint8_t why)
{
    if (EEPROM.read(OFF_REASON_ADDR) != why)
        EEPROM.write(OFF_REASON_ADDR, why);
}
// ---------------------------------------------------------------------------------------------------------------
// 4. WHERE THE FIRMWARE WAS WHEN IT LAST STOPPED - the breadcrumb (B14, 30-9-2026)
//    Twice today the transmitter stood still with its power button dead, and the pilot pulled the battery: after
//    that nothing above can say where the code was. Three registers of the chip's SNVS domain live on the clock's
//    coin cell and outlast a pulled battery: LPGPR0 holds a number for the long or blocking place the code is in
//    (a CrumbGuard sets it on the way in and puts the previous one back on the way out - after a hang it still says
//    where), LPGPR1 the uptime at the last kick of the watchdog (so: when it hung), LPGPR2 the page showing. Read at
//    the next start, said in the hello (crumb=N;crumbup=S;crumbview=V) and to the screen, then cleared.
// (the Crumb numbers, CrumbGuard, CRUMB(), CrumbKick and CrumbView live in 1Definitions.h: every header uses them)

void ReadWhyOff() // at start-up, once
{
    LastOffReason = EEPROM.read(OFF_REASON_ADDR);
    if (LastOffReason > OFF_FIRMWARE_SWAP)
        LastOffReason = OFF_NONE; // (an EEPROM never written reads 255)
    if (LastOffReason != OFF_NONE)
        EEPROM.write(OFF_REASON_ADDR, OFF_NONE);
    LastResetCause = SRC_SRSR; // bit 0 power-on, bit 1 a software reset (or a lock-up), bit 7 the watchdog (WDOG3)
    SRC_SRSR = LastResetCause; // (write one to clear: the next start sees only its own cause)
    LastCrumb = (uint8_t)SNVS_LPGPR0;
    if (LastCrumb > CRUMB_LAST)
        LastCrumb = CRUMB_NONE; // (never written: whatever the register held)
    LastCrumbUpMs = SNVS_LPGPR1;
    LastCrumbView = SNVS_LPGPR2;
    // (B20: three register writes timed with the cycle counter, said in the hello as snvs=. The CPU sees almost nothing:
    //  the writes are posted. The cost lands on the NEXT access to the peripheral bus - the serial port's interrupt
    //  among them - which waits for the slow clock domain. Proven by result, not by this number: B19 lost a third of
    //  the screen's link frames, B20 none - 2-10-2026, 348 kB in 128 s with 121 repeats against 6.9 s with 1.)
    const uint32_t t0 = ARM_DWT_CYCCNT;
    SNVS_LPGPR0 = CRUMB_NONE;
    SNVS_LPGPR1 = 0;
    SNVS_LPGPR2 = 0;
    SnvsWriteCycles = ARM_DWT_CYCCNT - t0;
}
// B172 (Malcolm, 2 Nov 2026: the Models page "spontaneously returned to the front screen" several times): a restart of this
// board comes up on the front page too, and the pilot sees nothing else. Said in the log once, at the next start (the
// once-a-second chores, when the clock has been read and the log can be written): the watchdog (SRC_SRSR bit 7), or a
// software reset nobody asked for (bit 1, no power-on bit, and no reason noted on the way out: a lock-up or a fault), with
// where the code was (the breadcrumb), the page showing, and how long it had run.
// B173: EVERY start is logged, not only the watchdog and the faults - the first test of B172 jumped again and left no line, and
// the log's "Time since boot: 0 minutes and 26 seconds" said the board had started not long before. A power-on reset with no
// reason noted on the way out is the one that matters most: the power itself went (a dip, a lead, a pulled battery) and the
// board came up again on the front page as if nothing had happened.
FLASHMEM void LogRestartCause()
{
    const bool watchdog = (LastResetCause & 0x80) != 0;
    const bool power = (LastResetCause & 0x01) != 0;
    const bool soft = (LastResetCause & 0x02) != 0;
    const char *how = watchdog                                        ? "the watchdog reset it"
                      : power && LastOffReason == OFF_NONE            ? "power on, and nothing had switched it off: the power itself went"
                      : power                                         ? "power on"
                      : soft && LastOffReason == OFF_FIRMWARE_SWAP    ? "a restart into new firmware"
                      : soft && LastOffReason == OFF_RESTORE_RESTART  ? "a restart after the files were put back"
                      : soft                                          ? "a reset nobody asked for (a fault)"
                                                                      : "a reset of an unknown kind";
    char line[200];
    snprintf(line, sizeof(line), "Started: %s (rst=0x%lX off=%u); before it: page %lu, crumb %u, %lu s after that start B173",
             how, (unsigned long)LastResetCause, (unsigned)LastOffReason, (unsigned long)LastCrumbView, (unsigned)LastCrumb, (unsigned long)(LastCrumbUpMs / 1000));
    LogText(line, strlen(line), true);
    if (TransmitterName[0]) // B216: which transmitter this log is of (TransmitterName.h)
    {
        snprintf(line, sizeof(line), "Transmitter: %s", TransmitterName);
        LogText(line, strlen(line), true);
    }
}

#define CONTROL_FINGERPRINT_VERSION 1

static uint32_t FingerprintSoFar = 0;
static inline void Fp(int32_t v)
{
    const uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    FingerprintSoFar = ldrc::crc32(b, 4, FingerprintSoFar);
}

// Nothing here changes anything: every variable is only read.
uint32_t ControlFingerprint()
{
    int i, j;
    FingerprintSoFar = 0;
    Fp(CONTROL_FINGERPRINT_VERSION);

    // ---- the model (in the order, and over the ranges, in which ReadOneModel() reads them from the file)
    for (i = 0; i < CHANNELSUSED; ++i)
        for (j = 1; j <= 4; ++j)
        {
            uint8_t five[5]; // (B118: the five of old, as the file keeps them - a 5-point curve folds in exactly as before)
            CurveLegacyFive(j, i, five);
            Fp(five[4]);
            Fp(five[3]);
            Fp(five[2]);
            Fp(five[1]);
            Fp(five[0]);
        }
    for (j = 0; j < MAXMIXES; ++j)
        for (i = 0; i < CHANNELSUSED + 1; ++i)
            Fp(Mixes[j][i]);
    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
        for (i = 0; i < CHANNELSUSED + 1; ++i)
            Fp(Trims[j][i]);
    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
        for (i = 0; i < CHANNELSUSED + 1; ++i)
            Fp(ServoSpeed[j][i]);
    Fp(TrimMultiplier);
    Fp(CopyTrimsToAll ? 1 : 0);
    for (i = 0; i < CHANNELSUSED; ++i)
        Fp(SubTrims[i]);
    Fp(ReversedChannelBITS); // which servos turn the other way
    for (i = 0; i < 4; ++i)
        Fp(InputTrim[i]);
    Fp(BuddyControlled);
    for (i = 0; i < CHANNELSUSED; ++i)
        Fp(InPutStick[i]); // which stick moves which channel
    for (i = 0; i < 4; ++i)
        Fp(DualRateRate[i]);
    Fp(ArmingChannel);
    for (i = 0; i < CHANNELSUSED; ++i)
        Fp(FailSafeChannel[i] ? 1 : 0);
    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
        for (i = 0; i < CHANNELSUSED + 1; ++i)
            Fp(Exponential[j][i]);
    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
        for (i = 0; i < CHANNELSUSED + 1; ++i)
            Fp(InterpolationTypes[j][i]);
    for (j = 0; j < BYTESPERMACRO; ++j)
        for (i = 0; i < MAXMACROS; ++i)
            Fp(MacrosBuffer[i][j]);
    Fp(UseMotorKill ? 1 : 0);
    Fp(MotorChannelZero);
    Fp(MotorChannel);
    Fp(Drate1);
    Fp(Drate2);
    Fp(Drate3);
    for (i = 0; i < 8; ++i)
        Fp(DualRateChannels[i]);
    for (i = 0; i < 4; ++i)
        Fp(BanksInUse[i]);
    for (i = 0; i < 16; ++i)
        Fp(ChannelOutPut[i]); // which channel goes out on which output
    for (i = 0; i < 11; ++i)
    {
        Fp(ServoFrequency[i]);
        Fp(ServoCentrePulse[i]);
    }
    Fp(LinkRatesToBanks ? 1 : 0);
    Fp(RotorFlight_V);

    // ---- the transmitter (as LoadAllParameters() reads them)
    for (i = 0; i < CHANNELSUSED; ++i)
    {
        Fp(ChannelMin[i]); // the sticks' calibration
        Fp(ChannelMidLow[i]);
        Fp(ChannelCentre[i]);
        Fp(ChannelMidHi[i]);
        Fp(ChannelMax[i]);
    }
    // (3 Dec 2026, stick modes 3 and 4: firmware older than them reads a stored 3 or 4 as MODE 1 - every control on another stick - and gave this place
    //  the same number. So modes 3 and 4 give a number no older firmware can: put over a transmitter in mode 3 or 4, that firmware is not kept. Modes 1
    //  and 2, and any other value: the number as ever. One number in this place, as before - the shape is not changed.)
    Fp(SticksMode == 3 || SticksMode == 4 ? 0x5300 + SticksMode : SticksMode);
    for (i = 0; i < 8; ++i)
        Fp(SwitchNumber[i]);
    for (i = 0; i < 8; ++i)
        Fp(TrimNumber[i]);
    Fp(BankSwitch); // which switch does what
    Fp(Autoswitch);
    for (i = 0; i < 4; ++i)
        Fp(TopChannelSwitch[Ch9_SW + i]); // the switches of channels 9-12: the four of version 1, in version 1's place
    for (i = 0; i < 4; ++i)
        Fp(SwitchReversed[i] ? 1 : 0); // the top edge's four: version 1's
    Fp(BuddySwitch);
    Fp(DualRatesSwitch);
    Fp(SafetySwitch);
    // B34 (the first B32-B34 update was refused by this very check: the number had changed for settings that had not):
    // what B32 and B33 added - the front four's reversed flags and the switches of channels 5-8 and 13-16 - is folded in
    // only when one of them is in use. A setup an earlier firmware could hold gives the number it always gave, so the
    // update is compared and kept; a setup that uses them is compared between firmwares that both read them.
    {
        static const uint8_t extra[8] = {0, 1, 2, 3, 8, 9, 10, 11}; // channels 5-8 and 13-16
        bool inUse = false;
        for (i = 4; i < 8; ++i)
            if (SwitchReversed[i])
                inUse = true;
        for (i = 0; i < 8; ++i)
            if (TopChannelSwitch[extra[i]])
                inUse = true;
        if (inUse)
        {
            Fp(0x5EC2);
            for (i = 4; i < 8; ++i)
                Fp(SwitchReversed[i] ? 1 : 0);
            for (i = 0; i < 8; ++i)
                Fp(TopChannelSwitch[extra[i]]);
        }
        if (FrontSwitchUnused) // B38: a front switch marked Not used parks its channel's input - only when set, after everything else
        {
            Fp(0x5EC3);
            Fp(FrontSwitchUnused);
        }
        if (MaxRangeNarrow) // B113: the narrow max range - only when chosen, after everything else
        {
            Fp(0x5EC4);
            Fp(MaxRangeNarrow);
        }
    }
    for (i = 0; i < CHANNELSUSED; ++i) // B118: a curve of other than five points - its count and every point, only when in use
        if (CurveN(i) != 5)
        {
            Fp(0x5EC5);
            Fp(i);
            Fp(CurveN(i));
            for (j = 1; j <= 4; ++j)
                for (int k = 0; k < CurveN(i); ++k)
                    Fp(CurvePoint[j][i][k]);
        }
    if (SixBanks) // B130: banks 5 and 6 - only when the model uses them, after everything else (a four-bank model gives the number it always gave)
    {
        Fp(0x5EC6);
        for (j = 5; j <= 6; ++j)
        {
            for (i = 0; i < CHANNELSUSED + 1; ++i)
                Fp(Trims[j][i]);
            for (i = 0; i < CHANNELSUSED + 1; ++i)
                Fp(ServoSpeed[j][i]);
            for (i = 0; i < CHANNELSUSED + 1; ++i)
                Fp(Exponential[j][i]);
            for (i = 0; i < CHANNELSUSED + 1; ++i)
                Fp(InterpolationTypes[j][i]);
            for (i = 0; i < CHANNELSUSED; ++i)
                for (int k = 0; k < CurveN(i); ++k)
                    Fp(CurvePoint[j][i][k]);
            Fp(DualRateRate[j - 1]);
            Fp(BanksInUse[j - 1]);
        }
    }
    return FingerprintSoFar;
}

// "mfp=1.89ABCDEF": part of what the Teensy says of itself when the screen knocks (LinkMode.h).
const char *ControlFingerprintText()
{
    static char text[24];
    snprintf(text, sizeof(text), "mfp=%d.%08lX", CONTROL_FINGERPRINT_VERSION, (unsigned long)ControlFingerprint());
    return text;
}

// ---------------------------------------------------------------------------------------------------------------
// A model that was connected two seconds ago and is not now may be IN THE AIR, out of contact (the red LED comes on
// after 2 s without an answer, and the transmitter then calls itself "not connected" while it tries to get the
// model back). For MODEL_JUST_NOW_MS after the last contact the transmitter could be treated as if the model were
// still there: no file link, no update. Malcolm, 30-9-2026, having tried it: "the additional pause of one minute
// after it disconnected is unnecessary and might be frustrating" - so it is 0, and the bit is never set. (The
// pilot who has just switched his model off is the one pressing the button; a pilot whose model is out of contact
// in the air is not.) The screen understands the bit still, should it ever be wanted again.
#define MODEL_JUST_NOW_MS 0
static bool ModelWasSeen = false;
static uint32_t ModelLastSeenMs = 0;

void NoteModelContact() // called every 50 ms, from TellScreen()
{
    if (BoundFlag && ModelMatched)
    {
        ModelWasSeen = true;
        ModelLastSeenMs = millis();
    }
    else if (ModelWasSeen && (millis() - ModelLastSeenMs) >= (uint32_t)MODEL_JUST_NOW_MS)
    {
        ModelWasSeen = false;
    }
}
bool ModelJustNow() { return ModelWasSeen && !(BoundFlag && ModelMatched); }

// (SafetyON is read from the switch every 50 ms. Armed is NOT used: it is set when the switch MOVES, so a transmitter
//  switched on with its safety already off would not count as armed.)
bool SafetyIsDefined() { return SafetySwitch != 0; }
bool SafetyIsOff() { return SafetyIsDefined() && !SafetyON; }
// Malcolm's rule, in one place:
bool RadiosMustBeOff() { return SafetyIsDefined() ? SafetyIsOff() : MotorEnabled; }
// B211 (the fifteenth review): A LINE FOR THE LOG WAITS WHILE THE MODEL MAY FLY - AND, WITH NO SAFETY SWITCH, WHILE A MODEL IS CONNECTED AT ALL. With no
// safety switch the radios' rule goes by the motor switch - and a glider on the glide, a helicopter in an autorotation, has that OFF: the screen's
// own lines and this release's notes went to the card at once (an open, a write and a close: tens of milliseconds with no packet). A safety switch
// that is ON is the pilot's own word that the model is on the ground: written at once, as before. (What waits is written when the model has gone,
// at the safety's change, at power-off: LogFiles.h FlushDeferredLog.)
#ifdef ELRS_TEST
bool LogMustWait() { return RadiosMustBeOff() || (!SafetyIsDefined() && ((BoundFlag && ModelMatched) || ElrsFlies())); }   // (the sixteenth review: ... or flown by the module - a test build's)
#else
bool LogMustWait() { return RadiosMustBeOff() || (!SafetyIsDefined() && BoundFlag && ModelMatched); }
#endif

// bit 0 (1):  the motor is enabled
// bit 1 (2):  the safety is off (a safety switch is defined, and it is off)
// bit 2 (4):  a model is connected
// bit 3 (8):  a safety switch is defined
// bit 4 (16): a model was connected less than a minute ago
// bit 5 (32): THE SCREEN'S RADIOS MUST BE OFF (the rule above)
uint8_t ScreenStatusNow()
{
    uint8_t s = 0;
    if (MotorEnabled)
        s |= 1;
    if (SafetyIsOff())
        s |= 2;
    if (BoundFlag && ModelMatched)
        s |= 4;
    if (SafetyIsDefined())
        s |= 8;
    if (ModelJustNow())
        s |= 16;
    if (CurrentMode == SCANWAVEBAND)
        s |= 128; // B175 (Malcolm, 3 Nov 2026, two transmitters scanning side by side - 4 hits a second against 162): the screen's own WiFi and Bluetooth, centimetres from the scan antenna, are the loudest thing in the band - off while the scan runs (screen 1.11.166)
    if (RadiosMustBeOff())
        s |= 32;
    if (BindingEnabled)
        s |= 64; // B95: binding is enabled - the screen's own front screens say so in their strip
    return s;
}

// Why the file link stays shut, or LE_OK. Flying comes first: the Teensy is a file server OR a transmitter.
uint8_t LinkRefusal()
{
    NoteModelContact();
    if (BoundFlag && ModelMatched)
        return ldrc::LE_BUSY; // a model is connected
    if (ModelJustNow())
        return ldrc::LE_MODEL_JUST_NOW; // ... or was, a moment ago
    if (RadiosMustBeOff())
        return SafetyIsDefined() ? ldrc::LE_SAFETY_OFF : ldrc::LE_MOTOR_ON;
    if (ModalWaits || CurrentMode != NORMAL)
        return ldrc::LE_NOT_NOW; // a question is on screen, or the radio is calibrating or scanning
    if (!LinkPageAllows())
        return ldrc::LE_PAGE_OPEN; // B179: the pilot is on a page
    return ldrc::LE_OK;
}

// B179 (Malcolm, 5 Nov 2026, on the Governor page: "I just saw it jump again to the front screen" - a knock from the screen, 52 s
// after power-on, opened the link, and the link's end draws the front page afresh). The link opens only when the pilot is on the
// front page (or its screen saver), or on Transmitter setup, where Check for update is - the one link the pilot asks for by hand
// and expects to end on the front page. Anywhere else the knock is answered (who we are, and this as the reason) and the link
// stays shut: the screen's updater takes the answer as the answer, a job from the Mac is told to wait. 254 is "no page yet".
bool LinkPageAllows()
{
    return CurrentView == FRONTVIEW || CurrentView == TXSETUPVIEW || CurrentView == BLANKVIEW || CurrentView == 254;
}

// "mfp=1.89ABCDEF;st=8;off=0;rst=0x1": what the Teensy adds when it says who it is (LinkServer::hello).
const char *LinkHelloExtra()
{
    static char text[208]; // (B216: 176, and the name behind everything else - the hello line has 236 in all, and what is cut off its end is then the name's)
    snprintf(text, sizeof(text), "%s;st=%u;off=%u;rst=0x%lX;crumb=%u;crumbup=%lu;crumbview=%lu;snvs=%lu;%s%s", ControlFingerprintText(), (unsigned)ScreenStatusNow(), (unsigned)LastOffReason, (unsigned long)LastResetCause,
             (unsigned)LastCrumb, (unsigned long)(LastCrumbUpMs / 1000), (unsigned long)LastCrumbView, (unsigned long)(SnvsWriteCycles / (F_CPU_ACTUAL / 1000000u)), PerfHelloText(), TransmitterNameHello());
    return text;
}

// Twelve bytes, written straight to the wire. A busy wire: the next 50 ms call, and after 200 ms it is written anyway
// (B144; it waited for ever before, and the once-a-second word could be left out every second). Unlike SendCommand() it
// throws nothing away that may be arriving from the screen at that moment.
// TELLSCREEN-LOGIC-BEGIN (dev/test_rxline)
void TellScreen(bool evenIfUnchanged)
{
    CRUMB(CRUMB_TELLSCREEN);
    static uint8_t Told = 255;
    static bool Owed = false;    // B144: a word due (a change, or the once-a-second one) and not yet sent
    static uint32_t OwedAt = 0;  // ... since when
    NoteModelContact();
    const uint8_t Now = ScreenStatusNow();
    if (!Owed && (evenIfUnchanged || Now != Told))
    {
        Owed = true;
        OwedAt = millis();
    }
    if (!Owed)
        return;
    // (B144: after the front page's once-a-second burst the port's buffer is nearly full, and the once-a-second word was
    //  left out every second - see RxUpdate.h TellScreenRx. A word waits for room, at the next 50 ms call; after 200 ms it
    //  goes anyway: the write waits a fraction of a millisecond.)
    if (NEXTION.availableForWrite() < 16 && millis() - OwedAt < 200)
        return;
    char b[20];
    snprintf(b, sizeof(b), "ldrcst=%u\xFF\xFF\xFF", (unsigned)Now);
    NEXTION.write((const uint8_t *)b, strlen(b));
    Told = Now;
    Owed = false;
}
// TELLSCREEN-LOGIC-END

// ---------------------------------------------------------------------------------------------------------------
// 6. A RESTART IN FLIGHT (11 Nov 2026, Malcolm: "If transmitter restarts in flight - and was quiet for less than 30 seconds,
//    then it should avoid sending disarmed to allow continued flight.")
//    On the ground the rule is "connect DISARMED": Armed changes only when the safety switch CHANGES (Motor_sign.h
//    SafetySwitchChanged), so a start with the safety already off sends the arming channel low until the safety is cycled;
//    and a motor switch found ON before a connection silences the transmitter until it is switched off (Motor_sign.h
//    MotorEnabledHasChanged, main.cpp EnsureMotorIsOff). After a restart in the AIR (a brown-out, a lead, the watchdog) the
//    same rules would disarm a flying helicopter, or silence its link.
//    So while a model is connected and flying (RadiosMustBeOff: the safety off, or with no safety switch the motor on), every
//    2 s a stamp - the time, and whether it was armed - goes into the clock chip's battery-backed RAM (DS1307 0x08..0x0D).
//    (Not the Teensy's own SNVS registers: they lose everything at a power cut - every "Started: power on" in the logs says
//    "crumb 0, 0 s".) It is cleared when the flying stops (the safety on). At the next start, a stamp less than 30 s old
//    with no reason noted on the way out (LastOffReason: not the power button, not an inactivity switch-off, not an update)
//    makes this start a RESTART IN FLIGHT. Until the model is connected again (60 s at most) or the safety goes on:
//    - the arming channel is sent ARMED from the first packet, if the model was armed and the safety switch is still off;
//    - the motor switch is taken as it stands (no "switch it off first", no silence);
//    - no box is put up at start-up (a box that waits reads no switches), and no "Safety off" warning at the connection.
//    (15 Dec 2026) THE STAMP'S TIME IS THE CLOCK CHIP'S OWN, read at each stamp: the same count the next start compares it with.
//    It was the Teensy's clock, set from the chip at power-up - and that one stays on the old count when the chip is put right
//    later (WiFi or a phone, 10 s or more adrift: CorrectRtcFromPhoneTime), until something happens to read the chip into it
//    again. Stamps as much too old, or "in the future", are no restart in flight. And a chip found STOPPED at power-on (its coin
//    cell flat or missing: ClockHalted) had no stamps for that whole power-on, though the first time from WiFi or a phone starts
//    it: now it is stamped from the moment it gives a time, and a restart that leaves it its 5 V (the watchdog, a reset) finds
//    the stamp on a running chip. With no coin cell a real power cut still stops the chip: no time at the next start, so the
//    ground's rules - only the coin cell cures that. A chip that did not answer at all at power-on is left alone, as before.
//    Stamp and check now read the SAME clock, so three things are made sure of (the independent review, 15 Dec 2026):
//    - THE CLOCK MUST BE SEEN TO COUNT before it is stamped: from one look to the next its seconds must have moved on as
//      millis() has. A chip that answers and stands still (its crystal dead, CH clear) would never let a stamp grow old: every
//      later start would be "a restart in flight". Such a chip gets no stamp, and one already there is cleared; so is the stamp
//      of a clock that jumped (it was put right): the next looks prove the clock again and stamp it afresh, in its new count.
//    - A stamp written in a power-on that found the chip STOPPED carries its own mark (FLIGHT_STAMP_MAGIC_HELD): that chip's
//      coin cell does not carry it through a power cut, so at a start by POWER-ON such a stamp proves nothing (a weak cell can
//      keep the registers and let the clock stand still while off). It counts only at a start that left the chip its 5 V - the
//      watchdog, a reset (SRC_SRSR without the power-on bit).
//    - A start that finds the chip stopped clears the stamp it cannot judge (it used up the switch-off reason: a later start
//      must not find that stamp again once the clock has been started).
#define FLIGHT_STAMP_REG 0x08            // the DS1307's RAM, 0x08..0x3F: battery-backed, unused until now
#define FLIGHT_STAMP_MAGIC 0xF5
#define FLIGHT_STAMP_MAGIC_HELD 0xF6 // (15 Dec 2026) ... written in a power-on that found the chip stopped: good only at a start that is no power-on
#define FLIGHT_RESTART_SECONDS 30
#define FLIGHT_RESTART_LONGEST_MS 60000UL
#define FLIGHT_STAMP_EVERY_MS 2000
bool FlightRestart = false;
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: the stamp said that the ELRS module had said the switch mode that carries channel 5 (ElrsCrsf.h)
bool FlightRestartElrsCarried = false;
uint8_t FlightRestartElrsId = 0; // (x19) ... and the ELRS link's model number plus one (0: none), bits 2 to 7 of the same byte
#endif
static bool FlightRestartArmed = false;  // (the stamp's: the model was armed)
static uint32_t FlightRestartAt = 0, FlightRestartQuiet = 0;
static bool FlightRestartToLog = false;
static bool FlightStampOnChip = false;
static uint32_t FlightStampLastMs = 0;
static bool FlightChipLooked = false;                     // (15 Dec 2026) the clock chip's seconds at the last look of the stamping round, and when:
static uint32_t FlightChipSeenS = 0, FlightChipSeenMs = 0; // a clock is stamped only when it has been seen to count

static bool ClockRam(uint8_t reg, uint8_t *b, uint8_t n, bool write) // the clock chip's RAM: write n bytes, or read them
{
    Wire.beginTransmission(DS1307_ADDRESS);
    Wire.write(reg);
    if (write)
        Wire.write(b, n);
    if (Wire.endTransmission() != 0)
        return false;
    if (write)
        return true;
    if (Wire.requestFrom((uint8_t)DS1307_ADDRESS, n) != n)
        return false;
    for (uint8_t i = 0; i < n; ++i)
        b[i] = Wire.read();
    return true;
}

FLASHMEM void FlightRestartCheck() // setup(): after ReadWhyOff and CheckTheClock
{
    uint8_t z[6] = {0, 0, 0, 0, 0, 0};
    if (ClockDead)
    {
        if (ClockHalted)
            ClockRam(FLIGHT_STAMP_REG, z, 6, true); // (15 Dec 2026) it answers and has no time: whatever stamp it holds cannot be judged, now or at a later start
        return;
    }
    uint8_t b[6];
    if (!ClockRam(FLIGHT_STAMP_REG, b, 6, false) || (b[0] != FLIGHT_STAMP_MAGIC && b[0] != FLIGHT_STAMP_MAGIC_HELD))
        return;
    ClockRam(FLIGHT_STAMP_REG, z, 6, true); // one look at each stamp
    if (LastOffReason != OFF_NONE)
        return; // switched off on purpose: the ground's rules
    if (b[0] == FLIGHT_STAMP_MAGIC_HELD && (LastResetCause == 0 || (LastResetCause & 1) != 0))
        return; // (15 Dec 2026) the stamp of a chip whose coin cell does not hold it, and this start is by power-on (or of no known kind): the ground's rules
    if (!RTC.read(tm))
        return;
    const uint32_t stamp = (uint32_t)b[1] | ((uint32_t)b[2] << 8) | ((uint32_t)b[3] << 16) | ((uint32_t)b[4] << 24);
    const uint32_t now = (uint32_t)makeTime(tm);
    if (now < stamp || now - stamp >= FLIGHT_RESTART_SECONDS)
        return;
    FlightRestart = true;
    FlightRestartArmed = (b[5] & 1) != 0;
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: ... and whether the ELRS module had said the switch mode that carries channel 5 (ElrsCrsf.h ElrsBegin: such a model flies on)
    FlightRestartElrsCarried = (b[5] & 2) != 0;
    FlightRestartElrsId = (uint8_t)(b[5] >> 2); // (x19: the number the flying link had, plus one - the module is told that one again, ElrsBegin)
#endif
    FlightRestartAt = millis();
    FlightRestartQuiet = now - stamp;
    FlightRestartToLog = true;
}

FLASHMEM void FlightRestartArm() // setup(), last, before the first packet: the switches as they stand, so that the first packet is right
{
    if (!FlightRestart)
        return;
    ReadSafetySwitch();
    ReadAutoAndMotorSwitch();
    if (SafetyON)
        MotorEnabled = false;
    SafetyWasOn = SafetyON;          // (no "change" at the first round of the switches: what is set here stands)
    MotorWasEnabled = MotorEnabled;
    Armed = FlightRestartArmed && SafetyIsOff();
    if (MotorEnabled)
        MotorStartTime = millis();
}

FLASHMEM void FlightStampTick() // the once-a-second round (in flash: it runs beside a millisecond's read of the clock chip)
{
    if (FlightRestart && (LedWasGreen || millis() - FlightRestartAt > FLIGHT_RESTART_LONGEST_MS))
        FlightRestart = false; // connected again (or given up): the ground's rules again
    if (FlightRestartToLog && UseLog)
    {
        FlightRestartToLog = false;
        char l[120];
        snprintf(l, sizeof(l), PSTR("STARTED IN FLIGHT: the link was quiet %lu s - %s, the motor switch as it stands"), (unsigned long)FlightRestartQuiet,
                 Armed ? PSTR("armed as it was") : PSTR("not armed (it was not, or the safety is on)"));
        LogText(l, (uint16_t)strlen(l), true);
    }
    if (ClockDead && !ClockHalted)
        return; // (nothing answered at the clock's address at power-on: the chip is not spoken to here)
    if (LedWasGreen && RadiosMustBeOff())
    {
        if (FlightStampOnChip && millis() - FlightStampLastMs < FLIGHT_STAMP_EVERY_MS)
            return;
        tmElements_t chip; // (its own: the shared tm is left as its last reader left it)
        if (!RTC.read(chip))
            return; // (no time just now - stopped and not yet set, or no answer: no stamp. One already there stays, and ages)
        const uint32_t now = (uint32_t)makeTime(chip); // (15 Dec 2026) the chip's own seconds: what FlightRestartCheck will compare with
        { // THE CLOCK MUST BE SEEN TO COUNT: since the last look its seconds have moved on as millis() has
            const uint32_t ms = millis(), gone = ms - FlightChipSeenMs, whole = gone / 1000; // (whole seconds since the last look, by millis())
            const bool fwd = FlightChipLooked && now >= FlightChipSeenS;
            const uint32_t went = now - FlightChipSeenS; // (the chip's seconds since then)
            if (FlightChipLooked && gone > 5000)
            { // (the review's second pass) a look more than 5 s old is no measure: over a long pause the chip and millis() drift a second apart, and
              //  "one second out" would stay "one second out" look after look. This look becomes the measure; what is on the chip stays, and ages
                FlightChipSeenS = now;
                FlightChipSeenMs = ms;
                return;
            }
            if (fwd && ((went == 0 && gone < 1500) || (went >= 1 && (went + 1 == whole || went == whole + 2))))
                return; // (too close to say: the same second may still be running; or one second out, which a read a millisecond early or late
                        //  makes of a good clock. No verdict - the look before stays the one to measure from, and what is on the chip stays)
            const bool counts = fwd && went >= 1 && went >= whole && went <= whole + 1;
            const bool had = FlightChipLooked;
            FlightChipLooked = true;
            FlightChipSeenS = now;
            FlightChipSeenMs = ms;
            if (!counts)
            { // the first look; or it stood still; or it jumped (put right, forwards or back) or runs far out: no stamp from this look, and the one there is in a count that no longer holds
                if (had && FlightStampOnChip)
                {
                    uint8_t z[6] = {0, 0, 0, 0, 0, 0};
                    if (ClockRam(FLIGHT_STAMP_REG, z, 6, true))
                        FlightStampOnChip = false;
                }
                return;
            }
        }
        if (now < 1704067200UL)
            return; // (a chip never set: 1 Jan 2024. No stamp, no restart in flight: the ground's rules)
        uint8_t b[6] = {(uint8_t)(ClockHalted ? FLIGHT_STAMP_MAGIC_HELD : FLIGHT_STAMP_MAGIC), (uint8_t)now, (uint8_t)(now >> 8), (uint8_t)(now >> 16), (uint8_t)(now >> 24), (uint8_t)(Armed ? 1 : 0)};
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: the stamp's second bit - an ELRS model is flying and its module has said the switch mode that carries channel 5 (ElrsCrsf.h)
        if (ElrsModuleCarries())
            b[5] |= 2;
        b[5] |= (uint8_t)(ElrsStampNumber() << 2); // (x19: the ELRS link's model number plus one, 1 to 63; 0 with no ELRS link)
#endif
        if (ClockRam(FLIGHT_STAMP_REG, b, 6, true))
        {
            FlightStampOnChip = true;
            FlightStampLastMs = millis();
        }
    }
    else if (FlightStampOnChip && !RadiosMustBeOff())
    { // the flying has stopped (the safety on): no start from now on is one in flight (a link merely lost keeps its stamp to age)
        uint8_t z[6] = {0, 0, 0, 0, 0, 0};
        if (ClockRam(FLIGHT_STAMP_REG, z, 6, true))
            FlightStampOnChip = false;
    }
}

#endif
