#!/usr/bin/env python3
"""Host test of the model's note (B216, ModelNote.h; Malcolm, 12 and 13 Dec 2026).
   1. The REAL routines on the Mac over a fake card: what may stand in a note; the slot's file and the .MOD's block, whole or spoilt; and what is
      known of the note of the model in memory through reads, saves, renames, backups and restores - with the card's reads and writes COUNTED:
      a save of a model back into the slot it came from, its name unchanged, touches nothing.
   2. A long random walk of those against a plain book of what each slot's note ought to be.
   3. The source, read: where the model is read and saved (SDcard.h), the defaults, the two pages; nothing of it in the fingerprint or the CRC.
   python3 dev/test_modelnote/test_modelnote.py"""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TC = os.path.join(ROOT, 'TransmitterCode')
def src(rel): return open(os.path.join(TC, rel), encoding='utf-8', errors='replace').read()
checks = fails = 0
def check(ok, what):
    global checks, fails
    checks += 1
    if not ok: fails += 1; print('FAIL:', what)
mn = src('include/ModelNote.h')
a = mn.index('// MNOTE-LOGIC-BEGIN'); b = mn.index('// MNOTE-LOGIC-END')
PROG = r'''
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <string>
#include <map>
#define FLASHMEM
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { ++fails; fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)
// the fake card: a slot's file, or none
static std::map<int, std::string> card; static int reads = 0, writes = 0, removes = 0; static bool failWrite = false;
#define MNOTE_FILE_LEN_ 195
bool MNoteCardRead(uint8_t slot, uint8_t *blk) { ++reads; auto it = card.find(slot); if (it == card.end() || it->second.size() != MNOTE_FILE_LEN_) return false; memcpy(blk, it->second.data(), MNOTE_FILE_LEN_); return true; }
bool MNoteCardWrite(uint8_t slot, const uint8_t *blk) { ++writes; if (failWrite) return false; card[slot] = std::string((const char *)blk, MNOTE_FILE_LEN_); return true; }
bool MNoteCardRemove(uint8_t slot) { ++removes; if (failWrite) return false; card.erase(slot); return true; }
''' + mn[a:b] + r'''
static void ops0() { reads = writes = removes = 0; }
static int ops() { return reads + writes + removes; }
static std::string fileNote(int slot, const char *name) // what a fresh transmitter would read for this slot's model
{
    auto it = card.find(slot); char t[MNOTE_MAX + 1] = "";
    if (it != card.end() && it->second.size() == MNOTE_FILE_LEN) MNoteFileUnpack((const uint8_t *)it->second.data(), name, t);
    return t;
}
static void readSlot(int s, const char *name) { MNoteUnknown(); MNoteFromSlot((uint8_t)s, name); }
int main()
{
    CHECK(MNOTE_FILE_LEN == MNOTE_FILE_LEN_ && MNOTE_INLINE_MAX == 164 && MNOTE_MAX == 160);
    char out[400]; uint8_t blk[MNOTE_FILE_LEN], ib[MNOTE_INLINE_MAX + 8];
    const char *his = "This version flew very well on Thursday the 17th Nov., but perhaps has a bit too much exponential on the elevator.";
    // what may stand in a note
    MNoteClean(out, his); CHECK(!strcmp(out, his));
    MNoteClean(out, "  flies well  "); CHECK(!strcmp(out, "flies well"));
    MNoteClean(out, " "); CHECK(!strcmp(out, "")); MNoteClean(out, ""); CHECK(!strcmp(out, ""));
    MNoteClean(out, "a\x01" "b\xC3\xA9" "c\x7F\r\nd"); CHECK(!strcmp(out, "abcd"));
    MNoteClean(out, "the \"new\" blades"); CHECK(!strcmp(out, "the 'new' blades"));
    MNoteClean(out, "3\\4 turn, ends in \\"); CHECK(!strcmp(out, "3/4 turn, ends in /"));                                 // no backslash goes to the screen (before the closing quote it would swallow it)
    { char again[400]; MNoteClean(again, out); CHECK(!strcmp(again, out)); }
    { std::string l(200, 'x'); MNoteClean(out, l.c_str()); CHECK(strlen(out) == 160); }
    { std::string l(159, 'x'); l += " yz"; MNoteClean(out, l.c_str()); CHECK(strlen(out) == 159); }                     // cut at 160, then the space at its end goes
    // the slot's file
    MNoteFilePack(blk, "RAW 420", his); CHECK(MNoteFileUnpack(blk, "RAW 420", out) && !strcmp(out, his));
    CHECK(!MNoteFileUnpack(blk, "RAW 421", out) && !out[0]);                                                              // another model's: not taken
    CHECK(!MNoteFileUnpack(blk, "RAW 42", out) && !out[0]);
    { const char *n30 = "123456789012345678901234567890"; MNoteFilePack(blk, n30, "x"); CHECK(MNoteFileUnpack(blk, n30, out) && !strcmp(out, "x")); }
    { std::string l(160, 'q'); MNoteFilePack(blk, "M", l.c_str()); CHECK(MNoteFileUnpack(blk, "M", out) && l == out); }
    MNoteFilePack(blk, "RAW 420", his);
    for (int i = 0; i < MNOTE_FILE_LEN; ++i) for (int bit = 0; bit < 8; ++bit)
    {   // spoilt in any one bit: no note, never a wrong one
        uint8_t c[MNOTE_FILE_LEN]; memcpy(c, blk, sizeof c); c[i] ^= (uint8_t)(1 << bit);
        strcpy(out, "stale"); CHECK(!MNoteFileUnpack(c, "RAW 420", out)); CHECK(!out[0]);
    }
    { uint8_t z[MNOTE_FILE_LEN]; memset(z, 0, sizeof z); CHECK(!MNoteFileUnpack(z, "", out)); memset(z, 0xFF, sizeof z); CHECK(!MNoteFileUnpack(z, "", out)); }
    // the .MOD's block
    int n = MNoteInlinePack(ib, his, 0x12345678u); CHECK(n == 4 + (int)strlen(his)); CHECK(MNoteInlineUnpack(ib, n, 0x12345678u, out) && !strcmp(out, his));
    CHECK(MNoteInlineUnpack(ib, n + 5, 0x12345678u, out) && !strcmp(out, his));
    for (int bit = 0; bit < 32; ++bit) { strcpy(out, "stale"); CHECK(!MNoteInlineUnpack(ib, n, 0x12345678u ^ (1u << bit), out)); CHECK(!out[0]); }   // ANOTHER CONTENT'S MARK before it (an older file's block left behind a newer mark): not taken                                                        // bytes behind it are not its
    CHECK(!MNoteInlineUnpack(ib, n - 1, 0x12345678u, out) && !out[0]);                                                                 // the file ends inside it
    for (int i = 0; i < n; ++i) for (int bit = 0; bit < 8; ++bit)
    {
        uint8_t c[MNOTE_INLINE_MAX]; memset(c, 0, sizeof c); memcpy(c, ib, n); c[i] ^= (uint8_t)(1 << bit);
        strcpy(out, "stale"); const bool took = MNoteInlineUnpack(c, MNOTE_INLINE_MAX, 0x12345678u, out); CHECK(!took); CHECK(!out[0]);
    }
    n = MNoteInlinePack(ib, "", 7); CHECK(n == 4); CHECK(MNoteInlineUnpack(ib, 4, 7, out) && !out[0]);                         // the empty block (over an old note in a file written again)
    { std::string l(160, 'w'); n = MNoteInlinePack(ib, l.c_str(), 9); CHECK(n == 164); CHECK(MNoteInlineUnpack(ib, 164, 9, out) && l == out); }
    { uint8_t z[8] = {0}; CHECK(!MNoteInlineUnpack(z, 8, 0, out)); memset(z, 0xFF, 8); CHECK(!MNoteInlineUnpack(z, 8, 0xFFFFFFFFu, out)); CHECK(!MNoteInlineUnpack(ib, 3, 9, out)); }

    // ---- the model in memory
    // 1. EVERY SAVE IN THE AIR: read from a slot, saved back into it, name unchanged - the card is not touched for the note, whether it has one or not
    card.clear(); MNoteFilePack(blk, "Goblin", "tail a bit loose"); card[3] = std::string((char *)blk, MNOTE_FILE_LEN);
    readSlot(3, "Goblin"); ops0(); for (int k = 0; k < 50; ++k) MNoteSaveSlot(3, "Goblin"); CHECK(ops() == 0); CHECK(fileNote(3, "Goblin") == "tail a bit loose");
    readSlot(4, "Trainer"); ops0(); for (int k = 0; k < 50; ++k) MNoteSaveSlot(4, "Trainer"); CHECK(ops() == 0); CHECK(card.count(4) == 0);
    // 2. the list of ninety: reads alone never touch the card
    ops0(); for (int s = 1; s <= 90; ++s) readSlot(s, "x"); CHECK(ops() == 0);
    // 3. looked at: one read, then none; saved back: nothing
    readSlot(3, "Goblin"); ops0(); MNoteLoad(); CHECK(reads == 1 && !strcmp(ModelNote, "tail a bit loose")); MNoteLoad(); CHECK(ops() == 1);
    MNoteSaveSlot(3, "Goblin"); CHECK(ops() == 1);
    // 4. typed: the same - nothing; another - one write with the next save, then nothing
    CHECK(!MNoteSet(" tail a bit loose ")); MNoteSaveSlot(3, "Goblin"); CHECK(ops() == 1);
    CHECK(!MNoteEdited); CHECK(MNoteSet("tail fixed 13 Dec")); CHECK(MNoteEdited); ops0(); MNoteSaveSlot(3, "Goblin"); CHECK(writes == 1 && reads == 0); MNoteSaveSlot(3, "Goblin"); CHECK(ops() == 1);
    CHECK(fileNote(3, "Goblin") == "tail fixed 13 Dec");
    // 5. typed without having been looked at (the page always looks first; MNoteSet does it itself)
    readSlot(3, "Goblin"); CHECK(!MNoteSet("tail fixed 13 Dec")); CHECK(MNoteSet("x")); MNoteSaveSlot(3, "Goblin"); CHECK(fileNote(3, "Goblin") == "x");
    // 6. emptied: the file goes
    readSlot(3, "Goblin"); CHECK(MNoteSet("")); MNoteSaveSlot(3, "Goblin"); CHECK(card.count(3) == 0); ops0(); MNoteSaveSlot(3, "Goblin"); CHECK(ops() == 0);
    // 7. into another slot (not looked at): the note goes with the model, the first slot keeps its own
    card.clear(); MNoteFilePack(blk, "Goblin", "note G"); card[3] = std::string((char *)blk, MNOTE_FILE_LEN);
    readSlot(3, "Goblin"); MNoteSaveSlot(7, "Goblin"); CHECK(fileNote(7, "Goblin") == "note G" && fileNote(3, "Goblin") == "note G");
    // 8. renamed (not looked at, then looked at): the file is the new name's
    readSlot(3, "Goblin"); MNoteSaveSlot(3, "Goblin 2"); CHECK(fileNote(3, "Goblin 2") == "note G" && fileNote(3, "Goblin") == "");
    readSlot(3, "Goblin 2"); MNoteLoad(); MNoteSaveSlot(3, "Goblin 3"); CHECK(fileNote(3, "Goblin 3") == "note G"); ops0(); MNoteSaveSlot(3, "Goblin 3"); CHECK(ops() == 0);
    // 9. another model's file in the slot (a firmware before this one moved models about): not taken; put right at the next save after a look
    readSlot(7, "Trainer"); MNoteLoad(); CHECK(!ModelNote[0]); MNoteSaveSlot(7, "Trainer"); CHECK(card.count(7) == 0);
    //    ... and never taken, nor touched, by saves in the air
    MNoteFilePack(blk, "Goblin", "note G"); card[7] = std::string((char *)blk, MNOTE_FILE_LEN);
    readSlot(7, "Trainer"); ops0(); MNoteSaveSlot(7, "Trainer"); CHECK(ops() == 0); card.erase(7);
    // 10. a restore: a .MOD's note into a slot that had another; a .MOD with none into a slot that had one
    MNoteFilePack(blk, "Old", "old note"); card[5] = std::string((char *)blk, MNOTE_FILE_LEN);
    MNoteUnknown(); MNoteKnown("from the backup"); MNoteSaveSlot(5, "Goblin 3"); CHECK(fileNote(5, "Goblin 3") == "from the backup"); ops0(); MNoteSaveSlot(5, "Goblin 3"); CHECK(ops() == 0);
    MNoteUnknown(); MNoteKnown(""); MNoteSaveSlot(5, "Plain"); CHECK(card.count(5) == 0); ops0(); MNoteSaveSlot(5, "Plain"); CHECK(ops() == 0);
    // 11. a new model, a model deleted (the defaults): no note, and the slot's old file goes
    MNoteFilePack(blk, "Old", "old note"); card[5] = std::string((char *)blk, MNOTE_FILE_LEN);
    readSlot(5, "Old"); MNoteKnown(""); MNoteSaveSlot(5, "Not in use"); CHECK(card.count(5) == 0);
    // 12. a backup (MNoteLoad, then the block): the owed note is fetched
    readSlot(3, "Goblin 3"); MNoteLoad(); n = MNoteInlinePack(ib, ModelNote, 5); CHECK(MNoteInlineUnpack(ib, n, 5, out) && !strcmp(out, "note G"));
    // 13. a read that never reached the model's extension, then a save into a slot: that slot's note does not stay with whatever is saved there
    MNoteFilePack(blk, "Old", "old note"); card[5] = std::string((char *)blk, MNOTE_FILE_LEN);
    readSlot(3, "Goblin 3"); MNoteUnknown(); MNoteSaveSlot(5, "Whatever"); CHECK(card.count(5) == 0); CHECK(fileNote(3, "Goblin 3") == "note G");
    // 14. the card would not write: NOT tried again by itself (the next save may be one in the air); typed again, it is written
    readSlot(3, "Goblin 3"); MNoteSet("new"); failWrite = true; MNoteSaveSlot(3, "Goblin 3"); CHECK(fileNote(3, "Goblin 3") == "note G");
    failWrite = false; ops0(); for (int k = 0; k < 20; ++k) MNoteSaveSlot(3, "Goblin 3"); CHECK(ops() == 0);
    CHECK(MNoteSet("new 2")); MNoteSaveSlot(3, "Goblin 3"); CHECK(fileNote(3, "Goblin 3") == "new 2");
    // 16. the high slots are slots of their own (the banks' file's slot is worked out from a 16-bit place and wraps at 23)
    card.clear(); readSlot(2, "Low"); MNoteSet("low note"); MNoteSaveSlot(2, "Low"); readSlot(24, "High"); MNoteSet("high note"); MNoteSaveSlot(24, "High");
    readSlot(90, "Last"); MNoteSet("last note"); MNoteSaveSlot(90, "Last");
    CHECK(fileNote(2, "Low") == "low note" && fileNote(24, "High") == "high note" && fileNote(90, "Last") == "last note" && card.size() == 3);
    // 15. slot 0 (a .MOD in hand) is no slot
    ops0(); MNoteSaveSlot(0, "x"); CHECK(ops() == 0);

    // ---- a long walk against a plain book
    {
        card.clear(); srand(20261213);
        const int S = 40; std::string name[S + 1], note[S + 1];
        for (int s = 1; s <= S; ++s) { name[s] = "Model " + std::to_string(s); note[s] = ""; }
        std::string memName = "Not in use", memNote = ""; int origin = 0; bool clean = false; int serial = 100;
        MNoteKnown("");
        auto text = [&]() { std::string t; const int len = rand() % 4 == 0 ? 0 : 1 + rand() % 160; for (int i = 0; i < len; ++i) t += (char)(32 + rand() % 95); return t; };
        for (int step = 0; step < 120000; ++step)
        {
            switch (rand() % 8)
            {
            case 0: case 1: { const int s = rand() % 3 ? 1 + rand() % 4 : 1 + rand() % S; readSlot(s, name[s].c_str()); memName = name[s]; memNote = note[s]; origin = s; clean = true; break; }
            case 2: case 3: { int d = rand() % 3 ? 1 + rand() % 4 : 1 + rand() % S; if (clean && rand() % 2) d = origin;
                              ops0(); MNoteSaveSlot((uint8_t)d, memName.c_str()); if (clean && d == origin) CHECK(ops() == 0);
                              name[d] = memName; note[d] = memNote; if (d != origin) clean = false; break; }   // (gone elsewhere: no longer the plain in-the-air case)
            case 4: { memName = "Renamed " + std::to_string(++serial); clean = false; break; }
            case 5: { const std::string t = text(); MNoteSet(t.c_str()); { char c[MNOTE_MAX + 1]; MNoteClean(c, t.c_str()); memNote = c; } clean = false; break; }
            case 6: { MNoteLoad(); CHECK(memNote == ModelNote); clean = false; break; }            // (a look: after it the note is known, and a save may tidy a stale file)
            case 7: { if (rand() % 2) { const std::string t = text(); MNoteUnknown(); MNoteKnown(t.c_str()); { char c[MNOTE_MAX + 1]; MNoteClean(c, t.c_str()); memNote = c; } memName = "Restored " + std::to_string(++serial); }
                      else { MNoteKnown(""); memNote = ""; memName = "Not in use " + std::to_string(++serial); }
                      origin = 0; clean = false; break; }
            }
            if (step % 7 == 0) for (int s = 1; s <= S; ++s) CHECK(fileNote(s, name[s].c_str()) == note[s]);
        }
        for (int s = 1; s <= S; ++s) CHECK(fileNote(s, name[s].c_str()) == note[s]);
    }
    printf("%d %d\n", checks, fails);
    return fails ? 1 : 0;
}
'''
with tempfile.TemporaryDirectory() as td:
    p = os.path.join(td, 't.cpp'); open(p, 'w').write(PROG)
    r = subprocess.run(['c++', '-std=c++17', '-O1', '-Wall', '-Wno-unused-function', '-o', os.path.join(td, 't'), p], capture_output=True, text=True)
    if r.returncode: print(r.stderr[:3000]); print('test_modelnote: the routines did not compile'); sys.exit(1)
    r = subprocess.run([os.path.join(td, 't')], capture_output=True, text=True)
    sys.stderr.write(r.stderr[:3000])
    try: c, f = map(int, r.stdout.split()); checks += c; fails += f
    except Exception: fails += 1; print('FAIL: the routines did not run to their end')

# ---- the source, read
sd = src('include/SDcard.h'); mo = src('include/MenuOptions.h'); main = src('src/main.cpp'); sf = src('include/SDFiles.h'); fg = src('include/FlightGuard.h')
def body(text, head):
    i = text.index(head); j = text.index('{', i); d = 0
    for k in range(j, len(text)):
        if text[k] == '{': d += 1
        elif text[k] == '}':
            d -= 1
            if d == 0: return text[j:k + 1]
    raise ValueError(head)
rom = body(sd, 'FLASHMEM bool ReadOneModel(uint32_t Mnum)')
check(rom.index('MNoteUnknown();') < rom.index('ReadModelExtension();'), 'a model read: the note known till then is dropped before the model is read')
check(rom.index('MNoteUnknown();') > rom.index('if (SdCardBad())') and rom.index('MNoteUnknown();') > rom.rindex('ModelNotLoaded = true;', 0, rom.index('MNoteUnknown();')), 'a card that cannot be read leaves memory, and its note, as they are')
rme = sd[sd.index('FLASHMEM void ReadModelExtension()'):sd.index('FLASHMEM void SaveModelExtension()')]
rme = rme[:rme.index('FLASHMEM bool ElrsSlotPeek')] if 'FLASHMEM bool ElrsSlotPeek' in rme else rme
check(re.search(r'if \(SingleModelFlag\)\s*MNoteKnown\(""\);\s*else\s*MNoteFromSlot\(MNoteSlotNow, ModelName\);', rme) is not None, 'read: a .MOD has no note until its block says so; a slot\'s is owed from its file')
check('MNoteCardRead' not in rme and 'MNoteLoad' not in rme, 'reading a model from models.dat reads no note file')
check(rme.index('MNoteInlineUnpack') > rme.index('ModelEditedTake(ed, ModelContentCrc)'), 'the .MOD\'s note is read behind the edited block, under a sound mark')
check(re.search(r'if \(SingleModelFlag && size >= np \+ 4\)', rme) is not None, 'the in-line note only in a .MOD')
sme = sd[sd.index('FLASHMEM void SaveModelExtension()'):sd.index('void ReadTxExtension()')]   # (its #ifdef halves each open a brace: cut by its neighbours)
check(re.search(r'if \(SingleModelFlag\)\s*MNoteLoad\(\);', sme) is not None, 'a .MOD: the owed note is fetched before it is written')
check(re.search(r'if \(SingleModelFlag && ModelNote\[0\] != 0 && size <= a\)\s*size = a \+ 1;', sme) is not None, 'a .MOD with a note gets its extension')
check(re.search(r'else if \(MNoteEdited && ModelBackupCrc != 0\)', sme) is not None and 'MNoteEdited = false;' in sme, 'a note typed anew marks a backed-up model changed, once')
check(re.search(r'if \(!SingleModelFlag\)\s*MNoteSaveSlot\(MNoteSlotNow, ModelName\);', sme) is not None, 'a slot: the note file follows the save')
check(sme.index('MNoteInlinePack') > sme.index('ModelEditedBuild(ed, ModelContentCrc, ModelEditedEpoch)'), 'the note\'s block is written behind the edited block')
check('if (ModelNote[0] || had)' in sme, 'no note: no block - unless one stands there already')
crc = sme[sme.index('if (ModelCrcOn)'):sme.index('DoingCheckSm = true;')]
check('MNote' not in crc and 'ModelNote' not in crc, 'the note is no part of the content CRC')
check('MNote' not in fg and 'ModelNote' not in fg, 'the note is no part of the fingerprint (FlightGuard.h)')
check('MNoteSlotNow = SingleModelFlag ? 0 : (uint8_t)Mnum;' in rom and 'MNoteSlotNow = SingleModelFlag ? 0 : (uint8_t)mnum;' in sd and not re.search(r'MNote\w+\(BanksSlot', sd), 'the note\'s slot is the slot\'s own number, never worked out from StartLocation (16 bits: wraps at slot 23)')
check('MNoteInlineUnpack(nb, avail, ModelContentCrc, text)' in rme and 'MNoteInlinePack(nb, ModelNote, ModelContentCrc)' in sme, 'the .MOD\'s note block belongs to its mark\'s content')
check('MNoteKnown("");' in body(main, 'FLASHMEM void SetDefaultValues(bool Calibrating)'), 'the defaults are a model with no note')
check(main.index('#include "ModelNote.h"') < main.index('#include "SDcard.h"'), 'ModelNote.h before SDcard.h')
for f in ('MNoteCardRead', 'MNoteCardWrite', 'MNoteCardRemove'):
    check('if (SdCardBad())' in body(sf, 'FLASHMEM bool ' + f), f + ': a card that has stopped is not asked')
check('MNOTE_FILE_LEN' in body(sf, 'FLASHMEM bool MNoteCardRead') and 'f.size() == MNOTE_FILE_LEN' in sf, 'a note file is read only whole')
start = body(mo, 'void RXOptionsViewStart()')
check(re.search(r'MNoteLoad\(\);[^\n]*\n\s*SendText\(\(char \*\)"Note", ModelNote\);', start) is not None, 'Model options shows the note')
rd = body(mo, 'FLASHMEM void ReadRXOptionsView()'); nb = body(mo, 'FLASHMEM static void ReadModelNoteBox()')
check(re.search(r'if \(GetValue\(\(char \*\)"nov"\) == 1\)\s*\{', nb) is not None and nb.index('"nov"') < nb.index('GetText((char *)"Note", nt, sizeof(nt));'), 'the note is taken only from a page that has the box')
check(re.search(r'if \(BoxesLost == lostBefore\)\s*MNoteSet\(nt\);', nb) is not None, '... and only when the box answered')
check(rd.rstrip().rstrip('}').rstrip().endswith('ReadModelNoteBox(); // B216: the model\'s note, last of all (nothing of the page can be lost behind it)'), 'the note is asked for last: nothing of the page can be lost behind it')
smi = body(mo, 'void ShowModelImage()')
check(re.search(r'SendCommand\(temp\);\s*if \(CurrentView == MODELSVIEW\)\s*ShowModelNote\(\);', smi) is not None, 'the Models page: the note is drawn after the picture, and only there')
smn = body(mo, 'FLASHMEM void ShowModelNote()')
check(smn.index('MNoteLoad();') < smn.index('SendText((char *)"MNote", ModelNote);') < smn.index('vis MNote,1'), 'the Models page\'s box')
for name, text in (('ModelNote.h', mn), ('SDFiles.h', sf)):
    for m in re.finditer(r'^(?:static )?(?:bool|void|int|uint8_t) (MNote\w+)\([^\n]*\)\s*(?://[^\n]*)?\n?\{', text, re.M):   # (a routine's body, not its prototype)
        check(False, name + ': ' + m.group(1) + ' is not in FLASHMEM')
# ---- the page files (the sibling ESP32-board2, when it is there)
import json
PAGES = os.path.join(ROOT, '..', 'ESP32-board2', 'board4', 'nextion-emulator', 'sd', 'hmi', 'pages')
if os.path.isdir(PAGES):
    def page(n): return json.load(open(os.path.join(PAGES, '%d.json' % n), encoding='utf-8'))
    def comp(pg, name): return next((c for c in pg['comps'] if c['n'] == name), None)
    p9 = page(9); note = comp(p9, 'Note'); nov = comp(p9, 'nov')
    check(p9['name'] == 'RXOptionsView', 'page 9 is Model options')
    check(note is not None and note['t'] == 'text' and note.get('g') == 'g' and note['a'].get('txt_maxl') == 160 and note['a'].get('key') == 1 and note.get('txt', '') == '', 'Model options: the box Note - 160 characters, the text keyboard, empty in the file')
    check(nov is not None and nov['t'] == 'variable' and nov.get('val') == 1, 'Model options: nov = 1 (this page file has the box)')
    ids = [c['i'] for c in p9['comps']]; check(len(ids) == len(set(ids)), 'Model options: no two parts share a number')
    p15 = page(15); mnote = comp(p15, 'MNote')
    check(p15['name'] == 'ModelsView' and p15['id'] == 15, 'page 15 is the Models page')
    check(mnote is not None and mnote['t'] == 'text' and mnote.get('g') == 'g' and mnote['a'].get('key') == 1 and mnote['a'].get('txt_maxl') == 160 and mnote.get('txt', '') == '' and mnote['a'].get('isbr') == 1, 'Models page: the box MNote - the text keyboard, 160 characters, wrapped, empty in the file')
    post15 = p15['ev'].get('postinitialize', '')
    check('if(ned.val==1)' in post15 and 'ned.val=0' in post15 and 'if(MNote.txt!=nold.txt)' in post15 and 'va0.val=128+13\n    print va0.val' in post15 and post15.count('print') == 2, 'Models page: after the keyboard, a note that is another now is announced by the button code 13 - once, and only then')
    check('ned.val=1' in (mnote.get('ev') or {}).get('p', '') and 'nold.txt=MNote.txt' in (mnote.get('ev') or {}).get('p', ''), 'Models page: the tap on the note remembers its words and raises the flag')
    check(re.search(r'\n    ModelNoteFromModelsPage,\s+// 13 ', main) is not None, 'the button code 13 is the note taken from the Models page')
    f = body(mo, 'ModelNoteFromModelsPage') if 'body' in globals() else mo
    check('CurrentView != MODELSVIEW' in f and 'BoxesLost == lostBefore && MNoteSet(nt)' in f and 'SaveOneModel(ModelNumber)' in f, 'the note from the Models page: only on that page, only when the box answered, saved only when it is another')

    names = [c['n'] for c in p15['comps']]
    check(mnote is not None and names.index('MNote') == names.index('exp0') + 1, 'Models page: MNote is drawn straight after the picture it lies over')
    check('if(MNote.txt=="")' in p15['ev'].get('preinitialize', '') and 'vis MNote,0' in p15['ev'].get('preinitialize', ''), 'Models page: with no note the box is hidden as the page comes up')
    ids = [c['i'] for c in p15['comps']]; check(len(ids) == len(set(ids)), 'Models page: no two parts share a number')
    p56 = page(56)
    check(p56['name'] == 'keybdA' and p56['id'] == 56 and page(57)['name'] == 'keybdB', 'the keyboards are pages 56 and 57 still')
    check(comp(p56, 'showL') is not None and 'inputlenth.val>40' in p56['ev'].get('preinitialize', ''), 'the text keyboard: the long form, for a box of more than 40 characters')
    check(comp(p56, 'input')['a'].get('txt_maxl') == 32, 'the text keyboard: input.txt_maxl as it was (a number box takes its length from it)')
    for c in p56['comps']:
        if c['t'] == 'button' and c['n'] not in ('b210', 'b251'):
            check(c.get('ev', {}).get('r', '').rstrip().endswith('print "UKRULES"'), 'the text keyboard: key %s keeps the screen awake' % c['n'])
else:
    print('(the screen\'s page files are not beside this tree: not looked at)')
print('test_modelnote: %d checks, %d failures' % (checks, fails))
sys.exit(1 if fails else 0)
