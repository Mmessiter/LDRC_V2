#!/usr/bin/env python3
"""B216: the simple log (LogDetail.h). The real rule (the lines between LOGDETAIL-LOGIC-BEGIN/END) is compiled on the Mac and asked about
lines of real logs: what the pilot keeps, what the workshop keeps. Also: the copy routine's gate, as LogFilesDisplay.h writes it, run over a
whole log - nothing but whole entries may go, and with "Show all" the copy is the old one byte for byte."""
import os, re, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); INC = os.path.join(HERE, '..', '..', 'TransmitterCode', 'include')
src = open(os.path.join(INC, 'LogDetail.h')).read()
logic = src[src.index('// LOGDETAIL-LOGIC-BEGIN'):src.index('// LOGDETAIL-LOGIC-END')]
disp = open(os.path.join(INC, 'LogFilesDisplay.h')).read()
m = re.search(r'    auto put = \[&\]\(char c\)\n.*?\n    };\n(    while \(\(n = src\.read.*?)\n    if \(oi\)\n', disp, re.S)
assert m, 'the copy loop was not found in LogFilesDisplay.h'
put = disp[disp.index('    auto put = [&](char c)'):disp.index('    while ((n = src.read')]
loop = m.group(1)
wrapnow = disp[disp.index('FLASHMEM bool WrapNow'):disp.index('/****', disp.index('FLASHMEM bool WrapNow'))]
defs = disp
wp = re.search(r'#define WRAPPOINT\s+(\S+)', defs).group(1); mx = re.search(r'#define MXLINELENGTH\s+(\S+)', defs).group(1)
cpp = r'''
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <string>
#define FLASHMEM
#define ELRS_TEST
#define WRAPPOINT %s
#define MXLINELENGTH %s
%s
%s
static void KickTheDog() {}
struct Src { const std::string &s; size_t at = 0; int read(char *b, size_t n) { size_t k = s.size() - at; if (k > n) k = n; memcpy(b, s.data() + at, k); at += k; return (int) k; } };
struct Dst { std::string s; void write(const char *b, size_t n) { s.append(b, n); } };
static uint32_t ViewFileSize;
static std::string copy(const std::string &file, bool simple) {
    char in[512]; char out[1024]; uint16_t col = 0, oi = 0; int n; static char entry[400]; uint16_t en = 0; bool passing = false;
    Src src{file}; Dst dst; ViewFileSize = 0;
%s
%s
    if (oi) dst.write(out, oi);
    return dst.s;
}
int main(int argc, char **argv) {
    if (argc == 3 && !strcmp(argv[1], "line")) { printf("%%d\n", LogLineIsWorkshop(argv[2], (uint16_t) strlen(argv[2])) ? 1 : 0); return 0; }
    FILE *f = fopen(argv[2], "rb"); std::string s; char b[4096]; size_t k; while ((k = fread(b, 1, sizeof b, f)) > 0) s.append(b, k); fclose(f);
    std::string o = copy(s, !strcmp(argv[1], "simple")); fwrite(o.data(), 1, o.size(), stdout); return 0;
}
''' % (wp, mx, wrapnow, logic, put, loop)
d = tempfile.mkdtemp(); open(d + '/t.cpp', 'w').write(cpp)
r = subprocess.run(['c++', '-std=c++17', '-O1', '-Wall', '-o', d + '/t', d + '/t.cpp'], capture_output=True, text=True)
if r.returncode: print(r.stderr); sys.exit(1)
ask = lambda s: subprocess.run([d + '/t', 'line', s], capture_output=True, text=True).stdout.strip() == '1'
bad = []; n = 0
PILOT = ["10.31.39 - Connected to B Thundr1", "               - RX Volts per cell: 3.93", "10.36.15 - Motor On", "10.38.02 - Bank 2", "10.38.02 - Rate: 2",
         "               - ELRS packets per second: 330 (rate 333 Hz)", "               - ELRS power: 25 to 100 mW", "               - Lowest link quality: 93%; weakest signal: -95 dBm",
         "               - (End of this flight log.)", "10.41.27 - Safety On", "               - Time connected: 14 minutes and 28 seconds", "10.07.40 - Transmitter powered off while still connected",
         "\r\n10.31.39 - Connected to B52", "               - Disconnected from Jet B216", "               - Model memory matched: RAW 420 MCM (heard 1FAA0)", "               - ELRS: THROTTLE HELD - this model's throttle",
         "09.00.00 - ELRS: NO MODULE - not one good frame from it", "09.00.00 - ELRS: NOT CALLED CONNECTED (number 3) - the", "               - Max Current: 52.50 Amps", "10.37.15 - Motor running for 1 minute",
         "               - Receiver type: ELRS, RM RP4TD-M 2400 (Rotorflight 4.6.0)", "               - Time since boot: 14 minutes and 36 seconds", "", "\r\n", "               - Longest gap: 54 ms", "10.00.00 - RX: 2"]
SHOP = ["08.23.10 - Started: power on (rst=0x1 off=1); before it: page 0, crumb 0, 0 s after that start B173", "               - Transmitter: Red 1,Main test transmitter.",
        "               - ELRS: module 'RM Ranger Nano', receiver '', flight controller ''", "08.33.25 - ELRS: model's receiver is ELRS - the module has the link, LDRC's radio is silent",
        "               - ELRS: LINK UP 3497 ms after the line began (2412 ms after the model id) - connected", "10.32.06 - OK page 28: back to page 31 B216", "10.33.37 - Rotorflight OK: Model menu B216",
        "10.36.02 - Sounds saved: volume 53>67 fanfare 0>0 clicks 1>1 vario 0>0 clock 1>1 banks 1>1 connected 1>1 (page 19) B177", "10.32.08 - Front page from page 31: 'code 48'f 0 ms; framing on B178",
        "09.27.06 - Screen: core 1 (the loop's) silent for 367 ms: task loopTask", "\r\n10.00.00 - Screen frame dropped (an unframed code): 1 2", "               - Screen press not obeyed (its page had gone): x",
        "10.00.00 - The screen was showing another page (its key", "10.00.00 - ELRS: AMS - MODEL FOUND: the receiver obeys", "10.46.08 - ELRS: given up - nothing heard and the motor switch off (Disconnected)",
        "09.24.52 - Front page by itself: the screen restarted (rst=3) B172", "10.00.00 - Screen answer late: 'get tch0' after 300 ms B211"]
for s in PILOT:
    n += 1
    if ask(s): bad.append('a pilot\'s line was called the workshop\'s: ' + repr(s))
for s in SHOP:
    n += 1
    if not ask(s): bad.append('a workshop line was called the pilot\'s: ' + repr(s))
show = '--show' in sys.argv
logs = [a for a in sys.argv[1:] if a != '--show']
# a log of its own making, when none is given: every line above, an entry over the hold's 400, a last entry with no end mark
sample = d + '/sample.LOG'
open(sample, 'wb').write(('|\r\n'.join(SHOP[:5] + PILOT + SHOP[5:] + ['10.00.00 - Bank 3 ' + 'x' * 600, 'say "this"']) + '|\r\n10.00.01 - Motor Off').encode('latin1'))
logs.append(sample)
for L in logs:
    raw = open(L, 'rb').read()
    full = subprocess.run([d + '/t', 'all', L], capture_output=True).stdout
    simple = subprocess.run([d + '/t', 'simple', L], capture_output=True).stdout
    # "Show all": the old copy - every character of 32 and over, '"' as ', with wrap marks added only
    want = bytes(39 if c == 34 else c for c in raw if c >= 32)
    n += 1
    if full.replace(b'|', b'') != want.replace(b'|', b''): bad.append(L + ': the full copy lost or changed a character')
    # simple: every entry of the file either whole or absent, in order, nothing else
    ents = [bytes(39 if c == 34 else c for c in e if c >= 32) for e in raw.split(b'|')]
    keep = b''.join(e for e in ents if not ask(e.decode('latin1')) ) if len(ents) < 4000 else None
    n += 1
    if keep is not None and simple.replace(b'|', b'') != keep.replace(b'|', b''): bad.append(L + ': the simple copy is not the pilot\'s entries, whole and in order')
    n += 1
    if len(simple) > len(full): bad.append(L + ': simple is longer than full')
    if show: sys.stdout.write(simple.decode('latin1').replace('|', '\n'))
for b in bad: print('FAIL', b)
print('test_logdetail: %d checks, %d failures' % (n, len(bad))); sys.exit(1 if bad else 0)
