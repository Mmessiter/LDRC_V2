#!/usr/bin/env python3
"""B216 (Malcolm, 14 Dec 2026): on the Models page the right-hand list goes to the backup of the model chosen on the left.
The REAL ShowBackupOfThisModel of main.cpp is lifted and run on the Mac against a pretend list of files."""
import os, re, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, '..', '..', 'TransmitterCode', 'src', 'main.cpp'), encoding='utf-8', errors='replace').read()
i = src.index('FLASHMEM static void ShowBackupOfThisModel()'); j = src.index('\n}\n', i) + 3
real = src[i:j]
cpp = r'''
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cctype>
#include <initializer_list>
#define FLASHMEM
static char ModelName[31]; static uint8_t ExportedFileCounter; static char TheFilesList[150][24]; static int FileNumberInView; static uint16_t LastFileInView;
static int sent = -1, shown = 0;
static char toUpperCase(char c) { return (char) toupper((unsigned char) c); }
static void SendValue(char *box, int v) { if (!strcmp(box, "Mfiles")) sent = v; }
static void ShowFileNumber() { ++shown; }
%s
static int checks = 0, fails = 0;
static void files(std::initializer_list<const char *> l) { ExportedFileCounter = 0; memset(TheFilesList, '#', sizeof TheFilesList); for (auto n : l) { memcpy(TheFilesList[ExportedFileCounter], n, strlen(n) + 1 > 12 ? 12 : strlen(n) + 1); ++ExportedFileCounter; } }
static void want(const char *model, int at, int expect, const char *what) {   // expect: the row sent, -1 none
    strcpy(ModelName, model); FileNumberInView = at; LastFileInView = 999; sent = -1; shown = 0; ShowBackupOfThisModel(); ++checks;
    const bool ok = sent == expect && (expect < 0 ? (FileNumberInView == at && shown == 0 && LastFileInView == 999) : (FileNumberInView == expect && shown == 1 && LastFileInView == expect));
    if (!ok) { ++fails; printf("FAIL %%s: model '%%s' sent %%d, wanted %%d\n", what, model, sent, expect); }
}
int main() {
    files({"ALPHA.MOD", "BT1.MOD", "BT12.MOD", "BTHUNDR1.MOD", "BTHUNDR2.MOD", "RAW420MC.MOD", "bthund.mod"});
    want("B Thundr1", 0, 3, "eight characters, the space left out");
    want("B Thundr2", 0, 4, "its neighbour");
    want("RAW 420 MCM", 2, 5, "cut at eight");
    want("BT1", 0, 1, "a short name is not the longer one that begins the same");
    want("BT12", 0, 2, "the longer one");
    want("bt1", 5, 1, "the model's letters in either case");
    want("B Thund", 0, 6, "the file's letters in either case");
    want("Alpha", 0, -1, "already on its row: nothing is sent");
    want("Not in use", 3, -1, "no backup: the list stays");
    want("", 3, -1, "no name: the list stays");
    want("   ", 3, -1, "spaces only: the list stays");
    files({}); want("BT1", 0, -1, "no files at all");
    files({"BTHUNDR1.MOD"}); want("B Thundr1 the second", 0, -1, "the one file, already chosen"); want("B Thundr1 the second", 7, 0, "... and from a stale row");
    printf("test_backupfollows: %%d checks, %%d failures\n", checks, fails); return fails ? 1 : 0;
}
''' % real
d = tempfile.mkdtemp(); open(d + '/t.cpp', 'w').write(cpp)
r = subprocess.run(['c++', '-std=c++17', '-Wall', '-o', d + '/t', d + '/t.cpp'], capture_output=True, text=True)
if r.returncode: print(r.stderr); print('compile failed'); sys.exit(1)
r = subprocess.run([d + '/t'], capture_output=True, text=True); sys.stdout.write(r.stdout); sys.exit(r.returncode)
