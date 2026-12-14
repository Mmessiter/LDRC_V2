#!/usr/bin/env python3
"""Host test of the transmitter's own name (B216, TransmitterName.h; Malcolm, 13 Dec 2026).
   1. The REAL routines on the Mac over a fake EEPROM: what may stand in a name, the block and its sum, a Teensy never named (FF), a block
      spoilt in any one byte, a save writes only what differs and reads back, the words for the hello line.
   2. The source, read: the page's name is taken only from a page that has the box, never with a model connected, never from no answer; the
      name is no part of the fingerprint or of the card's files; the EEPROM bytes are nobody else's; the hello line keeps its room.
   3. The page file (the sibling ESP32-board2, when it is there): the box, its 30 characters, the mark tnv = 1.
   python3 dev/test_txname/test_txname.py"""
import json, os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TC = os.path.join(ROOT, 'TransmitterCode')
def src(rel): return open(os.path.join(TC, rel), encoding='utf-8', errors='replace').read()
checks = fails = 0
def check(ok, what):
    global checks, fails
    checks += 1
    if not ok: fails += 1; print('FAIL:', what)
tn = src('include/TransmitterName.h')
a = tn.index('// TXTAG-LOGIC-BEGIN'); b = tn.index('// TXTAG-LOGIC-END')
rest = tn[b:tn.index('#endif', b)]
PROG = r'''
#include <cstdio>
#include <cstdint>
#include <cstring>
#define FLASHMEM
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static uint8_t cells[4284]; static int writes = 0;
struct { uint8_t read(int a) { return cells[a]; } void write(int a, uint8_t v) { cells[a] = v; ++writes; } } EEPROM;
''' + tn[a:b] + rest + r'''
int main()
{
    char out[64]; uint8_t blk[TXTAG_LEN];
    // what may stand in a name
    TxTagClean(out, "  Green 2  "); CHECK(!strcmp(out, "Green 2"));
    TxTagClean(out, " "); CHECK(!strcmp(out, ""));
    TxTagClean(out, ""); CHECK(!strcmp(out, ""));
    TxTagClean(out, "Pt\xC3\xA9ol\x01my\x7F"); CHECK(!strcmp(out, "Ptolmy"));
    TxTagClean(out, "Mehul's \"new\" one"); CHECK(!strcmp(out, "Mehul's 'new' one"));                                  // as the screen will show it (Nextion.h CopyTextForNextion)
    { char again[64]; TxTagClean(again, out); CHECK(!strcmp(again, out)); }                                                // ... and what the page gives back is the same name
    TxTagClean(out, "123456789012345678901234567890EXTRA"); CHECK(strlen(out) == 30 && !strcmp(out, "123456789012345678901234567890"));
    TxTagClean(out, "12345678901234567890123456789 X"); CHECK(!strcmp(out, "12345678901234567890123456789"));   // cut at 30, then the space at its end goes
    // a Teensy never named: FF everywhere, and zero everywhere
    memset(cells, 0xFF, sizeof cells); strcpy(TransmitterName, "stale"); ReadTransmitterName(); CHECK(!strcmp(TransmitterName, ""));
    memset(cells, 0, sizeof cells); strcpy(TransmitterName, "stale"); ReadTransmitterName(); CHECK(!strcmp(TransmitterName, ""));
    memset(cells, 0xFF, sizeof cells);
    // a save: kept, read back, only its own 33 bytes touched
    writes = 0; CHECK(SaveTransmitterName(" Green 2 ")); CHECK(!strcmp(TransmitterName, "Green 2")); CHECK(writes == TXTAG_LEN);
    for (int i = 0; i < 4284; ++i) if (i < TXTAG_ADDR || i >= TXTAG_ADDR + TXTAG_LEN) CHECK(cells[i] == 0xFF);
    CHECK(cells[4200] == 0xFF && cells[4201] == 0xFF && cells[4203] == 0xFF && cells[4204] == 0xFF);
    CHECK(TXTAG_ADDR + TXTAG_LEN <= 4284);
    writes = 0; CHECK(!SaveTransmitterName("Green 2")); CHECK(!SaveTransmitterName("  Green 2 ")); CHECK(writes == 0);           // the same name: nothing written
    writes = 0; CHECK(SaveTransmitterName("Green 3")); CHECK(writes == 2); CHECK(!strcmp(TransmitterName, "Green 3"));            // one letter and the sum
    strcpy(TransmitterName, "x"); ReadTransmitterName(); CHECK(!strcmp(TransmitterName, "Green 3"));                              // as after a power cycle
    CHECK(SaveTransmitterName("")); CHECK(!strcmp(TransmitterName, "")); ReadTransmitterName(); CHECK(!strcmp(TransmitterName, "")); // a name taken away is a whole block too
    CHECK(cells[TXTAG_ADDR] == TXTAG_MARK0 && cells[TXTAG_ADDR + 1] == TXTAG_MARK1);
    CHECK(SaveTransmitterName("123456789012345678901234567890")); CHECK(strlen(TransmitterName) == 30);
    // a block spoilt in any one byte, by any one bit: no name (never a wrong name)
    SaveTransmitterName("Ptolemy");
    for (int i = 0; i < TXTAG_LEN; ++i) for (int bit = 0; bit < 8; ++bit)
    {
        cells[TXTAG_ADDR + i] ^= (uint8_t)(1 << bit);
        strcpy(TransmitterName, "x"); ReadTransmitterName(); CHECK(!strcmp(TransmitterName, ""));
        cells[TXTAG_ADDR + i] ^= (uint8_t)(1 << bit);
    }
    ReadTransmitterName(); CHECK(!strcmp(TransmitterName, "Ptolemy"));
    // pack and unpack
    TxTagPack(blk, "Blue 1"); CHECK(TxTagUnpack(blk, out) && !strcmp(out, "Blue 1"));
    // the hello line
    CHECK(!strcmp(TransmitterNameHello(), ";name=Ptolemy"));
    SaveTransmitterName("a;b=c"); CHECK(!strcmp(TransmitterNameHello(), ";name=a b c"));
    SaveTransmitterName("123456789012345678901234567890"); CHECK(!strcmp(TransmitterNameHello(), ";name=12345678901234567890"));
    SaveTransmitterName(""); CHECK(!strcmp(TransmitterNameHello(), ""));
    printf("%d %d\n", checks, fails);
    return fails ? 1 : 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    open(os.path.join(d, 't.cpp'), 'w').write(PROG)
    r = subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-o', os.path.join(d, 't'), os.path.join(d, 't.cpp')], capture_output=True, text=True)
    check(r.returncode == 0, 'the real routines compile on the Mac: ' + r.stderr[:600])
    if r.returncode == 0:
        r = subprocess.run([os.path.join(d, 't')], capture_output=True, text=True)
        sys.stderr.write(r.stderr)
        n, f = (r.stdout.split() + ['0', '1'])[:2]
        checks += int(n); fails += int(f)
        check(r.returncode == 0 and int(n) > 280, 'the real routines over the fake EEPROM (%s checks)' % n)

# 2. the source, read
mo = src('include/MenuOptions.h'); fg = src('include/FlightGuard.h'); mc = src('src/main.cpp'); sd = src('include/SDcard.h')
end = mo[mo.index('void SystemPage1End()'):mo.index('void Blank()')]
take = mo[mo.index('FLASHMEM static bool TakeTransmitterName'):mo.index('void SystemPage1End()')]
check(re.search(r'if \(GetValue\(tnv\) == 1\)[^{]*\{[^}]*GetText\(TxTag, nm, sizeof\(nm\)\);\s*if \(BoxesLost == lost\)\s*TxTagRefused = TakeTransmitterName\(nm\);', end, re.S), 'the name is asked only of a page that says tnv = 1, and no answer is not a name')
check(end.count('GetText(TxTag') == 1 and 'SaveTransmitterName' not in end, 'the page end saves the name through TakeTransmitterName only')
check(take.index('strcmp(clean, TransmitterName) == 0') < take.index('SticksModeMustStay()') < take.index('SaveTransmitterName(clean)'), 'the same name: nothing; a model connected: refused; only then the save')
check('return true;' in take[take.index('SticksModeMustStay()'):take.index('SaveTransmitterName(clean)')], 'a model connected: refused before the EEPROM is touched')
check('The transmitter\'s name was not changed.' in end and end.index('if (TxTagRefused)') > end.index('SendCommand(pTXSetupView)'), 'the refusal is said, after the page has gone')
check(re.search(r'if \(TxTagRefused\)[^}]*if \(!RadiosMustBeOff\(\)\)\s*MsgBox', end, re.S), 'no waiting box while the model may fly')
start = mo[mo.index('void SystemPage1Start()'):mo.index('FLASHMEM static bool SticksModeMustStay')]
check('SendText(Tx_Tag, TransmitterName);' in start, 'the page is given the name')
fp = fg[fg.index('#define CONTROL_FINGERPRINT_VERSION'):fg.index('const char *ControlFingerprintText') if 'const char *ControlFingerprintText' in fg else fg.index('LinkPageAllows')]
check('TransmitterName' not in fp and 'TxTag' not in fp, 'the name is no part of the fingerprint')
check('CONTROL_FINGERPRINT_VERSION 1\n' in fg, 'the fingerprint is version 1 still')
nx = src('include/Nextion.h'); cp = nx[nx.index('void CopyTextForNextion'):nx.index('void BuildText')]
check("if (c == '\"')\n            c = '\\'';" in cp and cp.count('c = ') == 3, 'the screen is sent a name as TxTagClean keeps it: a double quote as an apostrophe, and nothing else changed below 0xFE')
check('TransmitterName' not in sd and 'TxTag' not in sd, 'the name is in no file of the card')
check(mc.index('#include "TransmitterName.h"') < mc.index('#include "MenuOptions.h"') < mc.index('#include "FlightGuard.h"'), 'TransmitterName.h before its users')
check(mc.index('FwTrialAtBoot();') < mc.index('ReadTransmitterName();') < mc.index('void loop()') and mc.index('ReadTransmitterName();') < mc.index('LogRestartCause();'), 'the name is read in setup, before the start is logged')
check(mc.count('ReadTransmitterName();') == 1, 'read once')
used = set()
for rel in os.listdir(os.path.join(TC, 'include')):
    if rel.endswith('.h') and rel != 'TransmitterName.h':
        for m in re.finditer(r'#define\s+\w+\s+(42\d\d)\b', src('include/' + rel)): used.add(int(m.group(1)))
check(used and not any(4210 <= u <= 4242 for u in used), 'nobody else keeps a byte at 4210-4242 (others: %s)' % sorted(used))
writers = [rel for rel in os.listdir(os.path.join(TC, 'include')) if rel.endswith('.h') and 'SaveTransmitterName(' in src('include/' + rel)]
check(sorted(writers) == ['MenuOptions.h', 'TransmitterName.h'], 'the name is saved from System page one only (%s)' % writers)
check('static char text[208];' in fg and 'PerfHelloText(), TransmitterNameHello());' in fg and fg.index('snvs=%lu;%s%s"') > 0, 'the hello line: the name last, behind everything else')
check('if (TransmitterName[0])' in fg and '"Transmitter: %s"' in fg, 'a named transmitter says so in its log at each start')
for word in ('ReadTransmitterName', 'SaveTransmitterName', 'TransmitterNameHello', 'TxTagClean', 'TxTagSum', 'TxTagPack', 'TxTagUnpack', 'TxTagForHello'):
    check(re.search(r'^FLASHMEM [^\n]*\b%s\(' % word, tn, re.M), word + ' is in flash, not in the fast memory')
check(re.search(r'^FLASHMEM static bool TakeTransmitterName\(', mo, re.M), 'TakeTransmitterName is in flash')

# 3. the page file
pagef = os.path.join(os.path.dirname(ROOT), 'ESP32-board2', 'board4', 'nextion-emulator', 'sd', 'hmi', 'pages', '25.json')
if os.path.exists(pagef):
    pg = json.load(open(pagef)); by = {c['n']: c for c in pg['comps']}
    if 'TxTag' in by:
        check(by['TxTag']['t'] == 'text' and by['TxTag']['a']['txt_maxl'] == 30 and by['TxTag']['a']['key'] == 1, 'the box TxTag: text, 30 characters, the letters keyboard')
        check(by.get('tnv', {}).get('val') == 1 and by['tnv']['t'] == 'variable' and by['tnv']['sta'] == 0, 'the mark tnv = 1')
        check(len({c['i'] for c in pg['comps']}) == len(pg['comps']), 'every part of page 25 has its own id')
        check(by['TxTag']['y'] + by['TxTag']['h'] <= by['Progress']['y'] and by['TxName']['y'] + by['TxName']['h'] <= by['TxTag']['y'], 'the new row stands clear')
    else: print('NOTE: this page 25 has no TxTag box yet (a main board with the name takes none from it)')
else: print('NOTE: no sibling ESP32-board2: the page file was not looked at')
print('test_txname: %d checks, %d failures' % (checks, fails))
sys.exit(1 if fails else 0)
