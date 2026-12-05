#!/usr/bin/env python3
"""A card with no /log folder never got a log (5 Dec 2026, found by Malcolm on a new transmitter): MakeLogFolder (SDFiles.h) makes it at switch-on.
   The real routine is lifted from the source and run against a card that counts what is asked of it; the text is checked for where it is called."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sd = open(os.path.join(ROOT, 'TransmitterCode', 'include', 'SDFiles.h')).read()
mn = open(os.path.join(ROOT, 'TransmitterCode', 'src', 'main.cpp')).read()
m = re.search(r'FLASHMEM void MakeLogFolder\(\)\n\{.*?\n\}\n', sd, re.S)
fails = 0; checks = 0
def check(ok, what):
    global fails, checks
    checks += 1
    if not ok: fails += 1; print('FAIL:', what)
check(bool(m), 'MakeLogFolder is in SDFiles.h, in flash')
if m:
    src = r'''
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#define FLASHMEM
struct Card { std::set<std::string> dirs; int asked = 0, made = 0; bool takes = true;
              bool exists(const char *p) { ++asked; return dirs.count(p) > 0; }
              bool mkdir(const char *p) { ++made; if (takes) dirs.insert(p); return takes; } } SD;
#define TINYCARD SD
''' + m.group(0) + r'''
int fails = 0, checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
int main() {
    MakeLogFolder(); CHECK(SD.made == 1 && SD.dirs.count("/log") == 1);            // a fresh card: made, once
    MakeLogFolder(); CHECK(SD.made == 1 && SD.asked == 2);                          // there already: only asked
    SD = Card(); SD.dirs.insert("/log"); MakeLogFolder(); CHECK(SD.made == 0);      // a card that has it: not touched
    SD = Card(); SD.takes = false; MakeLogFolder(); MakeLogFolder(); CHECK(SD.made == 2 && SD.dirs.empty()); // a card that will not take it: asked again next time, nothing else
    printf("%d %d\n", checks, fails); return fails != 0;
}'''
    with tempfile.TemporaryDirectory() as d:
        open(os.path.join(d, 't.cpp'), 'w').write(src)
        r = subprocess.run(['c++', '-std=c++17', '-o', os.path.join(d, 't'), os.path.join(d, 't.cpp')], capture_output=True, text=True)
        check(r.returncode == 0, 'the lifted routine compiles: ' + r.stderr[:300])
        if r.returncode == 0:
            r = subprocess.run([os.path.join(d, 't')], capture_output=True, text=True)
            print(r.stdout.strip()); c, f = (int(x) for x in r.stdout.strip().split('\n')[-1].split())
            checks += c; fails += f
norm = re.sub(r'//[^\n]*', '', mn)
at = re.search(r'CheckSDCard\(\);\s*if \(SD_Card_Exists\)\s*MakeLogFolder\(\);\s*if \(SD_Card_Exists\)\s*TidyLogFolder\(\);', norm)
check(bool(at), 'main.cpp: the folder is made right behind the card\'s check and before the tidying, only with a card')
check(mn.count('MakeLogFolder()') == 1 and sd.count('MakeLogFolder()') == 1, 'called in one place, defined once')
check('mkdir' not in re.search(r'FASTRUN void OpenLogFileW\(\)\n\{.*?\n\}\n', sd, re.S).group(0), 'the log\'s opener (fast memory, in flight) makes no folder')
print(f'test_logfolder: {checks} checks, {fails} failures')
sys.exit(1 if fails else 0)
