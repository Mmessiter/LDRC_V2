#!/usr/bin/env python3
"""Host test of B130 (Malcolm, 19 Oct 2026: "I have an idea for allowing the transmitter to support six banks rather than only
four ... the switch would select bank 4 only if the switch handling banks 1, 2 & 3 is in the Bank 1 position. Thus, it would
convert that switch in selecting banks 4, 5, 6" - and "using six or four banks could become an option").
  1. The model file. Banks 5 and 6 have no room in the record, so they live in a block of their own (SDcard.h BanksBlockBuild /
     BanksBlockTake): in-line in a .MOD, in /banks56/<slot>.b56 for models.dat, with a four-byte header in the record. Here the
     real ReadModelExtension / SaveModelExtension (and their helpers) run over a fake card beside B129's (git show HEAD), over
     random curves, both max ranges and both kinds of file:
       - a FOUR-bank model saves exactly the bytes B129 saved, and reads the same curves back (a firmware before B130 reads a
         B130 file, and B130 reads an old one: no change for a model that never chose six banks);
       - a six-bank .MOD carries banks 5 and 6 in-line and reads back whole; B129's reader takes its curves and ignores the rest;
       - a six-bank model in models.dat writes the banks file and the header; the file is taken only whole, sound and named
         for this model (a bad checksum, another model's name, no file: banks 5 and 6 are bank 4's twins, named after the four);
       - Six banks turned off keeps the file; turned on again takes it back (nothing lost);
       - (B217) every slot, 1 to 90, has its OWN file: to B216 the record's place was kept in 16 bits and from slot 23 on the
         file's number was a low slot's (23 gave 1, 24 gave 2 ...). A file that firmware wrote for a high slot is read when the
         slot's own gives nothing, and taken only under this model's name; the next save writes the slot's own file and leaves
         the old one alone; the slot's own file, once there, is the one read. The B113 fallback looks in the slot's own record.
  2. The switches (Switches.h ReadBankSwitch / ReadAutoAndMotorSwitch): with four banks, as ever; with six, the 'Bank 4 & Motor'
     switch's mid and near positions pick 4, 5 or 6 by the 'Banks 1 2 3' switch; a block on bank changes holds; the motor
     follows the switch regardless.
  3. The buddy byte (BuddyWireless.h): banks 1 to 6 and rates 1 to 4 travel and come back; a pupil on four banks takes 4 for 5
     and 6.
  4. The settings guard (FlightGuard.h ControlFingerprint): B129's and B130's, over the same random four-bank setups, give the
     same number (the update is compared and kept); with six banks on, a different one.
  5. Sources and pages: the file loops stay at four, the pages and help say six, the clips are on the card.
   python3 dev/test_banks/test_banks.py"""
import json, os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TC = os.environ.get('TXV1B_TC', os.path.join(ROOT, 'TransmitterCode'))
MNOTE_C = '\nstatic std::map<int, std::vector<uint8_t>> noteFiles; static int noteReads = 0, noteWrites = 0;\nbool MNoteCardRead(uint8_t slot, uint8_t *blk) { ++noteReads; auto it = noteFiles.find(slot); if (it == noteFiles.end() || it->second.size() != 195) return false; memcpy(blk, it->second.data(), 195); return true; }\nbool MNoteCardWrite(uint8_t slot, const uint8_t *blk) { ++noteWrites; noteFiles[slot] = std::vector<uint8_t>(blk, blk + 195); return true; }\nbool MNoteCardRemove(uint8_t slot) { ++noteWrites; noteFiles.erase(slot); return true; }\n#include "' + os.path.join(TC, 'include', 'ModelNote.h') + '"\n'   # B216: the model's note (the real routines, over a fake card's /notes)

SCREEN = os.path.join(ROOT, '..', 'ESP32-board2', 'board4', 'nextion-emulator')
checks = fails = 0
def check(c, what):
    global checks, fails
    checks += 1
    if not c:
        fails += 1
        print('FAIL:', what)
def src(rel): return open(os.path.join(TC, rel), encoding='utf-8', errors='replace').read()
def lift_from(text, head, rename=None):
    lines = text.split('\n')
    for i, l in enumerate(lines):
        if l.startswith(head):
            for j in range(i + 1, len(lines)):
                if lines[j] == '}':
                    out = '\n'.join(lines[i:j + 1]) + '\n'
                    return out if not rename else out.replace(rename[0], rename[1])
    raise SystemExit('cannot lift ' + head)
def lift(rel, head, rename=None): return lift_from(src(rel), head, rename)
def lift_old(text, head, rename=None):   # B149: the committed source may carry a FLASHMEM on the heading (it does since B149)
    try: return lift_from(text, head, rename)
    except SystemExit: return lift_from(text, 'FLASHMEM ' + head, rename)
def one_liner(text, head):
    for l in text.split('\n'):
        if l.startswith(head): return l + '\n'
    raise SystemExit('cannot find ' + head)
def old_ref():   # B216: "the firmware before" is the one before the model's note (the commit before ModelNote.h came) - the note's own scenarios need a
    # firmware that knows nothing of it; with the note not yet committed that is HEAD, as it always was
    r = subprocess.run(['git', 'log', '--diff-filter=A', '--format=%H', '--', 'TransmitterCode/include/ModelNote.h'], cwd=ROOT, capture_output=True, text=True)
    sha = r.stdout.split()
    return sha[-1] + '^' if sha else 'HEAD'
OLD_REF = old_ref()
def old_source(rel):
    r = subprocess.run(['git', 'show', OLD_REF + ':TransmitterCode/' + rel], cwd=ROOT, capture_output=True, text=True)
    if r.returncode: raise SystemExit('git show failed: ' + r.stderr)
    return r.stdout
def build_run(name, prog, defines=()):
    with tempfile.TemporaryDirectory() as d:
        cpp = os.path.join(d, name + '.cpp'); open(cpp, 'w').write(prog)
        r = subprocess.run(['clang++', '-std=c++17', '-O1', '-w'] + ['-D' + x for x in defines] + ['-o', os.path.join(d, name), cpp], capture_output=True, text=True)
        if r.returncode:
            print(r.stderr[:4000]); raise SystemExit(name + ' does not compile on the host')
        r = subprocess.run([os.path.join(d, name)], capture_output=True, text=True)
        sys.stdout.write(r.stdout); sys.stderr.write(r.stderr)
        return r.returncode, r.stdout

defs1 = src('include/1Definitions.h'); sdc = src('include/SDcard.h'); util = src('include/Utilities.h'); sw = src('include/Switches.h')
sdc_old = old_source('include/SDcard.h'); fg = src('include/FlightGuard.h'); fg_old = old_source('include/FlightGuard.h')
START_TYPE = re.search(r'^(u?int\d*_t|int) StartLocation = 0;', src('include/1Definitions.h'), re.M).group(1)   # B217: the harness keeps the record's place in the firmware's own type
DEFS = '\n'.join(l for l in defs1.split('\n') if re.match(r'#define (TX_EXT_MAGIC|TX_EXT_MAGIC2|TX_EXT_MAGIC3|TX_EXT_MAGIC4|CURVE_POINTS_MAX|CURVE_STORE_MAX|CURVE_UNSET|BANKS_USED|BANKS_IN_FILE|BANK_NAMES_N|CHANNELSUSED|MAXMODELNUMBER|TXSIZE|MODELSIZE|DEFAULT_EXPO|EXPONENTIALCURVES|MAXMIXES|BYTESPERMACRO|MAXMACROS) ', l)) + '\n'
DEFS += '\n'.join(l for l in sdc.split('\n') if l.startswith('#define MODEL_EXT_OFFSET_B113 ') or l.startswith('#define MODEL_EXT2_') or l.startswith('#define TX_EXT_MAGIC7') or l.startswith('#define TX_EXT_MAGIC8') or l.startswith('#define BANKS_BLOCK_LEN')) + '\n'
for want in ('BANKS_USED 6', 'BANKS_IN_FILE 4', 'BANK_NAMES_N 38', 'BANKS_BLOCK_LEN', 'TX_EXT_MAGIC7 0xC7', 'TX_EXT_MAGIC8 0xC8', 'MODELSIZE 1024 * 3'):
    check(want in DEFS, 'the define ' + want)
EDITED_SRC = (lambda t: '\n'.join(l.split('//')[0].rstrip() for l in t.split('\n') if l.startswith(('#define TX_EXT_MAGIC10 ', '#define MODEL_EDITED_LEN '))) + '\n' + ''.join((lambda h: (lambda ls, i: '\n'.join(ls[i:ls.index('}', i) + 1]) + '\n')(t.split('\n'), next(k for k, l in enumerate(t.split('\n')) if l.startswith(h))))(h) for h in ('static void ModelEditedBuild(', 'static uint32_t ModelEditedTake(')))(open(os.path.join(TC, 'include', 'SDcard.h'), encoding='utf-8', errors='replace').read())   # B212: the edited-time block's two numbers and two routines, as SDcard.h has them
COMMON = r'''
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <map>
#define FLASHMEM
#define FASTRUN
#define DMAMEM
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)
''' + DEFS + r'''
static uint32_t seed = 20261019;
static uint32_t rnd() { seed = seed * 1103515245u + 12345u; return seed >> 8; }
'''
# ------------------------------------------------------------------------------------------------------------ 1. the model file
P1 = COMMON + r'''
int Trims[BANKS_USED + 1][CHANNELSUSED + 1];
uint8_t Exponential[BANKS_USED + 1][CHANNELSUSED + 1], InterpolationTypes[BANKS_USED + 1][CHANNELSUSED + 1], ServoSpeed[BANKS_USED + 1][CHANNELSUSED + 1];
uint8_t CurvePointCount[CHANNELSUSED + 1], CurvePoint[BANKS_USED + 1][CHANNELSUSED + 1][CURVE_POINTS_MAX], CurveStore[BANKS_USED + 1][CHANNELSUSED + 1][CURVE_STORE_MAX];
uint8_t BanksInUse[BANKS_USED] = {0, 1, 2, 3, 32, 33}, DualRateRate[BANKS_USED + 1];
char ModelName[40] = "Havok"; uint32_t ModelNumber = 1;
bool SixBanks = false, SingleModelFlag = false; uint8_t MaxRangeNarrow = 0;
static bool ModelCrcOn = false, MarkBackedUp = false; static uint32_t ModelCrcAcc = 0xFFFFFFFFu, ModelContentCrc = 0, ModelBackupCrc = 0, ModelBackupEpoch = 0, ModelEditedEpoch = 0;   // (B170: the mark)
// the card, as SdFat behaves (test_curve_points): a seek beyond the end fails and the position stays; a write at the end appends
static std::vector<uint8_t> card; static long FileCheckSum = 0; static bool DoingCheckSm = false; static ''' + START_TYPE + ''' StartLocation = 0; static int SDCardAddress = 0;   // (B217: StartLocation as the firmware declares it - it was 16 bits wide to B216, and wrapped from slot 23 on)
static size_t cardPos = 0; static int seekWriteFails = 0;
struct FakeFile { size_t size() { return card.size(); } };
static FakeFile ModelsFileNumber;
static bool cardSeek(size_t a) { if (a > card.size()) return false; cardPos = a; return true; }
static uint8_t SDRead8BITS(int a) { cardSeek((size_t) a); const uint8_t r = cardPos < card.size() ? card[cardPos++] : 255; if (!DoingCheckSm) FileCheckSum += r * (a + 1); return r; }
static void SDUpdate8BITS(int a, uint8_t v) { if (!cardSeek((size_t) a)) ++seekWriteFails; if (!DoingCheckSm) FileCheckSum += v * (a + 1); if (cardPos >= card.size()) card.resize(cardPos + 1, 0); card[cardPos++] = v; }
// the banks files
static std::map<int, std::vector<uint8_t>> bankFiles; static int bankWrites = 0, bankReads = 0;
bool BanksFileRead(uint8_t slot, uint8_t *blk, int n) { ++bankReads; auto it = bankFiles.find(slot); if (it == bankFiles.end() || (int) it->second.size() != n) return false; memcpy(blk, it->second.data(), n); return true; }
bool BanksFileWrite(uint8_t slot, const uint8_t *blk, int n) { ++bankWrites; bankFiles[slot] = std::vector<uint8_t>(blk, blk + n); return true; }
''' + MNOTE_C + r'''
static bool CurveCountOk(uint8_t n) { return n == 3 || n == 5 || n == 7 || n == 9; }
''' + lift('include/Utilities.h', 'uint8_t CurveN(uint8_t ch)') + 'uint8_t CurveMid(uint8_t n) { return (n - 1) / 2; }\n' \
   + lift('include/Utilities.h', 'uint8_t CurveStorePos(uint8_t n, uint8_t k)') + lift('include/Utilities.h', 'void CurveStoreSync(uint8_t b, uint8_t ch)') + lift('include/Utilities.h', 'void CurveStoreClear(uint8_t b, uint8_t ch)') \
   + lift('include/SDcard.h', 'static uint8_t Ext2Sum(') + lift('include/SDcard.h', 'static void ModelCrcByte(') + lift('include/SDcard.h', 'static void ModelCrcFold(') + 'static uint32_t fakeNow = 0; static uint32_t BackupEpochNow() { return fakeNow >= 1704067200u ? fakeNow : 0; }   // (B212: the clock, set by the test; 2024 or later as SDcard.h has it)\n' + '#define MODEL_MARK_LEN 15\n#define TX_EXT_MAGIC9 0xC9\n' + EDITED_SRC + one_liner(sdc, '#define MODEL_MARK_FLOOR') + lift('include/SDcard.h', 'static bool ModelMarkInWindow(') + 'struct File { const std::vector<uint8_t> *v; size_t p; void seek(size_t x) { p = x; } int read() { return p < v->size() ? (*v)[p++] : -1; } }; static int dogKicks = 0; static void KickTheDog() { ++dogKicks; }\n' + lift('include/MenuOptions.h', 'FLASHMEM static uint32_t ModFileEditedEpoch(File &f)') + one_liner(sdc, 'static uint8_t BanksSlot()') + one_liner(sdc, 'static uint8_t BanksSlotOld(') \
   + lift('include/SDcard.h', 'FLASHMEM void BanksCopy(') + lift('include/SDcard.h', 'FLASHMEM static void BanksFromFour()') \
   + lift('include/SDcard.h', 'FLASHMEM static int BanksBlockBuild(') + lift('include/SDcard.h', 'FLASHMEM static bool BanksBlockTake(') + lift('include/SDcard.h', 'FLASHMEM static bool BanksFromFile(') \
   + lift('include/SDcard.h', 'FLASHMEM void SixBanksSet(') + lift('include/SDcard.h', 'FLASHMEM void ReadModelExtension()') + lift('include/SDcard.h', 'FLASHMEM void SaveModelExtension()') \
   + 'static uint8_t DualRateValue = 100; static uint16_t ReversedChannelBITS = 0; static int savesSeen = 0, seenClears = 0; static void SaveOneModel(uint32_t) { ++savesSeen; } static void GetCurveDots(uint8_t, uint16_t) {} static void AdjSeenClear() { ++seenClears; } static uint8_t BanksCount() { return SixBanks ? 6 : 4; }\n' + lift('include/Utilities.h', 'void CurveSetStraight(uint8_t b, uint8_t ch, uint8_t lo, uint8_t hi)') \
   + '#define MINMICROS 500\n#define MAXMICROS 2500\nstatic uint32_t millis() { return 0; }\nstatic uint8_t SourceOfOutput(uint8_t o) { return o; }\nstatic uint16_t CurveMicros(uint8_t d) { const uint32_t lo = MaxRangeNarrow ? 945 : 500, hi = MaxRangeNarrow ? 2055 : 2500; return (uint16_t)(lo + ((uint32_t)d * (hi - lo) + 90) / 180); }\n' \
   + lift('include/RF_Adjust.h', 'FLASHMEM static int AdjFcUs(') + 'static int AdjTxBankUs(int ch0, int bank) { int v = CurveMicros(CurvePoint[bank][ch0][0]); if (ReversedChannelBITS & (1 << ch0)) v = MAXMICROS - (v - MINMICROS); return AdjFcUs((uint16_t)v); }\n' \
   + one_liner(src('include/RF_Adjust.h'), 'static uint32_t AdjSeenHoldUntil') + one_liner(src('include/RF_Adjust.h'), 'struct AdjUndoRec') + one_liner(src('include/RF_Adjust.h'), '#define ADJ_UNDO_MAX') + one_liner(src('include/RF_Adjust.h'), 'DMAMEM static AdjUndoRec AdjUndo') + one_liner(src('include/RF_Adjust.h'), 'static int AdjUndoN') \
   + lift('include/RF_Adjust.h', 'FLASHMEM static void AdjUndoKeep(') + lift('include/RF_Adjust.h', 'FLASHMEM static void AdjModelRevert(') + lift('include/RF_Adjust.h', 'FLASHMEM static void AdjModelCommit(') \
   + lift('include/RF_Adjust.h', 'FLASHMEM static int AdjHeightUs(') + lift('include/RF_Adjust.h', 'FLASHMEM static int AdjHeightFor(') + lift('include/RF_Adjust.h', 'FLASHMEM static void AdjSpaceBanks(') \
   + lift_old(sdc_old, 'void ReadModelExtension()', ('void ReadModelExtension()', 'void ReadModelExtensionOld()')) \
   + lift_old(sdc_old, 'void SaveModelExtension()', ('void SaveModelExtension()', 'void SaveModelExtensionOld()')) + r'''
// helpers
static const int SEQ = 2111;   // the checked sequence and its checksum, as measured on a real models.dat (19 Oct 2026)
static void randomCurve(int b, int ch, int n) { CurvePointCount[ch] = (uint8_t) n; for (int k = 0; k < CURVE_POINTS_MAX; ++k) CurvePoint[b][ch][k] = k < n ? (uint8_t) (rnd() % 181) : 0; CurveStoreClear(b, ch); CurveStoreSync(b, ch); for (int s = 0; s <= 8; s += 2) if (CurveStore[b][ch][s] == CURVE_UNSET) CurveStore[b][ch][s] = (uint8_t) (rnd() % 181); }   // (the five of old are always in the store: a model starts from them)
static void randomModel(bool six) {   // a model in memory: counts, curves in every bank, trims etc. of banks 5 and 6 random when six
    for (int ch = 0; ch < CHANNELSUSED; ++ch) {
        const int n = (int[]){3, 5, 5, 7, 9}[rnd() % 5];
        for (int b = 1; b <= BANKS_USED; ++b) randomCurve(b, ch, n);
        if (rnd() % 3 == 0) { const int b = 1 + rnd() % BANKS_USED; for (int tries = 0; tries < 40; ++tries) { const int s = rnd() % CURVE_STORE_MAX; if (CurveStore[b][ch][s] == CURVE_UNSET) { CurveStore[b][ch][s] = (uint8_t) (rnd() % 181); break; } } }   // (a height remembered for another count: a slot the count does not use)
    }
    for (int b = 0; b <= BANKS_USED; ++b) for (int i = 0; i < CHANNELSUSED + 1; ++i) {
        Trims[b][i] = 40 + rnd() % 81; ServoSpeed[b][i] = 1 + rnd() % 100; Exponential[b][i] = 1 + rnd() % 200; InterpolationTypes[b][i] = rnd() % 3;
    }
    for (int b = 0; b < BANKS_USED; ++b) { BanksInUse[b] = rnd() % BANK_NAMES_N; DualRateRate[b] = rnd() % 4; }
    MaxRangeNarrow = rnd() % 2; SixBanks = six;
}
struct Snap { int tr[2][CHANNELSUSED]; uint8_t sp[2][CHANNELSUSED], ex[2][CHANNELSUSED], it[2][CHANNELSUSED], st[2][CHANNELSUSED][CURVE_STORE_MAX], pt[2][CHANNELSUSED][CURVE_POINTS_MAX], nm[2], dr[2]; uint8_t four[4][CHANNELSUSED + 1][CURVE_POINTS_MAX]; uint8_t range; };
static Snap snap() { Snap s; for (int b = 0; b < 2; ++b) { s.nm[b] = BanksInUse[4 + b]; s.dr[b] = DualRateRate[4 + b]; for (int c = 0; c < CHANNELSUSED; ++c) { s.tr[b][c] = Trims[5 + b][c]; s.sp[b][c] = ServoSpeed[5 + b][c]; s.ex[b][c] = Exponential[5 + b][c]; s.it[b][c] = InterpolationTypes[5 + b][c]; memcpy(s.st[b][c], CurveStore[5 + b][c], CURVE_STORE_MAX); memcpy(s.pt[b][c], CurvePoint[5 + b][c], CURVE_POINTS_MAX); } } memcpy(s.four, &CurvePoint[1][0][0], sizeof(s.four)); s.range = MaxRangeNarrow; return s; }
static bool sameFiveSix(const Snap &s) { const Snap now = snap(); return memcmp(&s, &now, offsetof(Snap, four)) == 0; }
static bool sameFour(const Snap &s) { return memcmp(s.four, &CurvePoint[1][0][0], sizeof(s.four)) == 0 && s.range == MaxRangeNarrow; }
static void scramble56() { for (int b = 5; b <= 6; ++b) for (int c = 0; c < CHANNELSUSED + 1; ++c) { Trims[b][c] = 77; ServoSpeed[b][c] = 33; Exponential[b][c] = 44; InterpolationTypes[b][c] = 1; memset(CurveStore[b][c], 3, CURVE_STORE_MAX); memset(CurvePoint[b][c], 4, CURVE_POINTS_MAX); } BanksInUse[4] = BanksInUse[5] = 9; DualRateRate[4] = DualRateRate[5] = 2; }
static void record(int fileSize, int start) { card.assign(fileSize, 0); for (int i = 0; i < SEQ; ++i) card[start + i] = (uint8_t) rnd(); StartLocation = start; SDCardAddress = start + SEQ; FileCheckSum = 0; seekWriteFails = 0; }
static void freshMod() { card.clear(); for (int i = 0; i < SEQ; ++i) card.push_back((uint8_t) rnd()); StartLocation = 0; SDCardAddress = SEQ; FileCheckSum = 0; seekWriteFails = 0; SingleModelFlag = true; }
static bool fourTwins() { for (int b = 5; b <= 6; ++b) for (int c = 0; c < CHANNELSUSED + 1; ++c) if (Trims[b][c] != Trims[4][c] || ServoSpeed[b][c] != ServoSpeed[4][c] || Exponential[b][c] != Exponential[4][c] || InterpolationTypes[b][c] != InterpolationTypes[4][c] || memcmp(CurveStore[b][c], CurveStore[4][c], CURVE_STORE_MAX) || memcmp(CurvePoint[b][c], CurvePoint[4][c], CURVE_POINTS_MAX)) return false; return true; }
int main()
{
    CHECK(BANKS_BLOCK_LEN == 582);
    CHECK(SEQ + 3 + MODEL_EXT2_LEN + 4 <= MODELSIZE);                 // the header after the curves' block is still inside the record
    CHECK(SEQ + 3 + MODEL_EXT2_LEN + 4 + MODEL_MARK_LEN + MODEL_EDITED_LEN <= MODELSIZE); // (B170: and the mark after it; B212: and the edited time after that)
    CHECK(SEQ + 3 + MODEL_EXT2_LEN + 4 + BANKS_BLOCK_LEN > MODELSIZE); // (and the block would not be: hence the file of its own)
    // ---- a. four banks: B130 writes what B129 wrote, in a fresh .MOD and in a models.dat record, once and again
    int same = 0, trials = 0;
    for (int t = 0; t < 120; ++t) {
        randomModel(false);
        const bool mod = t % 2 == 0;
        auto fill = [&]() { if (mod) freshMod(); else { SingleModelFlag = false; record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + (t % 7) * MODELSIZE); } };
        const uint32_t s0 = seed;
        fill(); SaveModelExtensionOld(); if (t % 3 == 0) { SDCardAddress = StartLocation + SEQ; SaveModelExtensionOld(); } std::vector<uint8_t> a = card;
        seed = s0; fill(); SaveModelExtension(); if (t % 3 == 0) { SDCardAddress = StartLocation + SEQ; SaveModelExtension(); } std::vector<uint8_t> b = card;
        // B170: the new firmware adds the mark (MODEL_MARK_LEN bytes, 0x5A 0xC9 ...) after what B129 wrote: a .MOD is that much longer,
        // a record has it where B129 left zeros. Taken out, the bytes must be B129's.
        // B212: ... and the edited time (MODEL_EDITED_LEN bytes, 0x5A 0xCA ...) after the mark. The source this is compared with is the last
        // COMMITTED one: it wrote neither (B129), or the mark alone (B170 to B211) - whichever of the two the new firmware adds is taken out.
        auto unmarked = [&](std::vector<uint8_t> v, const std::vector<uint8_t> &ref) {
            const size_t both = MODEL_MARK_LEN + MODEL_EDITED_LEN;
            if (v.size() == ref.size() + both && v[ref.size()] == TX_EXT_MAGIC && v[ref.size() + 1] == 0xC9) { v.resize(ref.size()); return v; }
            if (v.size() == ref.size() + MODEL_EDITED_LEN && v[ref.size()] == TX_EXT_MAGIC && v[ref.size() + 1] == 0xCA) { v.resize(ref.size()); return v; }
            for (size_t i = 0; i + 2 <= v.size() && i < ref.size(); ++i) if (v[i] != ref[i]) {
                const size_t n = (v[i] == TX_EXT_MAGIC && v[i + 1] == 0xC9) ? both : (v[i] == TX_EXT_MAGIC && v[i + 1] == 0xCA) ? (size_t) MODEL_EDITED_LEN : 0;
                for (size_t k = 0; k < n && i + k < v.size() && i + k < ref.size(); ++k) v[i + k] = ref[i + k];
                break; }
            return v; };
        b = unmarked(b, a);
        ++trials; if (a == b) ++same; else if (same + 3 > trials) fprintf(stderr, "differs: trial %d (%s), sizes %zu %zu\n", t, mod ? ".MOD" : "models.dat", a.size(), b.size());
        CHECK(seekWriteFails == 0 && bankWrites == 0);
        // and B130 reads B129's bytes as B129 does (what the extension holds is disturbed first: the range, banks 5 and 6, and
        // the curves when a curves' block follows the header - the five of old come from the sequence, not from here)
        Snap s = snap();
        const bool hasCurves = card.size() > (size_t) (StartLocation + SEQ + 4) && card[StartLocation + SEQ + 3] == TX_EXT_MAGIC;
        auto disturb = [&]() { MaxRangeNarrow = !s.range; scramble56(); if (hasCurves) memset(&CurvePoint[1][0][0], 0, sizeof(s.four)); };
        disturb(); SDCardAddress = StartLocation + SEQ; ReadModelExtension();
        if (!sameFour(s) && t < 6) { int d = 0, first = -1; for (int i = 0; i < (int) sizeof(s.four); ++i) if (((uint8_t *) s.four)[i] != (&CurvePoint[1][0][0])[i]) { ++d; if (first < 0) first = i; } fprintf(stderr, "trial %d %s hasCurves %d range %d/%d points differ %d first %d (bank %d ch %d k %d) count %d\n", t, mod ? ".MOD" : "models.dat", hasCurves, s.range, MaxRangeNarrow, d, first, first / (17 * 9) + 1, (first / 9) % 17, first % 9, CurveN((first / 9) % 17)); }
        CHECK(sameFour(s) && !SixBanks && fourTwins());
        disturb(); SDCardAddress = StartLocation + SEQ; ReadModelExtensionOld();
        CHECK(sameFour(s));
    }
    printf("four banks: %d of %d saves byte for byte B129's\n", same, trials);
    CHECK(same == trials);
    // ---- b. a six-bank .MOD: banks 5 and 6 in-line; back whole; B129 takes the curves and ignores the rest
    for (int t = 0; t < 60; ++t) {
        randomModel(true); freshMod();
        SaveModelExtension();
        const bool curves = card.size() > SEQ + 3 + 4 + BANKS_BLOCK_LEN + MODEL_MARK_LEN + MODEL_EDITED_LEN;
        CHECK(card.size() == (size_t) (SEQ + 3 + (curves ? MODEL_EXT2_LEN : 0) + 4 + BANKS_BLOCK_LEN + MODEL_MARK_LEN + MODEL_EDITED_LEN) && seekWriteFails == 0 && bankWrites == 0);   // (B170: the mark after the in-line block; B212: the edited time after the mark)
        Snap s = snap(); scramble56(); SixBanks = false;
        SDCardAddress = SEQ; ReadModelExtension();
        CHECK(SixBanks && sameFiveSix(s) && sameFour(s));
        scramble56(); MaxRangeNarrow = !s.range; if (curves) memset(&CurvePoint[1][0][0], 0, sizeof(s.four)); SDCardAddress = SEQ; ReadModelExtensionOld();
        CHECK(sameFour(s));   // (B129: the four banks' curves and the range, nothing else)
        // the in-line block damaged: the model is read with four banks' twins, not garbage
        const size_t at = card.size() - 1 - MODEL_MARK_LEN - MODEL_EDITED_LEN; card[at] ^= 1; SixBanks = false; scramble56(); SDCardAddress = SEQ; ReadModelExtension();   // (the block's last byte: before the mark)
        CHECK(SixBanks && fourTwins()); card[at] ^= 1;
        // the header's sum damaged: four banks
        const size_t hdr = SEQ + 3 + (curves ? MODEL_EXT2_LEN : 0); CHECK(card[hdr] == TX_EXT_MAGIC && card[hdr + 1] == TX_EXT_MAGIC7 && card[hdr + 2] == 1);
        card[hdr + 3] ^= 0x40; SDCardAddress = SEQ; ReadModelExtension(); CHECK(!SixBanks && fourTwins()); card[hdr + 3] ^= 0x40;
    }
    // ---- c. a six-bank model in models.dat: the banks file and the header
    for (int t = 0; t < 40; ++t) {
        randomModel(true); SingleModelFlag = false; const int slot = 1 + rnd() % MAXMODELNUMBER;
        snprintf(ModelName, sizeof(ModelName), "Model %d", t);
        record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + (slot - 1) * MODELSIZE);
        bankFiles.clear(); bankWrites = 0;
        SaveModelExtension();
        CHECK(bankWrites == 1 && bankFiles.count(slot) == 1 && bankFiles[slot].size() == BANKS_BLOCK_LEN && seekWriteFails == 0);
        CHECK(memcmp(bankFiles[slot].data() + 3, ModelName, strlen(ModelName) + 1) == 0);   // named inside
        const bool curves6 = card[StartLocation + SEQ + 3] == TX_EXT_MAGIC && card[StartLocation + SEQ + 4] == TX_EXT_MAGIC4;
        const size_t hdr = StartLocation + SEQ + 3 + (curves6 ? MODEL_EXT2_LEN : 0);   // the header: after the curves' block when there is one
        CHECK(card[hdr] == TX_EXT_MAGIC && card[hdr + 1] == TX_EXT_MAGIC7 && card[hdr + 2] == 1 && card[hdr + 3] == (uint8_t) (TX_EXT_MAGIC7 + 1));
        Snap s = snap();
        scramble56(); SixBanks = false; SDCardAddress = StartLocation + SEQ; ReadModelExtension();
        CHECK(SixBanks && sameFiveSix(s) && sameFour(s));
        const size_t size = card.size(); CHECK(size == (size_t) (TXSIZE + MAXMODELNUMBER * MODELSIZE));   // (never beyond the record)
        // the file's checksum wrong: twins of bank 4, named after the four's pattern
        bankFiles[slot][BANKS_BLOCK_LEN - 1] ^= 1; scramble56(); SDCardAddress = StartLocation + SEQ; ReadModelExtension();
        CHECK(SixBanks && fourTwins() && BanksInUse[4] == (BanksInUse[3] == 3 ? 32 : BanksInUse[3] == 31 ? 36 : 34) && BanksInUse[5] == BanksInUse[4] + 1 && DualRateRate[4] == 0);
        bankFiles[slot][BANKS_BLOCK_LEN - 1] ^= 1;
        // another model's name in the file: not taken
        char was[40]; strcpy(was, ModelName); strcpy(ModelName, "Someone else"); scramble56(); SDCardAddress = StartLocation + SEQ; ReadModelExtension();
        CHECK(SixBanks && fourTwins()); strcpy(ModelName, was);
        // no file: not taken
        auto keep = bankFiles[slot]; bankFiles.erase(slot); scramble56(); SDCardAddress = StartLocation + SEQ; ReadModelExtension();
        CHECK(SixBanks && fourTwins()); bankFiles[slot] = keep;
        // turned off: the header says four, the file stays; on again: taken back
        SDCardAddress = StartLocation + SEQ; ReadModelExtension(); CHECK(sameFiveSix(s));
        SixBanks = false; bankWrites = 0; SDCardAddress = StartLocation + SEQ; SaveModelExtension();
        CHECK(bankWrites == 0 && bankFiles.count(slot) == 1 && card[hdr + 2] == 0 && card[hdr + 3] == (uint8_t) (TX_EXT_MAGIC7 + 0));
        scramble56(); SDCardAddress = StartLocation + SEQ; ReadModelExtension(); CHECK(!SixBanks && fourTwins());
        ModelNumber = slot; SixBanksSet(true); CHECK(SixBanks && sameFiveSix(s));
        bankFiles.erase(slot); SixBanks = false; SixBanksSet(true); CHECK(SixBanks && fourTwins());
        SixBanksSet(false); CHECK(!SixBanks);
        (void) size;
    }
    // ---- c2. B217: every slot its own banks file; the file an older firmware wrote for a high slot is still found
    // the number that firmware gave a slot's file: its own line (B216 as published), over a record's place kept in 16 bits
    { uint16_t StartLocation16 = 0; auto b216 = [&]() { return (uint8_t)((StartLocation16 - TXSIZE) / (MODELSIZE) + 1); };
      for (int slot = 1; slot <= 90; ++slot) { StartLocation16 = (uint16_t) (TXSIZE + (slot - 1) * MODELSIZE); CHECK(BanksSlotOld((uint8_t) slot) == b216()); CHECK((BanksSlotOld((uint8_t) slot) == slot) == (slot <= 22)); CHECK(BanksSlotOld((uint8_t) slot) >= 1 && BanksSlotOld((uint8_t) slot) <= 22); }
      CHECK(BanksSlotOld(0) == 0 && BanksSlotOld(23) == 1 && BanksSlotOld(24) == 2 && BanksSlotOld(43) == 21 && BanksSlotOld(44) == 1 && BanksSlotOld(86) == 22 && BanksSlotOld(87) == 1 && BanksSlotOld(90) == 4); }
    for (int slot = 1; slot <= 90; ++slot) {
        const int old = BanksSlotOld((uint8_t) slot);
        randomModel(true); SingleModelFlag = false; snprintf(ModelName, sizeof(ModelName), "Slot %d", slot);
        record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + (slot - 1) * MODELSIZE);
        bankFiles.clear(); bankWrites = 0; SaveModelExtension();
        CHECK(bankWrites == 1 && bankFiles.size() == 1 && bankFiles.count(slot) == 1);       // the slot's own file, and no other
        Snap s = snap();
        if (old == slot) continue;                                                           // (slots 1 to 22 never had another)
        // the card as the older firmware left it: this model's block under the low number, nothing under the slot's own
        bankFiles[old] = bankFiles[slot]; bankFiles.erase(slot);
        scramble56(); SixBanks = false; SDCardAddress = StartLocation + SEQ; ReadModelExtension();
        CHECK(SixBanks && sameFiveSix(s) && sameFour(s));                                    // found, and taken
        SixBanks = false; scramble56(); ModelNumber = slot; SixBanksSet(true); CHECK(SixBanks && sameFiveSix(s));   // Model options, Six banks on: the same
        // the next save writes the slot's own file; the old one is not touched
        const std::vector<uint8_t> oldWas = bankFiles[old];
        Trims[5][0] = Trims[5][0] == 80 ? 81 : 80; bankWrites = 0; SDCardAddress = StartLocation + SEQ; SaveModelExtension();
        CHECK(bankWrites == 1 && bankFiles.size() == 2 && bankFiles.count(slot) == 1 && bankFiles[old] == oldWas && bankFiles[slot] != oldWas);
        Snap s2 = snap();
        // ... and from then on the slot's own file is the one read (the old one differs: it is not this)
        scramble56(); SixBanks = false; SDCardAddress = StartLocation + SEQ; ReadModelExtension(); CHECK(SixBanks && sameFiveSix(s2) && !sameFiveSix(s));
        SixBanks = false; scramble56(); SixBanksSet(true); CHECK(SixBanks && sameFiveSix(s2));
        // the slot's own file spoilt: the old one, this model's still, is taken rather than bank 4's twins
        bankFiles[slot][BANKS_BLOCK_LEN - 1] ^= 1; scramble56(); SDCardAddress = StartLocation + SEQ; ReadModelExtension(); CHECK(SixBanks && sameFiveSix(s)); bankFiles[slot][BANKS_BLOCK_LEN - 1] ^= 1;
        // the old file is the LOW slot's own model's (another name inside), and the slot has none of its own: not taken - bank 4's twins
        { char was[40]; strcpy(was, ModelName); strcpy(ModelName, "The low one"); uint8_t blk[BANKS_BLOCK_LEN]; BanksBlockBuild(blk); bankFiles[old] = std::vector<uint8_t>(blk, blk + BANKS_BLOCK_LEN); strcpy(ModelName, was); }
        const std::vector<uint8_t> lowWas = bankFiles[old]; bankFiles.erase(slot);
        scramble56(); SDCardAddress = StartLocation + SEQ; ReadModelExtension(); CHECK(SixBanks && fourTwins());
        SixBanks = false; SixBanksSet(true); CHECK(SixBanks && fourTwins());
        // ... and saving the high one leaves the low one's file as it is (it wrote over it, to B216)
        bankWrites = 0; SDCardAddress = StartLocation + SEQ; SaveModelExtension(); CHECK(bankWrites == 1 && bankFiles.count(slot) == 1 && bankFiles[old] == lowWas);
        // the old file spoilt (checksum), none of the slot's own: not taken
        bankFiles.erase(slot); bankFiles[old] = oldWas; bankFiles[old][BANKS_BLOCK_LEN - 1] ^= 1; scramble56(); SDCardAddress = StartLocation + SEQ; ReadModelExtension(); CHECK(SixBanks && fourTwins());
        // neither file: not taken
        bankFiles.clear(); scramble56(); SDCardAddress = StartLocation + SEQ; ReadModelExtension(); CHECK(SixBanks && fourTwins());
    }
    // ---- c3. B217: the B113 fallback (a record whose extension is not just past the checksum) looks in the slot's OWN record, high slots too
    for (int slot : {1, 22, 23, 24, 44, 65, 90}) {
        randomModel(false); SingleModelFlag = false; SixBanks = false; const int start = TXSIZE + (slot - 1) * MODELSIZE, wrapped = (uint16_t) start;
        for (int narrow = 0; narrow < 2; ++narrow) {
            record(TXSIZE + MAXMODELNUMBER * MODELSIZE, start);
            card[start + SEQ] = 0; card[start + SEQ + 1] = 0; card[start + SEQ + 2] = 0;                                    // (nothing just past the checksum)
            card[start + 3064] = TX_EXT_MAGIC; card[start + 3065] = TX_EXT_MAGIC2; card[start + 3066] = (uint8_t) narrow;       // B113's place in this record
            if (wrapped != start) { card[wrapped + 3064] = TX_EXT_MAGIC; card[wrapped + 3065] = TX_EXT_MAGIC2; card[wrapped + 3066] = (uint8_t) !narrow; }   // (the low record a 16-bit place points at says the opposite)
            MaxRangeNarrow = 7; SDCardAddress = start + SEQ; ReadModelExtension(); CHECK(MaxRangeNarrow == narrow);
        }
    }
    // ---- d. the Adjust page's spacing (B132; B141: by what the flight controller sees): the bank line's channel flat in every
    // bank, each in the middle of its zone - on the wide range 0, 63, 81, 99, 117, 180 degrees for six (988, 1193 ... 2012 us
    // at the flight controller), 0, 75, 105, 180 for four; the card untouched until AdjModelCommit; AdjModelRevert puts the
    // channel back
    for (int six = 0; six < 2; ++six) {
        randomModel(six); SixBanks = six; MaxRangeNarrow = 0; const int ch = 6; savesSeen = seenClears = 0; AdjUndoN = 0; AdjModelDirty = false;
        uint8_t was[BANKS_USED + 1][CURVE_POINTS_MAX]; for (int b = 0; b <= BANKS_USED; ++b) memcpy(was[b], CurvePoint[b][ch], CURVE_POINTS_MAX);
        char note[200]; AdjSpaceBanks(ch, note, sizeof(note));
        CHECK(strcmp(note, six ? "Channel 7 set bank by bank: 988, 1193, 1398, 1602, 1807, 2012 us, the middle of each zone (0, 63, 81, 99, 117, 180 degrees)." : "Channel 7 set bank by bank: 988, 1330, 1670, 2012 us, the middle of each zone (0, 75, 105, 180 degrees).") == 0);
        const int n = six ? 6 : 4; const int want4[] = {0, 75, 105, 180}, want6[] = {0, 63, 81, 99, 117, 180};
        for (int b = 1; b <= n; ++b) for (uint8_t k = 0; k < CurveN(ch); ++k) CHECK(CurvePoint[b][ch][k] == (six ? want6 : want4)[b - 1]);
        CHECK(savesSeen == 0 && seenClears == 2 && AdjModelDirty && AdjUndoN == 1 && AdjUndo[0].ch == ch);
        if (!six) for (uint8_t k = 0; k < CurveN(ch); ++k) CHECK(CurvePoint[5][ch][k] == was[5][k] && CurvePoint[6][ch][k] == was[6][k]);   // (banks 5 and 6 untouched with four)
        // B139: a REVERSED channel is spaced the other way round (the reversal is applied after the curve), so the wire still rises from bank 1
        ReversedChannelBITS = (uint16_t)(1 << ch); savesSeen = seenClears = 0; AdjSpaceBanks(ch, note, sizeof(note));
        CHECK(strstr(note, six ? "(180, 117, 99, 81, 63, 0 degrees, reversed)." : "(180, 105, 75, 0 degrees, reversed).") != nullptr && strncmp(note, "Channel 7 set bank by bank: 988, ", 33) == 0);
        for (int b = 1; b <= n; ++b) for (uint8_t k = 0; k < CurveN(ch); ++k) CHECK(CurvePoint[b][ch][k] == 180 - (six ? want6 : want4)[b - 1]);
        CHECK(savesSeen == 0 && seenClears == 2 && AdjUndoN == 1);   // (kept once per channel and page)
        ReversedChannelBITS = 0;
        for (int c = 0; c < CHANNELSUSED; ++c) if (c != ch) for (uint8_t k = 0; k < CurveN(c); ++k) CHECK(CurvePoint[1][c][k] == CurvePoint[1][c][k]);
        // leaving without saving: the channel back as it was, in every bank; the card not written
        AdjModelRevert();
        for (int b = 0; b <= BANKS_USED; ++b) for (uint8_t k = 0; k < CurveN(ch); ++k) CHECK(CurvePoint[b][ch][k] == was[b][k]);
        CHECK(savesSeen == 0 && !AdjModelDirty && AdjUndoN == 0);
        // saved: the card written once, the undo forgotten
        AdjSpaceBanks(ch, note, sizeof(note)); CHECK(AdjModelDirty); AdjModelCommit(); CHECK(savesSeen == 1 && !AdjModelDirty && AdjUndoN == 0 && CurvePoint[2][ch][0] == (six ? 63 : 75));
        // another model loaded meanwhile: nothing of it is touched
        AdjSpaceBanks(ch, note, sizeof(note)); ModelNumber = 2; savesSeen = 0; AdjModelRevert(); CHECK(CurvePoint[2][ch][0] == (six ? 63 : 75) && AdjUndoN == 0); ModelNumber = 1;
        // the narrow range (945 to 2055): the middles by the same rule
        MaxRangeNarrow = 1; AdjSpaceBanks(ch, note, sizeof(note)); CHECK(strstr(note, six ? "(0, 41, 74, 106, 139, 180 degrees)." : "(0, 63, 117, 180 degrees).") != nullptr); MaxRangeNarrow = 0; AdjModelRevert();
    }
    // ---- e. B212 (Malcolm, 24 Nov 2026): WHEN THE MODEL WAS LAST EDITED IS KEPT IN ITS OWN DATA, and goes with it to another transmitter
    {
        const uint32_t T0 = 1790000000u;   // (a day in 2026)
        auto plain = [&]() { for (int ch = 0; ch < CHANNELSUSED; ++ch) for (int b = 1; b <= 4; ++b) randomCurve(b, ch, 5); MaxRangeNarrow = 0; SixBanks = false; };
        // (seq: the checked sequence's part of the content CRC, as SaveOneModel leaves it for the extension)
        auto save = [&](uint32_t seq) { ModelCrcOn = true; ModelCrcAcc = 0xFFFFFFFFu ^ seq; SDCardAddress = StartLocation + SEQ; SaveModelExtension(); };
        auto read = [&]() { ModelContentCrc = 9; ModelBackupCrc = 9; ModelBackupEpoch = 9; ModelEditedEpoch = 9; SDCardAddress = StartLocation + SEQ; ReadModelExtension(); };
        auto markAt = [&]() { for (size_t i = StartLocation + SEQ; i + MODEL_MARK_LEN + MODEL_EDITED_LEN <= card.size(); ++i) { uint32_t w; if (ModelMarkInWindow(&card[i], &w)) return i; } return (size_t) 0; };
        auto inFile = [&](const std::vector<uint8_t> &v) { File f{&v, 0}; return ModFileEditedEpoch(f); };
        for (int kind = 0; kind < 2; ++kind) {   // a record of models.dat; a .MOD
            plain(); MaxRangeNarrow = 1;
            if (kind) freshMod(); else { SingleModelFlag = false; record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + 3 * MODELSIZE); }
            ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = ModelEditedEpoch = 0; MarkBackedUp = false;
            fakeNow = T0; save(111); const uint32_t c1 = ModelContentCrc;
            CHECK(c1 != 0 && ModelEditedEpoch == 0);                                             // a record with no mark saved for the first time: nothing is known to have changed
            read(); CHECK(ModelContentCrc == c1 && ModelEditedEpoch == 0 && ModelBackupCrc == 0);
            fakeNow = T0 + 100; save(111); CHECK(ModelContentCrc == c1 && ModelEditedEpoch == 0); // saved again as it is: no time is invented
            fakeNow = T0 + 200; save(222); const uint32_t c2 = ModelContentCrc;
            CHECK(c2 != c1 && ModelEditedEpoch == T0 + 200);                                     // CHANGED: the time is that save's
            read(); CHECK(ModelContentCrc == c2 && ModelEditedEpoch == T0 + 200);
            fakeNow = T0 + 300; save(222); CHECK(ModelEditedEpoch == T0 + 200); read(); CHECK(ModelEditedEpoch == T0 + 200);   // the save at switching off: not an edit
            fakeNow = T0 + 400; MarkBackedUp = true; save(222); MarkBackedUp = false;
            CHECK(ModelEditedEpoch == T0 + 200 && ModelBackupEpoch == T0 + 400 && ModelBackupCrc == c2);   // a backup: its own time moves, the edited time does not
            read(); CHECK(ModelEditedEpoch == T0 + 200 && ModelBackupEpoch == T0 + 400);
            fakeNow = T0 + 500; MaxRangeNarrow = 0; save(222); CHECK(ModelContentCrc != c2 && ModelEditedEpoch == T0 + 500);   // the extension's content changed (the range): an edit too
            fakeNow = 0; save(333); CHECK(ModelEditedEpoch == 0); read(); CHECK(ModelEditedEpoch == 0);                    // changed with a clock never set: NOT KNOWN (the time it had is no longer true)
            fakeNow = T0 + 550; save(333); CHECK(ModelEditedEpoch == 0);                                                   // ... and it stays not known while nothing changes
            fakeNow = 1000; save(444); CHECK(ModelEditedEpoch == 0);                                                       // (a clock at 1970: not a time)
            fakeNow = T0 + 600; save(555); const uint32_t c5 = ModelContentCrc; CHECK(ModelEditedEpoch == T0 + 600);
            // where it is: straight after the mark - at the end of a .MOD, inside the slot of models.dat
            const size_t m = markAt();
            CHECK(m != 0 && card[m] == 0x5A && card[m + 1] == 0xC9 && card[m + MODEL_MARK_LEN] == 0x5A && card[m + MODEL_MARK_LEN + 1] == 0xCA && seekWriteFails == 0);
            if (kind) CHECK(m + MODEL_MARK_LEN + MODEL_EDITED_LEN == card.size()); else CHECK(m + MODEL_MARK_LEN + MODEL_EDITED_LEN <= (size_t) StartLocation + MODELSIZE - 8);   // (B113's old place, the slot's last 8 bytes, is not reached)
            // damage: never a wrong time - no time
            std::vector<uint8_t> keep = card;
            card[m + MODEL_MARK_LEN + 6] ^= 1; read(); CHECK(ModelContentCrc == c5 && ModelEditedEpoch == 0); card = keep;      // the time's own byte
            card[m + MODEL_MARK_LEN + 1] = 0xCB; read(); CHECK(ModelContentCrc == c5 && ModelEditedEpoch == 0); card = keep;    // not the block's name
            card[m + MODEL_MARK_LEN + 3] ^= 0x10; card[m + MODEL_MARK_LEN + MODEL_EDITED_LEN - 1] += 0x10; read(); CHECK(ModelContentCrc == c5 && ModelEditedEpoch == 0); card = keep;   // sound, but another content's
            { uint8_t ed[MODEL_EDITED_LEN]; ModelEditedBuild(ed, c5, 1000); memcpy(&card[m + MODEL_MARK_LEN], ed, sizeof(ed)); read(); CHECK(ModelEditedEpoch == 0); card = keep; }   // sound, this content's, 1970
            card[m + 3] ^= 1; read(); CHECK(ModelContentCrc == 0 && ModelEditedEpoch == 0); card = keep;                        // the mark not sound: neither is believed
            if (kind) { card.resize(m + MODEL_MARK_LEN + MODEL_EDITED_LEN - 1); read(); CHECK(ModelContentCrc == c5 && ModelEditedEpoch == 0); card = keep; }   // the file ends inside the block
            if (kind) { card.resize(m + MODEL_MARK_LEN); read(); CHECK(ModelContentCrc == c5 && ModelEditedEpoch == 0 && ModelBackupCrc == c2); card = keep; }   // a file from a firmware that kept no time: its mark as ever
            read(); CHECK(ModelEditedEpoch == T0 + 600);
            // A FIRMWARE WITHOUT IT CHANGES THE MODEL: it writes its mark (the new content's CRC) and leaves these bytes. The time is not this
            // content's: not known - and stays so until this firmware sees a change
            const std::vector<uint8_t> blockOfC5(card.begin() + m + MODEL_MARK_LEN, card.begin() + m + MODEL_MARK_LEN + MODEL_EDITED_LEN);
            fakeNow = T0 + 650; save(777); const uint32_t c7 = ModelContentCrc; memcpy(&card[m + MODEL_MARK_LEN], blockOfC5.data(), MODEL_EDITED_LEN);   // (the mark as it would write it; the block as it would leave it)
            read(); CHECK(ModelContentCrc == c7 && ModelEditedEpoch == 0);
            fakeNow = T0 + 700; save(777); CHECK(ModelEditedEpoch == 0); read(); CHECK(ModelEditedEpoch == 0);
            fakeNow = T0 + 800; save(888); CHECK(ModelEditedEpoch == T0 + 800); read(); CHECK(ModelEditedEpoch == T0 + 800);
            // ... and when it only SAVED the model (nothing changed): its mark is the same, the block is this content's still - the time stays
            keep = card; read(); CHECK(ModelEditedEpoch == T0 + 800);
            MaxRangeNarrow = 0;
        }
        // a bare .MOD (four banks, the five points of old, the wide range): nothing is added while no time is known ...
        plain(); freshMod(); ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = ModelEditedEpoch = 0; fakeNow = T0; save(5); const uint32_t cb = ModelContentCrc;
        CHECK(card.size() == (size_t) SEQ && ModelEditedEpoch == 0 && cb != 0);
        // ... and a known time is carried in it: the extension is written for it, and a firmware of before reads the model as it did
        freshMod(); ModelEditedEpoch = T0 - 5000; fakeNow = T0; save(5);
        CHECK(card.size() == (size_t) (SEQ + 3 + MODEL_MARK_LEN + MODEL_EDITED_LEN) && ModelContentCrc == cb && ModelEditedEpoch == T0 - 5000 && seekWriteFails == 0);
        save(5); save(5); save(5); CHECK(card.size() == (size_t) (SEQ + 3 + MODEL_MARK_LEN + MODEL_EDITED_LEN) && ModelEditedEpoch == T0 - 5000);   // (a backup writes its file four times)
        read(); CHECK(ModelEditedEpoch == T0 - 5000 && ModelContentCrc == cb && MaxRangeNarrow == 0 && !SixBanks);
        { Snap s0 = snap(); MaxRangeNarrow = 1; SDCardAddress = SEQ; ReadModelExtensionOld(); CHECK(MaxRangeNarrow == 0 && sameFour(s0)); }
        CHECK(inFile(card) == T0 - 5000);
        // THE POINT. Transmitter A: the model edited, then backed up later. The file goes to transmitter B, read there days after and saved
        // into a memory of B's - on both, and in the file, the model's time is when it was EDITED on A
        plain(); MaxRangeNarrow = 1; SingleModelFlag = false; record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + 1 * MODELSIZE);
        ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = ModelEditedEpoch = 0; fakeNow = T0; save(10); fakeNow = T0 + 50; save(20); const uint32_t c20 = ModelContentCrc;
        CHECK(ModelEditedEpoch == T0 + 50);
        freshMod(); fakeNow = T0 + 1000; for (int i = 0; i < 4; ++i) save(20);                       // A: '> Backup >', a quarter of an hour later
        CHECK(ModelEditedEpoch == T0 + 50 && ModelContentCrc == c20);
        const std::vector<uint8_t> theFile = card; CHECK(inFile(theFile) == T0 + 50);                // A's box for the file
        const uint32_t days3 = 3 * 86400;
        card = theFile; SingleModelFlag = true; StartLocation = 0; read();                           // B: the file, as it arrived, read
        CHECK(ModelContentCrc == c20 && ModelEditedEpoch == T0 + 50);
        SingleModelFlag = false; record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + 7 * MODELSIZE);
        fakeNow = T0 + days3; MarkBackedUp = true; save(20); MarkBackedUp = false;                   // ... and saved into B's memory 8
        CHECK(ModelEditedEpoch == T0 + 50 && ModelBackupEpoch == T0 + days3);
        read(); CHECK(ModelEditedEpoch == T0 + 50 && ModelContentCrc == c20);
        CHECK(inFile(theFile) == T0 + 50);                                                           // B's box for the file: A's edit, not B's card's date
        fakeNow = T0 + days3 + 60; save(21); CHECK(ModelEditedEpoch == T0 + days3 + 60);             // edited on B: now B's is the later one
        freshMod(); fakeNow = T0 + days3 + 600; for (int i = 0; i < 4; ++i) save(21); CHECK(inFile(card) == T0 + days3 + 60);
        {   // B216 (ModelNote.h): THE MODEL'S NOTE. In models.dat it is the slot's own small file and the record is byte for byte what it was; a .MOD
            // carries it in-line behind the edited block, and a .MOD of a model with no note is byte for byte what B215 wrote.
            noteFiles.clear(); plain(); MaxRangeNarrow = 1; strcpy(ModelName, "Noted"); MNoteKnown("");
            SingleModelFlag = false; const uint32_t sRec = seed; record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + 2 * MODELSIZE); MNoteSlotNow = 3;
            ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = ModelEditedEpoch = 0; fakeNow = T0; save(30); const std::vector<uint8_t> recPlain = card; const uint32_t c30 = ModelContentCrc;
            CHECK(noteFiles.empty());
            CHECK(MNoteSet("flew well 17 Nov")); save(30); CHECK(card == recPlain); CHECK(ModelContentCrc == c30);        // the record and the content CRC: untouched by a note
            CHECK(noteFiles.count(3) == 1);
            noteWrites = 0; for (int i = 0; i < 20; ++i) save(30); CHECK(noteWrites == 0);                                // saved again and again: the file is left alone
            noteReads = 0; strcpy(ModelNote, "junk"); read(); CHECK(MNotePending && noteReads == 0 && ModelContentCrc == c30); // read: the note is owed, the card not asked
            noteWrites = 0; for (int i = 0; i < 20; ++i) save(30); CHECK(noteWrites == 0 && noteReads == 0 && card == recPlain); // ... and every save in the air touches nothing
            const uint32_t sMod = seed; freshMod(); for (int i = 0; i < 4; ++i) save(30);                                  // '> Backup >': the owed note fetched (one read), in the file
            const std::vector<uint8_t> modNote = card; CHECK(noteReads == 1 && !MNotePending);
            MNoteKnown(""); seed = sMod; freshMod(); for (int i = 0; i < 4; ++i) save(30); const std::vector<uint8_t> modPlain = card;
            seed = sMod; freshMod(); for (int i = 0; i < 4; ++i) { SDCardAddress = SEQ; ModelCrcOn = true; ModelCrcAcc = 0xFFFFFFFFu ^ 30; SaveModelExtensionOld(); }
            CHECK(card == modPlain);                                                                                       // NO NOTE: exactly the file the firmware before wrote
            CHECK(modNote.size() == modPlain.size() + 4 + strlen("flew well 17 Nov") && std::equal(modPlain.begin(), modPlain.end(), modNote.begin()));   // a note: the same file, and the block behind it
            CHECK(inFile(modNote) == inFile(modPlain));                                                                    // (the Models page's box for the file finds its mark as before)
            card = modNote; SingleModelFlag = true; StartLocation = 0; strcpy(ModelNote, "junk"); read();                  // another transmitter: the file read ...
            CHECK(!MNotePending && !strcmp(ModelNote, "flew well 17 Nov") && ModelContentCrc == c30);
            SingleModelFlag = false; record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + 7 * MODELSIZE); MNoteSlotNow = 8; save(30);         // ... and saved into its memory 8
            CHECK(noteFiles.count(8) == 1); strcpy(ModelNote, "junk"); read(); CHECK(MNotePending); MNoteLoad(); CHECK(!strcmp(ModelNote, "flew well 17 Nov"));
            card = modPlain; SingleModelFlag = true; StartLocation = 0; strcpy(ModelNote, "junk"); read(); CHECK(!MNotePending && !ModelNote[0]);   // a file with no note
            { std::vector<uint8_t> bad = modNote; bad[bad.size() - 3] ^= 1; card = bad; StartLocation = 0; strcpy(ModelNote, "junk"); read(); CHECK(!ModelNote[0] && ModelContentCrc == c30); }   // its block spoilt: no note, the model as it is
            { std::vector<uint8_t> cut = modNote; cut.resize(cut.size() - 5); card = cut; StartLocation = 0; strcpy(ModelNote, "junk"); read(); CHECK(!ModelNote[0] && ModelContentCrc == c30); }  // the file ends inside it
            { MaxRangeNarrow = 0; card = modNote; StartLocation = 0; SDCardAddress = SEQ; ReadModelExtensionOld(); CHECK(MaxRangeNarrow == 1); MaxRangeNarrow = 1; }   // the firmware before reads the file with a note as it read the other
            // the note emptied, and the backup written again OVER the earlier file of that name: the old note must not come back with a restore
            card = modNote; SingleModelFlag = true; StartLocation = 0; read(); CHECK(MNoteSet("")); for (int i = 0; i < 4; ++i) save(30);
            CHECK(card.size() == modNote.size()); strcpy(ModelNote, "junk"); read(); CHECK(!MNotePending && !ModelNote[0]);
            // ... and a longer note over a shorter, a shorter over a longer
            const char *longN = "This version flew very well on Thursday the 17th Nov., but perhaps has a bit too much exponential on the elevator.";
            CHECK(MNoteSet(longN)); for (int i = 0; i < 4; ++i) save(30); read(); CHECK(!strcmp(ModelNote, longN));
            CHECK(MNoteSet("short")); for (int i = 0; i < 4; ++i) save(30); read(); CHECK(!strcmp(ModelNote, "short"));
            // a restore of a model with no note into a memory that had another model's note: its file goes
            card = modPlain; SingleModelFlag = true; StartLocation = 0; read();
            SingleModelFlag = false; record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + 7 * MODELSIZE); MNoteSlotNow = 8; save(30); CHECK(noteFiles.count(8) == 0);
            // A BARE .MOD (nothing but the checked sequence: no range, no curves, no edited time known): without a note it stays bare, as the firmware
            // before wrote it; with one it gets its extension, and the note comes back from it
            plain(); MaxRangeNarrow = 0; MNoteKnown(""); ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = ModelEditedEpoch = 0; fakeNow = 0;
            const uint32_t sBare = seed; freshMod(); for (int i = 0; i < 4; ++i) { ModelContentCrc = ModelEditedEpoch = 0; save(40); } CHECK((int) card.size() == SEQ);
            seed = sBare; freshMod(); ModelContentCrc = ModelEditedEpoch = 0; CHECK(MNoteSet("a note on a bare file")); for (int i = 0; i < 4; ++i) { ModelEditedEpoch = 0; save(40); }
            CHECK((int) card.size() > SEQ); strcpy(ModelNote, "junk"); read(); CHECK(!strcmp(ModelNote, "a note on a bare file") && MaxRangeNarrow == 0);
            fakeNow = T0;
            // A NOTE TYPED ANEW ON A MODEL BACKED UP BEFORE: the mark says "changed since its backup" (the note is no part of the content CRC), until it is backed up again
            plain(); MaxRangeNarrow = 1; MNoteKnown(""); SingleModelFlag = false; record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + 4 * MODELSIZE); MNoteSlotNow = 5;
            ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = ModelEditedEpoch = 0; save(50); CHECK(ModelBackupCrc == 0);
            CHECK(MNoteSet("never backed up")); save(50); CHECK(ModelBackupCrc == 0);                              // never backed up: nothing to be behind
            MarkBackedUp = true; save(50); MarkBackedUp = false; CHECK(ModelBackupCrc == ModelContentCrc && ModelBackupCrc != 0);
            save(50); CHECK(ModelBackupCrc == ModelContentCrc);                                                     // saved as it is: still level with its backup
            CHECK(MNoteSet("typed after the backup")); save(50); CHECK(ModelBackupCrc != 0 && ModelBackupCrc != ModelContentCrc);
            read(); CHECK(ModelBackupCrc != 0 && ModelBackupCrc != ModelContentCrc);                                // ... and the record says so
            save(50); CHECK(ModelBackupCrc != ModelContentCrc);
            CHECK(MNoteSet("and again")); MarkBackedUp = true; save(50); MarkBackedUp = false; CHECK(ModelBackupCrc == ModelContentCrc); save(50); CHECK(ModelBackupCrc == ModelContentCrc);   // backed up with it: level
            // A FIRMWARE BEFORE B216 WRITES A CHANGED MODEL OVER A FILE THAT HAS A NOTE: its own mark, and the old note's block still behind it. That
            // block is the OLD content's: a restore must not bring it back
            plain(); MaxRangeNarrow = 1; MNoteKnown(""); ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = ModelEditedEpoch = 0;
            freshMod(); CHECK(MNoteSet("the old model's note")); for (int i = 0; i < 4; ++i) save(60);
            strcpy(ModelNote, "junk"); read(); CHECK(!strcmp(ModelNote, "the old model's note"));
            { const size_t len = card.size(); for (int i = 0; i < 4; ++i) { SDCardAddress = SEQ; ModelCrcOn = true; ModelCrcAcc = 0xFFFFFFFFu ^ 61; SaveModelExtensionOld(); } CHECK(card.size() == len); }
            strcpy(ModelNote, "junk"); read(); CHECK(!MNotePending && !ModelNote[0]);
            // a high slot is a slot of its own
            plain(); MaxRangeNarrow = 1; SingleModelFlag = false; record(TXSIZE + MAXMODELNUMBER * MODELSIZE, TXSIZE + 39 * MODELSIZE); MNoteSlotNow = 40;
            ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = ModelEditedEpoch = 0; MNoteKnown(""); CHECK(MNoteSet("slot forty")); noteFiles.clear(); save(70);
            CHECK(noteFiles.size() == 1 && noteFiles.count(40) == 1);
            (void)sRec; MNoteKnown(""); noteFiles.clear(); MNoteSlotNow = 0;
        }
        // THE FILE'S BOX looks along the file for the file's own mark (nothing of the model in memory is read or changed by it)
        {
            const uint32_t eWas = ModelEditedEpoch, cWas = ModelContentCrc; const std::vector<uint8_t> fileB = card;
            // a long file (six banks, in-line) written over by a short one of the same name: the long one's last bytes stay AFTER the new end
            randomModel(true); freshMod(); ModelContentCrc = 0; ModelEditedEpoch = 0; fakeNow = T0 + 5; save(40); fakeNow = T0 + 6; save(41); const uint32_t tLong = T0 + 6;
            const std::vector<uint8_t> longFile = card; CHECK(inFile(longFile) == tLong && longFile.size() > (size_t) SEQ + BANKS_BLOCK_LEN);
            plain(); MaxRangeNarrow = 1; SDCardAddress = SEQ; ModelContentCrc = 0; ModelEditedEpoch = 0; fakeNow = T0 + 7000; save(50); fakeNow = T0 + 7001; save(51);
            CHECK(card.size() == longFile.size() && ModelEditedEpoch == T0 + 7001 && inFile(card) == T0 + 7001);   // the file's own time, not the one left behind it
            const size_t m = markAt(); CHECK(m != 0 && m + MODEL_MARK_LEN + MODEL_EDITED_LEN < card.size() - MODEL_MARK_LEN - MODEL_EDITED_LEN);
            card = longFile; SDCardAddress = SEQ; ModelContentCrc = 0; ModelEditedEpoch = 0; fakeNow = T0 + 8000; save(60);
            CHECK(ModelEditedEpoch == 0 && inFile(card) == 0);                                              // the file's own time not known: NOT the long one's
            card = longFile; SDCardAddress = SEQ; ModelContentCrc = 0; ModelEditedEpoch = 0; fakeNow = T0 + 9000; save(70); fakeNow = T0 + 9001; save(71);
            { const size_t m2 = markAt(); for (int i = 0; i < MODEL_EDITED_LEN; ++i) card[m2 + MODEL_MARK_LEN + i] = longFile[m2 + MODEL_MARK_LEN + i]; }   // (a firmware without it wrote the short one: its mark, no block)
            CHECK(inFile(card) == 0);
            // bytes that only look like a mark and its block, inside the checked sequence: not asked
            { std::vector<uint8_t> v = theFile; uint8_t mk[MODEL_MARK_LEN + MODEL_EDITED_LEN]; mk[0] = 0x5A; mk[1] = 0xC9; for (int i = 2; i < 14; ++i) mk[i] = (uint8_t) (i * 7); mk[14] = Ext2Sum(mk + 2, 12);
              ModelEditedBuild(mk + MODEL_MARK_LEN, (uint32_t) mk[2] | ((uint32_t) mk[3] << 8) | ((uint32_t) mk[4] << 16) | ((uint32_t) mk[5] << 24), T0 + 99999); uint32_t w = 0;
              CHECK(ModelMarkInWindow(mk, &w) && w == T0 + 99999);
              memcpy(&v[100], mk, sizeof(mk)); CHECK(inFile(v) == T0 + 50); memcpy(&v[MODEL_MARK_FLOOR - 1], mk, sizeof(mk)); CHECK(inFile(v) == T0 + 50);
              memcpy(&v[MODEL_MARK_FLOOR], mk, sizeof(mk)); CHECK(inFile(v) == T0 + 99999); }                // (from the floor on, the first sound mark is the file's)
            CHECK(MODEL_MARK_FLOOR < SEQ);
            // no mark at all; nothing; too short; a big file of anything
            { std::vector<uint8_t> v(theFile.begin(), theFile.begin() + SEQ); CHECK(inFile(v) == 0); v.clear(); CHECK(inFile(v) == 0); v.assign(20, 0x5A); CHECK(inFile(v) == 0);
              v.assign(40000, 0); for (auto &b : v) b = (uint8_t) rnd(); dogKicks = 0; CHECK(inFile(v) == 0 && dogKicks == 64);
              v.assign(40000, 0x5A); CHECK(inFile(v) == 0); v.assign(40000, 0); CHECK(inFile(v) == 0); }
            CHECK(ModelEditedEpoch == 0 || ModelEditedEpoch == T0 + 9001); (void) eWas; (void) cWas; (void) fileB;
        }
        fakeNow = 0; MarkBackedUp = false; ModelCrcOn = false;
    }
    printf("test_banks (file): %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''
# ------------------------------------------------------------------------------------------------------------ 2. the switches
P2 = COMMON + r'''
static uint8_t pos[9]; static uint8_t GetSwitchPosition(uint8_t n) { return n >= 1 && n <= 8 ? pos[n] : 0; }
static uint8_t Bank = 1, BankSwitch = 4, Autoswitch = 1, CurrentMode = 0, ParametersToBeSentPointer = 0; static bool MotorEnabled = false, BlockBankChanges = false, SixBanks = false;
#define NORMAL 0
static bool CopyBankRunning() { return false; } static bool EasyHoldsBanks() { return false; } static uint32_t millis() { return 1000; }
static bool RfSaveHoldsBank() { return false; }   // (B211, e101: RF_Verify.h - a bank page's save holds the bank switch itself; dev/test_bankblock and dev/test_savehold run the real one)
static bool RescueHoldsBanks() { return false; }   // (B211, the sixteenth review: RF_Rescue.h - the Rescue page's save holds the bank switch; dev/test_rescuebank runs the real one with the real ReadBankSwitch)
''' + one_liner(sw, 'uint8_t BanksCount()') + lift('include/Switches.h', 'uint8_t BankOf123()') + one_liner(sw, 'static uint8_t UpperBank()') \
   + lift('include/Switches.h', 'void ReadBankSwitch()') + lift('include/Switches.h', 'void ReadAutoAndMotorSwitch()') + r'''
int main()
{
    for (int six = 0; six < 2; ++six) for (int a = 1; a <= 3; ++a) for (int bsw = 0; bsw <= 3; ++bsw) {
        SixBanks = six; BankSwitch = bsw ? 4 : 0; pos[4] = (uint8_t) bsw; pos[1] = (uint8_t) a; Autoswitch = 1; BlockBankChanges = false; Bank = 99; MotorEnabled = !(a != 3);
        ReadBankSwitch(); ReadAutoAndMotorSwitch();
        const int b123 = bsw ? bsw : 1;
        const int want = a == 1 ? b123 : (six ? 3 + b123 : 4);
        CHECK(Bank == want);
        CHECK(MotorEnabled == (a != 3));
        CHECK(BanksCount() == (six ? 6 : 4));
        // a block on bank changes (a transfer running): the bank stays, the motor still follows the switch
        BlockBankChanges = true; Bank = 2; MotorEnabled = (a == 3); ReadBankSwitch(); ReadAutoAndMotorSwitch();
        CHECK(Bank == 2 && MotorEnabled == (a != 3));
    }
    printf("test_banks (switches): %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''
# ------------------------------------------------------------------------------------------------------------ 3. the buddy byte
bw = src('include/BuddyWireless.h')
enc = '\n'.join(l for l in bw.split('\n') if re.match(r'\s*\*C1 (=|\|=) ', l) and 'C1 = 1;' not in l)
dec = '\n'.join(l for l in bw.split('\n') if re.match(r'\s*(DualRateInUse|Bank|MotorEnabled|SafetyON) = .*C1', l))
check(enc.count('\n') == 4 and dec.count('\n') == 3, 'the buddy byte: five lines encode, four decode (%d, %d)' % (enc.count('\n'), dec.count('\n')))
P3 = COMMON + r'''
static uint8_t Bank = 1, DualRateInUse = 1; static bool MotorEnabled = false, SafetyON = false, SixBanks = false;
static uint8_t BanksCount() { return SixBanks ? 6 : 4; }
static void encode(uint8_t *C1) {
''' + enc + r'''
}
static void decode(uint8_t C1) {
''' + dec + r'''
    if (Bank > BanksCount())
        Bank = 4;
}
int main()
{
    for (int six = 0; six < 2; ++six) for (int b = 1; b <= 6; ++b) for (int r = 1; r <= 4; ++r) for (int m = 0; m < 2; ++m) for (int s = 0; s < 2; ++s) {
        SixBanks = true; Bank = (uint8_t) b; DualRateInUse = (uint8_t) r; MotorEnabled = m; SafetyON = s;
        uint8_t C1 = 0xFF; encode(&C1);
        CHECK((C1 & 1) == 0);   // (bit 0 = the pupil has the switches: never set here)
        SixBanks = six; Bank = 0; DualRateInUse = 0; MotorEnabled = !m; SafetyON = !s; decode(C1);
        CHECK(Bank == (six || b <= 4 ? b : 4) && DualRateInUse == r && MotorEnabled == (bool) m && SafetyON == (bool) s);
    }
    printf("test_banks (buddy): %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''
# ------------------------------------------------------------------------------------------------------------ 4. the fingerprint
crc = lift('lib/LdrcLink/LdrcLink.cpp', 'uint32_t crc32(const uint8_t *data, size_t n, uint32_t crc)')
FP_DECL = r'''
namespace ldrc {
''' + crc + r'''
}
#define Ch9_SW 4
#define CONTROL_FINGERPRINT_VERSION 1
int Trims[7][CHANNELSUSED + 1]; uint8_t ServoSpeed[7][CHANNELSUSED + 1], Exponential[7][CHANNELSUSED + 1], InterpolationTypes[7][CHANNELSUSED + 1];
uint8_t CurvePoint[7][CHANNELSUSED + 1][CURVE_POINTS_MAX], CurvePointCount[CHANNELSUSED + 1], Mixes[MAXMIXES + 1][17], SubTrims[CHANNELSUSED + 1], InputTrim[4], InPutStick[CHANNELSUSED], DualRateRate[7];
uint8_t MacrosBuffer[MAXMACROS][BYTESPERMACRO], MotorChannelZero, MotorChannel, Drate1, Drate2, Drate3, DualRateChannels[8], BanksInUse[6], ChannelOutPut[16], ServoFrequency[11], ServoCentrePulse[11], RotorFlight_V, SticksMode, SwitchNumber[8], TrimNumber[8], BankSwitch, Autoswitch, TopChannelSwitch[12], BuddySwitch, DualRatesSwitch, SafetySwitch, FrontSwitchUnused, MaxRangeNarrow, ArmingChannel, BuddyControlled;
uint16_t ChannelMin[CHANNELSUSED], ChannelMidLow[CHANNELSUSED], ChannelCentre[CHANNELSUSED], ChannelMidHi[CHANNELSUSED], ChannelMax[CHANNELSUSED], ReversedChannelBITS, TrimMultiplier;
bool CopyTrimsToAll, FailSafeChannel[CHANNELSUSED], LinkRatesToBanks, UseMotorKill, SwitchReversed[8], SixBanks = false;
uint8_t CurveN(uint8_t ch) { const uint8_t n = CurvePointCount[ch]; return (n == 3 || n == 7 || n == 9) ? n : 5; }
uint8_t CurveMid(uint8_t n) { return (n - 1) / 2; }
''' + lift('include/Utilities.h', 'void CurveLegacyFive(uint8_t b, uint8_t ch, uint8_t *five)') + r'''
static void fill(uint32_t s, bool six) {   // the same setup from the same seed, whatever the firmware; banks 5 and 6 garbage unless six
    seed = s;
    auto r8 = [&]() { return (uint8_t) rnd(); };
    for (int b = 0; b < 7; ++b) for (int i = 0; i < CHANNELSUSED + 1; ++i) { Trims[b][i] = r8(); ServoSpeed[b][i] = r8(); Exponential[b][i] = r8(); InterpolationTypes[b][i] = r8(); for (int k = 0; k < CURVE_POINTS_MAX; ++k) CurvePoint[b][i][k] = r8(); }
    for (int i = 0; i < CHANNELSUSED + 1; ++i) CurvePointCount[i] = (uint8_t) ((int[]){3, 5, 7, 9}[rnd() % 4]);
    for (int j = 0; j <= MAXMIXES; ++j) for (int i = 0; i < 17; ++i) Mixes[j][i] = r8();
    for (int i = 0; i < CHANNELSUSED + 1; ++i) SubTrims[i] = r8();
    for (int i = 0; i < 4; ++i) InputTrim[i] = r8();
    for (int i = 0; i < CHANNELSUSED; ++i) { InPutStick[i] = r8(); FailSafeChannel[i] = rnd() & 1; ChannelMin[i] = (uint16_t) rnd(); ChannelMidLow[i] = (uint16_t) rnd(); ChannelCentre[i] = (uint16_t) rnd(); ChannelMidHi[i] = (uint16_t) rnd(); ChannelMax[i] = (uint16_t) rnd(); ChannelOutPut[i] = r8(); }
    for (int i = 0; i < 7; ++i) DualRateRate[i] = r8();
    for (int j = 0; j < MAXMACROS; ++j) for (int i = 0; i < BYTESPERMACRO; ++i) MacrosBuffer[j][i] = r8();
    MotorChannelZero = r8(); MotorChannel = r8(); Drate1 = r8(); Drate2 = r8(); Drate3 = r8(); for (int i = 0; i < 8; ++i) DualRateChannels[i] = r8();
    for (int i = 0; i < 6; ++i) BanksInUse[i] = r8();
    for (int i = 0; i < 11; ++i) { ServoFrequency[i] = r8(); ServoCentrePulse[i] = r8(); }
    RotorFlight_V = r8(); SticksMode = r8(); for (int i = 0; i < 8; ++i) { SwitchNumber[i] = r8(); TrimNumber[i] = r8(); SwitchReversed[i] = rnd() & 1; }
    BankSwitch = r8(); Autoswitch = r8(); for (int i = 0; i < 12; ++i) TopChannelSwitch[i] = r8(); BuddySwitch = r8(); DualRatesSwitch = r8(); SafetySwitch = r8();
    FrontSwitchUnused = r8(); MaxRangeNarrow = rnd() & 1; ArmingChannel = r8(); BuddyControlled = r8(); ReversedChannelBITS = (uint16_t) rnd(); TrimMultiplier = (uint16_t) (rnd() % 26);
    CopyTrimsToAll = rnd() & 1; LinkRatesToBanks = rnd() & 1; UseMotorKill = rnd() & 1;
    SixBanks = six;
}
'''
def fp_program(text, six_too):
    body = lift_from(text, 'uint32_t ControlFingerprint()')
    fpdef = '\n'.join(l for l in text.split('\n') if l.startswith('static uint32_t FingerprintSoFar') ) + '\n' + lift_from(text, 'static inline void Fp(int32_t v)')
    return COMMON + FP_DECL + fpdef + body + r'''
int main()
{
    for (uint32_t s = 1; s <= 8; ++s) { fill(s, false); printf("%u %08X\n", s, (unsigned) ControlFingerprint()); }
''' + (r'''    for (uint32_t s = 1; s <= 8; ++s) { fill(s, true); printf("six %u %08X\n", s, (unsigned) ControlFingerprint()); }
''' if six_too else '') + r'''
    return 0;
}
'''
# ------------------------------------------------------------------------------------------------------------ run
rc1, _ = build_run('t_file', P1); check(rc1 == 0, 'the file')
rc2, _ = build_run('t_switches', P2); check(rc2 == 0, 'the switches')
rc3, _ = build_run('t_buddy', P3); check(rc3 == 0, 'the buddy byte')
# B217: the record's place is 32 bits wide in the firmware itself, and both readers of the banks file go through the one routine
check('uint32_t StartLocation = 0;' in defs1 and not re.search(r'uint16_t\s+StartLocation', defs1 + sdc) and 'bool SdModelRecordReadable(uint32_t address)' in src('include/SdHealth.h')
      and sdc.count('StartLocation = SDCardAddress;') == 2 and len(re.findall(r'\bStartLocation\s*[&|^+\-*/%]?=[^=]', sdc)) == 2 and 'if (ModelsFileNumber.seek(address))' in src('include/SdHealth.h') and not re.search(r'\baddress\s*[&|^+\-*/%]?=[^=]', lift('include/SdHealth.h', 'FLASHMEM __attribute__((noinline)) bool SdModelRecordReadable(uint32_t address)'))   # (the review: set in two places, whole, and nowhere cut down; the record check seeks to the very place)
      and 'if (!SdModelRecordReadable(StartLocation))' in sdc and 'const int b = StartLocation + MODEL_EXT_OFFSET_B113;' in sdc
      and 'taken = BanksFromFile(BanksSlot());' in sdc and 'BanksFromFile((uint8_t)ModelNumber)' in sdc and sdc.count('BanksFileRead(') == 2 and sdc.count('BanksFileWrite(') == 1
      and 'BanksFileWrite(BanksSlot(), blk, BANKS_BLOCK_LEN);' in sdc and 'BanksFileWrite(BanksSlotOld' not in sdc,
      'B217 the record\'s place is 32 bits wide: every slot its own banks file, written there only; the old file only read, through BanksFromFile')
old_text = fg_old.replace('#define BANKS_USED', '#define BANKS_USED_unused')   # (B129's loops say BANKS_USED + 1: four there)
rc4, out_old = build_run('t_fp_old', fp_program(old_text, False).replace('#define BANKS_USED 6', '#define BANKS_USED 4'))   # (B129's world: four)
rc5, out_new = build_run('t_fp_new', fp_program(fg, True))
four_old = [l for l in out_old.split('\n') if l and not l.startswith('six')]
four_new = [l for l in out_new.split('\n') if l and not l.startswith('six')]
six_new = [l.split()[2] for l in out_new.split('\n') if l.startswith('six')]
check(rc4 == 0 and rc5 == 0 and len(four_old) == 8 and four_old == four_new, 'the fingerprint of a four-bank setup: B130 gives B129\'s number (%s vs %s)' % (four_old[:2], four_new[:2]))
check(len(six_new) == 8 and all(six_new[i] != four_new[i].split()[1] for i in range(8)), 'with six banks on, a different number')
print('fingerprint: 8 setups the same as B129\'s; 8 differ with six banks on')
# ------------------------------------------------------------------------------------------------------------ 5. sources and pages
main_cpp = src('src/main.cpp'); menu = src('include/MenuOptions.h')
check(sdc.count('for (j = 0; j < BANKS_IN_FILE + 1; ++j)') == 8 and 'BANKS_USED + 1; ++j)\n' not in sdc.replace('for (int j = 0; j < BANKS_USED + 1; ++j)', ''), 'SDcard.h: the eight file loops stay at four banks')
check(fg.count('for (j = 0; j < BANKS_IN_FILE + 1; ++j)') == 4 and fg.index('Fp(0x5EC5)') < fg.index('Fp(0x5EC6)') < fg.index('return FingerprintSoFar;'), 'FlightGuard.h: four file loops; banks 5 and 6 folded in last, only when used')
check('#define BANKS_USED 6' in defs1 and '#define BANKS_IN_FILE 4' in defs1 and '#define MAXFILELEN (1024 * 4)' in defs1 and defs1.count('{"Profile 6"}') == 1 and 'BANKFIVE,   // "Profile 5"' in defs1, '1Definitions.h: six banks, the file at four, a 4k .MOD, the names and sounds')
check(sw.count('Bank = UpperBank();') == 2 and 'Bank = 4;' not in sw.split('void ReadAutoAndMotorSwitch()')[1].split('/****')[0], 'Switches.h: the mid and near positions pick the upper bank')
check('SendValue((char *)"c3", SixBanks ? 1 : 0);' in menu and 'SixBanksSet(six == 1);' in menu, 'Model options: the Six banks switch sent and read')
check('b <= BanksCount() && found < 3' in main_cpp and '"vis BK%d,%d"' in main_cpp and 'SixBanks = false; // B130' in main_cpp and 'if (Bank >= 1 && Bank <= 4)\n        SendCommand(FMPress[Bank - 1]);' in main_cpp, 'main.cpp: the centre note, the Bank names page, the defaults and the old front marks')
adj = src('include/RF_Adjust.h'); kt = adj[adj.index('FLASHMEM void AdjustKindTapped()'):]; kt = kt[:kt.index('\n}\n')]
fit = adj[adj.index('FLASHMEM static bool AdjFitBankRow(int i)'):]; fit = fit[:fit.index('\n}\n')]
right = adj[adj.index('FLASHMEM static bool AdjBankRowRight(const AdjRow &r)'):]; right = right[:right.index('\n}\n')]
check('if (AdjBankLine(r) && (!fits || n < BanksCount() || room < AdjRoomWanted(lo, hi, n)))' in fit and 'AdjSpaceBanks(r.ch + 5, AdjBankWhy, sizeof(AdjBankWhy));' in fit and 'if (!spaced && r.kind == AK_SWITCH && r.n == n' in fit and 'if (!AdjBankLine(r) && !fits) { AdjBankFitted[i] = false; return false; }' in fit, "B133: a bank line that cannot tell every bank apart is spaced, no question asked, then fitted; a rates switch of its own is left alone")
check('AdjBankLine(r) ? (n < BanksCount() || r.n != BanksCount()) : r.n < n' in right and 'return r.fn == 2 || (r.fn == 1 && LinkRatesToBanks);' in adj, "B133: a bank line is right only with a zone for every bank of the model; the rates selector follows the banks only when the rates do")
check('GetConfirmation((char *)"page AdjustView", ask)' not in kt and '"Banks 1 to %d of %d"' not in adj, "B132's offer and its words are gone")
check('Press Save: the bank selector now matches this transmitter' in adj and 'AdjBankWhy[0] ? "\\r\\n" : ""' in adj, 'the live fit says what it set, then Press Save')
wnc = main_cpp[main_cpp.index('void WriteNewCurve()'):]; wnc = wnc[:wnc.index('\n}\n')]
check('for (int p = 1; p <= BanksCount(); ++p)' in wnc, "B131: the curve page's Copy to all banks reaches banks 5 and 6 (Malcolm, 19 Oct: 'omitted 5,6')")
check(main_cpp.count('for (int fm = 1; fm <= BanksCount(); ++fm)') == 1 and 'for (int fm = 1; fm < 5; ++fm)' not in main_cpp and 'for (j = 1; j <= 4; ++j)' not in main_cpp and 'for (int j = 1; j <= 4; ++j)' not in main_cpp, 'main.cpp: no four-bank loop left (trims to centre, the defaults, InitCentreDegrees)')
check('The trims of every bank' in src('include/Trims.h') and 'fm <= BanksCount()' in src('include/Trims.h'), 'Trims.h: every bank')
# B212: when the model was last edited, in its own data (the behaviour is run above, program "file", part e)
sdc_now = src('include/SDcard.h'); mo_now = src('include/MenuOptions.h')
check('const uint32_t t = Teensy3Clock.get(); // (B169: follows the clock chip)\n    return t >= 1704067200u ? t : 0;' in sdc_now, 'B212: the clock the edited time is taken from is as the test\'s own (2024 or later, else not known)')
check(sdc_now.count('if (ModelCrcOn && ModelContentCrc != 0 && (uint32_t)~ModelCrcAcc != ModelContentCrc)\n        ModelEditedEpoch = BackupEpochNow();') == 1 and sdc_now.count('ModelEditedEpoch = BackupEpochNow()') == 1, 'B212: the edited time moves in ONE place: a save whose content CRC is not the one it had')
check(sdc_now.index('ModelEditedEpoch = BackupEpochNow();') > sdc_now.index('ModelCrcFold(blk, BANKS_BLOCK_LEN);') and sdc_now.index('ModelEditedEpoch = BackupEpochNow();') < sdc_now.index('    int end = pos;   // B170: where the mark goes'), 'B212: ... after the whole content is in the CRC, before anything of the extension is written')
check(sdc_now.count('|| ModelEditedEpoch != 0) // (B212: a known edited time is carried, in a bare .MOD too)') == 2, 'B212: both builds (with and without the ELRS test code) write the extension for a known edited time')
check('ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = 0; // B170: until its mark is read\n    ModelEditedEpoch = 0;' in sdc_now, 'B212: a model read begins with no edited time (a memory not in use has none)')
check(re.search(r'ModelEditedEpoch\s*=(?!=)', main_cpp) is None and len(re.findall(r'ModelEditedEpoch\s*=(?!=)', sdc_now)) == 4 and re.search(r'ModelEditedEpoch\s*=(?!=)', mo_now) is None, 'B212: nothing but the model\'s read and save sets the edited time')
check('const uint32_t edited = ModFileEditedEpoch(f);' in mo_now and '"%s\\r\\nLast edited %s\\r\\n(%lu bytes)"' in mo_now and 'Written to this card' in mo_now and '"%s\\r\\nWritten on' not in mo_now, 'B212: the file\'s box says when the model was edited; the card\'s date only for a file with no such time, and called what it is')
check('if (again)\n            ShowModelEditedDate();' in mo_now and 'snprintf(msg, sizeof(msg), "%s\\r\\nLast edited %s", ModelName, when);' in mo_now, 'B212: two taps on the chosen model say when it was last edited')
for f, want in (('BANKNAME.TXT', "'Six banks'"), ('ONESWICH.TXT', "'Six banks'"), ('RXSETUP1.TXT', 'SIX BANKS:')):
    t = open(os.path.join(ROOT, 'Help files for SD', f)).read()
    check(want in t and all(len(l) <= 70 for l in t.replace('|', '\n').split('\n')), f + ' says six banks, lines of 70 or fewer')
if os.path.exists(SCREEN):
    pg = json.load(open(os.path.join(SCREEN, 'sd', 'hmi', 'pages', '20.json'))); by = {c['n']: c for c in pg['comps']}
    check(all(k in by for k in ('BK5', 'BK6', 't5', 't6', 't7')) and all(len(by['BK%d' % k]['opt']) == 38 for k in range(1, 7)) and by['BK1']['opt'][34] == 'Bank 5' and by['b1']['ev']['r'].endswith('BK6.val=35'), 'page 20: six boxes, 38 names, the presets set six')
    pg9 = json.load(open(os.path.join(SCREEN, 'sd', 'hmi', 'pages', '9.json'))); by9 = {c['n']: c for c in pg9['comps']}
    check('c3' in by9 and by9['c3']['t'] == 'switch' and by9['l_t5']['txt'] == 'Six banks (off: four)', 'page 9: the Six banks switch (B142: says what off means)')
    for i in (105, 106, 107, 108):
        check(os.path.getsize(os.path.join(SCREEN, 'sd', 'hmi', 'audio', '%d.wav' % i)) > 20000, 'clip %d on the card' % i)
    res = json.load(open(os.path.join(SCREEN, 'hmi', 'resources.json')))
    check(all(str(i) in res['audio'] for i in (105, 106, 107, 108)), 'the clips in resources.json')
    sm = open(os.path.join(SCREEN, 'src', 'main.cpp')).read()
    check('keepFolder("/banks56"' in sm and 'endsWith(name, ".b56")' in sm, 'the screen keeps and puts back the banks files')
else:
    print('(ESP32-board2 is not here: the pages not checked)')
print('test_banks: %d checks, %d failures' % (checks, fails))
sys.exit(1 if fails else 0)
