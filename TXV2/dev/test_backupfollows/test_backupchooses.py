#!/usr/bin/env python3
"""B216 (Malcolm, 14 Dec 2026), THE OTHER WAY ROUND: the backups' list chooses the memory on the left; a backup of no memory says so after
two seconds. The REAL routines of main.cpp (from the note "THE OTHER WAY ROUND" to the end of CheckModelName, with ShowBackupOfThisModel) are
lifted and run on the Mac against a pretend screen, card and clock."""
import os, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, '..', '..', 'TransmitterCode', 'src', 'main.cpp'), encoding='utf-8', errors='replace').read()
i = src.index('FLASHMEM static void ShowBackupOfThisModel()'); j = src.index('\n}\n', src.index('bool CheckModelName()', i)) + 3
real = src[i:j]
k = real.index("// B216: '< Restore <' - the question"); k2 = real.index('// B216 (Malcolm, 14 Dec 2026: "Can we do it the other way round too?')
real = real[:k] + real[k2:]   # (RestoreFileIntoModel itself - the Restore button's old lines, moved whole - is stood in for below: what is asked, and of which file and memory)
cpp = r'''
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cctype>
#include <string>
#include <vector>
#include <initializer_list>
#define FLASHMEM
#define DMAMEM
#define MAXMODELNUMBER 91
#define SCREEN_MODELS_PAGE 15
static char ModelName[31]; static uint8_t ExportedFileCounter; static char TheFilesList[150][24]; static int FileNumberInView; static uint16_t LastFileInView = 120;
static int ModelNumber = 1, LastModelLoaded = 1; static uint8_t ScreenPageId = 15; static bool ScreenMarkAwaited = false;
static uint32_t clockMs = 100000; static uint32_t millis() { return clockMs; }
static int scrM = 0, scrF = 0, session = 0, connected = 0; static bool stripOn = false; static std::string strip; static std::vector<int> loads; static int sessionAsked = 0;
static std::vector<std::string> names(91, "Not in use");
struct { int available() { return 0; } } NEXTION;
static char toUpperCase(char c) { return (char) toupper((unsigned char) c); }
static uint32_t GetValue(char *b) { return !strcmp(b, "MMems") ? scrM : scrF; }
static void SendValue(char *b, int v) { if (!strcmp(b, "Mfiles")) scrF = v; else if (!strcmp(b, "MMems")) scrM = v; }
static void SendText(char *b, char *t) { if (!strcmp(b, "bmsg")) strip = t; }
static void SendCommand(char *c) { if (!strcmp(c, "vis bmsg,1")) stripOn = true; else if (!strcmp(c, "vis bmsg,0")) stripOn = false; }
static void ShowFileNumber() {} static void UpdateModelsNameEveryWhere() {} static void DisplayModelImage() {} static void ClearText() {}
static void NoteModelFileKey(int model, const char *name);
static void ReadOneModel(int n) { loads.push_back(n); strcpy(ModelName, names[n].c_str()); }
static int ScreenSessionCheck() { ++sessionAsked; return session; }
static bool SticksModeMustStay() { return connected; }
static char SingleModelFile[40]; static std::vector<std::string> asked; static int answer = 0;
static void RestoreFileIntoModel(char *Prompt) { asked.push_back(std::string(Prompt) + " [" + SingleModelFile + " -> " + std::to_string(ModelNumber) + "]"); if (answer) { names[ModelNumber] = "Restored"; strcpy(ModelName, "Restored"); for (int m = 1; m < 91; ++m) NoteModelFileKey(m, names[m].c_str()); } }
%s
static int checks = 0, fails = 0;
#define CHECK(c, what) do { ++checks; if (!(c)) { ++fails; printf("FAIL line %%d: %%s\n", __LINE__, what); } } while (0)
static void files(std::initializer_list<const char *> l) { ExportedFileCounter = 0; memset(TheFilesList, 0, sizeof TheFilesList); for (auto n : l) { strncpy(TheFilesList[ExportedFileCounter], n, 12); ++ExportedFileCounter; } }
static void poll(int n = 1) { for (int k = 0; k < n; ++k) { clockMs += 500; CheckModelName(); } }
static void open(int model) {   // the page opened on a memory: the list built (every name noted), the first looks
    for (int m = 1; m < 91; ++m) NoteModelFileKey(m, names[m].c_str());
    clockMs += 5000; ModelNumber = LastModelLoaded = model; strcpy(ModelName, names[model].c_str()); scrM = model - 1; scrF = 0; LastFileInView = 120; loads.clear(); stripOn = false; session = 0; connected = 0; sessionAsked = 0; asked.clear(); answer = 0;
}
int main() {
    names[1] = "Alpha"; names[2] = "B Thundr1"; names[3] = "RAW 420 MCM"; names[7] = "B Thundr1"; names[9] = "Glider";
    files({"ALPHA.MOD", "BTHUNDR1.MOD", "GLIDER.MOD", "OLDJET.MOD", "RAW420MC.MOD"});
    // 1. the page opens on memory 3 with the files' list at row 0 (ALPHA): NOTHING is chosen by the page's coming up
    open(3); poll(6);
    CHECK(loads.empty() && scrM == 2 && ModelNumber == 3 && !stripOn, "the page's first looks must not choose a memory from the files' row");
    // 2. the pilot moves the files' list to BTHUNDR1: memory 2 (the first of the two of that name) is chosen and loaded, once; the files' row stays
    scrF = 1; poll();
    CHECK(loads.size() == 1 && loads[0] == 2 && scrM == 1 && ModelNumber == 2 && scrF == 1 && sessionAsked == 1, "the file's memory is chosen and loaded");
    poll(8); CHECK(loads.size() == 1 && scrM == 1 && scrF == 1 && !stripOn, "... and nothing more follows (no to and fro)");
    // 3. to GLIDER: memory 9
    scrF = 2; poll(); CHECK(loads.size() == 2 && loads[1] == 9 && scrM == 8, "the next file's memory");
    // 4. to OLDJET, a backup of no memory: nothing for two seconds; then the first memory "Not in use" (4) is chosen and loaded, and the question asked ONCE - answered No: it stays
    scrF = 3; poll(); CHECK(loads.size() == 2 && scrM == 8 && asked.empty(), "no memory: nothing moves, nothing asked yet");
    poll(2); CHECK(asked.empty() && !stripOn, "... nor at 1.5 s");
    poll(3); CHECK(asked.size() == 1 && asked[0] == "Restore OLDJET.MOD into memory 4 now? [OLDJET.MOD -> 4]" && scrM == 3 && ModelNumber == 4 && loads.back() == 4 && !stripOn, "the first free memory chosen, the question asked of that file and that memory");
    poll(30); CHECK(asked.size() == 1 && scrM == 3 && scrF == 3 && !stripOn, "... once: No leaves the empty memory and the file chosen, nothing more is asked");
    // 5. on OLDJET, then away within the two seconds: never asked
    scrF = 0; poll(); scrF = 3; poll(); scrF = 4; poll(); poll(8); CHECK(asked.size() == 1 && loads.back() == 3 && scrM == 2, "moved on in time: not asked; RAW420MC's memory chosen");
    // 6. answered Yes: restored (the stand-in names the memory), and the lists rest
    answer = 1; scrF = 3; poll(6); CHECK(asked.size() == 2 && names[4] == "Restored" && scrM == 3, "Yes: the file is restored into the free memory"); poll(30); CHECK(asked.size() == 2, "... and nothing more is asked"); names[4] = "Not in use"; answer = 0;
    // 6b. no memory is free: the strip says it, six seconds
    { std::vector<std::string> keep = names; for (int m = 1; m < 91; ++m) if (names[m] == "Not in use") names[m] = "Full"; open(3); poll(3); scrF = 3; poll(6); CHECK(asked.empty() && stripOn && strip == "No memory is free. Choose one to replace, then press Restore." && scrM == 2, "no free memory: said in the strip, nothing chosen"); poll(13); CHECK(!stripOn, "... and taken away"); names = keep; }
    // 7. the memory chosen already has that name (memory 7, the second "B Thundr1"): its file chosen on the right moves nothing
    // 7b. TWO CHOICES BY HAND, ONE AFTER THE OTHER, BOTH STAND (a backup restored into another memory)
    open(3); poll(3); scrF = 2; poll(); CHECK(loads.back() == 9 && scrM == 8, "the file GLIDER chosen: its memory 9 shown"); poll(4); scrM = 0; poll();
    CHECK(loads.back() == 1 && ModelNumber == 1 && scrF == 2, "then memory 1 chosen by hand within fifteen seconds: loaded, and the file GLIDER stays chosen"); poll(30); CHECK(scrF == 2 && scrM == 0 && loads.back() == 1, "... and both rest");
    open(3); poll(3); scrM = 0; poll(); CHECK(loads.back() == 1 && scrF == 0, "memory 1 chosen: its file ALPHA shown"); poll(4); scrF = 2; poll();
    CHECK(loads.back() == 1 && scrM == 0 && ModelNumber == 1 && scrF == 2 && !stripOn, "then the file GLIDER chosen by hand within fifteen seconds: memory 1 stays chosen"); poll(30); CHECK(scrM == 0 && scrF == 2 && loads.back() == 1 && !stripOn, "... and both rest, nothing said");
    open(3); poll(3); scrM = 0; poll(); poll(4); scrF = 3; poll(6); CHECK(!stripOn && asked.size() == 1 && asked[0] == "Restore OLDJET.MOD into memory 4 now? [OLDJET.MOD -> 4]" && scrM == 3, "a memory chosen by hand, then a backup of NO memory: THE SAME OFFER (one answer, always)");
    poll(4); scrM = 2; poll(); CHECK(loads.back() == 3 && scrF == 3 && asked.size() == 1, "... answered No, then a memory in use chosen by hand: the file stays chosen (Restore puts it over that memory)"); poll(10); CHECK(scrF == 3 && scrM == 2 && asked.size() == 1 && !stripOn, "... and both rest");
    open(3); poll(3); scrM = 0; poll(); poll(32); scrF = 2; poll(); CHECK(loads.back() == 9 && scrM == 8, "after the fifteen seconds the files' list chooses again");
    open(3); poll(3); scrF = 2; poll(); poll(24); scrM = 0; poll(); CHECK(loads.back() == 1 && scrF == 2, "twelve seconds after the file was chosen the memory chosen by hand still leaves the file where it is");
    // 8. A MODEL IS CONNECTED: the backups' list chooses nothing and says nothing
    open(3); poll(3); connected = 1; scrF = 1; poll(3); scrF = 3; poll(8); CHECK(loads.empty() && scrM == 2 && !stripOn && asked.empty(), "connected: nothing chosen, nothing said, nothing asked");
    open(3); poll(3); scrF = 3; poll(2); connected = 1; poll(6); CHECK(asked.empty() && loads.empty() && scrM == 2, "connected within the two seconds: no question, no memory chosen");
    open(3); poll(3); session = 1; scrF = 3; poll(8); CHECK(asked.empty() && loads.empty(), "another screen session: no free memory loaded, no question");
    // 9. the screen is not the one the page was drawn on: nothing is loaded
    open(3); poll(3); session = 1; scrF = 1; poll(4); CHECK(loads.empty() && ModelNumber == 3, "another screen session: no memory loaded for the files' row");
    // 10. a gap in the looks (a box was up for some seconds), the row different afterwards: not the pilot's move
    open(3); poll(3); scrF = 2; clockMs += 4000; poll(4); CHECK(loads.empty() && scrM == 2, "a row that differs after a pause in the looks is not a move");
    printf("test_backupchooses: %%d checks, %%d failures\n", checks, fails); return fails ? 1 : 0;
}
''' % real
d = tempfile.mkdtemp(); open(d + '/t.cpp', 'w').write(cpp)
r = subprocess.run(['c++', '-std=c++17', '-Wall', '-Wno-unused-function', '-o', d + '/t', d + '/t.cpp'], capture_output=True, text=True)
if r.returncode: print(r.stderr[:3000]); print('compile failed'); sys.exit(1)
r = subprocess.run([d + '/t'], capture_output=True, text=True); sys.stdout.write(r.stdout); sys.exit(r.returncode)
