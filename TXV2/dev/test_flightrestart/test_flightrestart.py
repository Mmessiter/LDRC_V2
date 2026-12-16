#!/usr/bin/env python3
"""Host test of the RESTART IN FLIGHT (11 Nov 2026, Malcolm: "If transmitter restarts in flight - and was quiet for less than
30 seconds, then it should avoid sending disarmed to allow continued flight."). Section 6 of include/FlightGuard.h, from
"#define FLIGHT_STAMP_REG" to its end, compiled on the Mac over a make-believe clock chip (its battery-backed RAM on a fake
Wire), a clock, the switches and the log:
  - while connected and flying, a stamp every 2 s (the time, armed or not); cleared when the flying stops; a lost link keeps it;
  - at the next start: less than 30 s old and no reason noted on the way out = a restart in flight; older, a switch-off on
    purpose, no stamp, a dead clock, or a second start = not; each stamp is looked at once;
  - FlightRestartArm: the arming as it was if the safety is still off, the motor switch as it stands, no "change" left for
    the first round of the switches; nothing at all on an ordinary start;
  - the restart ends at the next connection, or after 60 s; it is logged once;
  - (15 Dec 2026) the stamp's time is the clock CHIP's own, read at each stamp: a chip put right after power-up (WiFi, a
    phone) and a Teensy clock still on the old count no longer make the stamps too old or "in the future"; a chip found
    STOPPED at power-on (coin cell flat or missing) is stamped from the moment it has a time again; a chip that did not
    answer at power-on is left alone; a chip never set, stopped, or silent just now gets no stamp;
  - (the review, 15 Dec 2026) the clock must be SEEN TO COUNT before it is stamped: a chip that answers and stands still
    gets no stamp and loses the one it had, so does a clock that jumped (the next looks prove it again); the stamp of a
    power-on that found the chip stopped has its own mark and counts only at a start that is no power-on; a start that
    finds the chip stopped clears the stamp it cannot judge.
   python3 dev/test_flightrestart/test_flightrestart.py"""
import os, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = open(os.path.join(ROOT, 'TransmitterCode', 'include', 'FlightGuard.h')).read()
a = src.index('#define FLIGHT_STAMP_REG'); b = src.rindex('#endif')
block = src[a:b]
prog = r'''
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
#define FLASHMEM
#define PSTR(s) (s)
#define DS1307_ADDRESS 0x68
enum { OFF_NONE = 0, OFF_BUTTON = 1, OFF_INACTIVE = 2 };
static uint32_t nowMs = 100000; static uint32_t millis() { return nowMs; }
// ---- the clock chip: its seconds, and its 56 bytes of battery-backed RAM behind a fake Wire
static uint8_t chipRam[64]; static bool chipAnswers = true; static int chipWrites = 0;
static bool chipHalted = false; static int chipTalks = 0; static bool chipStill = false;   // ... / (the review) it answers, has a time, and does not count: a dead crystal   // (15 Dec 2026) it answers but stands still (no time; its RAM works) / every time the chip is spoken to
static uint32_t chipSeconds = 1762800000UL;          // (10 Nov 2026)
struct FakeWire {
    uint8_t addr = 0, reg = 0; bool regSet = false; std::vector<uint8_t> out; uint8_t ptr = 0;
    void beginTransmission(uint8_t a) { addr = a; regSet = false; out.clear(); }
    size_t write(uint8_t v) { if (!regSet) { reg = v; regSet = true; } else out.push_back(v); return 1; }
    size_t write(const uint8_t *b, size_t n) { for (size_t i = 0; i < n; ++i) write(b[i]); return n; }
    uint8_t endTransmission() { ++chipTalks; if (!chipAnswers || addr != DS1307_ADDRESS) return 2; for (size_t i = 0; i < out.size(); ++i) chipRam[reg + i] = out[i]; if (!out.empty()) ++chipWrites; ptr = reg; return 0; }
    uint8_t requestFrom(uint8_t a, uint8_t n) { return (chipAnswers && a == DS1307_ADDRESS) ? n : 0; }
    int read() { return chipRam[ptr++]; }
} Wire;
struct tmElements_t { uint32_t s; } tm;
struct FakeRtc { bool read(tmElements_t &t) { ++chipTalks; if (!chipAnswers) return false; t.s = chipSeconds; return !chipHalted; } } RTC;   // (DS1307RTC::read: false for no answer AND for a halted clock)
static uint32_t makeTime(const tmElements_t &t) { return t.s; }
static uint32_t teensySeconds = 1762800000UL;        // (set from the chip at power-up, B169)
struct FakeTeensyClock { uint32_t get() { return teensySeconds; } } Teensy3Clock;
// ---- the transmitter
static bool ClockDead = false, ClockHalted = false, LedWasGreen = false, UseLog = true;
static uint8_t LastOffReason = OFF_NONE;
static uint32_t LastResetCause = 1;   // (SRC_SRSR as ReadWhyOff reads it: bit 0 power-on, bit 1 a software reset, bit 7 the watchdog)
static bool SafetyON = false, SafetyWasOn = false, MotorEnabled = false, MotorWasEnabled = false, Armed = false;
static uint32_t MotorStartTime = 0;
static bool safetyDefined = true, switchSafetyOn = false, switchMotorOn = true;
static void ReadSafetySwitch() { SafetyON = safetyDefined && switchSafetyOn; }
static void ReadAutoAndMotorSwitch() { MotorEnabled = switchMotorOn; }
static bool SafetyIsOff() { return safetyDefined && !SafetyON; }
static bool RadiosMustBeOff() { return safetyDefined ? SafetyIsOff() : MotorEnabled; }
static std::vector<std::string> logs;
static void LogText(char *t, uint16_t, bool) { logs.push_back(t); }
@BLOCK@
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static uint32_t stampTime() { return (uint32_t)chipRam[0x09] | ((uint32_t)chipRam[0x0A] << 8) | ((uint32_t)chipRam[0x0B] << 16) | ((uint32_t)chipRam[0x0C] << 24); }
// a restart: what the chip keeps stays, the Teensy's memory goes (its globals as they start)
enum { POWER_ON = 0x01, SOFT_RESET = 0x02, WATCHDOG = 0x80 };
static void reboot(uint32_t quietS, uint8_t offReason = OFF_NONE, uint32_t cause = POWER_ON) {
    if (!chipStill) chipSeconds += quietS;
    teensySeconds = chipSeconds; nowMs = 900; LastResetCause = cause;
    FlightRestart = false; FlightRestartArmed = false; FlightRestartAt = 0; FlightRestartQuiet = 0; FlightRestartToLog = false; FlightStampOnChip = false; FlightStampLastMs = 0;
    FlightChipLooked = false; FlightChipSeenS = 0; FlightChipSeenMs = 0;
    ClockDead = !chipAnswers || chipHalted; ClockHalted = ClockDead && chipAnswers;   // (CheckTheClock, Utilities.h: no time at power-on; and whether the chip answered all the same)
    LastOffReason = offReason; LedWasGreen = false; SafetyON = SafetyWasOn = MotorEnabled = MotorWasEnabled = Armed = false; MotorStartTime = 0;
    FlightRestartCheck();
}
static void fly(uint32_t seconds, bool armed) {    // connected, the safety off: the once-a-second round
    LedWasGreen = true; switchSafetyOn = false; SafetyON = false; Armed = armed; MotorEnabled = true;
    for (uint32_t i = 0; i < seconds; ++i) { nowMs += 1000; if (!chipStill) chipSeconds += 1; teensySeconds += 1; FlightStampTick(); }
}
int main() {
    memset(chipRam, 0xA5, sizeof chipRam);           // (a new chip's RAM holds anything)
    // ---- 1. an ordinary start (no stamp on a new chip): nothing
    reboot(0); CHECK(!FlightRestart);
    FlightRestartArm(); CHECK(!Armed && !MotorEnabled);  // (nothing touched on an ordinary start)
    // ---- 2. flying: a stamp every 2 s, the time and the armed bit
    chipWrites = 0; fly(10, true);
    CHECK(chipRam[0x08] == 0xF5 && chipRam[0x0D] == 1 && stampTime() >= chipSeconds - 2 && stampTime() <= chipSeconds);
    CHECK(chipWrites >= 4 && chipWrites <= 6);         // (every 2 s, not every second)
    // ---- 3. the power goes in flight; back 10 s later: a restart in flight, armed as it was, the motor as its switch
    switchSafetyOn = false; switchMotorOn = true;
    reboot(10); CHECK(FlightRestart && FlightRestartArmed && FlightRestartQuiet >= 10 && FlightRestartQuiet <= 12);
    CHECK(chipRam[0x08] == 0);                         // (looked at once: the stamp is gone)
    FlightRestartArm(); CHECK(Armed && MotorEnabled && MotorWasEnabled == MotorEnabled && SafetyWasOn == SafetyON && !SafetyON && MotorStartTime != 0);
    // the log says it once
    logs.clear(); nowMs += 1000; FlightStampTick(); nowMs += 1000; FlightStampTick();
    CHECK(logs.size() == 1 && logs[0].find("STARTED IN FLIGHT") == 0 && logs[0].find("armed as it was") != std::string::npos);
    // it lasts until the model is connected again
    CHECK(FlightRestart); LedWasGreen = true; nowMs += 1000; FlightStampTick(); CHECK(!FlightRestart);
    // ---- 4. the safety put ON during the restart: not armed, the motor off
    fly(6, true); switchSafetyOn = true; switchMotorOn = true;
    reboot(5); CHECK(FlightRestart); FlightRestartArm(); CHECK(!Armed && !MotorEnabled && SafetyON && SafetyWasOn);
    switchSafetyOn = false;
    // ---- 5. it was flying NOT armed (connected with the safety off, never cycled): not armed after the restart either
    fly(6, false); reboot(5); CHECK(FlightRestart && !FlightRestartArmed); FlightRestartArm(); CHECK(!Armed && MotorEnabled);
    // ---- 6. quiet for 30 s or more: the ground's rules
    fly(6, true); reboot(31); CHECK(!FlightRestart); FlightRestartArm(); CHECK(!Armed && !MotorEnabled);
    fly(6, true); reboot(30); CHECK(!FlightRestart);
    fly(6, true); reboot(28); CHECK(FlightRestart);
    // ---- 7. switched off on purpose (the power button, the inactivity time), however soon after: the ground's rules
    fly(6, true); reboot(3, OFF_BUTTON); CHECK(!FlightRestart && chipRam[0x08] == 0);
    fly(6, true); reboot(3, OFF_INACTIVE); CHECK(!FlightRestart);
    // ---- 8. a second start after a restart in flight: the stamp was looked at once
    fly(6, true); reboot(5); CHECK(FlightRestart); reboot(2); CHECK(!FlightRestart);
    // ---- 9. the flying stops (the safety on): the stamp is cleared; a link merely lost keeps it (to age)
    fly(6, true); CHECK(chipRam[0x08] == 0xF5);
    LedWasGreen = false; nowMs += 3000; FlightStampTick(); CHECK(chipRam[0x08] == 0xF5);   // lost link, still armed: kept
    switchSafetyOn = true; SafetyON = true; nowMs += 1000; FlightStampTick(); CHECK(chipRam[0x08] == 0);   // disarmed: cleared
    reboot(3); CHECK(!FlightRestart); switchSafetyOn = false;
    // ---- 10. a model with NO safety switch: flying = the motor on; never armed by the restart (it could not be armed)
    safetyDefined = false; fly(6, false); reboot(4); CHECK(FlightRestart); FlightRestartArm(); CHECK(!Armed && MotorEnabled); safetyDefined = true;
    // ---- 11. not connected again within 60 s: the ground's rules again
    fly(6, true); reboot(4); CHECK(FlightRestart); LedWasGreen = false; nowMs += 61000; FlightStampTick(); CHECK(!FlightRestart);
    // ---- 12. a clock chip that does not answer at power-on: left alone for that power-on, even if it answers later; no restart in flight
    chipAnswers = false; reboot(0); CHECK(ClockDead && !ClockHalted); chipAnswers = true; memset(chipRam, 0, sizeof chipRam);
    chipTalks = 0; fly(6, true); CHECK(chipRam[0x08] == 0 && chipTalks == 0);
    reboot(3); CHECK(!FlightRestart);
    // ---- 13. a clock chip that stops answering at the start: the ground's rules
    fly(6, true); chipAnswers = false; reboot(3); CHECK(!FlightRestart); chipAnswers = true;
    // ---- 14. (15 Dec 2026) the chip was put right AFTER the Teensy took its time (WiFi, a phone: 10 s or more adrift), and the
    //          Teensy's own clock still counts the old time: the stamp carries the CHIP's seconds, so the restart is known
    reboot(0); teensySeconds = chipSeconds - 45;            // (the chip was 45 s slow and has been put right; the Teensy's clock has not)
    fly(6, true); CHECK(chipRam[0x08] == 0xF5 && stampTime() >= chipSeconds - 2 && stampTime() <= chipSeconds);
    reboot(10); CHECK(FlightRestart && FlightRestartArmed && FlightRestartQuiet >= 10 && FlightRestartQuiet <= 12);
    reboot(0); teensySeconds = chipSeconds + 20;            // (the chip was 20 s fast: put back; the Teensy's clock is "in the future")
    fly(6, true); CHECK(stampTime() >= chipSeconds - 2 && stampTime() <= chipSeconds);
    reboot(10); CHECK(FlightRestart && FlightRestartQuiet >= 10 && FlightRestartQuiet <= 12);
    reboot(0); teensySeconds = 1546300800UL;                // (the Teensy's clock never set - 1 Jan 2019 - and the chip right: stamped all the same)
    fly(6, true); CHECK(chipRam[0x08] == 0xF5); reboot(5); CHECK(FlightRestart);
    // ---- 15. (15 Dec 2026) the chip STOPPED at power-on (coin cell flat or missing: it answers, it has no time) - no stamp while it
    //          stands still; started later (WiFi, a phone), it is stamped; a restart that leaves it running finds the stamp
    memset(chipRam, 0xA5, sizeof chipRam);                  // (it lost everything: its RAM holds anything)
    chipHalted = true; reboot(0); CHECK(ClockDead && ClockHalted && !FlightRestart);
    CHECK(chipRam[0x08] == 0 && chipRam[0x0D] == 0 && chipRam[0x0E] == 0xA5);                // (the start cleared the six bytes it cannot judge, and no more)
    chipWrites = 0; fly(6, true); CHECK(chipWrites == 0 && chipRam[0x08] == 0);    // still stopped: nothing written
    chipHalted = false;                                     // (the time arrived: the write has started it)
    fly(6, true); CHECK(chipRam[0x08] == 0xF6 && chipRam[0x0D] == 1 && stampTime() >= chipSeconds - 2 && stampTime() <= chipSeconds);   // its own mark: this power-on found the chip stopped
    reboot(8, OFF_NONE, WATCHDOG); CHECK(!ClockDead && FlightRestart && FlightRestartArmed && FlightRestartQuiet >= 8 && FlightRestartQuiet <= 10);   // the 5 V stayed: the stamp counts
    FlightRestartArm(); CHECK(Armed && MotorEnabled);
    CHECK(chipRam[0x08] == 0);                              // (looked at once)
    // ... a software reset (a fault) counts too; a start by POWER-ON does not (a weak cell may have kept the registers and stood still), nor one of no known kind
    chipHalted = true; reboot(0); chipHalted = false; fly(6, true); CHECK(chipRam[0x08] == 0xF6); reboot(5, OFF_NONE, SOFT_RESET); CHECK(FlightRestart);
    chipHalted = true; reboot(0); chipHalted = false; fly(6, true); reboot(5, OFF_NONE, POWER_ON); CHECK(!FlightRestart && chipRam[0x08] == 0);
    chipHalted = true; reboot(0); chipHalted = false; fly(6, true); reboot(5, OFF_NONE, WATCHDOG | POWER_ON); CHECK(!FlightRestart);
    chipHalted = true; reboot(0); chipHalted = false; fly(6, true); reboot(5, OFF_NONE, 0); CHECK(!FlightRestart);
    chipHalted = true; reboot(0); chipHalted = false; fly(6, true); reboot(5, OFF_BUTTON, WATCHDOG); CHECK(!FlightRestart);
    // ... the weak cell itself: found stopped, started, flown, the power lost; the registers kept, the clock stood still while off - a day later, power-on: NOT in flight
    chipHalted = true; reboot(0); chipHalted = false; fly(6, true); chipStill = true; reboot(86400, OFF_NONE, POWER_ON); chipStill = false; CHECK(!ClockDead && !FlightRestart);
    // ... and an ordinary chip's stamp (0xF5) counts at a power-on start as it always did
    reboot(0); fly(6, true); CHECK(chipRam[0x08] == 0xF5); reboot(5, OFF_NONE, POWER_ON); CHECK(FlightRestart);
    reboot(0); fly(6, true); reboot(5, OFF_NONE, WATCHDOG); CHECK(FlightRestart);
    // ... the flying stops: the stamp is cleared, as on any chip
    reboot(0); fly(4, true); CHECK(chipRam[0x08] == 0xF5); switchSafetyOn = true; SafetyON = true; nowMs += 1000; FlightStampTick(); CHECK(chipRam[0x08] == 0);
    switchSafetyOn = false;
    // ---- 16. stopped at power-on, started, flown - and the power itself goes (no coin cell: the chip loses its time and its RAM,
    //          or keeps the RAM and stands still): no time at the next start, so the ground's rules
    chipHalted = true; reboot(0); chipHalted = false; fly(6, true); CHECK(chipRam[0x08] == 0xF6);
    chipHalted = true; reboot(3); CHECK(ClockDead && !FlightRestart);                 // (the RAM kept, the clock stopped: no time, no restart in flight)
    chipHalted = false; fly(6, true); memset(chipRam, 0xA5, sizeof chipRam); chipHalted = true; reboot(3); CHECK(!FlightRestart);
    chipHalted = false;
    // ---- 17. a chip that runs but was never set (the year 2000): no stamp
    reboot(0); { const uint32_t keep = chipSeconds; chipSeconds = 946684900UL; memset(chipRam, 0, sizeof chipRam); fly(6, true); CHECK(chipRam[0x08] == 0); chipSeconds = keep; }
    // ---- 18. the chip falls silent in flight: no new stamp, the one there stays and ages; it answers again: stamped again
    reboot(0); fly(6, true); { const uint32_t was = stampTime(); chipAnswers = false; fly(8, true); chipAnswers = true; CHECK(chipRam[0x08] == 0xF5 && stampTime() == was);
      fly(3, true); CHECK(stampTime() > was && stampTime() >= chipSeconds - 2); }
    reboot(4); CHECK(FlightRestart);
    // ... and it stops giving a time in flight (halted): the same
    reboot(0); fly(6, true); { const uint32_t was = stampTime(); chipHalted = true; chipWrites = 0; fly(8, true); CHECK(chipWrites == 0 && stampTime() == was); chipHalted = false; }
    // ---- 19. every 2 s still, with the chip's own time: one read and one write of the chip for each stamp
    reboot(0); chipTalks = 0; chipWrites = 0; fly(20, true); CHECK(chipWrites >= 9 && chipWrites <= 11 && chipTalks <= 2 * chipWrites + 2);
    // ---- 20. (the review) A CLOCK THAT ANSWERS AND STANDS STILL (a dead crystal: the date is right, it does not count) is never stamped -
    //          with a stamp that cannot grow old every later start would be "in flight"
    reboot(0); chipStill = true; chipWrites = 0; memset(chipRam, 0, sizeof chipRam); fly(30, true); CHECK(chipWrites == 0 && chipRam[0x08] == 0);
    reboot(86400); CHECK(!FlightRestart); chipStill = false;
    // ... it counted, was stamped, and stops counting in flight: the stamp is cleared at the next look; a start a day later is not in flight
    reboot(0); fly(6, true); CHECK(chipRam[0x08] == 0xF5); chipStill = true; fly(3, true); CHECK(chipRam[0x08] == 0);
    fly(20, true); CHECK(chipRam[0x08] == 0); reboot(86400); CHECK(!FlightRestart); chipStill = false;
    // ... it counts again: proven by two looks, stamped again
    reboot(0); chipStill = true; fly(5, true); chipStill = false; fly(3, true); CHECK(chipRam[0x08] == 0xF5 && stampTime() >= chipSeconds - 2); reboot(4); CHECK(FlightRestart);
    // ---- 21. (the review) the first look of a power-on stamps nothing: the clock is not yet seen to count
    reboot(0); memset(chipRam, 0, sizeof chipRam); chipWrites = 0; fly(1, true); CHECK(chipWrites == 0 && chipTalks > 0); fly(1, true); CHECK(chipWrites == 1 && chipRam[0x08] == 0xF5);
    // ... two looks inside the same second (the round came a little early): too soon to say - no verdict, the look before stays the measure
    reboot(0); LedWasGreen = true; switchSafetyOn = false; SafetyON = false; Armed = true; MotorEnabled = true; chipWrites = 0;
    nowMs += 1000; chipSeconds += 1; FlightStampTick();                       // the first look
    nowMs += 990; FlightStampTick(); CHECK(chipWrites == 0);                  // the same second, 990 ms on: not "standing still", not yet "counting"
    nowMs += 1000; chipSeconds += 2; FlightStampTick(); CHECK(chipWrites == 1 && chipRam[0x08] == 0xF5 && stampTime() == chipSeconds);   // 1990 ms and two seconds on: it counts
    // ... one second short over two (a read a millisecond early): no verdict either - the stamp there stays, nothing is cleared; the next look settles it
    nowMs += 2000; chipSeconds += 1; FlightStampTick(); CHECK(chipWrites == 1 && chipRam[0x08] == 0xF5);                               // 2000 ms, one second: one out
    nowMs += 1000; chipSeconds += 2; FlightStampTick(); CHECK(chipWrites == 2 && stampTime() == chipSeconds);                          // 3000 ms, three seconds: it counts
    nowMs += 2000; chipSeconds += 4; FlightStampTick(); CHECK(chipWrites == 2);                                                        // 2000 ms, four seconds: one out the other way
    nowMs += 1000; chipSeconds += 0; FlightStampTick(); CHECK(chipWrites == 3 && stampTime() == chipSeconds);                          // 3000 ms, four seconds: it counts
    // ---- 22. (the review) THE CLOCK JUMPS in flight (it is put right, forwards or back): the stamp in the old count is cleared at the next look,
    //          the looks after prove the clock again, and the fresh stamp is in the new count
    for (int jump : {+45, -45, +3600, -3600, +4, -4}) {
        reboot(0); fly(6, true); CHECK(chipRam[0x08] == 0xF5);
        chipSeconds += jump; fly(2, true); CHECK(chipRam[0x08] == 0);          // the old stamp is gone at the first look after the jump
        fly(2, true); CHECK(chipRam[0x08] == 0xF5 && stampTime() >= chipSeconds - 2 && stampTime() <= chipSeconds);
        reboot(10); CHECK(FlightRestart && FlightRestartQuiet >= 10 && FlightRestartQuiet <= 12);
    }
    // ... a restart between the jump and the fresh stamp: the ground's rules (no stamp is trusted across a jump)
    reboot(0); fly(6, true); chipSeconds -= 20; fly(2, true); reboot(3); CHECK(!FlightRestart);
    // ---- 23. (the review) a clock that runs far too slow or far too fast is not "counting"
    reboot(0); memset(chipRam, 0, sizeof chipRam); LedWasGreen = true; switchSafetyOn = false; SafetyON = false; Armed = true; MotorEnabled = true; chipWrites = 0;
    for (int i = 0; i < 40; ++i) { nowMs += 1000; if (i % 5 == 4) chipSeconds += 1; FlightStampTick(); } CHECK(chipWrites == 0 && chipRam[0x08] == 0);   // one second in five
    reboot(0); LedWasGreen = true; Armed = true; MotorEnabled = true; chipWrites = 0;
    for (int i = 0; i < 40; ++i) { nowMs += 1000; chipSeconds += 5; FlightStampTick(); } CHECK(chipWrites == 0 && chipRam[0x08] == 0);                      // five seconds in one
    // (a clock only a little slow or fast cannot be told from a good one over a second or two: it is stamped, and its 30 s are as long as it makes them)
    // ---- 24. the link lost and found again in flight: the stamp stays and ages while it is lost; the first look after proves the clock over the whole gap
    reboot(0); fly(6, true); { const uint32_t was = stampTime(); LedWasGreen = false; for (int i = 0; i < 20; ++i) { nowMs += 1000; chipSeconds += 1; FlightStampTick(); } CHECK(chipRam[0x08] == 0xF5 && stampTime() == was);
      fly(1, true); CHECK(chipRam[0x08] == 0xF5 && stampTime() == was);        // (the look before the gap is too old to measure from: this one becomes the measure; the stamp there stays)
      fly(1, true); CHECK(stampTime() == chipSeconds); }
    // ---- 26. (the review's second pass) A LONG PAUSE ON THE GROUND with the transmitter left on, the chip and millis() a second apart by then (their
    //          crystals differ): the look before the pause is no measure - a good clock is stamped two rounds into the next flight, not "one second out" for ever
    for (int driftMs : {-1500, -600, +600, +1500}) {
        reboot(0); fly(30, true); switchSafetyOn = true; SafetyON = true; nowMs += 1000; chipSeconds += 1; FlightStampTick(); CHECK(chipRam[0x08] == 0);   // landed: the stamp cleared
        nowMs += 3600000 + driftMs; chipSeconds += 3600;                                                   // an hour on the bench, the two clocks drifting
        fly(1, true); CHECK(chipRam[0x08] == 0); fly(1, true); CHECK(chipRam[0x08] == 0xF5 && stampTime() == chipSeconds);
        reboot(5); CHECK(FlightRestart);
    }
    // ---- 25. (the review) a start that finds the chip STOPPED clears the stamp it cannot judge: flown, the power cut (no coin cell: the RAM kept, the clock
    //          stopped), switched on - the switch-off reason is used up at that start; the time arrives and starts the clock; a reset: NOT in flight
    reboot(0); fly(6, true); CHECK(chipRam[0x08] == 0xF5);
    chipHalted = true; reboot(2, OFF_BUTTON); CHECK(ClockDead && ClockHalted && !FlightRestart && chipRam[0x08] == 0);
    chipHalted = false; switchSafetyOn = true; SafetyON = true; LedWasGreen = false; nowMs += 1000; FlightStampTick();
    reboot(3, OFF_NONE, WATCHDOG); CHECK(!FlightRestart); switchSafetyOn = false;
    // ... a chip that did not answer at that start is not written to (it cannot be)
    reboot(0); fly(6, true); chipAnswers = false; chipWrites = 0; reboot(2); CHECK(chipWrites == 0); chipAnswers = true;
    printf("test_flightrestart: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''.replace('@BLOCK@', block)
with tempfile.TemporaryDirectory() as d:
    c = os.path.join(d, 't.cpp'); exe = os.path.join(d, 't'); open(c, 'w').write(prog)
    r = subprocess.run(['clang++', '-std=c++17', '-O1', '-g', '-fsanitize=address,undefined', '-Wno-writable-strings', '-w', '-o', exe, c], capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[:3000]); print('FAIL: test_flightrestart did not compile'); sys.exit(1)
    r = subprocess.run([exe], capture_output=True, text=True)
    sys.stdout.write(r.stdout); sys.stderr.write(r.stderr[:3000])
    sys.exit(r.returncode)
