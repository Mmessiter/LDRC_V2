// *************************************** TransmitterName.h  *****************************************
// B216 (Malcolm, 13 Dec 2026: "Owing to the increasing potential for confusion as transmitters increase in number let's implement a formalised
// transmitter name ... There will be more than one of each colour." Free text, on System page one). THE TRANSMITTER'S OWN NAME: "Green 2", "Ptolemy".
//  - It is NOT the owner's name (TxName, which lives in the transmitter block of the models file on the card).
//  - IT IS KEPT IN THE TEENSY ITSELF (its EEPROM, 33 bytes from TXTAG_ADDR: 0x5A 0xD1, the name's 30 bytes, a checksum byte), not on the card: a card
//    moved to another transmitter, or a models file copied from one to another, carries no name with it. A Teensy never named reads as "" (erased
//    EEPROM is FF: no mark).
//  - It flies nothing: no part of the model's record, of the transmitter block, or of ControlFingerprint().
//  - It is typed on System page one (MenuOptions.h; box TxTag), written at the head of each start's log lines, and told to the screen's side of the
//    workshop door in the hello line ("name=", last; up to 20 characters of it, fewer when the line's 236 are used up: only the name's end is cut).
//  - WRITTEN ONLY WITH NO MODEL CONNECTED: a write to the EEPROM can hold the loop for some milliseconds (MenuOptions.h TakeTransmitterName).
#ifndef TRANSMITTERNAME_H
#define TRANSMITTERNAME_H
#include <Arduino.h>
#include <EEPROM.h>

// TXTAG-LOGIC-BEGIN (dev/test_txname)
#define TXTAG_MAX 30                  // characters (the box on the page takes as many)
#define TXTAG_ADDR 4210               // (4200 to 4204 are kept by FlightGuard.h, the module's driver and SdHealth.h; the Teensy 4.1 has 4284 bytes)
#define TXTAG_LEN (2 + TXTAG_MAX + 1) // 4210 to 4242
#define TXTAG_MARK0 0x5A
#define TXTAG_MARK1 0xD1
#define TXTAG_HELLO_MAX 20
char TransmitterName[TXTAG_MAX + 1] = "";

// What may stand in a name: the printable characters of ASCII. Anything else is left out, spaces at either end are dropped, and it is cut at 30; a double quote becomes '.
FLASHMEM void TxTagClean(char *out, const char *in)
{
    uint8_t n = 0;
    while (*in == ' ')
        ++in;
    for (; *in && n < TXTAG_MAX; ++in)
        if ((uint8_t)*in >= 32 && (uint8_t)*in <= 126)
            out[n++] = (*in == '"') ? '\'' : (*in == '\\') ? '/' : *in; // (a double quote goes to the screen as ' - Nextion.h CopyTextForNextion: kept as the page will show it, or the page's
                                                    //  own copy would differ from the Teensy's and be taken for a new name at every OK - the review, 13 Dec 2026)
    while (n && out[n - 1] == ' ')
        --n;
    out[n] = 0;
}
FLASHMEM uint8_t TxTagSum(const uint8_t *blk) // over the second mark and the 30 bytes; never the sum of an erased (FF) or an all-zero block's bytes by chance alone: the marks are asked first
{
    uint8_t s = 0xA7;
    for (uint8_t i = 1; i < TXTAG_LEN - 1; ++i)
        s = (uint8_t)(((s << 1) | (s >> 7)) ^ blk[i]);
    return s;
}
FLASHMEM void TxTagPack(uint8_t *blk, const char *name) // name: already clean
{
    memset(blk, 0, TXTAG_LEN);
    blk[0] = TXTAG_MARK0;
    blk[1] = TXTAG_MARK1;
    for (uint8_t i = 0; i < TXTAG_MAX && name[i]; ++i)
        blk[2 + i] = (uint8_t)name[i];
    blk[TXTAG_LEN - 1] = TxTagSum(blk);
}
FLASHMEM bool TxTagUnpack(const uint8_t *blk, char *name) // false, and name "", unless the block is whole
{
    name[0] = 0;
    if (blk[0] != TXTAG_MARK0 || blk[1] != TXTAG_MARK1 || blk[TXTAG_LEN - 1] != TxTagSum(blk))
        return false;
    char raw[TXTAG_MAX + 1];
    memcpy(raw, blk + 2, TXTAG_MAX);
    raw[TXTAG_MAX] = 0;
    TxTagClean(name, raw);
    return true;
}
// For the hello line, whose values end at ';' and whose names end at '=': neither may stand in it. At most 20 characters.
FLASHMEM void TxTagForHello(char *out, const char *name)
{
    uint8_t n = 0;
    for (; name[n] && n < TXTAG_HELLO_MAX; ++n)
        out[n] = (name[n] == ';' || name[n] == '=') ? ' ' : name[n];
    out[n] = 0;
}
// TXTAG-LOGIC-END

FLASHMEM void ReadTransmitterName() // once, at the start
{
    uint8_t blk[TXTAG_LEN];
    for (uint8_t i = 0; i < TXTAG_LEN; ++i)
        blk[i] = EEPROM.read(TXTAG_ADDR + i);
    TxTagUnpack(blk, TransmitterName);
}
// The name as typed, kept. False: nothing was written (it is the name already). Only the bytes that differ are written, and the block is read back:
// a block that does not read back whole leaves the name in memory as it was read (so the page shows what the Teensy really holds).
FLASHMEM bool SaveTransmitterName(const char *typed)
{
    char clean[TXTAG_MAX + 1];
    TxTagClean(clean, typed);
    if (strcmp(clean, TransmitterName) == 0)
        return false;
    uint8_t blk[TXTAG_LEN];
    TxTagPack(blk, clean);
    for (uint8_t i = 0; i < TXTAG_LEN; ++i)
        if (EEPROM.read(TXTAG_ADDR + i) != blk[i])
            EEPROM.write(TXTAG_ADDR + i, blk[i]);
    ReadTransmitterName();
    return true;
}
// "name=Green 2" for the hello line; "" for a transmitter never named.
FLASHMEM const char *TransmitterNameHello()
{
    static char text[6 + TXTAG_HELLO_MAX + 1];
    text[0] = 0;
    if (TransmitterName[0])
    {
        strcpy(text, ";name=");
        TxTagForHello(text + 6, TransmitterName);
    }
    return text;
}
#endif
