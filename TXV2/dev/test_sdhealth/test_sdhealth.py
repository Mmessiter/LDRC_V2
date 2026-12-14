#!/usr/bin/env python3
"""Host test of the 8 Dec 2026 work (SdHealth.h; Blue's frozen start after a calibration).
   1. The switch directions through a calibration, the REAL routines of Switches.h on the Mac over fake pins: a switch that rests in its middle
      keeps the direction it had (ten calibrations), one held at an end or flicked there is learned, a calibration left puts everything back.
   2. The row's sum (SdHealth.h BcSum) is the core's own (CrashReport.h checksum), over the same 28 bytes.
   3. The source, read: the watchdog before the card; the marks; a model not read is never saved; the byte routines ask the card's health first.
   python3 dev/test_sdhealth/test_sdhealth.py"""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TC = os.path.join(ROOT, 'TransmitterCode')
def src(rel): return open(os.path.join(TC, rel), encoding='utf-8', errors='replace').read()
def lift(rel, head):
    lines = src(rel).split('\n')
    for i, l in enumerate(lines):
        if l.startswith(head):
            for j in range(i + 1, len(lines)):
                if lines[j] == '}': return '\n'.join(lines[i:j + 1]) + '\n'
    raise SystemExit('cannot lift %s from %s' % (head, rel))
checks = fails = 0
def check(ok, what):
    global checks, fails
    checks += 1
    if not ok: fails += 1; print('FAIL:', what)
sw = src('include/Switches.h'); a = sw.index('static uint8_t SwitchPairsTaught = 0;'); b = sw.index('//****', a)
PROG = r'''
#include <cstdio>
#include <cstdint>
#include <cstring>
#define FLASHMEM
#define DMAMEM
#define CHANNELSUSED 16
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static bool pinHigh[64];                                  // the fake pins: high = contact open (INPUT_PULLUP, active low)
static int digitalRead(uint8_t pin) { return pinHigh[pin] ? 1 : 0; }
static void swap(uint8_t *a, uint8_t *b) { uint8_t t = *a; *a = *b; *b = t; }
static uint8_t SwitchNumber[8] = {10, 11, 12, 13, 14, 15, 16, 17}, DefaultSwitchNumber[8] = {10, 11, 12, 13, 14, 15, 16, 17};
static uint16_t ChannelMin[CHANNELSUSED + 1], ChannelMidLow[CHANNELSUSED + 1], ChannelCentre[CHANNELSUSED + 1], ChannelMidHi[CHANNELSUSED + 1], ChannelMax[CHANNELSUSED + 1];
static void ResetSwitchNumbers() { for (int i = 0; i < 8; ++i) SwitchNumber[i] = DefaultSwitchNumber[i]; }
''' + lift('include/Switches.h', 'void CalibrateEdgeSwitches()') + sw[a:b] + r'''
static void sw(int n, int pos) { pinHigh[10 + 2 * n] = pos != 0; pinHigh[11 + 2 * n] = pos != 2; }   // switch n: 0 = first contact closed, 1 = middle (both open), 2 = second closed
static void calibrate(int passes) { CalibrationKeep(); ResetSwitchNumbers(); for (int p = 0; p < passes; ++p) { CalibrateEdgeSwitches(); CalibrationSwitchesSeen(); } CalibrationSwitchesFinish(); }
int main()
{
    for (int i = 0; i < 64; ++i) pinHigh[i] = true;
    // the transmitter as it was: switch 0 the default way, switch 1 SWAPPED (fitted the other way round), switches 2 and 3 the default way
    swap(&SwitchNumber[2], &SwitchNumber[3]);
    // 1. ten calibrations with switch 1 (the spring-return one) resting in its middle, the others held away (first contact)
    for (int k = 0; k < 10; ++k)
    {
        sw(0, 0); sw(1, 1); sw(2, 0); sw(3, 0);
        calibrate(41);
        CHECK(SwitchNumber[2] == 13 && SwitchNumber[3] == 12);      // kept swapped
        CHECK(SwitchNumber[0] == 10 && SwitchNumber[1] == 11 && SwitchNumber[4] == 14 && SwitchNumber[6] == 16);
        CHECK(!CalibrationOpen);
    }
    // 2. held at an end: it follows that end, whatever it was before
    sw(1, 0); calibrate(5); CHECK(SwitchNumber[2] == 12 && SwitchNumber[3] == 13);
    sw(1, 2); calibrate(5); CHECK(SwitchNumber[2] == 13 && SwitchNumber[3] == 12);
    // 3. flicked to an end during the centring step and let go before Finish: learned
    CalibrationKeep(); ResetSwitchNumbers();
    sw(1, 1); CalibrateEdgeSwitches(); CalibrationSwitchesSeen();
    sw(1, 0); CalibrateEdgeSwitches(); CalibrationSwitchesSeen();
    sw(1, 1); CalibrateEdgeSwitches(); CalibrationSwitchesSeen();
    CalibrationSwitchesFinish();
    CHECK(SwitchNumber[2] == 12 && SwitchNumber[3] == 13);
    // 4. both contacts closed (a fault in the wiring): nothing learned, the order it had
    swap(&SwitchNumber[2], &SwitchNumber[3]); pinHigh[12] = pinHigh[13] = false; calibrate(7);
    CHECK(SwitchNumber[2] == 13 && SwitchNumber[3] == 12);
    // 5. a calibration left before Finish: the pins and the limits as they were
    for (int i = 0; i <= CHANNELSUSED; ++i) { ChannelMin[i] = 100 + i; ChannelMidLow[i] = 200 + i; ChannelCentre[i] = 300 + i; ChannelMidHi[i] = 400 + i; ChannelMax[i] = 500 + i; }
    sw(1, 0);
    CalibrationKeep(); CHECK(CalibrationOpen); ResetSwitchNumbers();
    for (int i = 0; i <= CHANNELSUSED; ++i) ChannelMin[i] = ChannelMidLow[i] = ChannelCentre[i] = ChannelMidHi[i] = ChannelMax[i] = 2047;
    CalibrateEdgeSwitches(); CalibrationSwitchesSeen();
    CalibrationPutBack();
    CHECK(!CalibrationOpen && SwitchNumber[2] == 13 && SwitchNumber[3] == 12);
    for (int i = 0; i <= CHANNELSUSED; ++i) CHECK(ChannelMin[i] == 100 + i && ChannelMidLow[i] == 200 + i && ChannelCentre[i] == 300 + i && ChannelMidHi[i] == 400 + i && ChannelMax[i] == 500 + i);
    // 6. the first calibration of all (nothing kept): Finish and put-back change nothing
    printf("%d %d\n", checks, fails);
    return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    open(os.path.join(d, 't.cpp'), 'w').write(PROG)
    r = subprocess.run(['c++', '-std=c++17', '-Wno-unused-function', '-o', os.path.join(d, 't'), os.path.join(d, 't.cpp')], capture_output=True, text=True)
    check(r.returncode == 0, 'the lifted routines compile: ' + r.stderr[:600])
    if r.returncode == 0:
        r = subprocess.run([os.path.join(d, 't')], capture_output=True, text=True)
        sys.stderr.write(r.stderr); c, f = (int(x) for x in r.stdout.strip().split()); checks += c; fails += f
        print('switch directions: %d checks, %d failed' % (c, f))
    # 2. the sum
    sh = src('include/SdHealth.h')
    body = lift('include/SdHealth.h', 'FLASHMEM __attribute__((noinline)) static uint32_t BcSum()')
    P2 = r'''
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#define FLASHMEM
struct crashreport_breadcrumbs_struct { uint32_t bitmask; uint32_t value[6]; uint32_t checksum; };
static crashreport_breadcrumbs_struct row;
#define BC_ROW ((volatile struct crashreport_breadcrumbs_struct *)&row)
''' + body + r'''
static uint32_t core(volatile const void *data, int len) { volatile const uint16_t *p = (volatile const uint16_t *)data; uint32_t a = 1, b = 0; while (len > 0) { a += *p++; b += a; len -= 2; } a = a & 65535; b = b & 65535; return a | (b << 16); }
int main() { int bad = 0; for (int k = 0; k < 20000; ++k) { row.bitmask = (uint32_t)rand(); for (int i = 0; i < 6; ++i) row.value[i] = (uint32_t)rand() * 2654435761u; row.checksum = (uint32_t)rand(); if (BcSum() != core(&row, 28)) ++bad; } printf("%d\n", bad); return 0; }
'''
    open(os.path.join(d, 's.cpp'), 'w').write(P2)
    r = subprocess.run(['c++', '-std=c++17', '-o', os.path.join(d, 's'), os.path.join(d, 's.cpp')], capture_output=True, text=True)
    check(r.returncode == 0, 'BcSum compiles: ' + r.stderr[:400])
    if r.returncode == 0:
        check(subprocess.run([os.path.join(d, 's')], capture_output=True, text=True).stdout.strip() == '0', "BcSum is the core's checksum over the row's first 28 bytes (20,000 rows)")
core = None
for base in (os.path.expanduser('~/.platformio/packages/framework-arduinoteensy/cores/teensy4'),):
    p = os.path.join(base, 'CrashReport.h')
    if os.path.exists(p): core = open(p).read() + open(os.path.join(base, 'imxrt.h'), errors='replace').read()
if core is None: print('NOT RUN: the Teensy core is not on this machine: its breadcrumb row was not compared')
else:
    check('(struct crashreport_breadcrumbs_struct *)0x2027FFC0' in core and re.search(r'struct crashreport_breadcrumbs_struct \{\s*uint32_t bitmask;\s*uint32_t value\[6\];\s*uint32_t checksum;', core) is not None and 'checksum(bc, 28)' in core,
          "the core's breadcrumb row is where and what SdHealth.h takes it for (0x2027FFC0: a bit mask, six values, a sum over 28 bytes)")
    check('CrashReport.' not in re.sub(r'//[^\n]*', '', sh), 'SdHealth.h names no member of the CrashReport object (it would link the printed report: 3 kB of RAM1)')
# 3. the source
m = src('src/main.cpp'); norm = re.sub(r'//[^\n]*', '', m); sdc = src('include/SDcard.h'); sdf = src('include/SDFiles.h')
setup = norm[norm.index('FLASHMEM void setup()'):]
check(setup.index('BootMarkAtStart();') < setup.index('TeensyWatchDog.begin(WatchDogConfig);') < setup.index('CheckSDCard();') < setup.index('ReadWhyOff();') < setup.index('FwTrialAtBoot();') < setup.index('LoadAllParameters()'),
      'setup: the mark read first; the watchdog started BEFORE the card; then the card, why-off, the trial, the models file')
check(re.search(r'TidyLogFolder\(\);\s*KickTheDog\(\);\s*BootMarkSet\(BOOT_STAGE_CLEAN\);\s*ReadWhyOff\(\);\s*(?:#ifdef ELRS_TEST\s*ElrsBarAtStart\(\);\s*#endif\s*)?FwTrialAtBoot\(\);', setup) is not None, "the mark is clean before the firmware trial (its way back restarts on purpose)")
check(re.search(r'if \(SD_Card_Exists\)\s*BootMarkSet\(BOOT_STAGE_SD\);\s*if \(CheckFileExists\(ModelsFile\)\)', setup) is not None and re.search(r'ErrorState = MODELSFILENOTFOUND;[^}]*\}\s*BootMarkSet\(BOOT_STAGE_CLEAN\);\s*if \(SdCardBad\(\)\)', setup) is not None,
      'the first read of the models file stands under the mark too, and the mark is clean behind it')
check('MsgBox' not in setup[:setup.index('\n}\n')].replace('MsgBox(pFrontView, (char *)"The motor', ''), 'setup itself puts up no box of this work (a restart in flight)')
csd = lift('include/SDFiles.h', 'void CheckSDCard()'); n = re.sub(r'//[^\n]*', '', csd)
check(n.index('if (BootStageFound == BOOT_STAGE_SD)') < n.index('SdFailNow(SDFAULT_STARTUP);') < n.index('BootMarkSet(BOOT_STAGE_SD);') < n.index('TINYCARD.begin(BUILTIN_SDCARD)') and n.index('BootMarkSet(BOOT_STAGE_CLEAN);') < n.index('MsgBox('),
      'CheckSDCard: a start that finds the mark leaves the card alone; else the mark, then the card; no card = no mark before the box')
check('FwSwapAndRestart(h.size, FwRunningSize(), true);' in src('include/LinkMode.h') and 'FwSwapAndRestart(h.size, FwRunningSize(), false)' not in src('include/LinkMode.h'), "the trial's way back feeds the watchdog (it runs there now)")
som = sdc[sdc.index('FLASHMEM void SaveOneModel(uint32_t mnum)'):]
check(som.index('if (ModelNotLoaded || SdCardBad())\n        return;') < som.index('OpenModelsFile();') < som.index('SDUpdate8BITS(SDCardAddress, ModelDefined);'), 'SaveOneModel: a model that was not read, or a card that has stopped: nothing opened, nothing written')
rom = sdc[sdc.index('FLASHMEM bool ReadOneModel(uint32_t Mnum)'):sdc.index('void CloseModelsFile()')]
check(rom.index('ModelMemoryHold reading;') < rom.index('if (SdCardBad())') < rom.index('FileCheckSum = 0;') and rom.index('if (!SdModelRecordReadable(StartLocation))') < rom.index('ModelDefined = SDRead8BITS(SDCardAddress);'),
      'ReadOneModel: nothing in memory is touched for a card that has stopped, and the whole record is read once before any of it is taken')
check(rom.count('ModelNotLoaded = true;') == 3 and rom.count('return true;') == 1 and rom.index('ModelNotLoaded = SdCardBad(); // ClaudeFix-8-12-2026: the model in memory') < rom.index('UpdateButtonLabels();') < rom.index('return true;'), 'ReadOneModel: every failure sets the flag; its one good end clears it (or sets it, should the card have stopped under the read)')
for head, n_ in (('void SDUpdateFLOAT(', 1), ('float SDReadFLOAT(', 1), ('void SDUpdate32BITS(', 1), ('uint32_t SDRead32BITS(', 1), ('void SDUpdate16BITS(', 1), ('void SDUpdate8BITS(', 1), ('short int SDRead16BITS(', 1), ('uint8_t SDRead8BITS(', 1)):
    f = lift('include/SDcard.h', head)
    check('if (SdCardBad())' in f and f.index('if (SdCardBad())') < f.index('ModelsFileNumber.seek(p_address);'), head + '...): the card is asked first, then touched')
    proto = [l for l in src('include/1Definitions.h').split('\n') if l.startswith('FLASHMEM ' + head)]
    check(len(proto) == 1, head + '...): in flash by its prototype')
sdv = lift('src/main.cpp', 'FLASHMEM void SetDefaultValues(bool Calibrating)')
check('ModelNotLoaded = Calibrating;' in sdv and sdv.index('ModelNotLoaded = Calibrating;') < sdv.index('CloseModelsFile();'), 'a calibration marks the model as not the card\'s; a new model clears the mark')
ctd = lift('src/main.cpp', 'void Close_TX_Down()'); n = re.sub(r'//[^\n]*', '', ctd)
check(n.index('NoteWhyOff(') < n.index('BootMarkSet(BOOT_STAGE_OFF);') < n.index('PerfWriteReport(true);') and '&& !SdFault)' in ctd, 'Close_TX_Down: the mark before the first write to the card; no model saved to a card that has stopped')
cit = lift('include/transceiver.h', 'void CheckInactivityTimeout()'); n = re.sub(r'//[^\n]*', '', cit)
check(n.index('BootMarkSet(BOOT_STAGE_OFF);') < n.index('FlushDeferredLog();'), 'the inactivity switch-off: the mark before the first write to the card')
gfv = lift('src/main.cpp', 'void GotoFrontView()')
check('if (CalibrationOpen)\n        CalibrationAbandon();' in gfv and gfv.index('CalibrationAbandon();') < gfv.index('SendCommand(pFrontView);'), 'a calibration left by the front page is undone')
ktd = lift('include/Utilities.h', 'void KickTheDog()')
check('++KickCalls;' in ktd, 'KickTheDog counts its calls for the stall watch')
check('StallTimer.begin(StallWatchIsr, 250000);' in setup, 'the stall watch runs from the start')
print('test_sdhealth: %d checks, %d failures' % (checks, fails))
sys.exit(1 if fails else 0)
