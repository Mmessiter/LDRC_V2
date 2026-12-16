// *************************************** ModelNote.h  *****************************************
// B216 (Malcolm, 12 Dec 2026: "in the models' options, it would be helpful if we could have space to add a comment which is saved with the model
// memory. For example: 'This version flew very well on Thursday the 17th Nov., but perhaps has a bit too much exponential on the elevator.'";
// 13 Dec, with the transmitter's name working: "Please can we have the same for model memories?"). THE MODEL'S NOTE: up to 160 characters, typed
// on Model options (box Note), shown on the Models page for the model in hand (box MNote).
//  - IT FLIES NOTHING. It is no part of the model's checked sequence, of its content CRC or of ControlFingerprint(): a firmware before B216 reads
//    a model exactly as it did, and a note typed or lost changes nothing a model is flown with.
//  - WHERE IT IS KEPT. The record in models.dat has no room (SDcard.h, at banks 5 and 6), so, as theirs, a model's note is a small file of its
//    own, /notes/<slot>.not: 0x5A 0xCB, a version, THE MODEL'S NAME (30), the note's length, its 160 bytes, a checksum byte. The name is inside so
//    that the note of another model once in the same slot (a firmware before B216 moved or deleted it and knew of no note) is never taken.
//    In a .MOD (a backup, a model sent to another transmitter) the note follows IN-LINE, after the edited block (SDcard.h): 0x5A 0xCB, its length,
//    its bytes, a checksum byte - so a copy carries it. A model with no note writes no block and no file: exactly what B215 wrote.
//  - THE CARD IS NOT TOUCHED FOR IT WHILE A MODEL IS FLOWN. Reading a model from models.dat reads no note (the Models page's list reads all ninety):
//    the note is only OWED from that slot's file (MNotePending). It is fetched when someone looks - Model options, the Models page - or when the
//    model is written somewhere else than where it came from (a backup, another slot). A save back into its own slot, name unchanged, which is
//    what every save in the air is, does nothing here at all.
#ifndef MODELNOTE_H
#define MODELNOTE_H

bool MNoteCardRead(uint8_t slot, uint8_t *blk);        // SDFiles.h: the slot's whole file into blk (MNOTE_FILE_LEN); false when there is none of that length
bool MNoteCardWrite(uint8_t slot, const uint8_t *blk); // ... written whole; false when it could not be
bool MNoteCardRemove(uint8_t slot);                    // ... gone (true too when there was none)

// MNOTE-LOGIC-BEGIN (dev/test_modelnote)
#define MNOTE_MAX 160                               // characters (the box on Model options takes as many)
#define MNOTE_NAME 30                               // (the model's name, as the banks' file keeps it)
#define MNOTE_MARK0 0x5A                            // (TX_EXT_MAGIC)
#define MNOTE_MARK1 0xCB                            // (the next after the edited block's 0xCA)
#define MNOTE_FILE_LEN (3 + MNOTE_NAME + 1 + MNOTE_MAX + 1) // 195
#define MNOTE_INLINE_MAX (3 + MNOTE_MAX + 1)        // 164: the block in a .MOD, at its longest
char ModelNote[MNOTE_MAX + 1] = "";  // the note of the model in memory - when MNotePending is false
bool MNotePending = false;           // true: ModelNote is NOT known yet - it is what the file of slot MNoteSrc holds under the name MNoteName (0: nothing)
uint8_t MNoteSrc = 0;                // (pending) the slot the model in memory was read from
uint8_t MNoteCard = 0;               // (known) the slot whose file is known to say exactly ModelNote under MNoteName - no file, for no note (0: none is)
char MNoteName[MNOTE_NAME + 1] = ""; // the model's name as that file has it
uint8_t MNoteSlotNow = 0;            // the slot of models.dat that ReadOneModel / SaveOneModel is at work on (0: a .MOD) - THE SLOT'S OWN NUMBER, as they were given it.
                                     // (Not worked out from StartLocation, as the banks' file does: that was 16 bits wide to B216, and from slot 23 on it had wrapped -
                                     //  the review, 13 Dec 2026: slot 24's note would have been slot 2's file.)
bool MNoteEdited = false;            // the note was typed anew and the model not saved since (SDcard.h SaveModelExtension: a model backed up before is marked changed)

// What may stand in a note: the printable characters of ASCII. Anything else is left out, spaces at either end are dropped, it is cut at 160, and a
// double quote becomes ' (as the screen shows it - Nextion.h CopyTextForNextion: or the page's copy would differ from this one at every OK).
FLASHMEM void MNoteClean(char *out, const char *in)
{
    uint8_t n = 0;
    while (*in == ' ')
        ++in;
    for (; *in && n < MNOTE_MAX; ++in)
        if ((uint8_t)*in >= 32 && (uint8_t)*in <= 126)
            out[n++] = (*in == '"') ? '\'' : (*in == '\\') ? '/' : *in; // (and a backslash becomes /: before a text's closing quote the screen would read it as "the quote is part of the text")
    while (n && out[n - 1] == ' ')
        --n;
    out[n] = 0;
}
FLASHMEM uint8_t MNoteSum(const uint8_t *p, int n) // (never 0 for nothing but zeros, nor FF for nothing but FF)
{
    uint8_t s = 0xB3;
    for (int i = 0; i < n; ++i)
        s = (uint8_t)(((s << 1) | (s >> 7)) ^ p[i]);
    return s;
}
FLASHMEM static bool MNoteSameName(const char *a, const char *b) { return strncmp(a, b, MNOTE_NAME) == 0; }
FLASHMEM void MNoteFilePack(uint8_t *blk, const char *name, const char *text) // text: already clean
{
    memset(blk, 0, MNOTE_FILE_LEN);
    blk[0] = MNOTE_MARK0;
    blk[1] = MNOTE_MARK1;
    blk[2] = 1;
    strncpy((char *)blk + 3, name, MNOTE_NAME);
    uint8_t n = 0;
    for (; n < MNOTE_MAX && text[n]; ++n)
        blk[3 + MNOTE_NAME + 1 + n] = (uint8_t)text[n];
    blk[3 + MNOTE_NAME] = n;
    blk[MNOTE_FILE_LEN - 1] = MNoteSum(blk + 1, MNOTE_FILE_LEN - 2);
}
FLASHMEM bool MNoteFileUnpack(const uint8_t *blk, const char *name, char *text) // false, and text "", unless the block is whole and is this name's
{
    text[0] = 0;
    if (blk[0] != MNOTE_MARK0 || blk[1] != MNOTE_MARK1 || blk[2] != 1 || blk[MNOTE_FILE_LEN - 1] != MNoteSum(blk + 1, MNOTE_FILE_LEN - 2))
        return false;
    const uint8_t n = blk[3 + MNOTE_NAME];
    if (n > MNOTE_MAX || strncmp((const char *)blk + 3, name, MNOTE_NAME) != 0)
        return false;
    char raw[MNOTE_MAX + 1];
    memcpy(raw, blk + 3 + MNOTE_NAME + 1, n);
    raw[n] = 0;
    MNoteClean(text, raw); // (whatever a file holds, only what may stand in a note comes out of it)
    return true;
}
// THE .MOD'S BLOCK BELONGS TO ITS MARK: the content CRC the mark before it holds is folded into the block's checksum. A firmware before B216 that
// writes a model over a file of this name leaves the old file's last bytes behind its own mark - an old note's block among them - and that
// block is then not this content's: not taken (the review, 13 Dec 2026).
FLASHMEM static uint8_t MNoteInlineSum(const uint8_t *buf, uint8_t n, uint32_t crc)
{
    uint8_t s = MNoteSum(buf + 1, 2 + n);
    for (int i = 0; i < 4; ++i)
        s = (uint8_t)(((s << 1) | (s >> 7)) ^ (uint8_t)(crc >> (8 * i)));
    return s;
}
FLASHMEM int MNoteInlinePack(uint8_t *buf, const char *text, uint32_t crc) // the block for a .MOD; its length (4 for no note)
{
    uint8_t n = 0;
    buf[0] = MNOTE_MARK0;
    buf[1] = MNOTE_MARK1;
    for (; n < MNOTE_MAX && text[n]; ++n)
        buf[3 + n] = (uint8_t)text[n];
    buf[2] = n;
    buf[3 + n] = MNoteInlineSum(buf, n, crc);
    return 4 + n;
}
FLASHMEM bool MNoteInlineUnpack(const uint8_t *buf, int avail, uint32_t crc, char *text) // avail: the bytes there are from the block's place to the file's end
{
    text[0] = 0;
    if (avail < 4 || buf[0] != MNOTE_MARK0 || buf[1] != MNOTE_MARK1)
        return false;
    const uint8_t n = buf[2];
    if (n > MNOTE_MAX || avail < 4 + n || buf[3 + n] != MNoteInlineSum(buf, n, crc))
        return false;
    char raw[MNOTE_MAX + 1];
    memcpy(raw, buf + 3, n);
    raw[n] = 0;
    MNoteClean(text, raw);
    return true;
}

// ---- what is known of the note of the model in memory
FLASHMEM void MNoteUnknown() // a model is about to be read into memory: whatever note was known was the other model's
{
    MNoteEdited = false;
    MNotePending = true;
    MNoteSrc = 0;
    MNoteCard = 0;
    MNoteName[0] = 0;
    ModelNote[0] = 0;
}
FLASHMEM void MNoteFromSlot(uint8_t slot, const char *name) // the model just read is models.dat's slot's: its note is owed from that slot's file (not read here)
{
    MNoteEdited = false;
    MNotePending = true;
    MNoteSrc = slot;
    MNoteCard = 0;
    strncpy(MNoteName, name, MNOTE_NAME);
    MNoteName[MNOTE_NAME] = 0;
    ModelNote[0] = 0;
}
FLASHMEM void MNoteKnown(const char *text) // the model in memory has this note, and no file is known to say so (a .MOD just read; a new model: "")
{
    MNoteEdited = false;
    MNotePending = false;
    MNoteSrc = 0;
    MNoteCard = 0;
    MNoteName[0] = 0;
    char clean[MNOTE_MAX + 1];
    MNoteClean(clean, text);
    strcpy(ModelNote, clean);
}
FLASHMEM void MNoteLoad() // the owed note, from its file (ONE READ OF THE CARD: only where someone looks, or the model goes elsewhere)
{
    if (!MNotePending)
        return;
    MNotePending = false;
    ModelNote[0] = 0;
    MNoteCard = MNoteSrc; // (no file: "no note" is what the card says for this slot)
    uint8_t blk[MNOTE_FILE_LEN];
    if (MNoteSrc >= 1 && MNoteCardRead(MNoteSrc, blk) && !MNoteFileUnpack(blk, MNoteName, ModelNote))
        MNoteCard = 0; // a file is there, and it is not this model's or not whole: the next save of the model into a slot puts that right
}
FLASHMEM bool MNoteSet(const char *typed) // Model options: true when the note is another now (saved with the model's next save)
{
    MNoteLoad();
    char clean[MNOTE_MAX + 1];
    MNoteClean(clean, typed);
    if (!strcmp(clean, ModelNote))
        return false;
    strcpy(ModelNote, clean);
    MNoteCard = 0;
    MNoteEdited = true;
    return true;
}
FLASHMEM void MNoteSaveSlot(uint8_t slot, const char *name) // the model in memory is being saved into models.dat's slot, under this name
{
    if (slot < 1)
        return;
    if (MNotePending)
    {
        if (MNoteSrc == slot && MNoteSameName(name, MNoteName))
            return; // BACK WHERE IT CAME FROM, name unchanged - every save in the air: the file is this model's already, and the card is left alone
        MNoteLoad(); // another slot, or renamed: the note goes with the model
    }
    if (MNoteCard == slot && MNoteSameName(name, MNoteName))
        return;
    bool ok;
    if (ModelNote[0])
    {
        uint8_t blk[MNOTE_FILE_LEN];
        MNoteFilePack(blk, name, ModelNote);
        ok = MNoteCardWrite(slot, blk);
    }
    else
        ok = MNoteCardRemove(slot); // no note: no file (one that stood there was another model's, or this one's before the note was emptied)
    (void)ok; // WRITTEN OR NOT, IT IS NOT TRIED AGAIN BY ITSELF: the next save may be one in the air, and a card that would not take the note is not asked
              // again there. (The note stays in memory; typed again, or the model renamed or put elsewhere, it is written again.)
    MNoteCard = slot;
    strncpy(MNoteName, name, MNOTE_NAME);
    MNoteName[MNOTE_NAME] = 0;
}
// MNOTE-LOGIC-END
#endif
