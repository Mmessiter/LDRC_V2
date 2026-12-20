// ElrsCrsf.h - an ExpressLRS transmitter module INSIDE the transmitter, driven by CRSF (Malcolm, 11 Nov 2026: "My vote is
// for ELRS, internally, switchable, and by serial link so that we get a higher frame rate and telemetry ... maybe we can
// address this by soldering one wire to the Teensy?").
//
// SINCE B215 THIS DRIVER IS IN EVERY BUILD (platformio.ini: build_flags = -DELRS_TEST). The words "TEST BUILDS ONLY" beside the
// #ifdef ELRS_TEST lines of this tree, and "a release" for a build without the driver, are the history of how it was made: left
// as they were written (the tests hold many of those lines word for word). Only -DELRS_TEST_CHATTY is still a test build's.
//
// THE WIRE. Teensy 4.1 pin 24 is Serial6's transmit pin, and on the main board its pad goes nowhere (the board's netlist,
// Circuits/Transmitter - CADCAM: T1-24 is on the "no connection" net). One wire from it, through a ~1 kOhm resistor (the
// Teensy's pins do not take 5 V), to the module's signal pin. A module bay's CRSF line is ONE wire used both ways, and the
// Teensy core does exactly that (SERIAL_HALF_DUPLEX: the receiver listens on the transmit pin between frames, and pin 25,
// Serial6's own receive pin, is left alone - it belongs to a switch). Ground, and the battery's 6.5-8.4 V, from the
// TX_MODULE header; that header's own signal pin (Teensy pin 6, the old PPM) is not touched.
//
// WHAT THE MODULE EXPECTS (read from ExpressLRS's source, src/lib/Handset/CRSFHandset.cpp, 11 Nov 2026): frames that start
// with 0xEE (its address) or 0xC8, a good CRC, and enough of them, or it looks for us at its next baud rate and polarity
// (400000 first, then 115200, 5250000, 3750000, 1870000, 921600, 2250000; inverted and not). Its own frames to us start
// with 0xC8. Every 200 ms it says its packet interval and how early or late our frames arrive (a 0x3A frame, subcommand
// 0x10, both in tenths of a microsecond).
//
// PHASE 1 = THE BENCH TEST, in TEST BUILDS ONLY (-DELRS_TEST, flashed to one transmitter; never in a release): the
// channels the LDRC link sends (SendBuffer, 500..2500 us) also go out as CRSF channel frames, at the module's own packet
// interval once it has said it; what the module sends back (its link statistics, the receiver's telemetry, its timing) is
// read and written to the log every 5 s. The LDRC link is untouched, so BOTH radios transmit: bench only, blades off.
// Phase 2 (a model setting, LDRC's radio quiet while ELRS flies, the module's power switched by pin 10, the telemetry in
// the usual front-screen boxes) comes after the bench test says the wire and the frames are right.
// THE BENCH SAID SO ON 12 NOV 2026 (the yellow transmitter, a Ranger Nano on ExpressLRS 3.6.4, Bthundr 1's Nexus-XR):
// 268,868 frames out and 38,611 back without one bad CRC, the sticks moving Rotorflight's Receiver page and the heli's
// telemetry coming back. It also showed what phase 1 did badly: see PHASE 2, STEP 1 below (the frames from a timer).
// PHASE 2, STEP 2 (13 Nov 2026, Malcolm: "Add to the model setup screen the option 'LDRC or ELRS receiver?' ... Do what's
// needed to the code so that when connected on ELRS we can get full telemetry"). Still TEST BUILDS ONLY. See THE MODEL'S
// OWN LINK below: a model set to ELRS on Model options flies on the module ALONE (LDRC's radio says nothing for it), its
// link counts as the transmitter's connection (the green light, "Connected", the log, the front page), and what the model
// sends back goes into the transmitter's usual telemetry boxes by the usual code.
// TO REMOVE IT (Malcolm, 11 Nov 2026: "In case of unexpected failure, please do the code in such a way that if necessary,
// it could be easily removed again!"): delete this file, dev/test_elrs, and every block marked ELRS in the other files
// (each inside #ifdef ELRS_TEST; where one has an #else, the #else's lines are the transmitter as it was: keep them).
// dev/test_elrs lists them all and fails if any ELRS line is found elsewhere. Nothing else in the transmitter knows of
// ELRS, and a release build does not contain it. A model saved as ELRS flies on LDRC under a firmware without this (the
// setting is one bit that such a firmware does not read, and drops at its next save). The Model options page keeps its
// switch hidden unless this code shows it.
#pragma once
#include <stdint.h>
#include <string.h>

// What of the block below is used only now and then (the module's own settings) is kept out of the fast memory that
// every pass of loop() runs from: on the Teensy such a function is kept whole (not folded into its caller) and in
// flash. (Found by review, 14 Nov 2026: RAM1's code had come within 1,880 bytes of taking another 32 kB of the stack's
// room.) Each gets a flash section of its own name: these are inline functions, which the compiler will not put beside
// ordinary ones in the one section FLASHMEM names ("section type conflict"); the Teensy's linker file takes every
// section whose name begins .flashmem. On the Mac, where the block is compiled by itself, the word means nothing.
#if defined(__IMXRT1062__)
#define ELRS_COLD(name) __attribute__((noinline, section(".flashmem.elrs_" #name)))
#endif
// ELRS-CRSF-BEGIN (dev/test_elrs/test_elrs.py compiles this block on the Mac)
#ifndef ELRS_COLD
#define ELRS_COLD(name)
#endif
namespace ElrsCrsf
{
constexpr uint8_t ADDR_MODULE = 0xEE;   // CRSF_ADDRESS_CRSF_TRANSMITTER: the module - where our channel frames go
constexpr uint8_t ADDR_HANDSET = 0xEA;  // CRSF_ADDRESS_RADIO_TRANSMITTER: us
constexpr uint8_t SYNC_BYTE = 0xC8;     // the module starts its frames to us with this (CRSFHandset.cpp: data[0] = CRSF_SYNC_BYTE)
constexpr uint8_t T_BATTERY = 0x08, T_RPM = 0x0C, T_TEMP = 0x0D, T_LINK_STATS = 0x14, T_RC = 0x16, T_ATTITUDE = 0x1E,
                  T_FLIGHT_MODE = 0x21, T_HANDSET = 0x3A;
constexpr uint8_t T_DEVICE_PING = 0x28, T_DEVICE_INFO = 0x29, T_CUSTOM = 0x88;   // "who is there?", its answer, and Rotorflight's own telemetry
constexpr uint8_t T_ELRS_STATUS = 0x2E;   // (x21) the module's own state, said when asked: its link's counts, its flags, a word
constexpr uint8_t T_PARAM_ENTRY = 0x2B, T_PARAM_READ = 0x2C, T_PARAM_WRITE = 0x2D;   // a piece of one of the module's own settings, our asking for it, our changing it
constexpr uint8_t ADDR_FC = 0xC8, ADDR_RX = 0xEC, ADDR_BROADCAST = 0x00;         // the flight controller, the receiver, everyone
constexpr uint8_t SUB_TIMING = 0x10;    // CRSF_HANDSET_SUBCMD_TIMING
constexpr uint8_t RC_FRAME_LEN = 26;    // address, length 24, type, 22 bytes of channels, CRC
constexpr uint8_t MAX_FRAME = 64;       // a CRSF frame is at most 64 bytes, its length byte at most 62
constexpr uint32_t DEFAULT_PERIOD_US = 4000;  // 250 Hz until the module has told us its interval

// CRC-8/DVB-S2 (polynomial 0xD5), over the type and the payload - the same as the receiver's crsfCrc8 (RXV2 Output.h).
inline uint8_t crc8(const uint8_t *d, uint8_t n)
{
    uint8_t crc = 0;
    for (uint8_t i = 0; i < n; ++i)
    {
        crc ^= d[i];
        for (uint8_t b = 0; b < 8; ++b)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0xD5) : (uint8_t)(crc << 1);
    }
    return crc;
}
// Microseconds to CRSF's 11-bit value: EXACTLY the receiver's rc11bit (RXV2 Output.h), so Rotorflight sees the same
// microseconds whichever link carried them: 1000 -> 173, 1500 -> 992, 2000 -> 1811, clamped to 172..1811.
inline uint16_t usToTicks(uint16_t us)
{
    long v = ((long)us - 1500) * 819L / 500L + 992L;
    if (v < 172) v = 172;
    if (v > 1811) v = 1811;
    return (uint16_t)v;
}
// The 16 channels as one CRSF channel frame to the module: 11 bits each, the lowest bits first.
inline void buildRcFrame(const uint16_t *us, uint8_t *out)
{
    out[0] = ADDR_MODULE;
    out[1] = 24;   // type + 22 + CRC
    out[2] = T_RC;
    uint32_t bits = 0;
    uint8_t nbits = 0, k = 3;
    for (uint8_t c = 0; c < 16; ++c)
    {
        bits |= ((uint32_t)usToTicks(us[c]) & 0x7FFu) << nbits;
        nbits += 11;
        while (nbits >= 8)
        {
            out[k++] = (uint8_t)(bits & 0xFFu);
            bits >>= 8;
            nbits -= 8;
        }
    }
    out[25] = crc8(&out[2], 23);
}

// ---- THE MODULE'S OWN SETTINGS: ITS LIST, READ THE WAY ITS HANDSET SCRIPT READS IT (14 Nov 2026) -----------------------
// Packet rate, telemetry ratio, switch mode, power: on other radios the module's Lua script sets these. They are the
// module's "parameters", numbered from 1, and its answer to "who is there?" says how many it has. (ExpressLRS 3.6.4:
// lib/LUA/lua.cpp sendCRSFparam, lib/LUA/tx_devLUA.cpp, lua/elrsV3.lua, CRSFHandset.cpp processInternalCrsfPackage.)
//   we ask       EE 06 2C EE EA [number][chunk] crc         "that chunk of that parameter, please"
//   it answers   EA len 2B EA EE [number][chunks still to come][data ...] crc
// The data of all of a parameter's chunks, end to end: [parent folder][kind; +0x80 = hidden][name]0, then by kind -
//   a choice (9):     [the choices, ';' between them]0 [value][min][max][default] [units]0    (an empty choice: not offered)
//   a number (0-3):   [value][min][max][default], a byte each or two, [units]0
//   a text (10, 12):  [the text]0
//   a folder (11):    [its parameters' numbers] FF
//   a command (13):   [step][its timeout, in 10 ms] [what it says]0
// A chunk carries what fits the module's frame (56 bytes at 250 packets a second: the packet rates' list comes in
// three). Its script waits half a second for an answer and then asks for the same chunk again; so does this.
// The list is read, and the log gets it (the first run with real telemetry, 14 Nov 2026, showed each value only every
// 5 s: the module's telemetry ratio is one of these settings, and its web page does not offer it). Changing one is the
// part after this (THE SETTINGS THE TRANSMITTER'S PAGE SHOWS).
constexpr uint8_t P_UINT8 = 0, P_INT8 = 1, P_UINT16 = 2, P_INT16 = 3, P_CHOICE = 9, P_STRING = 10, P_FOLDER = 11, P_INFO = 12, P_COMMAND = 13;
constexpr uint8_t PARAM_FRAME_LEN = 8;
constexpr uint8_t MAX_PARAMS = 64;          // the module's own limit (LUA_MAX_PARAMS)
constexpr uint32_t PARAM_ANSWER_MS = 500;
constexpr uint8_t PARAM_TRIES = 4;          // askings without an answer, in all, before a parameter is left and the next is read
ELRS_COLD(buildParamRead) inline void buildParamRead(uint8_t *out, uint8_t number, uint8_t chunk, uint8_t dest = ADDR_MODULE)
{   // (dest: whose parameter - the module's own; or, AMS, THE RECEIVER's: the module hands the frame on over the air, as for its own script's "Other Devices")
    out[0] = ADDR_MODULE;
    out[1] = 6;   // type, destination, origin, number, chunk, CRC
    out[2] = T_PARAM_READ;
    out[3] = dest;
    out[4] = ADDR_HANDSET;
    out[5] = number;
    out[6] = chunk;
    out[7] = crc8(&out[2], 5);
}
struct Param
{
    uint8_t number = 0, parent = 0, kind = 0xFF;   // kind: P_...; 0xFF = nothing read
    bool hidden = false;
    bool cut = false;                       // something of it did not fit here, or its data ended early: not to be relied on
    uint16_t value = 0, min = 0, max = 0;   // a choice's are positions in its list; a command's value is its step
    char name[32] = {0};
    char text[200] = {0};                   // a choice's choices; a text's text; what a command says
    char units[20] = {0};
};
// A string out of a parameter's data, from k: what can be printed, up to its 0. Returns where the next thing begins.
ELRS_COLD(paramText) inline uint16_t paramText(const uint8_t *d, uint16_t n, uint16_t k, char *dst, uint16_t room, bool &cut)
{
    uint16_t w = 0;
    while (k < n && d[k])
    {
        if (w + 1 < room) dst[w++] = (d[k] >= 0x20 && d[k] <= 0x7E) ? (char)d[k] : '?';
        else cut = true;
        ++k;
    }
    dst[w] = 0;
    if (k >= n) cut = true;   // no 0: the data ended inside the string
    return (uint16_t)(k + 1);
}
ELRS_COLD(paramParse) inline void paramParse(const uint8_t *d, uint16_t n, Param &o)
{
    const uint8_t number = o.number;
    o = Param();
    o.number = number;
    if (n < 3) { o.cut = true; return; }
    o.parent = d[0];
    o.kind = (uint8_t)(d[1] & 0x7F);
    o.hidden = (d[1] & 0x80) != 0;
    const uint16_t k = paramText(d, n, 2, o.name, sizeof(o.name), o.cut);
    switch (o.kind)
    {
    case P_CHOICE:
    {
        const uint16_t v = paramText(d, n, k, o.text, sizeof(o.text), o.cut);
        if ((uint32_t)v + 4 > n) { o.cut = true; return; }
        o.value = d[v]; o.min = d[v + 1]; o.max = d[v + 2];
        paramText(d, n, (uint16_t)(v + 4), o.units, sizeof(o.units), o.cut);
        break;
    }
    case P_UINT8:
    case P_INT8:
        if ((uint32_t)k + 4 > n) { o.cut = true; return; }
        o.value = d[k]; o.min = d[k + 1]; o.max = d[k + 2];
        paramText(d, n, (uint16_t)(k + 4), o.units, sizeof(o.units), o.cut);
        break;
    case P_UINT16:
    case P_INT16:
        if ((uint32_t)k + 8 > n) { o.cut = true; return; }
        o.value = (uint16_t)((d[k] << 8) | d[k + 1]); o.min = (uint16_t)((d[k + 2] << 8) | d[k + 3]); o.max = (uint16_t)((d[k + 4] << 8) | d[k + 5]);
        paramText(d, n, (uint16_t)(k + 8), o.units, sizeof(o.units), o.cut);
        break;
    case P_STRING:
    case P_INFO:
        paramText(d, n, k, o.text, sizeof(o.text), o.cut);
        break;
    case P_COMMAND:
        if ((uint32_t)k + 2 > n) { o.cut = true; return; }
        o.value = d[k]; o.min = d[k + 1];
        paramText(d, n, (uint16_t)(k + 2), o.text, sizeof(o.text), o.cut);
        break;
    case P_FOLDER:
        break;   // (the numbers of what is in it follow, to FF: each of those names this folder as its parent, which is enough)
    default:
        break;   // a kind not known here: its name is enough
    }
}
// The reading of the whole list, one parameter after another, one chunk after another.
struct ParamReader
{
    uint8_t count = 0;          // how many the module has; 0: not known, or none
    uint8_t number = 0;         // the one being read (1..count); 0: none
    uint8_t chunk = 0;          // the chunk asked for
    uint8_t remainWanted = 0;   // (chunk > 0) how many chunks the awaited one must say are still to come
    uint8_t tries = 0, failed = 0;
    bool waiting = false;       // a request is out and its answer has not come
    bool done = false;          // every one has been read, or left
    bool ready = false;         // `one` is a whole parameter: the caller takes it and clears this (nothing more is asked meanwhile)
    uint32_t askedMs = 0;
    uint16_t len = 0;
    uint32_t asked = 0, chunks = 0, stray = 0;   // requests sent, chunks taken, chunks that were not the one awaited
    uint8_t data[256];          // (the module's own buffer for one parameter is 256 bytes)
    Param one;
    uint8_t dest = ADDR_MODULE; // (AMS) whose list is read: the module's - or the receiver's, over the air:
    uint32_t answerMs = PARAM_ANSWER_MS;   // ... whose answers take longer (a request up, the answer down among the telemetry)
    uint8_t triesMost = PARAM_TRIES;
    // (the third review, S2) THE RECEIVER'S LIST IS ASKED FROM ITS END: its "Model Id" is the last but one (rx_devLUA.cpp registers it last before the
    // version), and each parameter is a round trip over the air - so: the last but one, the last, then the rest from the first (lastFirst; the module's
    // own list is read 1, 2, 3 ... as it always was). And its askings are counted A PIECE (triesAPiece): a parameter of three pieces whose third comes
    // late is not left for the lateness of all three together.
    bool lastFirst = false, triesAPiece = false;
    uint8_t turn = 0;           // how many parameters have been read or left before this one
    uint8_t numberAt(uint8_t t) const
    {
        if (!lastFirst || count < 2) return (uint8_t)(t + 1);
        return t == 0 ? (uint8_t)(count - 1) : t == 1 ? count : (uint8_t)(t - 1);
    }

    ELRS_COLD(readerStart) void start(uint8_t howMany)
    {
        count = howMany > MAX_PARAMS ? MAX_PARAMS : howMany;
        turn = 0;
        number = count ? numberAt(0) : 0;
        chunk = remainWanted = tries = failed = 0;
        waiting = ready = false;
        done = !count;
        len = 0;
        asked = chunks = stray = 0;
    }
    void toNext()
    {
        chunk = 0;
        len = 0;
        tries = 0;
        waiting = false;
        if (!lastFirst)
        {   // (the module's own list, as it always was read: the next number behind the one in hand)
            if (number >= count) { number = 0; done = true; }
            else ++number;
        }
        else if (++turn >= count) { number = 0; done = true; }
        else number = numberAt(turn);
    }
    // The request to send now (PARAM_FRAME_LEN bytes into out), or 0: none is due.
    ELRS_COLD(readerNext) uint8_t next(uint32_t nowMs, uint8_t *out)
    {
        if (!number || done || ready) return 0;
        if (waiting)
        {
            if ((uint32_t)(nowMs - askedMs) < answerMs) return 0;
            // No answer: THE SAME PIECE is asked for again, as the module's own script does (elrsV3.lua) - never the
            // parameter from its beginning: an answer still on its way would then be taken for its first piece, and a
            // wrong setting read without a mark (found by review, 14 Nov 2026). After PARAM_TRIES askings in all, the
            // parameter is left and the next is read; an answer of its that comes late then has the wrong number.
            waiting = false;
            if (++tries >= triesMost)
            {
                ++failed;
                toNext();
                if (done) return 0;
            }
        }
        buildParamRead(out, number, chunk, dest);
        waiting = true;
        askedMs = nowMs;
        ++asked;
        return PARAM_FRAME_LEN;
    }
    // The request just made never went out (the caller took it back): it is asked again, and was no try.
    void notSent() { waiting = false; }
    // The request went out only now (it lay in the timer's place a while): its half second runs from here.
    void sentAt(uint32_t nowMs) { if (waiting) askedMs = nowMs; }
    // A chunk from the module: [number][chunks still to come][data ...]
    ELRS_COLD(readerChunkIn) void chunkIn(const uint8_t *p, uint8_t n)
    {
        if (n < 2 || !waiting || p[0] != number || (chunk > 0 && p[1] != remainWanted)) { ++stray; return; }
        bool over = false;
        for (uint8_t i = 2; i < n; ++i)
        {
            if (len < sizeof(data)) data[len++] = p[i];
            else over = true;
        }
        ++chunks;
        waiting = false;
        if (p[1] && !over && chunk < 250)
        {   // more of it to come: the next chunk is asked for at once
            ++chunk;
            remainWanted = (uint8_t)(p[1] - 1);
            if (triesAPiece) tries = 0;
            return;
        }
        one.number = number;
        paramParse(data, len, one);
        if (over || p[1]) one.cut = true;
        ready = true;
        toNext();
    }
};

// ---- THE SETTINGS THE TRANSMITTER'S PAGE SHOWS, AND CHANGING ONE (14 Nov 2026, the second step) ------------------------
// Of the module's list the page takes four, BY THEIR NAMES (a setting's number differs from module to module and from
// one ExpressLRS to the next): how often the sticks are sent, how much of the air time is the model's replies, how the
// channels after the fourth are carried, and the most power. Each is a choice: its list has ';' between the choices,
// and an EMPTY one is a choice this module does not offer just now (a packet rate our line is too slow for) - its
// place still counts, because what is written to the module is the place.
//   we write    EE 06 2D EE EA [number][the choice's place] crc
// The module answers nothing to that. It takes the change or it does not (tx_devLUA.cpp: the switch mode only while NO
// model is connected; a packet rate at any time, unless it would change the switch mode's NUMBER) and says the new
// value only once it has told the receiver and saved it, so the setting is READ AGAIN afterwards - more than once if
// need be - and what the module then says is what the page shows.
// THE SWITCH MODE'S NUMBER MEANS ANOTHER MODE AT ANOTHER KIND OF PACKET RATE: 0 is "Wide" or "8ch", 1 is "Hybrid" or
// "16ch Rate/2" (the second of each at the "Full" rates). So a change of packet rate can change the switch mode without
// a word - and with it whether channel 5 is carried whole (carriesChannel5 below).
// (x19, 21 Nov 2026) ... and a fifth, "Model Match": whether the RECEIVER obeys this model number only (THE MODEL'S NUMBER, below).
constexpr uint8_t SET_RATE = 0, SET_TELEM = 1, SET_SWITCH = 2, SET_POWER = 3, SET_MATCH = 4, SET_COUNT = 5;
inline const char *setName(uint8_t k)
{
    static const char *const names[SET_COUNT] = {"Packet Rate", "Telem Ratio", "Switch Mode", "Max Power", "Model Match"};
    return k < SET_COUNT ? names[k] : "";
}
struct Setting
{
    bool known = false;      // the module has said it (in this reading of its list)
    bool cut = false;        // ... but not all of it fitted here: shown, never changed
    uint8_t number = 0;      // its number in this module's list
    uint8_t value = 0, max = 0;
    char options[200] = {0};
    char units[20] = {0};
};
ELRS_COLD(buildParamWrite) inline void buildParamWrite(uint8_t *out, uint8_t number, uint8_t value)
{
    out[0] = ADDR_MODULE;
    out[1] = 6;   // type, destination, origin, number, value, CRC
    out[2] = T_PARAM_WRITE;
    out[3] = ADDR_MODULE;
    out[4] = ADDR_HANDSET;
    out[5] = number;
    out[6] = value;
    out[7] = crc8(&out[2], 5);
}
// ---- THE WRONG MODEL NUMBER, SAID (x21, 21 Nov 2026) ------------------------------------------------------------------------
// Malcolm at the bench, 21 Nov 2026, "Only this number" on in the receiver and the transmitter on another number: "It connected
// even set to one!" - and the swash stood still. That is ExpressLRS: a receiver that obeys one number only still CONNECTS to its
// module on any other (its telemetry comes, the transmitter says "Connected") but hands NOTHING to the flight controller
// (rx_main.cpp: "the last 6 bits must modelmatch before sending any data to the FC"). The receiver says so in its link
// statistics, and the module keeps it as a flag of its own state, which it says when asked: a "write" to its setting number 0
// (no setting has that number: lua.cpp luaHandleUpdateParameter, "special case for elrs linkstat request") is answered by ONE
// frame, T_ELRS_STATUS: [destination][origin][bad packets][good packets, two bytes][FLAGS][a word, ended by 0]. Its script asks
// the same way, about once a second. Nothing of the module's is changed by it, and no settings are saved (no sync packets either:
// tx_devLUA.cpp sends those only when its configuration was modified).
// The flags (lua.h lua_Flags, a bit each): 0 a receiver is connected; 2 MODEL MISMATCH (connected, and the receiver obeys another
// number); 3 armed; 5 to 7 its "critical" ones (a change refused). Only bits 0 and 2 are read here.
// Asked ON THE GROUND ONLY, once a second while a model is heard, when nothing else of ours is in hand (ElrsOnTheGround). Said:
// when MISMATCH_LOOKS answers running said it (the receiver's first statistics of a connection may come before its sync) - the
// front page's box and its title, the warning sound, a line in the log (ElrsService). Taken away by the first answer that does
// not say it, by STATUS_UNANSWERED askings running that got no answer, or when the model is no longer heard. (Not by the clock: while
// the module's list is read nothing is asked, and what it last said stands.)
constexpr uint8_t STATUS_CONNECTED = 0x01, STATUS_MISMATCH = 0x04;
constexpr uint8_t STATUS_UNANSWERED = 3;
constexpr uint8_t MISMATCH_LOOKS = 2;
// ... AND ASKED ONLY INTO A WIRE THAT IS RUNNING: our last frame went no longer ago than this. Back from an absence of loop() the wire has
// been silent, the module may have dropped its handset, and what goes next is the channels and then the model id (ID_AFTER_FRAMES of them
// first: x8, x10) - no question of ours among them.
// (the second review, N1) ... and loop()'s copy of the sticks is fresh too (STATUS_COPY_LIVE_MS): in a mode that makes no copies the timer
// writes nothing, and an asking left in its place would lie there through the whole silence and go out first behind it.
constexpr uint32_t STATUS_WIRE_LIVE_MS = 50, STATUS_COPY_LIVE_MS = 20;
inline bool statusAskMay(bool heard, bool moduleKnown, bool placeFree, bool nothingInHand, bool idsQuiet, uint32_t wireMs, uint32_t copyMs, uint32_t nowMs)
{
    return heard && moduleKnown && placeFree && nothingInHand && idsQuiet && wireMs != 0 && (uint32_t)(nowMs - wireMs) < STATUS_WIRE_LIVE_MS
           && copyMs != 0 && (uint32_t)(nowMs - copyMs) < STATUS_COPY_LIVE_MS;
}
ELRS_COLD(buildStatusAsk) inline void buildStatusAsk(uint8_t *out) { buildParamWrite(out, 0, 0); }
inline bool mismatchSaid(uint8_t flags) { return (flags & STATUS_CONNECTED) && (flags & STATUS_MISMATCH); }
// The count of answers running that said it: heard (a model connected and speaking), a NEW answer (fresh) with its flags, or
// none to the last `unanswered` askings. Not heard: 0. A new answer: one more, or 0. No new answer: as it was - until
// STATUS_UNANSWERED askings running went without one: then 0 (nothing is known).
inline uint8_t mismatchCount(uint8_t looks, bool heard, bool fresh, uint8_t flags, uint8_t unanswered)
{
    if (!heard)
        return 0;
    if (fresh) // (x25: an answer WITHOUT the connected bit says nothing of the receiver's number - the module has no receiver just then (it lost
               // it a moment ago, it is told its number afresh, it waits for an id): the count stands. "Connected, no mismatch" empties it, as ever.)
        return mismatchSaid(flags) ? (uint8_t)(looks < 255 ? looks + 1 : 255) : (flags & STATUS_CONNECTED) ? 0 : looks;
    return unanswered >= STATUS_UNANSWERED ? 0 : looks;
}
inline bool mismatchDue(uint8_t looks) { return looks >= MISMATCH_LOOKS; }
// (x22, 25 Nov 2026 - Malcolm, 21 Nov: "with the wrong model number the LED should NOT go green and 'Connected!' should NOT be announced"; and
// the bench of AMS for ELRS, 25 Nov: "Connected!" came under the wrong memory's name, two seconds before "Model memory found") THE CONNECTION'S
// WORD WAITS FOR THE NUMBER. A model heard for the first time ON THE GROUND is not called connected (the green light, "Connected", the log)
// until the module has said whether its receiver obeys this memory's number - asked at once, and every WORD_ASK_EVERY_MS while it waits:
//  - "connected, no mismatch" in CLEAN_LOOKS answers running since the model was heard, or the number last changed: connected, as it always
//    was - a second later. (The fourth review, S1: ONE such answer is not a finding - it is what the module says by default from the moment it
//    has lost a receiver until that receiver's next link statistics (tx_main.cpp: connectionHasModelMatch = true at the disconnection, set from
//    statistics only), and a receiver with telemetry to send puts statistics between its data only about twice a second. CLEAN_LOOKS answers
//    WORD_ASK_EVERY_MS apart span that with room to spare.)
//  - "model mismatch", even once: NOT connected for as long as it says so (the receiver takes no sticks - nothing IS connected). The memories
//    are searched meanwhile (AMS), or "Wrong model number" is said; the right memory loaded - by the search, or by hand - and it is connected;
//  - no word (STATUS_UNANSWERED askings running unanswered, or WORD_WAIT_MS since the model was heard or the number last changed - the
//    module's list may be being read, and nothing is asked meanwhile): connected, as it always was. Nothing is withheld for want of an answer;
//    (x25: only of a module that has answered NO such asking since the model was heard, and has not said "mismatch" under this number - or
//    for a memory with no safety switch in use: see wordWaits)
//  - "Model memory found" is heard out first (WORD_AFTER_FOUND_MS: the screen starts a new clip by stopping the one playing).
// NEVER WHILE IT MAY FLY: there the first hearing connects at once, as it always did, and a word that waits is said the moment it may fly.
// But while the motor switch stands refused ("please turn it off": SendNoData) nothing is connected, exactly as before the model was heard -
// the switch, still on, must not start the motor at the connection. And not while nothing is heard (given up, or heard again, by LinkState).
// ONLY THE WORD WAITS: what goes to the module - the sticks, the throttle's rule - is the same with it or without it.
constexpr uint8_t CLEAN_LOOKS = 4;
constexpr uint32_t WORD_ASK_EVERY_MS = 300, WORD_WAIT_MS = 10000, WORD_AFTER_FOUND_MS = 1700;
inline bool cleanSaid(uint8_t flags) { return (flags & STATUS_CONNECTED) && !(flags & STATUS_MISMATCH); }
// The count of answers running that said "connected, no mismatch" (as mismatchCount; emptied where the number changes)
inline uint8_t cleanCount(uint8_t looks, bool heard, bool fresh, uint8_t flags)
{
    if (!heard)
        return 0;
    if (fresh)
        return cleanSaid(flags) ? (uint8_t)(looks < 255 ? looks + 1 : 255) : 0;
    return looks;
}
// (x25, 26 Nov 2026 - the bench of TEST 28: the wrong memory loaded by hand, the Models page still showing so that nothing was searched; the
// module said "model mismatch", flags 0x0D - and "Connected to ..." was said all the same, twice: 10.0 s and 8.4 s after the model was heard.)
// "MISMATCH" WAS HELD ONLY WHILE THE COUNT OF ITS ANSWERS STOOD: one answer that did not say it (the module with no receiver for a moment, or
// its default "no mismatch" behind a reconnection), or three askings unanswered, emptied the count - and from there the word came BY DEFAULT,
// "as it always was". Now: ONCE THE MODULE HAS SAID "MISMATCH" UNDER THIS NUMBER, NOTHING IS SAID BY DEFAULT. The word then comes only by
// CLEAN_LOOKS answers running that say "connected, no mismatch", under another number (the memory changed, by the search or by hand) - or
// when it may fly, where the first hearing connects at once as it always did.
// (the second round, the review's S1b) ... AND IT OUTLIVES THE HEARING: said once, it stands on this line and under this number whether the
// model is heard or not - a link that comes and goes does not make the number right (each return was a new hearing, and began with nothing
// known: the wrong memory was called connected 0.6 s into the second one). It ends by CLEAN_LOOKS clean answers running, by another number
// (ElrsNewNumber), and with the line (ElrsBegin, ElrsEnd) - by nothing else.
//   was: it had said it; heard, fresh, flags: this pass's answer; cleanLooks: the count of "connected, no mismatch" answers running.
inline bool mismatchHeard(bool was, bool heard, bool fresh, uint8_t flags, uint8_t cleanLooks)
{
    if (cleanLooks >= CLEAN_LOOKS)
        return false;
    return was || (heard && fresh && mismatchSaid(flags));
}
// (x25, the second round - the review's S1a) NO DEFAULT EITHER ONCE THE MODULE HAS ANSWERED ON ITS STATE AT ALL since this model was heard
// (`answered`): the defaults - WORD_WAIT_MS gone, STATUS_UNANSWERED askings unanswered - are for a module that does not answer such askings,
// and for nothing else. One that answers is believed only when it says "connected, no mismatch" CLEAN_LOOKS times running: an answer with
// no connected bit (the bench's 0x08, never explained) is not "the number is right". By the module's source a right receiver whose
// statistics are heard is always answered "connected", so this costs a right model nothing but the answers themselves: lost ones only
// delay the word (they do not empty the clean count).
// (the review's S3 - PRIORITY ONE) BUT ONLY FOR A MEMORY WITH A SAFETY SWITCH IN USE (`safetyInUse`). With none, nothing tells the ground
// from the air while the motor switch is off (a glide; the transmitter restarted with no stamp), and there is no way out from the switches:
// the motor switch is refused until a model is connected. So there the rule is TEST 25-28's, whole - the word waits while the module's
// LAST answer said "mismatch" (`flags`: the count stands and that answer said it), and comes by the defaults otherwise, WORD_WAIT_MS after
// the hearing at the latest. Neither the standing "mismatch" above nor the answered module withholds anything there.
// (x25, the third round - Y14 closed) ... AND "THREE ASKINGS UNANSWERED" IS A DEFAULT ONLY FOR A MODULE THAT HAS NEVER ANSWERED
// (`moduleAnswers`). Of a module that has, three unanswered askings are LOSS - a helicopter's telemetry fills the module's one queue - not
// "it cannot answer": the wrong receiver was called connected 0.6 s after it was heard when the first three were lost. What stays for it
// is the time: WORD_WAIT_MS with no answer at all in this hearing, as ever.
// (the last review, S1) "HAS ANSWERED" IS THE MODULE'S, NOT THE LINE'S: known from its first answer SINCE THE TRANSMITTER WAS SWITCHED ON, and
// kept through every line's end. The module is asked only while a model is heard, so on every line's first hearing "this line" knew nothing -
// and on the bench a load by hand began a new line each time: the rule did not cover the bench's own case. It is the same module for as long as
// the transmitter is on - unless it SAYS it is another: its name or its software, as its own list gives them, differ from what they were
// (moduleKey; another module in the bay, or the module flashed). Then nothing is known of it again. (Not at the link's beginning, where the
// version's TEXT is emptied for the page: that is every line - the very thing this must outlive. And never across a restart of the
// transmitter: it is in its memory only.) THE VERY FIRST HEARING AFTER SWITCH-ON STAYS AS IT WAS: nothing has been asked yet.
// If it is wrongly kept (a module that could answer and no longer can), the cost is the time's wait - WORD_WAIT_MS - never a word held.
// (With a safety switch in use only, as all of x25: with none, TEST 25-28's rule whole.)
inline uint32_t moduleKey(const char *name, const char *software)
{   // (FNV-1a over both texts, a stroke between; never 0 - 0 is "not read yet")
    uint32_t h = 2166136261u;
    for (const char *c = name; *c; ++c)
        h = (h ^ (uint8_t)*c) * 16777619u;
    h = (h ^ (uint8_t)'|') * 16777619u;
    for (const char *c = software; *c; ++c)
        h = (h ^ (uint8_t)*c) * 16777619u;
    return h ? h : 1;
}
// Is it still known to answer? keyWas: what it said it was when last looked at (0: never); keyNow: what it says now (0: not both known yet)
inline bool moduleStillAnswers(bool answers, uint32_t keyWas, uint32_t keyNow)
{
    return answers && (keyWas == 0 || keyNow == 0 || keyWas == keyNow);
}
// Does the word wait? (asked only of a model heard on the ground whose word has not been said)
inline bool wordWaits(bool switchRefused, bool mayFly, bool heard, uint8_t mismatchLooks, uint8_t cleanLooks, uint8_t unanswered, uint32_t sinceMs, bool foundJustNow,
                      bool mismatchWas = false, bool answered = false, bool safetyInUse = true, uint8_t flags = 0, bool moduleAnswers = false)
{
    if (switchRefused)
        return true;
    if (mayFly)
        return false;
    if (!heard || foundJustNow)
        return true;
    if (safetyInUse ? mismatchLooks != 0 : (mismatchLooks != 0 && mismatchSaid(flags)))
        return true;
    if (cleanLooks >= CLEAN_LOOKS)
        return false;
    if (safetyInUse && (mismatchWas || answered))
        return true; // (x25) no default behind a "mismatch" under this number, nor of a module that answers
    if (safetyInUse && moduleAnswers)
        return sinceMs < WORD_WAIT_MS; // (x25) askings unanswered by a module that is known to answer are loss: the time only
    return unanswered < STATUS_UNANSWERED && sinceMs < WORD_WAIT_MS;
}
// ... AND IS IT HELD - would TEST 25-28's rule have said the word in this pass, and this one does not? That is the state the pilot is TOLD of
// (below), and the log's line. (Never with no safety switch in use: the two rules are one there.)
inline bool wordHeld(bool switchRefused, bool mayFly, bool heard, uint8_t mismatchLooks, uint8_t cleanLooks, uint8_t unanswered, uint32_t sinceMs, bool foundJustNow,
                     bool mismatchWas, bool answered, bool safetyInUse, uint8_t flags, bool moduleAnswers)
{
    return wordWaits(switchRefused, mayFly, heard, mismatchLooks, cleanLooks, unanswered, sinceMs, foundJustNow, mismatchWas, answered, safetyInUse, flags, moduleAnswers)
           && !wordWaits(switchRefused, mayFly, heard, mismatchLooks, cleanLooks, unanswered, sinceMs, foundJustNow, false, false, false, flags);
}
// (x25, the third round) "MISMATCH" SAID IN THIS HEARING - the latch above, and an answer of THIS hearing that said it. The latch outlives a
// hearing; what the page says of it does not: "Wrong model number" is said only where this hearing's own answers said "mismatch" - another
// model may have been switched on meanwhile (the right one, its module silent: it was told "Wrong model number" of the hearing before).
inline bool mismatchHere(bool was, bool latch, bool heard, bool fresh, uint8_t flags)
{
    return latch && (was || (heard && fresh && mismatchSaid(flags)));
}
// (x25, the third round) HAS THE SEARCH GROUND TO ASK THE RECEIVER ITS NUMBER? As ever where two answers running say "mismatch" (`due`); and
// now also where the word is HELD (`held`) - at once on a "mismatch" that stands (`latch`, of this hearing or an earlier one), and in the
// other held states once WORD_WAIT_MS has gone (`late`: a right model on its way to four clean answers is not searched for). The search only
// ever asks the receiver and loads the ONE memory with the number it says: a receiver that says this memory's own number loads nothing - and
// connects nothing either (the word goes on waiting for the module's clean answers).
inline bool amsGround(bool due, bool held, bool latch, bool late)
{
    return due || (held && (latch || late));
}
// (x25, the second round - the review's S2) THE PILOT IS TOLD, in the front page's box (ElrsMismatchSecond, once a second): what stands there?
//   TOLD_WRONG  "Wrong model number", x21's words with its title and sound: as x21 has it (`due`: MISMATCH_LOOKS answers running said it, and
//               the search is not about to run or running - `amsHolds`); AND, where no search can begin (`due` not so, none running -
//               `amsRuns`), for as long as the word waits on a "mismatch" said under this number IN THIS HEARING (`latch`: mismatchHere,
//               the model heard, its word waiting, a safety switch in use) once it has been said (`said`) or the word is held (`held`). So it is no longer "taken away"
//               by answers that stop, or that lack the connected bit: it goes when the latch goes, the model is called connected, or is gone.
//   TOLD_UNSURE "Number not confirmed": the word is held and no "mismatch" was said in this hearing - the module answers, and never
//               "connected, no mismatch" CLEAN_LOOKS times running; or a "mismatch" of an EARLIER hearing stands. NOT BEFORE WORD_WAIT_MS (`late`): until then a model's word may wait in silence, as it
//               always could - and a right model whose answers are lost now and then (a helicopter's telemetry fills the module's one
//               queue) is held for a second or two on its way to four clean answers: no warning is sounded for that.
// Nothing while the module is missing (its own words have the box) or the number has just changed (x23: `settled`).
constexpr uint8_t TOLD_NOTHING = 0, TOLD_WRONG = 1, TOLD_UNSURE = 2;
inline uint8_t heldTold(bool noModule, bool settled, bool due, bool amsHolds, bool amsRuns, bool latch, bool held, bool said, bool late)
{
    if (noModule || !settled)
        return TOLD_NOTHING;
    if (due)
        return amsHolds ? TOLD_NOTHING : TOLD_WRONG;
    if (amsRuns)
        return TOLD_NOTHING;
    if (latch && (said || held))
        return TOLD_WRONG;
    return held && late ? TOLD_UNSURE : TOLD_NOTHING;
}
// (x23, 25 Nov 2026 - the bench of TEST 24: seven loads by the search; in three of them "Wrong model number" and its sound came 2 to 3 s behind
// "Model memory found", and went by themselves) THE NUMBER CHANGED ON A LIVE LINK: the module and the receiver settle on it again, and until they
// have the module goes on saying what it said of the OLD number ("model mismatch", flags 0x05, link quality down to 48 %) - for up to 3 s on the
// bench. So for NUMBER_SETTLE_MS behind such a change nothing is WARNED of and no search is begun on that word. (The connection's word needs no
// such rule: "mismatch" holds it back anyway, and "no mismatch" is believed only in CLEAN_LOOKS answers running.)
constexpr uint32_t NUMBER_SETTLE_MS = 5000;
inline bool numberSettled(bool changed, uint32_t sinceMs) { return !changed || sinceMs >= NUMBER_SETTLE_MS; }
// ... and is an asking of the module's state owed for it? (the once-a-second asking goes on beside it; a mismatch said MISMATCH_LOOKS times
// is known - the place is the receiver's asking's then)
inline bool wordAskDue(bool waiting, bool heard, uint8_t mismatchLooks, uint32_t sinceAskedMs)
{
    return waiting && heard && mismatchLooks < MISMATCH_LOOKS && sinceAskedMs >= WORD_ASK_EVERY_MS;
}
// (the second review, S1) WHILE THE MODEL MAY FLY NOTHING IS ASKED - so what stands is only as good as the module's last answer. It is
// kept into the air only if that answer said it and was no older than this at the first look in the air (answers come every second on
// the ground; none for longer - its list was being read, a change was in hand - and nothing is known: not said in flight).
constexpr uint32_t STATUS_AIR_FRESH_MS = 2500;
inline bool mismatchKeptInAir(uint8_t flags, uint32_t ageMs) { return mismatchSaid(flags) && ageMs < STATUS_AIR_FRESH_MS; }
// The choice at a place of a list, without the receiver sensitivity ExpressLRS adds to a packet rate ("250Hz(-108dBm)"
// is shown as "250Hz"). False: no such place, or the choice there is empty (not offered).
ELRS_COLD(optionText) inline bool optionText(const char *list, uint8_t place, char *dst, uint8_t room)
{
    const char *p = list;
    for (uint8_t k = 0; k < place; ++k)
    {
        while (*p && *p != ';') ++p;
        if (!*p) { dst[0] = 0; return false; }
        ++p;
    }
    uint8_t w = 0;
    const char *q = p;
    while (*q && *q != ';') ++q;                     // q: the choice's end
    const char *e = q;
    if (e - p > 5 && e[-1] == ')' && e[-2] == 'm' && e[-3] == 'B' && e[-4] == 'd')
    {   // "...(-108dBm)": cut at its bracket
        const char *b = e - 5;
        while (b > p && *b != '(') --b;
        if (*b == '(' && b > p) e = b;
    }
    while (p < e) { if (w + 1 < room) dst[w++] = *p; ++p; }
    dst[w] = 0;
    return w > 0;
}
// The k-th choice that IS offered: its place in the list (255: there are not so many).
ELRS_COLD(offeredPlace) inline uint8_t offeredPlace(const char *list, uint8_t k)
{
    uint8_t place = 0, seen = 0;
    const char *p = list;
    for (;;)
    {
        if (*p && *p != ';')
        {
            if (seen == k) return place;
            ++seen;
        }
        while (*p && *p != ';') ++p;
        if (!*p || place == 254) return 255;
        ++p;
        ++place;
    }
}
// ... and the other way: the place's rank among the offered ones (255: that place is not offered, or is not there).
ELRS_COLD(offeredRank) inline uint8_t offeredRank(const char *list, uint8_t place)
{
    for (uint8_t k = 0; k < 255; ++k)
    {
        const uint8_t at = offeredPlace(list, k);
        if (at == place) return at == 255 ? 255 : k;
        if (at == 255 || at > place) return 255;
    }
    return 255;
}
// A parameter just read: if it is one of the four, kept (true).
ELRS_COLD(keepSetting) inline bool keepSetting(const Param &p, Setting *set)
{
    if (p.kind != P_CHOICE) return false;
    for (uint8_t k = 0; k < SET_COUNT; ++k)
    {
        if (strcmp(p.name, setName(k)) != 0) continue;
        Setting &s = set[k];
        s.known = true;
        s.cut = p.cut;
        s.number = p.number;
        s.value = (uint8_t)(p.value > 255 ? 255 : p.value);
        s.max = (uint8_t)(p.max > 255 ? 255 : p.max);
        uint8_t i = 0;
        for (; p.text[i] && (size_t)i + 1 < sizeof(s.options); ++i) s.options[i] = p.text[i];
        s.options[i] = 0;
        for (i = 0; p.units[i] && (size_t)i + 1 < sizeof(s.units); ++i) s.units[i] = p.units[i];
        s.units[i] = 0;
        return true;
    }
    return false;
}
// THE MODULE'S SOFTWARE (16 Nov 2026, for the page): ExpressLRS lists its version as an INFORMATION item whose NAME is the version and the
// region ("3.6.4 CE_LBT"; its text is the source's commit - lua.cpp luaELRSversion). Kept (true) when this is that item: its name begins
// with digits, a point and a digit. A name cut short is not kept.
ELRS_COLD(keepVersion) inline bool keepVersion(const Param &p, char *dst, uint8_t room)
{
    if (p.kind != P_INFO || p.cut || room < 2) return false;
    const char *n = p.name;
    uint8_t i = 0;
    while (n[i] >= '0' && n[i] <= '9') ++i;
    if (i == 0 || n[i] != '.' || !(n[i + 1] >= '0' && n[i + 1] <= '9')) return false;
    uint8_t k = 0;
    for (; n[k] && k + 1 < room; ++k) dst[k] = n[k];
    dst[k] = 0;
    return true;
}
// What a setting is now, as words for the page: its choice and the module's own unit ("Std (1:64)", "50 mW"); "" when
// the module has not said it.
ELRS_COLD(settingWords) inline void settingWords(const Setting &s, char *dst, uint8_t room)
{
    dst[0] = 0;
    if (!s.known || room < 2) return;
    char o[40];
    if (!optionText(s.options, s.value, o, sizeof(o))) { o[0] = '?'; o[1] = 0; }
    uint8_t w = 0;
    for (uint8_t i = 0; o[i] && w + 1 < room; ++i) dst[w++] = o[i];
    uint8_t u = 0;
    while (s.units[u] == ' ') ++u;                   // the module's unit, one space before it, none after
    uint8_t ue = (uint8_t)strlen(s.units);
    while (ue > u && s.units[ue - 1] == ' ') --ue;
    if (ue > u)
    {
        if (w + 1 < room) dst[w++] = ' ';
        for (; u < ue && w + 1 < room; ++u) dst[w++] = s.units[u];
    }
    dst[w] = 0;
}
// Is this a change the page asks for only while no model is connected? The switch mode (the module itself refuses it
// otherwise) and the packet rate (the module would take most of them - and the switch mode's meaning with them: not
// behind a connected model's back).
// (16 Dec 2026, Malcolm: "enabling Wi-Fi with it still attached to the transmitter would be most convenient for a lot of people") THE MODULE'S OWN WIFI:
// its list has a COMMAND "Enable WiFi" (kind P_COMMAND; its value is its step). By ExpressLRS's own source, 3.6.4 and 4.1.0 alike (handleWifiBle):
//  - written 1 ("click") with NO model connected it says step 2 ("executing") ONCE, by itself, and then stops its radio and starts its WiFi. Its timing
//    frames go on, its list can be read - but READING THE COMMAND PUTS ITS STEP BACK TO 0 FIRST (CRSFEndpoint.cpp, PARAMETER_READ: "on first chunk of
//    a command, reset the step"): the list never says that the WiFi runs. So its own answer is caught as it comes (commandSaid), and the WiFi is
//    taken to be ON from the moment the click has gone out until there is PROOF that the radio is back (ElrsWifiLook);
//  - with a model connected it only asks "are you sure?" (3): never confirmed by us;
//  - written 5 ("cancel") it says 0 whatever it was doing, and, its WiFi on, restarts 0.4 s later - unless a setting of its waits to be saved, which
//    in this state it never is (checkRebootTime): the answer is no proof, its silence is. Its power gone does the same.
//  - link statistics come from a module whose radio runs, never from one in its WiFi (tx_main.cpp loop() turns back before them): 4.x sends them always.
constexpr uint8_t SET_WIFI = 101;   // (what a change is asked for: not one of the page's rows)
constexpr uint8_t CMD_CLICK = 1, CMD_RUNNING = 2, CMD_CANCEL = 5, CMD_UNSAID = 255;
constexpr uint8_t CMD_ASKS = 3;
// A piece [number][still to come][parent][kind][name, 0][step] ... that the module sent: the step of its "Enable WiFi", or CMD_UNSAID when it is anything else.
ELRS_COLD(commandSaid) inline uint8_t commandSaid(const uint8_t *p, uint8_t n)
{
    static const char NAME[] = "Enable WiFi";
    constexpr uint8_t L = sizeof(NAME);   // (with its 0)
    return n > 4 + L && (p[3] & 0x7F) == P_COMMAND && !memcmp(p + 4, NAME, L) ? p[4 + L] : CMD_UNSAID;
}
inline bool needsNoModel(uint8_t k) { return k == SET_RATE || k == SET_SWITCH || k == SET_WIFI; }
// One whole setting of the module's list: is it that command? Its number in this module's list.
ELRS_COLD(keepWifi) inline bool keepWifi(const Param &q, uint8_t &number)
{
    if (q.cut || q.kind != P_COMMAND || !q.number || strcmp(q.name, "Enable WiFi"))
        return false;
    number = q.number;
    return true;
}
// (x19) ... and the one the page asks for only while the model IS connected: "Model Match". The module tells the receiver its
// number only then (ExpressLRS 3.6.4 tx_devLUA.cpp: MSP_ELRS_MODEL_ID goes "if (connectionState == connected)") - set with no
// model there, the module would send the matched word to a receiver that was never told, and that receiver would obey nothing.
inline bool needsModel(uint8_t k) { return k == SET_MATCH; }
// The choices of a setting that the PAGE puts on its wheel: those the module offers, less two of the telemetry ratio's -
// "Off" (the transmitter knows a model is there only by its replies: with none it could never be connected - found by
// review, 14 Nov 2026) and "Race" (replies only while disarmed, and ExpressLRS takes channel 5 high - an LDRC model's
// throttle - for "armed": no telemetry with the motor running).
ELRS_COLD(pageOffers) inline bool pageOffers(uint8_t k, const char *list, uint8_t place)
{
    char o[40];
    if (!optionText(list, place, o, sizeof(o))) return false;
    if (k == SET_TELEM && (!strcmp(o, "Off") || !strcmp(o, "Race"))) return false;
    return true;
}
// The wheel's rank -> the place in the module's list (255: there are not so many on the wheel) ...
ELRS_COLD(pagePlace) inline uint8_t pagePlace(uint8_t k, const char *list, uint8_t rank)
{
    uint8_t seen = 0;
    for (uint8_t r = 0; r < 255; ++r)
    {
        const uint8_t place = offeredPlace(list, r);
        if (place == 255) return 255;
        if (!pageOffers(k, list, place)) continue;
        if (seen == rank) return place;
        ++seen;
    }
    return 255;
}
// ... and a place's rank on the wheel (255: it is not on the wheel).
ELRS_COLD(pageRank) inline uint8_t pageRank(uint8_t k, const char *list, uint8_t place)
{
    for (uint8_t rank = 0; rank < 255; ++rank)
    {
        const uint8_t at = pagePlace(k, list, rank);
        if (at == 255 || at > place) return 255;
        if (at == place) return rank;
    }
    return 255;
}
// DOES THIS SWITCH MODE CARRY CHANNEL 5 WHOLE? Only "16ch Rate/2" does (ExpressLRS 3.6.4 OTA.cpp, GenerateChannelData8ch12ch
// and UnpackChannelData8ch: every channel at 10 bits, half of them in each packet). In "Wide", "Hybrid", "8ch" and "12ch
// Mixed" channel 5 is ONE BIT - off or on: it is ExpressLRS's arming channel. An LDRC model's THROTTLE is channel 5.
// False too when the module has not said its switch mode (or not all of it).
ELRS_COLD(carriesChannel5) inline bool carriesChannel5(const Setting &sw)
{
    char o[40];
    return sw.known && !sw.cut && optionText(sw.options, sw.value, o, sizeof(o)) && !strcmp(o, "16ch Rate/2");
}
// THE THROTTLE HELD, as a rule (the driver's ElrsHeld). What the module LAST SAID of its switch mode is one of three
// things, and "it has not said" is not "it carries channel 5": a model whose throttle is channel 5 has its throttle held
// at motor-off until the module has said the one mode that carries it whole. (Review, 14 Nov 2026: held only when the
// mode was known to be wrong, the first seconds of every link - the list not read yet - and every reading-back of the
// list - "known" cleared for a moment - were unheld: on "Hybrid" that is full throttle above half stick.)
constexpr uint8_t CH5_UNKNOWN = 0, CH5_CARRIED = 1, CH5_ONE_BIT = 2;
// A reading of "Switch Mode": what it says. A setting not read just now (the list is being read again), or not read
// whole, says nothing new: what was known stays.
inline uint8_t channel5Said(const Setting &sw, uint8_t was)
{
    if (!sw.known || sw.cut) return was;
    return carriesChannel5(sw) ? CH5_CARRIED : CH5_ONE_BIT;
}
// WHICH THROTTLE (x6, 17 Nov 2026): not channel 5 alone. Channels 1 to 4 go whole in every mode (10 bits, in every packet - in "16ch
// Rate/2" in every other, as every channel does there); every other
// channel goes whole only in "16ch Rate/2" - in "Hybrid" and "Wide" channels 6 to 12 are a few bits, one of them a packet in turn, and
// 13 to 16 are not sent at all (OTA.cpp, GenerateChannelDataHybrid8 / HybridWide). So: a throttle on any channel above 4 is held until
// the module has said the one mode. ("8ch" and "12ch Mixed" carry some of 6 to 13 whole: not used - one rule, one mode to choose.)
// throttleChannel counts from 0 (the transmitter's MotorChannel: 4 is channel 5); a number that is no channel is held too.
constexpr uint8_t WHOLE_IN_EVERY_MODE = 4;   // channels 1 to 4
inline bool throttleHeld(uint8_t throttleChannel, uint8_t ch5) { return throttleChannel >= WHOLE_IN_EVERY_MODE && ch5 != CH5_CARRIED; }

// ---- THE MODEL'S NUMBER (x19, 21 Nov 2026. Malcolm: "First I'll need to set up at least 2 ELRS models - and set unique numbers into each") --
// Every model memory set to ELRS has a number, 0 to MODEL_ID_MAX, kept in its record; the module is told the number of THE LINK'S
// model (the "model id" frame, buildModelId). What ExpressLRS does with it (3.6.4, read 21 Nov 2026):
//  - THE MODULE KEEPS ITS SETTINGS ONCE FOR EACH NUMBER, 64 sets (config.h model_config[CONFIG_TX_MODEL_CNT]: packet rate,
//    telemetry ratio, SWITCH MODE, power, model match ...). An id frame with another number makes it change to that number's set at
//    once (tx_main.cpp ModelUpdateReq -> config.SetModelId) - so what was read of its settings before is ANOTHER SET'S, and the
//    throttle's rule above (channel5Said) must not be fed from it. A set never used is the module's defaults: 250 Hz, "Wide".
//  - It does not look whether the number is one of the 64 (TxConfig::SetModelId indexes its table with the byte as it comes): A
//    NUMBER ABOVE 63 MUST NEVER BE SENT. Ours never is: modelIdOf, and the record has six bits for it.
//  - "Model Match" on: the module mixes the number into its sync word, and tells the receiver the number once (only while
//    connected). A receiver that was told a number obeys only a module that sends that number, matched: it stays connected to any
//    other of the same binding phrase, answers with its telemetry - and gives the flight controller no channels. Number 63 mixes
//    in nothing (tx_main.cpp: UID5 ^= (~id) & 0x3F) - matched on 63 is not matched at all, so the page does not offer it.
//  - THE MODULE SAYS ITS NUMBER: the unit of its "Model Match" setting is " (ID: 5)" (tx_devLUA.cpp modelMatchUnit, written with
//    the settings' values in one go whenever either changes). So a reading of the list can PROVE whose settings it read: idSaid.
// THE RULE (the driver's ElrsIdRead): the switch mode's word is taken from a reading of the list only if that same reading said
// THE LINK'S NUMBER - and a reading begins only when every id owed has gone and the module has had ID_SETTLE_MS since (idQuiet),
// and counts for nothing if an id went while it was in hand. Not proven is "the module has not said": the throttle stays held.
constexpr uint8_t MODEL_ID_MAX = 62;
// (STAGE 2, 25 Nov 2026 - Malcolm: "When an unconnected transmitter is switched on ... it should search for LDRC model, and also periodically search
// also for a ELRS model") NUMBER 62 IS KEPT FOR THE SEARCH - "Yes reserving model 62 is ok!". A module that listens for a receiver must send, and what
// it sends is obeyed by a receiver that matches it; so it listens under a number with Model Match ON that no receiver was ever taught: nobody obeys
// it. Why 62: 63 is on the air what "match off" is (above), and 62 is the highest that is a number of its own. A memory is OFFERED 0 to
// MEMORY_ID_MAX; one that already says 62 still flies on 62 (modelIdOf is not changed).
// (TEST 51, 10 Dec 2026 - Malcolm: "let's be simple and search only LDRC - removing ELRS search options entirely") THE SEARCH IS GONE: nothing listens
// under 62 any more. THE NUMBER STAYS REFUSED all the same (the picker offers 0 to MEMORY_ID_MAX, ElrsPickOk takes no other): his two modules still hold a
// set 62 that a prepare wrote "Model Match: On" into.
constexpr uint8_t LISTEN_ID = 62, MEMORY_ID_MAX = 61;
constexpr uint8_t ID_NONE = 255;
// (TEST 51's review, M3) A RECORD THAT ALREADY SAYS 62 STILL LINKS UNDER 62 - on purpose, and not changed here. Only a memory saved before stage 2
// can say it (the picker has offered 0 to 61 since). It is passed, not turned into 0, because that is THE SAFE SIDE: to answer "0" would put
// the link on another number than the one its receiver was taught - under set 0's own "Model Match" - without a word; under 62 the model flies
// as it always did, and in his two modules set 62 holds "Model Match: On" (the prepares wrote it), so only the receiver of that number obeys.
// Nothing else sends 62 any more. The pilot may give such a memory another number on the page (0 to 61); he cannot go back to 62.
inline uint8_t modelIdOf(uint8_t stored) { return stored <= MODEL_ID_MAX ? stored : 0; } // (a record that says 63: none - number 0)
// The number the module says in its "Model Match" setting's unit, " (ID: 5)" - ID_NONE: not read, not read whole, or not that form.
ELRS_COLD(idSaid) inline uint8_t idSaid(const Setting &match)
{
    if (!match.known || match.cut) return ID_NONE;
    const char *u = match.units;
    while (*u && !(u[0] == 'I' && u[1] == 'D' && u[2] == ':')) ++u;
    if (!*u) return ID_NONE;
    u += 3;
    while (*u == ' ') ++u;
    uint16_t v = 0;
    uint8_t digits = 0;
    while (*u >= '0' && *u <= '9' && digits < 3) { v = (uint16_t)(v * 10 + (*u - '0')); ++u; ++digits; }
    if (!digits || digits > 2 || *u != ')' || v > 63) return ID_NONE;
    return (uint8_t)v;
}
constexpr uint32_t ID_SETTLE_MS = 500; // the module's moment behind the last id before its list is read (it changes set, and writes its list's values, within a few ms)
inline bool idQuiet(uint8_t idStep, uint8_t left, uint32_t sinceIdMs) { return idStep == 2 && left == 0 && sinceIdMs >= ID_SETTLE_MS; }
// THE SWITCH MODE'S WORD, WITH ITS NUMBER: channel5Said of a reading that said the link's number; of any other reading, nothing new.
ELRS_COLD(channel5Word) inline uint8_t channel5Word(const Setting &sw, uint8_t was, uint8_t idRead, uint8_t linkId)
{
    return (idRead != ID_NONE && idRead == linkId) ? channel5Said(sw, was) : was;
}

// ---- AMS FOR ELRS MODELS, STAGE 1 (24 Nov 2026 - elrs_tx23/AMS_ELRS_DESIGN.md; THE DECISIONS ONLY: nothing here touches the transmitter) --
// Malcolm: "make a start on implementing automatic model selection which includes ELRS models". An ELRS receiver says nothing of
// itself on the link - but IT CAN BE ASKED: every receiver has an information parameter "Model Id" (rx_devLUA.cpp luaModelNumber):
// the number it obeys, as text, or "Off" - and it answers a request for its parameters WHETHER OR NOT THE MODEL MATCHES
// (rx_main.cpp MspReceiveComplete: only what goes on to the flight controller waits for the match).
// SO: when x21 says "the receiver obeys another number", the receiver is asked which, and the ONE other memory set to ELRS with
// that number is loaded - once. Nothing is tried: while it is asked, the loaded memory stays in the board and the module on its
// number, under which this receiver takes nothing.
// (The first build of this TRIED the other memories' numbers in turn, and was withdrawn the same evening - REVIEW_AMS_2.md, F1 and
// F2: a link that can say whether a receiver matches is a link that gives a matching receiver its sticks. A receiver whose Model
// Match is off matches every set that is off; and a candidate was flown for as long as it took to see the safety go off.)
constexpr uint8_t RX_ID_OFF = 254;         // the receiver's "Model Id" says "Off": it obeys every module whose Model Match is off - it has no number
constexpr uint32_t RX_ANSWER_MS = 2500;    // a request for one of the receiver's parameters not answered within this: asked again (it goes up
constexpr uint8_t RX_TRIES = 3;            // over the air in pieces and its answer comes down among the telemetry; an asking again is one more frame
                                           // in the module's queue - not hurried) - so many times in all, for each piece
constexpr uint8_t RX_PINGS = 3;            // "who is there?" so many times for the receiver's count of parameters, PING_EVERY_MS apart
constexpr uint32_t AMS_ASK_MS = 40000;     // the whole asking not over within this: ended, nothing loaded
constexpr uint32_t AMS_AGAIN_MS = 10000;   // no model for this long: the next one that is mismatched is asked again
// THE RECEIVER'S WORD: its parameter "Model Id" - 0 to 63 (the number it obeys), RX_ID_OFF ("Off"), or ID_NONE: this is not that
// parameter, or it is not read whole, or it says neither. (63 is a number to it; no memory of ours has it: modelIdOf.)
ELRS_COLD(rxModelId) inline uint8_t rxModelId(const Param &q)
{
    if (q.kind != P_INFO || q.cut || strcmp(q.name, "Model Id")) return ID_NONE;
    if (!strcmp(q.text, "Off")) return RX_ID_OFF;
    uint16_t v = 0;
    uint8_t digits = 0;
    const char *c = q.text;
    while (*c >= '0' && *c <= '9' && digits < 4) { v = (uint16_t)(v * 10 + (*c - '0')); ++c; ++digits; }
    if (!digits || digits > 3 || *c || v > 63) return ID_NONE;
    return (uint8_t)v;
}
// WHICH MEMORY HAS THAT NUMBER: isElrs[m], number[m] (the record's own byte) for the memories first..last. The one OTHER memory set
// to ELRS whose number (modelIdOf) is `wanted` - 0: none has it, or more than one (`howMany` says how many: two memories with one
// number cannot be told apart, and neither is loaded). The loaded memory is never the answer.
inline uint8_t amsMemoryFor(const bool *isElrs, const uint8_t *number, uint8_t first, uint8_t last, uint8_t loaded, uint8_t wanted, uint8_t *howMany = nullptr)
{
    uint8_t n = 0, which = 0;
    if (wanted <= MODEL_ID_MAX)
        for (uint16_t m = first; m <= last; ++m)
            if (m != loaded && isElrs[m] && number[m] <= MODEL_ID_MAX && number[m] == wanted)
            {   // (a record that says more than MODEL_ID_MAX is number 0 to the link - modelIdOf - but nobody chose 0 for it: never the answer)
                if (!n) which = (uint8_t)m;
                if (n < 255) ++n;
            }
    if (howMany) *howMany = n;
    return n == 1 ? which : 0;
}

// ---- THE DONGLE'S OWN WORD (x20, 21 Nov 2026): the head of the receiver firmware's /api/state.json, as the screen hands it on (cut at 1500
// bytes): {"info":{"fw_version":"RXV2-0.9.926-...","build_date":"...","name":"Bthundr 1", ... ,"mac":"AA:BB:CC:DD:EE:FF", ...
// jsonText: the text behind the FIRST "key":" - up to its closing quote (a backslash takes the next character with it), cut to the
// room; false: no such key, or its value does not end within the body. Only printable characters are taken (the name goes to the screen).
ELRS_COLD(jsonText) inline bool jsonText(const char *body, const char *key, char *dst, uint8_t room)
{
    if (room) dst[0] = 0;
    if (!body || !key || room < 2) return false;
    const size_t kl = strlen(key);
    for (const char *p = body; *p; ++p)
    {
        if (*p != '"' || strncmp(p + 1, key, kl) != 0 || p[1 + kl] != '"') continue;
        const char *q = p + 2 + kl;
        while (*q == ' ') ++q;
        if (*q != ':') continue;
        ++q;
        while (*q == ' ') ++q;
        if (*q != '"') return false;
        ++q;
        uint8_t w = 0;
        for (; *q && *q != '"'; ++q)
        {
            if (*q == '\\' && q[1]) ++q;
            if (w + 1 < room && *q >= 0x20 && *q < 0x7F && *q != '"') dst[w++] = *q;
        }
        dst[w] = 0;
        return *q == '"';
    }
    return false;
}
// "AA:BB:CC:DD:EE:FF" (or the twelve digits alone) -> six bytes. False: not twelve hex digits, or all of them 0.
ELRS_COLD(macFromText) inline bool macFromText(const char *t, uint8_t mac[6])
{
    uint8_t n = 0, any = 0;
    for (; *t && n < 12; ++t)
    {
        uint8_t v;
        if (*t >= '0' && *t <= '9') v = (uint8_t)(*t - '0');
        else if (*t >= 'a' && *t <= 'f') v = (uint8_t)(*t - 'a' + 10);
        else if (*t >= 'A' && *t <= 'F') v = (uint8_t)(*t - 'A' + 10);
        else if (*t == ':' && n && (n % 2) == 0) continue;
        else return false;
        mac[n / 2] = (uint8_t)((n % 2) ? (mac[n / 2] | v) : (v << 4));
        any |= v;
        ++n;
    }
    return n == 12 && !*t && any != 0;
}

// What the module tells us. Each part has the millis() it last came (0 = never).
struct Telemetry
{
    // link statistics (0x14): the receiver's view of us (up) and ours of it (down)
    int16_t upRssi1 = 0, upRssi2 = 0;   // dBm (negative)
    uint8_t upLq = 0;                   // % of packets the receiver got
    int8_t upSnr = 0;
    uint8_t antenna = 0, rfMode = 0, txPower = 0;   // txPower: CRSF's enum (0 0 mW, 1 10, 2 25, 3 100, 4 500, 5 1000, 6 2000, 7 250, 8 50 mW)
    int16_t downRssi = 0;
    uint8_t downLq = 0;
    int8_t downSnr = 0;
    uint16_t nLink = 0;                 // (x24) how many link-statistics frames have been read (it wraps: only "another has come" is asked of it)
    uint32_t linkMs = 0;
    uint16_t nStats = 0;                // (16 Dec 2026) ... and how many of any kind, a quality of 0 too: the module's radio runs
    uint8_t wifiWatch = 0, wifiSaid = 255; // (... the number of "Enable WiFi" while an answer to it is awaited, and the step it said)
    // the model's battery (0x08), from the flight controller or the receiver
    uint16_t battDeciVolts = 0, battDeciAmps = 0;
    uint32_t battMah = 0;
    uint8_t battPct = 0;
    uint32_t battMs = 0;
    // head speed (0x0C, the first value; Rotorflight's is already the head's) and the first temperature (0x0D)
    int32_t rpm = 0;
    uint32_t rpmMs = 0;
    int16_t tempDeciC = 0;
    uint32_t tempMs = 0;
    // attitude (0x1E, CRSF's units) and the flight mode (0x21)
    int16_t pitch = 0, roll = 0, yaw = 0;
    char flightMode[16] = {0};
    // the module's timing (0x3A / 0x10), tenths of a microsecond
    int32_t intervalTenthsUs = 0, offsetTenthsUs = 0;
    uint32_t timingMs = 0;
    uint32_t timingFrames = 0;   // how many have come: 5 a second when our frames are in step, one more for every packet it had to send without us
    // counts
    uint32_t framesOk = 0, badCrc = 0, badLength = 0, unknownType = 0;
    uint32_t ownEcho = 0;   // our own frames heard on the one wire (see Parser): never counted as the module's
    // ---- PHASE 2, STEP 2: the model's telemetry in ONE set of units, whichever frame brought it (the standard frames
    // above, or Rotorflight's own 0x88), and which of them have come since loop() last took them (the F_ bits)
    uint32_t fresh = 0;
    uint16_t voltsCenti = 0, ampsCenti = 0;   // the flight pack: hundredths of a volt, hundredths of an amp
    uint32_t mah = 0;                         // milliamp-hours used
    uint8_t pct = 0, cells = 0;
    int32_t headRpm = 0, tailRpm = 0;
    int16_t escTempDeciC = 0, mcuTempDeciC = 0;   // tenths of a degree
    // who is there (0x29, the answers to our "who is there?")
    char fcName[24] = {0}, rxName[24] = {0}, moduleName[24] = {0};
    bool rotorflight = false;                 // the flight controller is Rotorflight: it said so by name, or sent its own 0x88 frames
    uint8_t rfMajor = 0, rfMinor = 0;         // its version as it said it ("Rotorflight 4.6.0": 4 and 6); 0 = not said
    // Rotorflight's own telemetry
    uint8_t govState = 255, armFlags = 255, pidProfile = 0, ratesProfile = 0;   // (255 = never said)
    uint32_t armDisable = 0;
    uint32_t customFrames = 0, customSensors = 0, customUnknown = 0;   // frames, values read, frames cut short by an id not in its table
    // how many of each kind have come (the log says, so the bench can see what a flight controller really sends)
    uint32_t nBattery = 0, nRpm = 0, nTemp = 0, nMode = 0, nAttitude = 0, nInfo = 0;
    // the module's own settings: how many it says it has (its answer to "who is there?"), and the reading of them
    uint8_t moduleParams = 0;
    uint32_t nModuleInfo = 0;
    ParamReader params;
    // (AMS for ELRS models) THE RECEIVER's own parameters: how many it says it has (its answer to "who is there?"), and the reading of them - asked
    // for only to find its "Model Id" (rxModelId)
    uint8_t rxParams = 0;
    uint32_t nRxInfo = 0;
    ParamReader rx;
    // (x21) the module's own state as it last said it (T_ELRS_STATUS): its flags, when, and how many such answers have come
    uint8_t statusFlags = 0;
    // (stage 2.0w, the review's S1) ... and ITS COUNT OF OUR FRAMES, bad and good, IN ITS HANDSET WATCHDOG'S LAST WINDOW: latched at every look of
    // that watchdog (CRSFHandset.cpp UARTwdt: GoodPktsCountResult, BadPktsCountResult; lua.cpp sendELRSstatus: [bad, one byte][good, two bytes]).
    // A look once a second while it has a handset; every quarter second while it has none - so the count says what its watchdog last SAW.
    uint8_t statusBad = 0;
    uint16_t statusGood = 0;
    uint32_t statusMs = 0, nStatus = 0;
};
constexpr uint32_t F_VOLTS = 1, F_AMPS = 2, F_MAH = 4, F_RPM = 8, F_ESC_TEMP = 16, F_KIND = 32;   // Telemetry::fresh

// A link-statistics RSSI byte as dBm. CRSF's own word is "dBm times -1" (45 = -45 dBm), but ExpressLRS sends the dBm
// itself as a signed byte (-50 dBm = 206: seen on the yellow transmitter's first link, 12 Nov 2026, which this code then
// logged as "-206 dBm"; its tx_main.cpp LinkStatsFromOta says "OpenTX's value is signed"). Read either way round: no
// radio hears +128 dBm, so a byte over 127 can only be the signed form.
inline int16_t rssiDbm(uint8_t b) { return (b > 127) ? (int16_t)((int16_t)b - 256) : (int16_t)(-(int16_t)b); }
inline int32_t be32(const uint8_t *p) { return (int32_t)(((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]); }
inline uint16_t be16(const uint8_t *p) { return (uint16_t)(((uint16_t)p[0] << 8) | p[1]); }
inline int32_t s24(const uint8_t *p)
{
    int32_t r = ((int32_t)p[0] << 16) | ((int32_t)p[1] << 8) | p[2];
    if (r & 0x800000) r |= ~0xFFFFFF;
    return r;
}

// ---- ROTORFLIGHT'S OWN TELEMETRY (frame 0x88, when its "ELRS custom telemetry" is on): [destination][origin][frame
// number], then one value after another, each [its id, 2 bytes][the value]. The values have no length of their own, so a
// frame can be read only with Rotorflight's table of them - copied here from the firmware that sends it (rotorflight-
// firmware 4.6.0 = Rotorflight 2.3, src/main/telemetry/crsf.c, crsfCustomTelemetrySensors; dev/test_elrs holds the same
// table as that file has it, and tries every entry). How many bytes follow the id; -1 = an id not in the table (a newer
// Rotorflight's): the rest of that frame cannot be read, and is left.
ELRS_COLD(customWidth) inline int customWidth(uint16_t id, const uint8_t *d, uint8_t left)
{
    switch (id)
    {
    case 0x1000: return 0;                                              // nothing
    case 0x1001: return 2;                                              // heartbeat
    case 0x1011: case 0x1012: case 0x1013: return 2;                    // battery volts, amps, mAh
    case 0x1014: return 1;                                              // battery charge, %
    case 0x1020: case 0x1021: return 1;                                 // cell count, a cell's volts
    case 0x102F: return (left && d[0] <= 16) ? 1 + d[0] : -1;           // every cell: a count, then one byte each
    case 0x1030: return 6;                                              // the four controls, packed
    case 0x1031: case 0x1032: case 0x1033: case 0x1034: return 2;       // pitch, roll, yaw, collective
    case 0x1035: return 1;                                              // throttle
    case 0x1041: case 0x1042: case 0x1043: return 2;                    // ESC 1: volts, amps, mAh
    case 0x1044: return 3;                                              // ... its eRPM
    case 0x1045: case 0x1046: return 2;                                 // ... power, throttle
    case 0x1047: case 0x1048: return 1;                                 // ... its two temperatures
    case 0x1049: case 0x104A: return 2;                                 // ... its BEC's volts and amps
    case 0x104E: return 4;                                              // ... status
    case 0x104F: return 1;                                              // ... model
    case 0x1051: case 0x1052: case 0x1053: return 2;                    // ESC 2
    case 0x1054: return 3;
    case 0x1057: case 0x105F: return 1;
    case 0x1080: case 0x1081: case 0x1082: case 0x1083: return 2;       // ESC, BEC, bus, processor volts
    case 0x1090: case 0x1091: case 0x1092: case 0x1093: return 2;       // ... and amps
    case 0x10A0: case 0x10A1: case 0x10A3: return 1;                    // ESC, BEC, processor temperature
    case 0x10B1: return 2;                                              // heading
    case 0x10B2: return 3;                                              // altitude
    case 0x10B3: return 2;                                              // climb
    case 0x10C0: case 0x10C1: return 2;                                 // head speed, tail speed
    case 0x1100: return 6;                                              // attitude, all three
    case 0x1101: case 0x1102: case 0x1103: return 2;
    case 0x1110: return 6;                                              // acceleration, all three
    case 0x1111: case 0x1112: case 0x1113: return 2;
    case 0x1121: case 0x1122: case 0x1123: case 0x1124: return 1;       // GPS: satellites, the three DOPs
    case 0x1125: return 8;                                              // ... where
    case 0x1126: case 0x1127: case 0x1128: case 0x1129: case 0x112A: return 2;
    case 0x1141: case 0x1142: case 0x1143: return 1;                    // the three loads
    case 0x1200: return 1;                                              // model id
    case 0x1201: return 2;                                              // flight mode
    case 0x1202: return 1;                                              // arming flags
    case 0x1203: return 4;                                              // why it will not arm
    case 0x1204: case 0x1205: return 1;                                 // rescue state, governor state
    case 0x1211: case 0x1212: case 0x1213: case 0x1214: return 1;       // PID, rates, LED, battery profile
    case 0x1220: return 6;                                              // the adjustment in hand
    default: return (id >= 0xDB00 && id <= 0xDB07) ? 4 : -1;            // its eight debug values
    }
}
// One of its values, into the common set (d = the bytes after the id; their number is customWidth's).
ELRS_COLD(customTake) inline void customTake(uint16_t id, const uint8_t *d, Telemetry &t, uint32_t nowMs)
{
    switch (id)
    {
    case 0x1011: t.voltsCenti = be16(d); t.fresh |= F_VOLTS; t.battMs = nowMs ? nowMs : 1; break;   // Rotorflight's own unit: 0.01 V
    case 0x1012: t.ampsCenti = be16(d); t.fresh |= F_AMPS; break;                                     // 0.01 A
    case 0x1013: t.mah = be16(d); t.fresh |= F_MAH; break;
    case 0x1014: t.pct = d[0]; break;
    case 0x1020: t.cells = d[0]; break;
    case 0x1047:                                                                                      // (ESC 1's own, where the combined one is not asked for)
    case 0x10A0: t.escTempDeciC = (int16_t)(d[0] * 10); t.fresh |= F_ESC_TEMP; t.tempMs = nowMs ? nowMs : 1; break;   // whole degrees
    case 0x10A3: t.mcuTempDeciC = (int16_t)(d[0] * 10); break;
    case 0x10C0: t.headRpm = be16(d); t.rpm = t.headRpm; t.fresh |= F_RPM; t.rpmMs = nowMs ? nowMs : 1; break;
    case 0x10C1: t.tailRpm = be16(d); break;
    case 0x1202: t.armFlags = d[0]; break;
    case 0x1203: t.armDisable = (uint32_t)be32(d); break;
    case 0x1205: t.govState = d[0]; break;
    case 0x1211: t.pidProfile = d[0]; break;
    case 0x1212: t.ratesProfile = d[0]; break;
    default: break;                                                                                   // read past, not used
    }
}
// A name out of a frame: what can be printed, up to its 0, the frame's end, or the room.
ELRS_COLD(takeName) inline void takeName(const uint8_t *p, uint8_t n, char *dst, uint8_t room)
{
    uint8_t k = 0;
    while (k < n && k + 1 < room && p[k]) { dst[k] = (p[k] >= 0x20 && p[k] <= 0x7E) ? (char)p[k] : '?'; ++k; }
    dst[k] = 0;
}
// "Rotorflight 4.6.0": is it, and its first two numbers (0 0 where it gives none).
ELRS_COLD(rotorflightName) inline bool rotorflightName(const char *s, uint8_t &major, uint8_t &minor)
{
    major = minor = 0;
    if (strncmp(s, "Rotorflight", 11) != 0) return false;
    const char *q = s + 11;
    while (*q == ' ') ++q;
    unsigned a = 0, b = 0;
    bool any = false;
    while (*q >= '0' && *q <= '9' && a < 100) { a = a * 10 + (unsigned)(*q - '0'); ++q; any = true; }
    if (!any || *q != '.') return true;
    ++q;
    any = false;
    while (*q >= '0' && *q <= '9' && b < 100) { b = b * 10 + (unsigned)(*q - '0'); ++q; any = true; }
    if (any && a < 100 && b < 100) { major = (uint8_t)a; minor = (uint8_t)b; }
    return true;
}

// One whole, checked frame: type and payload (n = the payload's length).
inline void decode(uint8_t type, const uint8_t *p, uint8_t n, Telemetry &t, uint32_t nowMs)
{
    switch (type)
    {
    case T_LINK_STATS:
        if (n < 10) return;
        ++t.nStats;
        t.upRssi1 = rssiDbm(p[0]);
        t.upRssi2 = rssiDbm(p[1]);
        t.upLq = p[2];
        t.upSnr = (int8_t)p[3];
        t.antenna = p[4];
        t.rfMode = p[5];
        t.txPower = p[6];
        t.downRssi = rssiDbm(p[7]);
        t.downLq = p[8];
        t.downSnr = (int8_t)p[9];
        // (11 Dec 2026, ExpressLRS 4.x - Red's bench with the module on 4.1.0: "Model connected" with no model.) A FRAME WHOSE UPLINK QUALITY IS 0
        // IS NOT THE MODEL HEARD. 3.x sent this frame only while its receiver was connected (tx_main.cpp: connectionState == connected), so that
        // it came at all was the proof; 4.x sends it ALWAYS (checkSendLinkStatsToHandset), with a quality of 0 while no receiver is connected -
        // and "heard" (linkHeard), the count the absence's allowance asks (nLink) and the scan of an old line (StatsScan) took each for the model:
        // connected with no model, and a model lost in the air never called silent. Its figures are still taken (the page's quality is 0).
        // (4.1 also goes on sending the LAST figures for up to 3 s behind a loss before the 0: that much later is it known here.)
        if (p[2] == 0)
            break;
        ++t.nLink;
        t.linkMs = nowMs ? nowMs : 1;
        break;
    case T_BATTERY:
        if (n < 8) return;
        t.battDeciVolts = be16(p);
        t.battDeciAmps = be16(p + 2);
        t.battMah = ((uint32_t)p[4] << 16) | ((uint32_t)p[5] << 8) | p[6];
        t.battPct = p[7];
        t.battMs = nowMs ? nowMs : 1;
        t.voltsCenti = (uint16_t)(t.battDeciVolts > 6553 ? 65530 : t.battDeciVolts * 10);   // (the frame's unit is 0.1 V and 0.1 A)
        t.ampsCenti = (uint16_t)(t.battDeciAmps > 6553 ? 65530 : t.battDeciAmps * 10);
        t.mah = t.battMah;
        t.pct = t.battPct;
        t.fresh |= F_VOLTS | F_AMPS | F_MAH;
        ++t.nBattery;
        break;
    case T_RPM: // [source][int24 BE] x N: the first is the head's (Rotorflight sends the head's, then the tail's)
        if (n < 4) return;
        t.rpm = t.headRpm = s24(p + 1);
        if (n >= 7) t.tailRpm = s24(p + 4);
        t.rpmMs = nowMs ? nowMs : 1;
        t.fresh |= F_RPM;
        ++t.nRpm;
        break;
    case T_TEMP: // [source][int16 BE, tenths of a degree] x N. One value is "the" temperature; two are Rotorflight's: its
                 // processor's, then the speed controller's (crsfFrameTemp in its crsf.c)
        if (n < 3) return;
        t.tempDeciC = (int16_t)be16(p + 1);
        if (n >= 5) { t.mcuTempDeciC = t.tempDeciC; t.escTempDeciC = (int16_t)be16(p + 3); }
        else t.escTempDeciC = t.tempDeciC;
        t.tempMs = nowMs ? nowMs : 1;
        t.fresh |= F_ESC_TEMP;
        ++t.nTemp;
        break;
    case T_ATTITUDE:
        if (n < 6) return;
        t.pitch = (int16_t)be16(p);
        t.roll = (int16_t)be16(p + 2);
        t.yaw = (int16_t)be16(p + 4);
        ++t.nAttitude;
        break;
    case T_FLIGHT_MODE:
    {
        uint8_t k = 0;
        while (k < n && k < sizeof(t.flightMode) - 1 && p[k]) { t.flightMode[k] = (p[k] >= 0x20 && p[k] <= 0x7E) ? (char)p[k] : '?'; ++k; }
        t.flightMode[k] = 0;
        ++t.nMode;
        break;
    }
    case T_CUSTOM: // Rotorflight's own telemetry (see customWidth above)
    {
        if (n < 3 || p[1] != ADDR_FC) return;
        ++t.customFrames;
        uint8_t k = 3;
        while (k + 2 <= n)
        {
            const uint16_t id = be16(p + k);
            k = (uint8_t)(k + 2);
            const int w = customWidth(id, p + k, (uint8_t)(n - k));
            if (w < 0 || k + w > n) { ++t.customUnknown; break; }   // (what came before it in the frame has been taken)
            customTake(id, p + k, t, nowMs);
            k = (uint8_t)(k + w);
            ++t.customSensors;
            if (!t.rotorflight) { t.rotorflight = true; t.fresh |= F_KIND; }   // only Rotorflight sends these
        }
        break;
    }
    case T_DEVICE_INFO: // the answer to "who is there?": [destination][origin][its name, ended by 0][...]
    {
        if (n < 3) return;
        char *dst = p[1] == ADDR_FC ? t.fcName : p[1] == ADDR_RX ? t.rxName : p[1] == ADDR_MODULE ? t.moduleName : nullptr;
        if (!dst) return;
        takeName(p + 2, (uint8_t)(n - 2), dst, sizeof(t.fcName));
        ++t.nInfo;
        if (p[1] == ADDR_MODULE || p[1] == ADDR_RX)
        {   // after its name's 0: a serial number, its hardware's and its software's versions (4 bytes each), HOW MANY SETTINGS IT HAS, their protocol's version
            uint8_t z = 2;
            while (z < n && p[z]) ++z;
            if (p[1] == ADDR_MODULE)
            {
                if ((uint16_t)z + 14 <= n) t.moduleParams = p[z + 13];
                ++t.nModuleInfo;
            }
            else
            {   // (AMS: the receiver's, the same form - rx_devLUA.cpp sendLuaDevicePacket)
                if ((uint16_t)z + 14 <= n) t.rxParams = p[z + 13];
                ++t.nRxInfo;
            }
        }
        if (p[1] == ADDR_FC)
        {
            uint8_t a, b;
            if (rotorflightName(dst, a, b)) { t.rotorflight = true; t.rfMajor = a; t.rfMinor = b; t.fresh |= F_KIND; }
        }
        break;
    }
    case T_PARAM_ENTRY: // a piece of one of the module's own settings: [destination][origin][number][chunks still to come][data ...]
        if (n < 4) return;
        if (p[1] == ADDR_MODULE && t.wifiWatch && p[2] == t.wifiWatch)
        {
            const uint8_t step = commandSaid(p + 2, (uint8_t)(n - 2));
            if (step != CMD_UNSAID) t.wifiSaid = step;
        }
        if (p[1] == ADDR_MODULE) t.params.chunkIn(p + 2, (uint8_t)(n - 2));
        else if (p[1] == ADDR_RX) t.rx.chunkIn(p + 2, (uint8_t)(n - 2));   // (AMS: a piece of one of THE RECEIVER's - it takes only the piece it awaits; a flight controller's are not asked for)
        break;
    case T_ELRS_STATUS: // (x21) the module's own state: [destination][origin][bad][good, two bytes][flags][a word ...]
        if (n < 6 || p[1] != ADDR_MODULE) return;
        t.statusFlags = p[5];
        t.statusBad = p[2];
        t.statusGood = (uint16_t)(((uint16_t)p[3] << 8) | p[4]);
        t.statusMs = nowMs ? nowMs : 1;
        ++t.nStatus;
        break;
    case T_HANDSET: // an extended frame: [destination][origin][subcommand][...]
        if (n < 11 || p[2] != SUB_TIMING) return;
        t.intervalTenthsUs = be32(p + 3);
        t.offsetTenthsUs = be32(p + 7);
        t.timingMs = nowMs ? nowMs : 1;
        ++t.timingFrames;
        break;
    default:
        ++t.unknownType;   // fine: the router passes on whatever the receiver sends
        break;
    }
}

// Assembles frames from the bytes as they come. Anything that is not a frame is skipped, a byte at a time.
struct Parser
{
    uint8_t buf[MAX_FRAME];
    uint8_t len = 0;
    // One byte. True when it completed a good frame FROM THE MODULE (decoded into t).
    bool feed(uint8_t b, Telemetry &t, uint32_t nowMs)
    {
        if (len == 0)
        {
            if (b == SYNC_BYTE || b == ADDR_HANDSET || b == ADDR_MODULE || b == 0xEC)
                buf[len++] = b;
            return false;
        }
        if (len == 1)
        {
            if (b < 2 || b > MAX_FRAME - 2)
            {   // not a length. If it is itself a start (200, 234, 236, 238 are all too long to be one), the frame it begins is not lost with it
                ++t.badLength;
                len = 0;
                if (b == SYNC_BYTE || b == ADDR_HANDSET || b == ADDR_MODULE || b == 0xEC)
                    buf[len++] = b;
                return false;
            }
            buf[len++] = b;
            return false;
        }
        buf[len++] = b;
        const uint8_t total = (uint8_t)(buf[1] + 2);
        if (len < total) return false;
        len = 0;
        if (crc8(&buf[2], (uint8_t)(total - 3)) != buf[total - 1]) { ++t.badCrc; return false; }
        // A good frame that starts with the MODULE'S address is one of OURS, heard back on the one wire (whether a
        // Teensy 4.1 hears its own half-duplex bytes is for the bench to say). The module's own frames start with 0xC8 or
        // our address. Counted apart and not read, so "frames back" in the log can only mean the module answered.
        if (buf[0] == ADDR_MODULE) { ++t.ownEcho; return false; }
        ++t.framesOk;
        decode(buf[2], &buf[3], (uint8_t)(total - 4), t, nowMs);
        return true;
    }
};

// ---- PHASE 2, STEP 1: THE FRAMES FROM A TIMER, IN STEP WITH THE MODULE, AND NEVER STALE --------------------------------
// (12 Nov 2026, the evening of the first link.) Phase 1 sent a frame from loop() whenever one was due. loop() is paced by
// the LDRC radio (about 4.5 ms a pass with no model), so the yellow transmitter sent 222 frames a second. The module
// sends 250 packets a second whatever we do: 28 a second went out with the channels of the packet before, and for each
// of those it sent a "you are late" timing frame at once - 138 timing frames in 5 s where 25 are due (dev/test_elrs
// gets that very figure out of a model of the module's code, which is how the model is known to be right).
//
// THE MODULE'S TIMING FRAME, exactly (ExpressLRS 3.6.4, CRSFHandset.cpp, JustSentRFpacket and sendSyncPacketToTX): at
// each radio packet it takes delta = now - when our last frame came. If delta is under its interval it averages delta
// over the packets of 20 ms; if not ("missing/late packet") it says -(delta % interval) at once. What it sends is that,
// less 100 us, in tenths of a microsecond: PLUS = our frame came that much earlier than it needs (it wants it 100 us
// before the packet), MINUS = that much late. The handset's part (EdgeTX, ModuleSyncStatus): make ONE period that much
// longer (or shorter), then go on at the module's interval. Pacer does that, with three cautions of its own:
//  - A period is never shortened by more than an eighth at a time: the module answers on the same wire after every
//    frame of ours (up to 64 bytes, 1.6 ms), and a frame sent much too soon would talk over it. A large "sooner" is
//    spread over the following periods. "Later" is given at once (it is never more than one interval).
//  - After a correction no other is taken until the module's average has forgotten the old timing (settleMs): two
//    timing frames measured before the first correction showed would otherwise both be acted on.
//  - Under DEAD_US nothing is done: its figure is an average of a few packets, and that close is as good as it gets.
//
// NEVER STALE (sticksFresh): the timer sends only a FINISHED copy of the channels, made by loop() at the end of its
// pass - never the transmitter's own send buffer, which loop() fills in stages (the mixes, then the buddy, then the
// safety switch that puts the throttle low: a timer reading it mid-pass could send the throttle the safety switch was
// about to cancel). And if loop() has made no copy for STICKS_STALE_MS (it is in another mode, or stuck), the timer
// sends NOTHING: the module then drops the link and the receiver's failsafe acts, which is right - a transmitter that
// goes on sending the last sticks it knew is the worst kind of failure.
constexpr int32_t DEAD_US = 10;
constexpr uint32_t STICKS_STALE_MS = 100;
inline bool sticksFresh(uint32_t lastCopyMs, uint32_t nowMs) { return lastCopyMs != 0 && (uint32_t)(nowMs - lastCopyMs) < STICKS_STALE_MS; }
// How long the module's word is left alone after a correction: the two periods the timer needs to take it up, the
// eight a large "sooner" may be spread over, and the 20 ms of the module's average.
inline uint32_t settleMs(uint32_t intervalUs) { return 20 + (10 * intervalUs + 999) / 1000; }

struct Pacer
{
    uint32_t intervalUs = DEFAULT_PERIOD_US; // the module's packet interval as it last said (4 ms until it has)
    int32_t lagUs = 0;                       // still to be put into (+) or taken out of (-) the periods to come
    uint32_t usedTimingFrames = 0;           // Telemetry::timingFrames when we last looked: each timing frame is used once
    uint32_t settleUntilMs = 0;              // no new correction before this
    bool settling = false;
    uint32_t corrections = 0;                // how many timing frames were acted on (for the log)

    // loop()'s part, whenever a timing frame may have come (on the Teensy: with interrupts off, the timer shares this).
    // True when a new one was acted on.
    bool onTiming(const Telemetry &t, uint32_t nowMs)
    {
        if (t.timingFrames == usedTimingFrames) return false;
        usedTimingFrames = t.timingFrames;
        if (t.intervalTenthsUs < 10000 || t.intervalTenthsUs > 200000) return false; // 1 to 20 ms, whatever a frame might say
        const uint32_t iv = (uint32_t)(t.intervalTenthsUs / 10);
        if (iv != intervalUs)
        {   // a new packet rate: its interval from now, and its offset only once it has measured us at it
            intervalUs = iv;
            lagUs = 0;
            settling = true;
            settleUntilMs = nowMs + settleMs(iv);
            return true;
        }
        if (settling)
        {
            if ((int32_t)(nowMs - settleUntilMs) < 0) return false; // measured before our last correction had shown
            settling = false;
        }
        int32_t off = t.offsetTenthsUs / 10;
        const int32_t lim = (int32_t)intervalUs;
        if (off > lim) off = lim;
        if (off < -lim) off = -lim;
        if (off > -DEAD_US && off < DEAD_US) return false; // close enough
        lagUs = off;
        settling = true;
        settleUntilMs = nowMs + settleMs(intervalUs);
        ++corrections;
        return true;
    }
    // The timer's part, once per frame: the period to load for the one after next.
    uint32_t nextPeriodUs()
    {
        int32_t step = lagUs;
        const int32_t most = (int32_t)(intervalUs / 8);
        if (step < -most) step = -most;
        lagUs -= step;
        return (uint32_t)((int32_t)intervalUs + step);
    }
};

// THE MODULE'S POWER SWITCH (12 Nov 2026: Malcolm builds it for the bench tests, then it goes on the revised board).
// Teensy pin 10 (the BUDDY header's outer pins) -> 10k -> a BC547B's base (4.7k and 100 nF from base to ground); its
// collector -> 47k -> the gate of an AO3401A (P-channel MOSFET) in the battery line to the module, with 100k and 1 uF from
// gate to source (the soft start) and 4.7k from the switched side to ground. HIGH = on. Low, or a pin nobody drives (the
// Teensy starting up; a release, which never touches pin 10) = off: the 14.7k to ground beats the pin's keeper. By
// simulation the module's supply is up about 11 ms after the pin rises (0.6 to 1.5 A at most, where a bare switch would
// take 10 to 19 A) and gone about 0.13 s after it falls. The serial line is left alone until the module has had power
// for POWER_SETTLE_MS: an unpowered module must not be fed through its signal pin.
constexpr uint8_t POWER_PIN = 10;
constexpr uint32_t POWER_SETTLE_MS = 300;
inline bool lineMayStart(bool powerOn, uint32_t powerOnMs, uint32_t nowMs)
{
    return powerOn && (uint32_t)(nowMs - powerOnMs) >= POWER_SETTLE_MS; // the subtraction is right across millis()'s roll-over
}

// ---- PHASE 2, STEP 2: THE MODEL'S OWN LINK ---------------------------------------------------------------------------
// (13 Nov 2026.) A model set to ELRS on Model options flies on the module alone. What the transmitter then has to know:
//
// IS THE MODEL THERE? The module says so itself: it sends its link statistics (frame 0x14) only while it hears the
// receiver, every 240 ms (ExpressLRS tx_main.cpp: "if ((connectionState == connected) ... tlm_report_interval"). So the
// link is HEARD while a 0x14 is under LINK_LOST_MS old. But hearing is not control: the model's replies are the weaker
// half of an ExpressLRS link, and far out they stop while the sticks still arrive. So, unlike LDRC:
//  - Nothing that is sent ever depends on what is heard. The channel frames go out while loop() runs, heard or not.
//  - Heard for the first time: connected (the green light, "Connected", the log, the boxes) - exactly as an LDRC model.
//  - No longer heard: SILENT - the front page says "No telemetry", the battery warnings stop (their figures are old),
//    and NOTHING ELSE changes: still connected, the motor switch still works (a bail-out must).
//  - Given up ("Disconnected", the red light, the motor switch refused until the model is heard again - LDRC's own rule
//    for a model that is not there) only when silent AND the motor switch is off - and, once the motor switch has been
//    on at all, has been off for MOTOR_OFF_GRACE_MS. On the bench that is at once. In the air it cannot happen with the
//    motor running, nor in the half minute after it is switched off (an autorotation: the switch must still bring the
//    motor back).
//    (TEST 34, 2 Dec 2026 - Malcolm, the bench: "After running the motor, a disconnection is recognised only after quite a long
//    pause and a wah-wah error noise ... if safety is on when disconnecting, we don't need the pause. Let's make it quicker.")
//    ... OR THE GROUND HAS STOOD: with a safety switch defined, the safety on and the motor switch off for GROUND_STOOD_MS without
//    a break (ElrsMayFly false - the transmitter's one rule for "the model cannot be flying"). The half minute is owed only to a
//    model that may be flying. So a pack pulled with the safety on is given up when the silence is noticed, as one whose motor
//    switch was never on - no "No telemetry" first. The ground never connects anything, never ends a model that is heard, and
//    never counts while the motor switch is on. No safety switch: the old rule, exactly (the caller says ground = false).
constexpr uint32_t LINK_LOST_MS = 2000;
// "NO TELEMETRY", SAID AGAIN (16 Nov 2026, the bench: one sound, and nothing more for as long as the model stayed silent): while nothing is
// heard and the MOTOR SWITCH IS ON the warning sounds again this often - the pilot is looking at the model, not at the page. Is it due?
// sinceMs = time since it last sounded.
constexpr uint32_t SILENT_AGAIN_MS = 4000;
inline bool silentSoundDue(bool green, bool silent, bool motorSwitchOn, uint32_t sinceMs) { return green && silent && motorSwitchOn && sinceMs >= SILENT_AGAIN_MS; }
constexpr uint32_t MOTOR_OFF_GRACE_MS = 30000;
inline bool linkHeard(const Telemetry &t, uint32_t nowMs) { return t.linkMs != 0 && (uint32_t)(nowMs - t.linkMs) < LINK_LOST_MS; }
// ---- (TEST 84, 20 Dec 2026 - Red's bench, B220, the module on ExpressLRS 4.1.0: the receiver unplugged with the safety on, and "Connected"
// stood for minutes, the quality frozen at 96; the module's own light pulsed = it knew it had no receiver) OLD FIGURES ARE NOT THE MODEL HEARD.
// The module went on saying its LAST link statistics (a quality above 0) while it called itself not connected. By its source (4.1.0 tx_main.cpp
// checkSendLinkStatsToHandset) it should say a quality of 0 no later than 3 s behind a loss; why it did not is NOT FOUND - so the cure asks nothing
// of the reason. WHAT IS PROVEN FROM THE SOURCE (3.6.4 lua.cpp 291, 4.1.0 TXModuleParameters.cpp 376; tx_main.cpp LinkStatsFromOta, the one
// place that writes the uplink figures): the "connected" bit of the module's state is its connectionState itself, and the four uplink figures
// change only when a packet of the receiver's comes - which makes it "connected" within a pass of its loop. So a module that answers "no
// receiver" time after time while its uplink figures stand still has heard nothing in all that time: the figures are old.
// THE RULE (on the ground only - the module's state is asked nowhere else; with a safety switch in use; of a model that has been CALLED
// connected, and no "mismatch" standing - under a wrong number the bit is known to come and go on a live link, 27 Nov 2026):
//   STALE_LOOKS answers running without the connected bit, the first of them STALE_MS or more before the last (over the 3 s + one report of
//   4.1's own allowance: a sound module has said its 0 by then and nothing is left to do), and not one change of the uplink figures among
//   them. DECIDED AT AN ANSWER, never between two: with one asking a second that is five answers over four seconds - a module that says
//   "connected" in any one of them is believed. (Answers that are lost add nothing: nothing is known then.)
// Then the link statistics are not "heard" (ElrsService) - silent, and by the ground's rule given up. IT ENDS at the first answer WITH the
// bit, at the first change of the uplink figures (a 0 too), when the model may fly (in the air everything is as it was: nothing is asked
// there), and with the line. NOTHING THAT IS SENT DEPENDS ON IT. Never from repetition alone: steady figures under "connected" answers are
// a good link, however long they stand.
constexpr uint8_t STALE_LOOKS = 5;
constexpr uint32_t STALE_MS = 3500;
constexpr uint32_t STALE_NOTE_MS = 20000;   // (the log only: figures that have stood still this long under a model called connected - said, whatever the module answers; TEST 85: and again every so long while they stand)
// (TEST 86, 20 Dec 2026 - Red's bench of TEST 85: no receiver powered, and the module's "connected" bit came back by itself, off and on, its figures still frozen. ONE
// answer with the bit ended "old", the frozen figures were heard again, the word waited in vain: wha-wha, "NOT CALLED CONNECTED", the search.) Figures once called
// old end only by a CHANGED FIGURE - or by this many answers WITH the bit RUNNING (the word's own count): never by one.
constexpr uint8_t STALE_BACK_LOOKS = CLEAN_LOOKS;
constexpr uint8_t STALE_NOTES_MAX = 30;     // (TEST 85, the card: ... but no more than so many lines of one set of figures - ten minutes of them)
inline uint32_t upFigures(const Telemetry &t) { return ((uint32_t)(uint8_t)t.upRssi1 << 24) | ((uint32_t)(uint8_t)t.upRssi2 << 16) | ((uint32_t)t.upLq << 8) | (uint8_t)t.upSnr; }
// (TEST 85, the review's S2: the rule's guards in one place, each tried by the test) MAY FIGURES BEGIN TO BE CALLED OLD? Only of a model that is heard and
// CALLED connected, with a safety switch in use (without one "the ground" is not known), its word not waiting for the module's, and no mismatch standing or
// being counted (those have their own rules, and a module says "no receiver" of a receiver on another number).
inline bool staleMayBegin(bool heard, bool calledConnected, bool safetyInUse, bool wordWaits, bool mismatchHeard, uint8_t mismatchLooks)
{
    return heard && calledConnected && safetyInUse && !wordWaits && !mismatchHeard && mismatchLooks == 0;
}
struct StaleWatch
{
    bool stale = false;      // the figures are old: the link statistics are not the model heard
    uint8_t looks = 0;       // answers running without the connected bit, the figures unchanged
    uint8_t backs = 0;       // (TEST 86) while old: answers running WITH the bit, the figures still unchanged
    uint32_t firstMs = 0;    // when the first of them came
    uint32_t figures = 0;    // the uplink figures as last seen (upFigures) ...
    uint32_t sinceMs = 0;    // ... and since when they stand
    // (TEST 85, the log only) the "stood still" line: when it was last said (or the figures last changed), how many of this set of figures, and what has
    // come SINCE THAT LINE: answers with the connected bit, answers without, askings sent, and the link-statistics count as it was then
    uint32_t noteMs = 0;
    uint8_t notes = 0;
    uint16_t yes = 0, no = 0, asks = 0, statsThen = 0;
    void clear() { stale = false; looks = 0; backs = 0; }
    void counted(uint16_t nStats) { yes = no = asks = 0; statsThen = nStats; }
    void asked() { if (asks < 65535) ++asks; }
    // Once a pass on the ground. mayBegin: a model is called connected and heard, a safety switch in use, no mismatch standing.
    // fresh, flags: an answer on the module's state has come in this pass. +1: the figures are old from now. 0: nothing new.
    // No longer old: -1 by a changed figure, -2 (TEST 86) by STALE_BACK_LOOKS answers with the bit running.
    int look(bool mayBegin, bool fresh, uint8_t flags, uint32_t figuresNow, uint32_t nowMs, uint16_t nStats = 0)
    {
        int r = 0;
        if (figuresNow != figures)
        {   // a packet of the receiver's has come (or the module has said its 0): nothing is old
            figures = figuresNow;
            sinceMs = nowMs;
            looks = 0;
            noteMs = nowMs;
            notes = 0;
            counted(nStats);
            if (stale) { stale = false; r = -1; }
        }
        if (fresh)
        {
            if (flags & STATUS_CONNECTED) { if (yes < 65535) ++yes; }
            else if (no < 65535) ++no;
            if (flags & STATUS_CONNECTED)
            {
                looks = 0;
                if (stale)
                {   // (TEST 86: not by one answer - the bit comes and goes by itself with no receiver there)
                    if (backs < 255) ++backs;
                    if (backs >= STALE_BACK_LOOKS) { stale = false; r = -2; }
                }
            }
            else
            {
                backs = 0;
                if (looks == 0) firstMs = nowMs;
                if (looks < 255) ++looks;
                if (!stale && mayBegin && looks >= STALE_LOOKS && (uint32_t)(nowMs - firstMs) >= STALE_MS)
                {
                    stale = true;
                    return 1;
                }
            }
        }
        if (!stale && !mayBegin)
            looks = 0;
        return r;
    }
    // (the log only) the figures of a model called connected - or figures called old - have stood still STALE_NOTE_MS: true, and (TEST 85) true again
    // every STALE_NOTE_MS while they stand, STALE_NOTES_MAX times at most for one set of figures. Never two closer than STALE_NOTE_MS.
    bool note(bool mayBegin, uint32_t nowMs)
    {
        if ((!mayBegin && !stale) || notes >= STALE_NOTES_MAX || (uint32_t)(nowMs - noteMs) < STALE_NOTE_MS) return false;
        noteMs = nowMs;
        ++notes;
        return true;
    }
};
// ---- (TEST 33, 1 Dec 2026 - Malcolm, 28 Nov 2026, a range test with a small receiver: "333" on the front page with a link quality of 75)
// THE FRONT PAGE'S "PACKETS PER SECOND" FOR AN ELRS MODEL = THE PACKETS ITS RECEIVER GOT, as LDRC's figure is the acknowledgements that
// came. Until this day it was the frames WE sent to the module while a model was heard - so it read the packet rate, 333, whatever the
// link was like. Now: THE MODULE'S PACKET RATE x THE RECEIVER'S OWN COUNT OF ITS LAST 100 PACKETS / 100 (the uplink link quality: byte 2 of
// the link statistics frame, upLq - what the receiver hears of us; the same figure the page's quality bar shows).
//  - THE RATE is the module's own word: the packet interval of its timing frames, five a second, which the timer's frames keep step with
//    (Pacer::intervalUs - so at 100 % the figure is what it always was). It is there on every line within a fifth of a second of the
//    module's first word, in the air too. Before it (and from a module that sends no timing frames): the 4 ms the timer itself begins
//    with, 250 a second. (NOT the "Packet Rate" row of its list: that is known only when the list has been read under proof of the number -
//    not in the air, not behind a restart in flight.)
//  - NOT HEARD = NOTHING: link statistics come only while the module hears the receiver (every 0.24 s). Their last word stands while the
//    model is called heard - LINK_LOST_MS, the driver's one rule for that - and then the figure is 0: what the receiver gets is not known
//    ("No telemetry": it may still hear every packet; nobody can say). The same rule as the quality bar's (ElrsQuality).
//  - To the nearest whole packet: 333 at 75 % is 250.
// Display arithmetic, once a second, where the transmitter makes the figure (main.cpp GetFrameRate): nothing of it in the timer, and
// nothing in the transmitter decides anything by it - the page, the Telemetry page's box, the average of both in the log.
inline uint16_t packetsGot(bool heard, uint8_t upLq, uint32_t intervalUs)
{
    if (!heard || intervalUs == 0) return 0;
    const uint32_t rate = (1000000u + intervalUs / 2) / intervalUs;
    return (uint16_t)((rate * (upLq > 100 ? 100u : (uint32_t)upLq) + 50u) / 100u);
}
// ---- (x24, 26 Nov 2026 - the bench of TEST 27: a receiver unplugged, and the transmitter called it connected for most of a minute)
// OUR OWN ABSENCE'S ALLOWANCE, GIVEN ONCE. When loop() has been away from the module's line over LINE_STALE_MS, what the line holds is
// old and is thrown away - and a model that was heard when loop() left is not called silent for our absence: the line gets its time to
// say, LINK_LOST_MS from our return. That allowance was given AT EVERY RETURN: a loop that was away over a quarter second once in every
// two seconds called a model that had gone "heard" for as long as it went on so - no "No telemetry", no warning with the motor on, no
// "Disconnected". Now: ONCE, AND NOT AGAIN UNTIL THE LINE HAS SAID A LINK-STATISTICS FRAME - one read as it came (Telemetry::nLink), or
// one found in what an absence had left on the line (StatsScan: the old line is thrown away as before, but it is LOOKED THROUGH for that
// one kind of frame first - a model that is there is never called silent because our own passes were too far apart to read it live).
//   green, silent: the link's state as loop() left it; saidSince: no allowance has been given since the line last said such a frame.
inline bool absenceAllowed(bool green, bool silent, bool saidSince) { return green && !silent && saidSince; }
// THE BOUND: a model that has gone is called silent in the service's FIRST PASS at or after this moment - whatever our absences.
//   saidMs: when the line last said a link-statistics frame (read as it came: then; found in an old line: our return from that absence);
//   allowedMs: our return from the ONE absence allowed since (0: none - no absence of ours since it spoke, or the model already silent).
// So, by the clock: no later than 2 x LINK_LOST_MS and ONE absence of ours behind its last frame - and the absence in which that moment falls.
inline uint32_t lostNoticedBy(uint32_t saidMs, uint32_t allowedMs) { return (allowedMs ? allowedMs : saidMs) + LINK_LOST_MS; }
// A LINK-STATISTICS FRAME IN AN OLD LINE: the bytes an absence left, looked through one at a time. True at the byte that ends one: the
// module's own frame, whole - a first byte the reader reads (Parser: not the module's own address, which begins a frame of OURS heard
// back), its length 12, its type, its ten bytes, its CRC. Nothing of it is taken as news (its figures are old): only THAT IT CAME.
constexpr uint8_t LINK_FRAME_LEN = 14;
struct StatsScan
{
    uint8_t w[LINK_FRAME_LEN];
    uint8_t n = 0;
    bool feed(uint8_t b)
    {
        for (uint8_t i = 1; i < LINK_FRAME_LEN; ++i)
            w[i - 1] = w[i];
        w[LINK_FRAME_LEN - 1] = b;
        if (n < LINK_FRAME_LEN)
            ++n;
        return n == LINK_FRAME_LEN && (w[0] == SYNC_BYTE || w[0] == ADDR_HANDSET || w[0] == 0xEC) && w[1] == LINK_FRAME_LEN - 2 && w[2] == T_LINK_STATS && w[5] != 0 && // (11 Dec 2026: an uplink quality of 0 is ExpressLRS 4.x saying NO model - decode, T_LINK_STATS)
               crc8(&w[2], LINK_FRAME_LEN - 3) == w[LINK_FRAME_LEN - 1];
    }
};
struct LinkState
{
    bool green = false;       // connected, as the rest of the transmitter means it
    bool silent = false;      // ... but nothing is heard from the model just now
    bool motorEverOn = false; // the motor switch has been on at some time since this began
    bool motorOff = true;     // ... and is off now, since:
    uint32_t motorOffSinceMs = 0;
    // Once a pass. +1: just connected. -1: just given up. 0: neither. ground: the ground has stood (TEST 34 - false where no safety switch is defined).
    int step(bool heard, bool motorOn, bool ground, uint32_t nowMs)
    {
        if (motorOn) { motorOff = false; motorEverOn = true; }
        else if (!motorOff) { motorOff = true; motorOffSinceMs = nowMs; }
        if (heard)
        {
            silent = false;
            if (green) return 0;
            green = true;
            return 1;
        }
        if (!green) return 0;
        silent = true;
        if (motorOff && (!motorEverOn || ground || (uint32_t)(nowMs - motorOffSinceMs) >= MOTOR_OFF_GRACE_MS))
        {
            green = silent = false;
            return -1;
        }
        return 0;
    }
};
// (TEST 34) WAS THE GROUND THE REASON? For the log's "given up" line: given up in this pass (s as step left it), the motor switch has been on, and its
// half minute had not gone - so it was the ground (with the motor never on the line says "never on"; after the half minute, "off NN s").
inline bool givenUpByGround(const LinkState &s, bool ground, uint32_t nowMs) { return ground && s.motorEverOn && (uint32_t)(nowMs - s.motorOffSinceMs) < MOTOR_OFF_GRACE_MS; }

// WHAT IT SAYS, INTO THE USUAL BOXES. The transmitter already has one place that knows what a model's telemetry means:
// ParseTelemetryItem (transceiver.h), fed by an LDRC receiver's acknowledgements - an item number and four bytes. The
// model's ELRS telemetry is turned into the same items, so the front page, the Telemetry page, the warnings and the log
// treat it exactly as they treat LDRC's. The items used (their numbers are LDRC's own):
constexpr uint8_t ITEM_VOLTS = 5, ITEM_RPM = 20, ITEM_AMPS = 21, ITEM_MAH = 22, ITEM_ESC_TEMP = 24, ITEM_ROTORFLIGHT = 31;
constexpr uint8_t MAX_ITEMS = 6;
struct Item { uint8_t id; uint8_t b[4]; };
inline void itemFloat(Item &it, uint8_t id, float v) { it.id = id; memcpy(it.b, &v, 4); }   // (as GetFloatFromAckPayload reads it)
inline void itemU32(Item &it, uint8_t id, uint32_t v) { it.id = id; it.b[0] = (uint8_t)v; it.b[1] = (uint8_t)(v >> 8); it.b[2] = (uint8_t)(v >> 16); it.b[3] = (uint8_t)(v >> 24); }
inline uint32_t rpmForItem(int32_t r) { return r < 0 ? 0u : (r > 65534 ? 65534u : (uint32_t)r); }   // (65535 and over is "no reading" to the transmitter)
// Which of the transmitter's two kinds of Rotorflight (RFVersions, 1Definitions.h: 1 = 2.2 and before, 2 = 2.3): by the
// version it gave ("4.6" is 2.3, "4.5" 2.2), else what the model's file knew, else the newer.
inline uint8_t rotorflightKind(const Telemetry &t, uint8_t fromFile)
{
    if (t.rfMajor == 4 && t.rfMinor) return t.rfMinor >= 6 ? 2 : 1;
    if (t.rfMajor > 4) return 2;
    return (fromFile == 1 || fromFile == 2) ? fromFile : 2;
}
// What has come since the last call, as items (out has room for MAX_ITEMS). "It is Rotorflight" goes first: the
// transmitter takes head speed, amps and mAh only from a model it knows to be one. halveVolts: the model is set to 12
// cells - an LDRC receiver measures such a pack through a divider and the transmitter doubles what it is told.
inline uint8_t takeItems(Telemetry &t, bool halveVolts, uint8_t kindFromFile, Item *out)
{
    uint8_t n = 0;
    const uint32_t f = t.fresh;
    t.fresh = 0;
    if ((f & F_KIND) && t.rotorflight) itemU32(out[n++], ITEM_ROTORFLIGHT, rotorflightKind(t, kindFromFile));
    if (f & F_VOLTS) itemFloat(out[n++], ITEM_VOLTS, (float)t.voltsCenti / (halveVolts ? 200.0f : 100.0f));
    if (f & F_RPM) itemU32(out[n++], ITEM_RPM, rpmForItem(t.headRpm));
    if (f & F_AMPS) itemFloat(out[n++], ITEM_AMPS, (float)t.ampsCenti / 100.0f);
    if (f & F_MAH) itemFloat(out[n++], ITEM_MAH, (float)t.mah);
    if (f & F_ESC_TEMP) itemFloat(out[n++], ITEM_ESC_TEMP, (float)t.escTempDeciC / 10.0f);
    return n;
}

// "WHO IS THERE?" (frame 0x28 to everyone, from us). The module answers for itself, and passes it on to the receiver and
// the flight controller once it hears them (CRSFHandset.cpp, ForwardDevicePings); each answers with its name (0x29). A
// flight controller named "Rotorflight ..." is how a model never flown on LDRC is known to be one. It goes out in place
// of ONE channel frame (as EdgeTX sends it), and only with the motor switch off.
constexpr uint8_t PING_LEN = 6;
constexpr uint32_t PING_EVERY_MS = 3000;
constexpr uint8_t PING_TRIES = 8;
inline void buildPing(uint8_t *out)
{
    out[0] = ADDR_MODULE;
    out[1] = 4;   // type, destination, origin, CRC
    out[2] = T_DEVICE_PING;
    out[3] = ADDR_BROADCAST;
    out[4] = ADDR_HANDSET;
    out[5] = crc8(&out[2], 3);
}
// ---- THE MODULE'S OWN START (16 Nov 2026) -------------------------------------------------------------------------------
// What a one-wire ExpressLRS module does when it gets its power, by its own source (3.6: lib/Handset/AutoDetect.cpp,
// CRSFHandset.cpp, src/tx_main.cpp) - and what this driver does about each:
//  1. "PPM OR SERIAL?" - by VOTES on the wire. Every burst of edges its capture hands over with at least one pair is a vote
//     for serial, a lone edge (25 us of nothing behind it) a vote for PPM; 101 more of the one than of the other decides,
//     and "PPM" is for good (it never answers again). THE KNOCK: until the module has spoken, "who is there?" goes out in
//     place of every channels frame - six bytes, always the same, whatever the sticks and switches. KNOCK_VOTES: before
//     that many have gone it cannot be listening (101 votes, and one good frame for its serial port).
//  2. ITS SERIAL PORT, INVERTED FIRST (a handset's line; another line it finds half a second later, by trying). So this
//     line is inverted, and the wire rests LOW from the moment the module has power (the pad's pull-down, then the port's
//     own): the module's rest, both pulls agreeing. (Not inverted, this board's pull-up stood against the module's
//     pull-down between frames - the wire near 2.2 V - and the votes were split: 16 Nov, the bench: 6 to 16 s, twice a minute.)
//  3. 2.5 s OF WAITING FOR A "MODEL ID" before its radio starts (tx_main.cpp UARTconnected: awaitingModelId) - and its
//     burst of sync packets is over by then: a receiver that had lost us found us only 5 to 17 s later. THE MODEL ID (frame
//     0x32: sub-command 0x10, command 0x05, the id; a CRC of its own, polynomial 0xBA, then the frame's - as EdgeTX's
//     createCrossfireModelIDFrame) goes ONCE, when the module has spoken and ID_AFTER_FRAMES channels frames have gone: its
//     radio starts at once, with our channels in hand. Id 0 is what the module has used so far (nobody ever said another).
// THE TIMER ENDS THE KNOCK BY ITSELF - KNOCK_UNREAD bytes waiting unread, or KNOCK_MOST_MS after the KNOCK_VOTES-th went - so
// the channels never wait for loop() to come to the line; and a module that took that one for its first good frame has
// our channels before its 2.5 s are over (KNOCK_MOST_MS is under ExpressLRS's shortest wait at any packet rate: 2500 ms).
// "What is sent never depends on what is heard" holds from there on, as before: only the knock's END may be hastened by
// hearing, never held up by silence beyond the clock.
constexpr uint8_t MODEL_ID_LEN = 10;
inline uint8_t crc8ba(const uint8_t *d, uint8_t n)
{
    uint8_t c = 0;
    for (uint8_t i = 0; i < n; ++i)
    {
        c ^= d[i];
        for (uint8_t b = 0; b < 8; ++b)
            c = (uint8_t)((c & 0x80) ? ((c << 1) ^ 0xBA) : (c << 1));
    }
    return c;
}
inline void buildModelId(uint8_t id, uint8_t *out)
{
    out[0] = ADDR_MODULE;
    out[1] = 8; // type, destination, origin, sub-command, command, id, the command's CRC, the frame's CRC
    out[2] = 0x32;
    out[3] = ADDR_MODULE;
    out[4] = ADDR_HANDSET;
    out[5] = 0x10;
    out[6] = 0x05;
    out[7] = id;
    out[8] = crc8ba(&out[2], 6);
    out[9] = crc8(&out[2], 7);
}
constexpr uint16_t KNOCK_VOTES = 102;
constexpr uint32_t KNOCK_MOST_MS = 2000;
constexpr uint32_t MODULE_WAITS_AT_LEAST_MS = 2500; // ExpressLRS common.cpp, DisconnectTimeoutMs: the shortest of its packet rates
static_assert(KNOCK_MOST_MS < MODULE_WAITS_AT_LEAST_MS, "the channels must reach a module that connected at the KNOCK_VOTES-th before its radio starts");
constexpr uint8_t KNOCK_UNREAD = 16;       // this many bytes waiting unread end the knock too (the timer's own look: loop() is not needed for it)
constexpr uint8_t ID_AFTER_FRAMES = 8;     // the model id goes when this many channels frames have gone since the knock ended
constexpr uint32_t ID_AGAIN_AWAY_MS = 500; // the wire silent for longer than this (x8: the timer's own measure - loop() away, or no copy of the sticks made): the model id again. The module's handset
                                           // watchdog looks once a second; a second of its own with no good frame of ours and it drops the handset and
                                           // waits for a model id as at its start. Half a second: no absence that can cost a whole one of its seconds is missed.
inline bool idAgainDue(uint32_t awayMs) { return awayMs > ID_AGAIN_AWAY_MS; }   // WHATEVER THE ID'S STEP (x1c): an id that went in the very pass loop() left in
                                           // went BEFORE the silence - the module, its handset dropped, waits for another all the same (the simulation's scene g2)
// ... AND NOT ONCE: a module that has dropped its handset looks at its line every 250 ms, and (ESP32: CRSFHandset.cpp autobaud, the states
// MEASURED -> INVERTED) one of those looks may turn the line's polarity over until the next. An id that comes in that quarter second is
// lost; the module then hears us again and waits its 2.5 s. So behind an absence the id goes ID_AGAIN_TIMES times, ID_AGAIN_EVERY_MS
// apart (each ID_AFTER_FRAMES channels frames behind its moment) - by the clock, never by what is heard. An id the module already has
// changes nothing in it (tx_main.cpp ModelUpdateReq: the same model, so only "awaiting the model id" is ended).
// ... AND WHEN THE MODULE ITSELF HAS BEEN SILENT (x10; the review's A1): a module that restarts by itself in the air - its supply for a
// moment, its own watchdog - meets no silence of ours. It connects on a channels frame and waits its 2.5 s for an id. It says nothing
// while it starts (0.4 s of votes at the least) and speaks 5 times a second and more once it has us (its timing frames): a module that
// speaks again after MODULE_QUIET_MS without a word gets the ids as behind a silence of the wire. heardMs: its last good frame before
// this one (0: none yet on this line - the line's own id is on its way).
constexpr uint32_t MODULE_QUIET_MS = 300;
constexpr uint32_t MODULE_SPEAKS_EVERY_MS = 200;    // (its timing frames, "25 in 5 s when in step": the driver's own log line)
constexpr uint32_t MODULE_STARTS_IN_MS = 400;       // (the least: KNOCK_VOTES frames at DEFAULT_PERIOD_US before it connects - the bench, 16 Nov: 0.41 s)
static_assert(MODULE_QUIET_MS > MODULE_SPEAKS_EVERY_MS && MODULE_QUIET_MS < MODULE_STARTS_IN_MS, "a module in step is not called silent; a module that restarted is");
inline bool moduleSpokeAgain(uint32_t heardMs, uint32_t nowMs) { return heardMs != 0 && (uint32_t)(nowMs - heardMs) > MODULE_QUIET_MS; }
// (x18; Malcolm, 20 Nov 2026: "warn the user if the selected model needs ELRS but it's not detected") NO MODULE: the module has not said ONE good
// frame since its line began, MODULE_MISSING_MS ago (it speaks 0.4 s after a start as it should be) - and that found at MODULE_MISSING_LOOKS looks
// a second apart (loop() back from an absence finds the line empty once: that is not a missing module). The front page then says "No ELRS module"
// where it says "Connected", with the warning sound, once. Only this: NEVER HEARD ON THIS LINE. A module that spoke and fell silent is not called
// missing here (it is silent by its own will behind "Enable WiFi", and its restarts have their own road: x10, x11) - and a model connected and no
// longer heard is "No telemetry", as before. Nothing but the words, the sound and a log line: the frames go on, the throttle's hold is as it was.
constexpr uint32_t MODULE_MISSING_MS = 3000;
constexpr uint8_t MODULE_MISSING_LOOKS = 2;
static_assert(MODULE_MISSING_MS > MODULE_STARTS_IN_MS + 2 * MODULE_SPEAKS_EVERY_MS, "a module that starts as it should is never called missing");
inline bool moduleMissing(bool connected, uint32_t heardMs, uint32_t lineBegunMs, uint32_t nowMs) { return !connected && heardMs == 0 && (uint32_t)(nowMs - lineBegunMs) >= MODULE_MISSING_MS; }
inline bool noModuleDue(uint8_t looks) { return looks >= MODULE_MISSING_LOOKS; }
// ... AND WHAT IT SAID BEFORE IS NOT ITS WORD ANY MORE (x11, the review's O3) when it was silent WHILE WE LISTENED: quietMs without a
// frame of its, of which our own service was away deafMs at the most in one piece. (Away ourselves, we cannot tell: a module that
// restarted in that very time is not caught here - it says its switch mode again whenever its list is read.)
inline bool moduleWasSilent(uint32_t quietMs, uint32_t deafMs) { return quietMs > deafMs && quietMs - deafMs > MODULE_QUIET_MS; }
constexpr uint8_t ID_AGAIN_TIMES = 3;
constexpr uint32_t ID_AGAIN_EVERY_MS = 300;
constexpr uint32_t MODULE_DEAF_LOOK_MS = 250;   // (CRSFHandset.cpp UARTwdt: "speed up the cycling" - a quarter of UARTwdtInterval, 1000 ms)
static_assert(ID_AGAIN_EVERY_MS > MODULE_DEAF_LOOK_MS, "two ids running must not both fall into one look of the module with its line turned over");
static_assert(ID_AGAIN_TIMES >= 2 && (ID_AGAIN_TIMES - 1) * ID_AGAIN_EVERY_MS < MODULE_WAITS_AT_LEAST_MS, "the last id must come before the module's own wait would have ended anyhow");
// idStep 2 = the id before it has gone; left = how many more are owed; sinceIdMs = how long ago that one went
inline bool idRepeatDue(uint8_t idStep, uint8_t left, uint32_t sinceIdMs) { return idStep == 2 && left != 0 && sinceIdMs >= ID_AGAIN_EVERY_MS; }
// The knock's part of the timer: what goes out in this period. 0 the channels (or a frame loop() left); 2 "who is there?".
// unread = bytes waiting on the line; sinceVotesMs = time since the KNOCK_VOTES-th went (asked only when knocks >= KNOCK_VOTES).
// knocking is put down, and timedOut up, as the knock ends.
inline uint8_t knockStep(bool &knocking, bool &timedOut, int unread, uint32_t knocks, uint32_t sinceVotesMs)
{
    if (!knocking) return 0;
    if (unread >= (int)KNOCK_UNREAD) { knocking = false; return 0; }
    if (knocks >= KNOCK_VOTES && sinceVotesMs >= KNOCK_MOST_MS) { timedOut = true; knocking = false; return 0; }
    return 2;
}
// A model's setting must stand this long before the link is changed (a search through the model memories reads one
// after another; none of them is "the model" until the reading stops). While a model set to ELRS waits out this time,
// LDRC's radio is already silent (ElrsLink): not one LDRC packet is sent for such a model, from the first pass on.
constexpr uint32_t MODEL_SETTLE_MS = 100;
// A RANGE-CHECK POWER LEFT IN (x16; Malcolm, 18 Nov 2026): the model heard, the safety off, and the module's own setting "Max Power" - as it
// last said it in its list - stands under FLYING_POWER_MW and under the module's highest choice. NOT the power it says it is sending now
// (its link statistics): with "Dynamic" power the module itself turns that down to 10 mW whenever the link is strong - a false alarm in
// every ordinary flight (x16's own test). setMw: the choice now; topMw: the highest the module offers (each 0: not known).
constexpr uint16_t FLYING_POWER_MW = 100;
inline bool lowPowerWarn(bool heard, bool safetyOff, uint16_t setMw, uint16_t topMw) { return heard && safetyOff && setMw != 0 && setMw < FLYING_POWER_MW && setMw < topMw; }
// THE RANGE WALK (x17; Malcolm, 18 Nov 2026): on a range-check power (lowPowerWarn's own test of the setting - the safety on or off: he walks
// with the motor off) and the model connected, THE LINK IS WEAK when the model is not heard any more, or the quality it reports is under
// RANGE_WEAK_LQ, or the better of its aerials hears us under RANGE_WEAK_DBM. Looked at once a second: weak at RANGE_WEAK_LOOKS looks
// running, the warning sound; then every RANGE_SOUND_EVERY-th look while it stays weak. (bestDbm 0: no figure - not weak by it.)
constexpr uint8_t RANGE_WEAK_LQ = 80;
constexpr int16_t RANGE_WEAK_DBM = -93;   // (12 dB above "333Hz Full"'s -105 dBm)
constexpr uint8_t RANGE_WEAK_LOOKS = 2, RANGE_SOUND_EVERY = 3;
inline bool rangeLinkWeak(bool connected, bool silent, uint16_t setMw, uint16_t topMw, uint8_t lq, int16_t bestDbm)
{
    return connected && setMw != 0 && setMw < FLYING_POWER_MW && setMw < topMw && (silent || lq < RANGE_WEAK_LQ || (bestDbm != 0 && bestDbm < RANGE_WEAK_DBM));
}
inline bool rangeSoundDue(uint16_t weakLooks) { return weakLooks >= RANGE_WEAK_LOOKS && (weakLooks - RANGE_WEAK_LOOKS) % RANGE_SOUND_EVERY == 0; }
// THE GROUND HAS STOOD (x13; review E2). The transmitter's "on the ground" is its safety switch on - and one reading of that switch in the
// air (a finger on the wrong switch for a moment) was the ground: the link ended, a stale word taken and the throttle held to the landing,
// an LDRC model let go. The ground counts when the safety has been on, and the motor switch off, for GROUND_STOOD_MS without a break.
// sinceGroundMs: how long the safety has been SEEN on, without a break (x13b: from the first look that saw it on).
constexpr uint32_t GROUND_STOOD_MS = 1500;
inline bool groundStood(uint32_t sinceGroundMs) { return sinceGroundMs >= GROUND_STOOD_MS; }
// "AN LDRC MODEL MAY BE FLYING" (x12; the door's fifth word, ldrcFlies) IS NOT "one is connected now": LDRC loses a model for three seconds
// in a fade and calls it disconnected - the model is in the air all the same, and LDRC must go on looking for it. A latch:
//   held: its state before; connected: LDRC has a model, matched, now; sinceConnectedMs: how long ago it last had one.
//   With a safety switch: set while connected with the safety off or the motor switch on; KEPT through the loss; let go only when the
//   safety is on and the motor switch off (the transmitter's own "on the ground"). With none defined: connected is flying (as ever); kept
//   while the motor switch is on, and for LDRC_GIVEN_UP_MS after the last connection.
constexpr uint32_t LDRC_GIVEN_UP_MS = 10000;
inline bool ldrcHolds(bool held, bool connected, bool safetyDefined, bool safetyOffOrMotorOn, bool motorOn, uint32_t sinceConnectedMs)
{
    if (safetyDefined)
        return safetyOffOrMotorOn && (held || connected);
    return connected || (held && (motorOn || sinceConnectedMs < LDRC_GIVEN_UP_MS));
}
// THE ONE DOOR between LDRC's radio and the module (the driver's ElrsLink). wantOn: the model in memory is set to ELRS; isOn: the
// module is the link just now; settled: wantOn has stood MODEL_SETTLE_MS; mayFly: the model may be flying (the driver's ElrsMayFly).
// x7: THE LINK IS NOT ENDED - AND THE MODULE'S POWER NOT TAKEN - WHILE THE MODEL MAY FLY, whatever road made the model in memory
// another (Model options, a model read for the Models list, the model match, a new model's defaults). It is begun whenever asked.
// x11 (the review's B1 + O1): ... AND NOT BEGUN WHILE AN LDRC MODEL IS CONNECTED AND MAY FLY (ldrcFlies: the driver's ElrsLdrcFlies) - a
// model set to ELRS in memory for a tenth of a second (the Models page's wheel resting on its row) took LDRC's radio from it.
inline bool linkMayChange(bool wantOn, bool isOn, bool settled, bool mayFly, bool ldrcFlies) { return wantOn != isOn && settled && (wantOn ? !ldrcFlies : !mayFly); }
// THE WIRELESS BUDDY FOR A MODEL SET TO ELRS (17 Dec 2026): the two transmitters talk on LDRC's radio as they always have - the master asks,
// the pupil's acknowledgement carries the pupil's channels - and the model is flown through the master's module.
//  - WHEN TO ASK: at the buddy pace while the pupil answers (paceMs: LDRC's PACEMAKER_BUDDY); every BUDDY_SEEK_MS while it does not
//    (an ask that gets no answer waits for its retry: not 250 times a second).
//  - WHOSE STICKS: the module's frames are the timer's and go on whatever the pupil's radio does, so the pupil's channels are flown only
//    while they are TRUSTED: the last answer younger than BUDDY_STALE_MS, and the run of answers it ends at least BUDDY_BACK_MS long -
//    two radios side by side may lose answers in bursts, and control must not flutter between two pilots. A run is broken by a gap of
//    BUDDY_STALE_MS between two answers; it is counted where the answers come (the ask), in loop() and in every wait alike.
constexpr uint32_t BUDDY_SEEK_MS = 100;
constexpr uint32_t BUDDY_STALE_MS = 150;
constexpr uint32_t BUDDY_BACK_MS = 500;
//  - ... AND AN ANSWER IS NOT YET A CHANNEL (the review, 17 Dec 2026): an acknowledgement may come empty. So: every channel the pupil flies has
//    come in this run of answers (none is flown that was never received), and the last answer with channels in it is younger than
//    BUDDY_DATA_MS (the pupil sends each of its channels afresh at least every 150 ms, moved or not).
constexpr uint32_t BUDDY_DATA_MS = 300;
constexpr uint32_t BUDDY_QUICK_MS = 1000; // (asked at the buddy pace for this long behind its last answer: a pupil just lost is looked for quickly)
inline bool buddyAnswers(uint32_t heardMs, uint32_t nowMs) { return heardMs != 0 && (uint32_t)(nowMs - heardMs) < BUDDY_QUICK_MS; }
inline bool buddyWhole(uint16_t seen, uint16_t controlled, uint32_t dataMs, uint32_t nowMs) { return (controlled & ~seen) == 0 && dataMs != 0 && (uint32_t)(nowMs - dataMs) < BUDDY_DATA_MS; }
inline bool buddyAskDue(bool pupilAnswers, uint32_t sinceAskMs, uint32_t paceMs) { return sinceAskMs >= (pupilAnswers ? paceMs : BUDDY_SEEK_MS); }
// heardMs: when the pupil last answered (0: not in this link); runMs: when the run of answers that one belongs to began
inline bool buddyRunBroken(uint32_t heardMs, uint32_t answerMs) { return heardMs == 0 || (uint32_t)(answerMs - heardMs) >= BUDDY_STALE_MS; }
inline bool buddyTrusted(uint32_t runMs, uint32_t heardMs, uint32_t nowMs) { return heardMs != 0 && (uint32_t)(nowMs - heardMs) < BUDDY_STALE_MS && (uint32_t)(heardMs - runMs) >= BUDDY_BACK_MS; }
//  - TAKING TURNS (19 Dec 2026; Malcolm's idea, as LDRC's own radio does with its receiver). Two 2.4 GHz radios in one case: asked at any moment, the
//    pupil's radio cost the module link quality (lowest 31 % on the bench of 18 Dec). MEASURED on the simulator on 19 Dec (TEST 74 and 75, the measuring
//    instrument in the driver; 333 Hz, the timer's period 3003 us, six rounds, all alike), by where in the timer's period the ask is DECIDED:
//      2750 us .. 250 us: the module's link quality 82-87 (not asked: 91-94) - the worst;  1750 .. 2250 us: 86-91;
//       250 .. 1500 us: the module unharmed, but only 79 % of the asks answered (the module's packet is on the air: it harms the pupil's answer);
//      2250 .. 2750 us: the module as good as not asked (91-93) AND 93-98 % answered, the ask at its shortest (1.2 ms).
//    So, WHILE THE MODULE'S PACKET INTERVAL IS THAT OF 333 Hz (its own word, the pacer's intervalUs - not the period loaded, which a correction of the
//    pacer moves for a few frames; no other packet rate has been measured: there the pupil is asked as ever), an ask that is due waits for
//    TURNS_FROM_US..TURNS_TO_US behind the timer's tick (the upper edge kept clear of the worst place) - and for TURNS_PACE_MS behind the last ask, so
//    that it is EVERY SECOND PERIOD, 6 ms, as it was measured (the review, 19 Dec: at the buddy pace of 4 whole milliseconds the very next period's
//    place, 3 ms on, was taken about half the time). It never waits longer than TURNS_LATEST_MS behind the last ask: a pass that came late, a timer
//    that does not tick - the pupil is asked all the same.
//    AND THE PUPIL IS TOLD TO BE PATIENT: it leaves for its recovery channel when no ask has come for the time the master's packet names
//    (BuddyWireless.h GetSpecialPacket: MasterPaceMaker - 4 or 5 ms, and at 6 ms every second ask found it gone: TEST 74, half unanswered). An ask
//    made in its turn names TURNS_PATIENCE_MS: longer than TURNS_LATEST_MS and a late pass. The pupil's firmware is as it was.
constexpr uint32_t TURNS_PERIOD_MIN_US = 2900, TURNS_PERIOD_MAX_US = 3100; // (333 Hz: 3003 us)
constexpr uint32_t TURNS_PACE_MS = 5; // (whole milliseconds: 4.0 to 5.0 ms of real time at the least - past the next period's place, before the one after)
constexpr uint32_t TURNS_FROM_US = 2250, TURNS_TO_US = 2700;
constexpr uint32_t TURNS_LATEST_MS = 9;
constexpr uint8_t TURNS_PATIENCE_MS = 12;
inline bool buddyTurns(uint32_t periodUs) { return periodUs >= TURNS_PERIOD_MIN_US && periodUs <= TURNS_PERIOD_MAX_US; }
inline bool buddyTurnNow(uint32_t phaseUs, uint32_t sinceAskMs) { return (phaseUs >= TURNS_FROM_US && phaseUs < TURNS_TO_US && sinceAskMs >= TURNS_PACE_MS) || sinceAskMs >= TURNS_LATEST_MS; }
inline uint8_t buddyPatience(bool turns, uint8_t paceMs) { return turns ? TURNS_PATIENCE_MS : paceMs; } // (what the ask's packet names: the pace as ever, where no turns are taken)
// THE LOOK FOR AN LDRC MODEL UNDER A MEMORY SET TO ELRS (20 Dec 2026; Malcolm: "If the transmitter is switched on with an ELRS model loaded, and then a
// model that uses LDRC is turned on, the transmitter should find it, connect to it and turn off ELRS"). While no ELRS model has the module's link and
// nothing can be flying, LDRC's radio asks "is one of my receivers there?" with EMPTY packets - two bytes, no channel, no parameter: no receiver can take
// a stick position from one - on the transmitter's OWN pipe only. The driver's part is ElrsLookPoll; this is when a packet goes:
//  - every LOOK_SEEK_MS while nothing answers (one of the three recovery channels each time, turn about: a receiver that waits is met within a few of them);
//  - every LOOK_PACE_MS once one has answered, for the few answers its ID takes (each half twice the same: four) - as few empty packets as that;
//  - TAKING TURNS with the module's radio where that is measured (333 Hz: buddyTurns, the place TURNS_FROM_US..TURNS_TO_US behind the timer's tick), and
//    never later than LOOK_LATE_MS behind its time;
//  - (the review, 20 Dec 2026: S1) A RECEIVER THAT ANSWERS AND GIVES NO WHOLE ID IS NOT KEPT ALIVE. Every packet it takes, empty or not, holds off its
//    failsafe, and a receiver sends its ID at the beginning of a connection only (RXV2: in its first 200 answers, begun again behind 500 ms without
//    one - Radio.h; V1: in its first 20, begun again by its failsafe, 1.5 s). So: no whole ID within LOOK_ID_ANSWERS answered packets, or within
//    LOOK_ID_MS of the first answer - the look goes SILENT for LOOK_REST_MS. The receiver fails safe as if the transmitter were off, and its ID begins
//    again for the next round. LOOK_ROUNDS such rounds with no ID between them: not asked again (as an ID no memory holds).
//      LOOK_ID_ANSWERS 24: a whole ID takes 4 answers (each half twice the same); 24 is six times that, more than all of a V1 receiver's 20 (it has
//        none left to give), an eighth of RXV2's 200 - and at LOOK_PACE_MS it holds a receiver's failsafe off for some 0.12 s more than switching the
//        transmitter off would.
//      LOOK_ID_MS 600: for the receiver whose answers are too few to count to 24 (the edge of its range): with the rest, at most 0.6 s in every 4.6 s
//        are spent on it, and every rest is long enough for its failsafe.
//      LOOK_REST_MS 4000: longer than RXV2's failsafe (3000 ms without a packet, Output.h) AND its 500 ms on top (3500), with half a second to
//        spare; V1's failsafe is 1500 ms.
//      LOOK_ROUNDS 3: one round is the usual case (a receiver that was connected a moment ago: silent, failed safe, found in the second);
//        three with no ID is a receiver that will not give one.
//  - the halves of an ID are of ONE receiver, heard now: they are forgotten when the look takes the radio, when it lets it go, and with every round.
//  - (the re-review, 20 Dec 2026: M1) A ROUND IS A ROUND HOWEVER IT ENDS. The look that has had an answer and is stopped - a page away, the safety off, a
//    wait, anything but a find - has ended a round: counted, and the rest owed FROM THE LAST PACKET THE RECEIVER TOOK. (Stopped and let go again every
//    tenth of a second, a receiver with no ID was kept alive for a minute and never given up.)
//  - NO WAIT AT A LINK'S BEGINNING (TEST 81 had one: 15 s in which only the module searched, against a restart in the air with the safety on and an
//    ELRS glider out of hearing). Taken out again, Malcolm, 20 Dec 2026: "15 seconds is too long", and "a restart in the air will never have safety
//    on". So the look begins LOOK_SEEK_MS behind the link, as in TEST 80: with both models on at switch-on LDRC wins, and he accepts that.
constexpr uint32_t LOOK_SEEK_MS = 20, LOOK_PACE_MS = 5, LOOK_LATE_MS = 4, LOOK_FOUND_MS = 60000;
constexpr uint32_t LOOK_ID_ANSWERS = 24, LOOK_ID_MS = 600, LOOK_REST_MS = 4000, LOOK_ROUNDS = 3;
constexpr uint32_t LOOK_RX_FAILSAFE_MS = 3000, LOOK_RX_ID_AGAIN_MS = 500, LOOK_RX_ID_NEEDS = 4, LOOK_V1_ID_ANSWERS = 20, LOOK_RXV2_ID_ANSWERS = 200; // (the receivers' own, read 20 Dec 2026)
static_assert(LOOK_REST_MS > LOOK_RX_FAILSAFE_MS + LOOK_RX_ID_AGAIN_MS, "the look's rest must outlast a receiver's failsafe and the gap that begins its ID again");
static_assert(LOOK_ID_ANSWERS >= 4 * LOOK_RX_ID_NEEDS && LOOK_ID_ANSWERS >= LOOK_V1_ID_ANSWERS && LOOK_ID_ANSWERS < LOOK_RXV2_ID_ANSWERS, "the look's count of answers for an ID");
static_assert(LOOK_ID_MS >= LOOK_ID_ANSWERS * (LOOK_PACE_MS + LOOK_LATE_MS) && LOOK_ID_MS < LOOK_RX_FAILSAFE_MS, "the look's time for an ID");
inline bool lookDue(bool answers, bool turns, uint32_t phaseUs, uint32_t sinceMs)
{
    const uint32_t pace = answers ? LOOK_PACE_MS : LOOK_SEEK_MS;
    if (sinceMs < pace)
        return false;
    return !turns || (phaseUs >= TURNS_FROM_US && phaseUs < TURNS_TO_US) || sinceMs >= pace + LOOK_LATE_MS;
}
inline bool lookForgets(uint32_t sinceFoundMs) { return sinceFoundMs >= LOOK_FOUND_MS; } // (the found model's "connected" line is owed no longer)
inline bool lookIdLate(uint32_t answers, uint32_t sinceFirstMs) { return answers >= LOOK_ID_ANSWERS || sinceFirstMs >= LOOK_ID_MS; }
inline bool lookRested(uint32_t sinceMs) { return sinceMs >= LOOK_REST_MS; }
inline bool lookGivesUp(uint32_t rounds) { return rounds >= LOOK_ROUNDS; }
// THE MODEL THE PUPIL IS TOLD OF. The id alone does not say which kind of memory is meant, and a pupil must not load an LDRC memory for an ELRS
// model nor the other way about (they may share an id: one copied from the other). So the master MARKS it: the id's seventh byte, always 0 in a
// stored id (a receiver's id has six bytes; the eighth is a paired dongle's mark). A pupil that knows the mark looks among its ELRS memories; one on
// older firmware finds nothing, says so once, and keeps the model it has. AN ELRS MEMORY WITH NO ID (0) is sent as the mark alone: "ELRS,
// no id" - the pupil keeps the model its pilot chose (0 itself is what every "Not in use" memory has: it was once loaded, and saved).
constexpr uint64_t BUDDY_ID_BYTE7 = 0x00FF000000000000ULL, BUDDY_ELRS_MARK = 0x00E1000000000000ULL;
inline uint64_t buddyMarked(uint64_t savedId) { return (savedId & ~BUDDY_ID_BYTE7) | BUDDY_ELRS_MARK; }
inline bool buddyIsMarked(uint64_t sentId) { return (sentId & BUDDY_ID_BYTE7) == BUDDY_ELRS_MARK; }
inline uint64_t buddyBare(uint64_t sentId) { return buddyIsMarked(sentId) ? (sentId & ~BUDDY_ID_BYTE7) : sentId; }
// When loop() has been away from the module's line this long (another mode, a long wait), what the line then holds is
// old: it is thrown away, not read as news.
constexpr uint32_t LINE_STALE_MS = 250;

// ---- THE TELEMETRY PAGE OVER ELRS (x5, 17 Nov 2026). For a model set to ELRS the Telemetry page (DataView) shows the module's link
// statistics (T_LINK_STATS above) in nine of LDRC's boxes, and their labels say so. What is "since Clear" is kept here: the page's Clear
// (main.cpp ZeroDataScreen - which the transmitter also calls 4 to 6 s after every connection, for LDRC's gaps) starts it afresh.
// THE SIGNAL. Each aerial's RSSI in dBm (rssiDbm above: always negative for a real reading). 0 = no reading: a receiver with one aerial
// sends nothing for the second (to be confirmed on the bench with the Nexus-XR). "The signal now" is the STRONGER aerial's - the one the
// link lives on.
inline int16_t strongerDbm(const Telemetry &t)
{
    if (t.upRssi1 == 0) return t.upRssi2;
    if (t.upRssi2 == 0) return t.upRssi1;
    return t.upRssi1 > t.upRssi2 ? t.upRssi1 : t.upRssi2;
}
// What is kept since Clear. look() once a pass, with the model heard before LinkState::step and after it (heard = connected and not
// silent: the front page's "Connected"). A LINK LOSS is heard -> not heard: in the air (silent: the motor still runs) and on the ground
// (given up at once) alike. Nothing here writes anywhere.
constexpr uint8_t NO_LQ = 255;
struct LinkTally
{
    uint8_t lowestLq = NO_LQ;   // the lowest LQ (%) while heard; NO_LQ = none yet
    int16_t weakestDbm = 0;     // the weakest "signal now" while heard; 0 = none yet
    uint16_t losses = 0;        // heard -> not heard, so many times
    void clear() { lowestLq = NO_LQ; weakestDbm = 0; losses = 0; }
    void look(bool heardBefore, bool heardNow, const Telemetry &t)
    {
        if (heardBefore && !heardNow && losses < 65535) ++losses;
        if (!heardNow || t.upLq == 0) return;   // (11 Dec 2026: a quality of 0 is ExpressLRS 4.x's frame of NO model, read in the 2 s before the model is called silent - not a figure of this link)
        const uint8_t lq = t.upLq > 100 ? 100 : t.upLq;
        if (lq < lowestLq) lowestLq = lq;
        const int16_t s = strongerDbm(t);
        if (s != 0 && (weakestDbm == 0 || s < weakestDbm)) weakestDbm = s;
    }
};
// The module's power (link statistics' txPower: CRSF's code) in mW; 0xFFFF = a code not in CRSF's list.
ELRS_COLD(powerMw) inline uint16_t powerMw(uint8_t code)
{
    static const uint16_t mw[9] = {0, 10, 25, 100, 500, 1000, 2000, 250, 50};
    return code < 9 ? mw[code] : 0xFFFF;
}
// A whole number as text (no printf here: the Mac compiles this block as it is). Returns the place after its last character.
ELRS_COLD(intText) inline char *intText(int32_t v, char *d, char *end)
{
    char b[12];
    uint8_t n = 0;
    uint32_t u = v < 0 ? (uint32_t)0 - (uint32_t)v : (uint32_t)v;
    do { b[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < sizeof(b));
    if (v < 0 && d < end) *d++ = '-';
    while (n && d < end) *d++ = b[--n];
    return d;
}
ELRS_COLD(wordText) inline char *wordText(const char *w, char *d, char *end)
{
    while (*w && d < end) *d++ = *w++;
    return d;
}
// "-48" (the label says dBm: "-100 dBm" does not fit the box); "-" for 0 (no reading). room includes the 0.
ELRS_COLD(dbmText) inline void dbmText(int16_t dbm, char *dst, uint8_t room)
{
    if (!room) return;
    char *d = dst, *end = dst + room - 1;
    d = dbm == 0 ? wordText("-", d, end) : intText(dbm, d, end);
    *d = 0;
}
// The nine boxes, in the page's order on the wire (Telemetry.h PopulateDataView), what each is, and the label beside each. A label's
// LDRC words are the page file's own (the screen's sd/hmi/pages/30.json - x5's test holds them to it): they are what is put back.
constexpr uint8_t DV_LQ = 0, DV_LOWEST = 1, DV_LOSSES = 2, DV_AERIAL1 = 3, DV_SIGNAL = 4, DV_AERIAL2 = 5, DV_POWER = 6, DV_WEAKEST = 7, DV_RXTYPE = 8, DV_BOXES = 9;
struct DataBox { const char *box; bool number; const char *label; const char *ldrcWords; const char *elrsWords; };
constexpr DataBox DATA_BOXES[DV_BOXES] = {
    {"lps", true, "t1", "Lost data packets", "Link quality %"},
    {"Ls", true, "t10", "Longest comms gap", "Lowest quality %"},
    {"Ts", true, "t11", "Transceiver swaps", "Link losses"},
    {"Sg", false, "t9", "Transceiver 1 time", "Aerial 1 (dBm)"},
    {"Ag", true, "t15", "Average comms gap", "Signal now (dBm)"},
    {"Gc", false, "t16", "Transceiver 2 time", "Aerial 2 (dBm)"},
    {"n1", false, "t30", "Transceiver 3 time", "Power now (mW)"},
    {"rx", false, "t14", "Packets received", "Weakest (dBm)"},
    {"Sbus", false, "", "", ""},   // (its label, "Receiver type", stays)
};
// THE LABELS. Which words the screen holds for the page: not known (this board has just started - a screen that ran on keeps what it was
// given), LDRC's (the page file's own), ELRS's. Which to write now (0: none): for an ELRS model its words at every opening of the page
// (pageFresh: a page command has gone since they were written - a screen that started again has lost them) or when it holds others; for
// an LDRC model the page's own words, only when the screen may hold others.
constexpr uint8_t WORDS_UNKNOWN = 0, WORDS_LDRC = 1, WORDS_ELRS = 2;
inline uint8_t wordsDue(bool elrs, bool pageFresh, uint8_t held)
{
    if (elrs) return (pageFresh || held != WORDS_ELRS) ? WORDS_ELRS : 0;
    return held != WORDS_LDRC ? WORDS_LDRC : 0;
}
// One label's command, as the screen takes it: t1.txt="Link quality %". False: this box has no label of ours.
ELRS_COLD(wordsCommand) inline bool wordsCommand(uint8_t k, uint8_t which, char *dst, uint8_t room)
{
    if (k >= DV_BOXES || !DATA_BOXES[k].label[0] || !room) return false;
    char *d = dst, *end = dst + room - 1;
    d = wordText(DATA_BOXES[k].label, d, end);
    d = wordText(".txt=\"", d, end);
    d = wordText(which == WORDS_ELRS ? DATA_BOXES[k].elrsWords : DATA_BOXES[k].ldrcWords, d, end);
    d = wordText("\"", d, end);
    *d = 0;
    return true;
}
// THE FIGURES, once a second (heard as for look()). A number box that has nothing true to show is HIDDEN (bit k of hide), never given a
// 0 that would read as a figure: the lowest quality before any, the signal now while the model is not heard. ("Link quality %" shows 0
// while not heard: that is what the receiver gets.)
struct DataFigures
{
    int32_t lq = 0, lowest = 0, signal = 0, losses = 0;
    uint16_t hide = 0;
    char weakest[12] = {0}, aerial1[12] = {0}, aerial2[12] = {0}, power[12] = {0};
};
ELRS_COLD(dataFigures) inline void dataFigures(const Telemetry &t, const LinkTally &k, bool heard, DataFigures &f)
{
    f = DataFigures();
    f.lq = heard ? (t.upLq > 100 ? 100 : t.upLq) : 0;
    f.lowest = k.lowestLq == NO_LQ ? 0 : k.lowestLq;
    f.signal = heard ? strongerDbm(t) : 0;
    f.losses = k.losses;
    if (k.lowestLq == NO_LQ) f.hide |= 1u << DV_LOWEST;
    if (f.signal == 0) f.hide |= 1u << DV_SIGNAL;
    dbmText(k.weakestDbm, f.weakest, sizeof(f.weakest));
    dbmText(heard ? t.upRssi1 : 0, f.aerial1, sizeof(f.aerial1));
    dbmText(heard ? t.upRssi2 : 0, f.aerial2, sizeof(f.aerial2));
    const uint16_t mw = heard ? powerMw(t.txPower) : 0xFFFF;
    char *d = f.power, *end = f.power + sizeof(f.power) - 1;
    d = mw == 0xFFFF ? wordText("-", d, end) : intText(mw, d, end); // (the label says mW: "1000 mW" does not fit the box)
    *d = 0;
}
// One box's command: lps.val=87, Sg.txt="-48", Sbus.txt="ExpressLRS".
ELRS_COLD(valueCommand) inline bool valueCommand(uint8_t k, const DataFigures &f, char *dst, uint8_t room)
{
    if (k >= DV_BOXES || !room) return false;
    char *d = dst, *end = dst + room - 1;
    d = wordText(DATA_BOXES[k].box, d, end);
    if (DATA_BOXES[k].number)
    {
        const int32_t v = k == DV_LQ ? f.lq : k == DV_LOWEST ? f.lowest : k == DV_SIGNAL ? f.signal : f.losses;
        d = intText(v, wordText(".val=", d, end), end);
    }
    else
    {
        const char *w = k == DV_WEAKEST ? f.weakest : k == DV_AERIAL1 ? f.aerial1 : k == DV_AERIAL2 ? f.aerial2 : k == DV_POWER ? f.power : "ExpressLRS";
        d = wordText("\"", wordText(w, wordText(".txt=\"", d, end), end), end);
    }
    *d = 0;
    return true;
}
// "vis Ls,0" / "vis Ls,1".
ELRS_COLD(visCommand) inline bool visCommand(uint8_t k, bool show, char *dst, uint8_t room)
{
    if (k >= DV_BOXES || !room) return false;
    char *d = dst, *end = dst + room - 1;
    d = wordText(show ? ",1" : ",0", wordText(DATA_BOXES[k].box, wordText("vis ", d, end), end), end);
    *d = 0;
    return true;
}

// ---- (TEST 51, 10 Dec 2026) WHAT IS LEFT OF STAGE 2 (the ELRS search, its prepare and its check are taken out - his word; test49tag has them) ----
// THE POWER'S REST (the link's own), the packet rate from the row's words (the end-of-flight summary's) and THE BAR's rules (a transmitter may still
// hold the mark of a prepare that was broken off: it is still read at every start, still taken down by a power-on alone, and still bars the line).
constexpr uint32_t POWER_REST_MS = 500;        // the module's power stays off this long before it is given again ON THE GROUND (its supply is gone 0.13 s
                                               // after the pin falls: THE MODULE'S POWER SWITCH, above) - where a switch is fitted: today, nowhere
constexpr uint16_t LISTEN_SLOWEST_HZ = 25;      // the slowest packet rate any ExpressLRS module has: what a rate that is not known is taken for
// THE PACKET RATE, in Hz, from the row's own words for the choice it is on: the first number in them ("333Hz Full" 333, "50Hz(-115dBm)" 50, "F1000" 1000,
// "D250" 250 - the rates with a letter send faster than their figure: the figure gives the longer L). 0: no number, or none a rate could be - not known.
ELRS_COLD(rateHzOf) inline uint16_t rateHzOf(const char *words)
{
    while (*words && (*words < '0' || *words > '9')) ++words;
    uint32_t hz = 0;
    for (uint8_t i = 0; i < 5 && *words >= '0' && *words <= '9'; ++i) hz = hz * 10 + (uint32_t)(*words++ - '0');
    return (hz >= LISTEN_SLOWEST_HZ && hz <= 2000 && !(*words >= '0' && *words <= '9')) ? (uint16_t)hz : 0;
}
// ... of the set the module is on for THIS link: its "Packet Rate" row as kept (only a sound reading keeps one), and that reading has said the link's
// own number (idRead == linkId: x19's proof). Anything less: 0.
ELRS_COLD(settingRateHz) inline uint16_t settingRateHz(const Setting &rate, uint8_t idRead, uint8_t linkId)
{
    if (!rate.known || rate.cut || idRead != linkId) return 0;
    char o[40];
    return optionText(rate.options, rate.value, o, sizeof(o)) ? rateHzOf(o) : 0;
}
constexpr uint8_t BAR_MARK = 0xA5;             // the mark's one value for "barred": anything else is "not"
constexpr bool barAtStart(uint8_t stored, uint32_t resetCause) { return stored == BAR_MARK && (resetCause & 1u) == 0; } // (bit 0 of the chip's reset record: power-on - the module lost its power with this board)
constexpr bool barBlocks(bool held, bool restartInFlight) { return held && !restartInFlight; }
// THE POWER'S REST: is the power-off still too new for the power to be given again? offMs: when pin 10 last fell in this session (0: it has
// not - a transmitter just started, a restart in flight among them, never waits). The driver asks this on the ground only (ElrsPowerOn).
inline bool powerRests(uint32_t offMs, uint32_t nowMs) { return offMs != 0 && (uint32_t)(nowMs - offMs) < POWER_REST_MS; }
} // namespace ElrsCrsf
// ELRS-CRSF-END

#ifdef ELRS_TEST
// ---------------------------------------------------------------------------------------------------------------------
// THE DRIVER (test builds only). Serial6 (TX6 = pin 24), one wire, 400000 baud, INVERTED - a handset's line, the one the
// module starts with (THE MODULE'S OWN START above: the wire rests low, held by this board's pull-down from the moment
// the module has power, and by the port's own between frames - in half duplex with the transmitter inverted the Teensy's
// core makes the pad's pull the 100k pull-down). It runs only for a model set to ELRS (ElrsModel: Model options), and then INSTEAD of LDRC's radio:
// SendData (transceiver.h) hands each of its calls to ElrsLink() and sends nothing itself. So the module's link is kept
// going wherever LDRC's is: in loop(), and through the transmitter's waits (DelayWithDog). ElrsLink() keeps a finished
// copy of the channels and reads what the module says; a hardware timer sends that copy, one frame per packet of the
// module's (PHASE 2, STEP 1 above). The timer never waits and never reads SendBuffer.
static ElrsCrsf::Parser ElrsParser;
static ElrsCrsf::Telemetry ElrsTelem;
static ElrsCrsf::Pacer ElrsPacer;          // the timer's and loop()'s: loop() touches it only with interrupts off
static ElrsCrsf::LinkState ElrsState;      // connected, silent, given up (THE MODEL'S OWN LINK above)
static IntervalTimer ElrsTimer;
static volatile uint16_t ElrsChannels[16]; // the FINISHED channels of loop()'s last pass: all the timer ever sends
static volatile uint32_t ElrsCopyMs = 0;   // when loop() made that copy (0 = never)
static volatile uint32_t ElrsSent = 0, ElrsSkipped = 0, ElrsHeldBack = 0, ElrsOtherSent = 0;
static volatile uint8_t ElrsOther[12];     // one frame of ours that is not the channels ("who is there?", a setting, the model id): loop() leaves it here ...
static volatile uint8_t ElrsOtherLen = 0;  // ... and the timer sends it once, in place of one channel frame
static constexpr uint8_t ELRS_ID_FIRST_MOST = 12;   // (B215, M1) a change of the link's number on a line that speaks: the id goes FIRST - no channels frame for at most this many of the timer's periods ...
static constexpr uint8_t ELRS_ID_MOMENT_PERIODS = 4; // ... and for this many behind the id (the module's moment to change its number: it goes on sending the channels it had)
static volatile uint8_t ElrsIdFirst = 0;   // (B215, M1) the periods left in which the timer sends NO channels frame: a new number's id goes first (ElrsNewNumber, on the ground only; 0 at every line's start and end)
static volatile uint32_t ElrsWireMs = 0;    // THE WIRE (x8): when the timer last wrote a frame of ours, whatever its kind (0: none yet on this line) ...
static volatile bool ElrsWireGap = false;   // ... and "the frame just written followed a silence longer than ID_AGAIN_AWAY_MS": set by the timer, taken by ElrsService (the model id again)
static volatile bool ElrsOtherIsId = false; // ... and what it is: the start's model id (true) is NOT taken back while the model may fly (ElrsService) - set with the frame, by every place that leaves one
static uint32_t ElrsIdsAgain = 0;           // the absences of loop() behind which the model id went again (ElrsService)
static uint32_t ElrsHeardMs = 0, ElrsHeardFrames = 0; // (x10) the module's last good frame, and how many it had sent by then
static uint8_t ElrsIdsLeft = 0;             // ... and how many more times it is owed behind the last one (ID_AGAIN_TIMES in all)
static_assert(sizeof(ElrsOther) >= ElrsCrsf::MODEL_ID_LEN, "the timer's place for a frame that is not the channels must hold the model id");
static_assert(sizeof(ElrsOther) >= ElrsCrsf::PING_LEN && sizeof(ElrsOther) >= ElrsCrsf::PARAM_FRAME_LEN, "the timer's place for a frame that is not the channels must hold a ping and a request for a setting");
static uint32_t ElrsLoadedUs = 0;          // the period the timer was last given (the timer's own)
static uint32_t ElrsLastLogMs = 0, ElrsPowerOnMs = 0, ElrsLoggedTiming = 0;
// THE MODULE'S OWN START (above): the knock, and the model id behind it
static volatile bool ElrsKnock = false;         // the module has not spoken yet: "who is there?" goes out in place of every channels frame
static volatile bool ElrsKnockTimedOut = false; // the timer ended it by the clock, nothing heard
static volatile uint32_t ElrsKnocks = 0;        // how many have gone (the timer's)
static volatile uint32_t ElrsKnockVotesMs = 0;  // when the KNOCK_VOTES-th went (the timer's)
static uint32_t ElrsLineBegunMs = 0, ElrsFirstByteMs = 0, ElrsFirstFrameMs = 0, ElrsKnockEndedMs = 0, ElrsKnockEndSent = 0, ElrsIdMs = 0;
static uint8_t ElrsIdStep = 0;                  // the model id: 0 not yet; 1 it lies in the timer's place; 2 it has gone
static bool ElrsStartSaid = false;              // the start's line for the log is written (or kept)
static uint32_t ElrsBytesIn = 0; // every byte the line gave us, frame or not: bytes but no frames = the wrong speed or polarity; no bytes = nothing answers
// (x16) THE MODULE'S "Max Power" IN MILLIWATTS: its choices are numbers ("25;50;100", the unit apart). The choice at a place (0: no such
// place, or not a number), and the highest of them all. (noinline: in flash, not built into the service - x12's lesson.)
__attribute__((noinline)) FLASHMEM static uint16_t ElrsPowerChoiceMw(const ElrsCrsf::Setting &s, uint8_t place)
{
    char o[16];
    if (!s.known || s.cut || !ElrsCrsf::optionText(s.options, place, o, sizeof(o)))
        return 0;
    uint32_t v = 0;
    for (const char *p = o; *p >= '0' && *p <= '9' && v < 10000; ++p)
        v = v * 10 + (uint32_t)(*p - '0');
    return (uint16_t)v;
}
__attribute__((noinline)) FLASHMEM static uint16_t ElrsPowerTopMw(const ElrsCrsf::Setting &s)
{
    uint16_t top = 0;
    for (uint8_t place = 0; place <= s.max && place < 32; ++place)
    {
        const uint16_t v = ElrsPowerChoiceMw(s, place);
        if (v > top)
            top = v;
    }
    return top;
}
static bool ElrsOn = false;      // the module is this model's link: this driver runs, and LDRC's radio says nothing
// (17 Dec 2026) THE PUPIL OF A WIRELESS BUDDY, asked on LDRC's radio for a model set to ELRS (ElrsBuddyAsk, ElrsBuddyFresh below)
static uint32_t ElrsBuddyAskMs = 0, ElrsBuddyHeardMs = 0, ElrsBuddyRunMs = 0; // when the pupil was last asked; when it last answered (0: not in this link); when that run of answers began
static uint32_t ElrsBuddyDataMs = 0, ElrsBuddyFull = 0, ElrsBuddyGapMs = 0, ElrsBuddySaidMs = 0; // when an answer last had channels in it; how many had; the longest time between two such within a run; when the log last had its line
static uint16_t ElrsBuddyGotMask = 0, ElrsBuddySeen = 0;                     // the channels in the answer in hand; those that have come in this run of answers
static bool ElrsBuddySet = false;   // LDRC's radio is turned to the pupil, and the asking goes on
static bool ElrsBuddyRadio = false; // ... it WAS turned to the pupil in this link: put back when the link ends (ElrsEnd)
static uint32_t ElrsBuddyAsks = 0, ElrsBuddyAnswers = 0, ElrsBuddyLost = 0; // (the log's figures: asks, answers, and how often the pupil's sticks were let go for want of answers)
static volatile uint32_t ElrsTickUs = 0; // (19 Dec 2026, taking turns) the instant of the timer's last tick, by micros() (ElrsSendIsr's first line): an ask's place in the period is counted from it
#ifdef ELRS_TURNS_MEASURE
// (18 Dec 2026) THE TURNS' MEASURE - AN INSTRUMENT, only in a build made with -DELRS_TURNS_MEASURE (no release, no test package has it). The bench of
// 18 Dec: with the pupil asked on LDRC's radio the module's link quality fell (lowest 31 %): two 2.4 GHz radios in one case. Malcolm's idea: TAKE TURNS -
// ask the pupil only while the module's radio is quiet. Where in the timer's period the module sends is not known: so it is measured. ON THE GROUND ONLY,
// the model heard, a cycle of 14 segments of 20 s: 0 the pupil not asked; 1 asked as ever; 2..13 asked only in one twelfth of the period (counted from the
// timer's tick). The log has one line a segment with the module's own link figures in it (ElrsTurnsLook, ElrsTurnsLine below).
static constexpr uint8_t ELRS_TURNS_BINS = 12, ELRS_TURNS_SEGS = ELRS_TURNS_BINS + 2;
static constexpr uint8_t ELRS_TURNS_PACE_MS = 10; // (19 Dec 2026) what a phase's ask tells the pupil to wait for the next one: three periods at 333 Hz and a millisecond
static constexpr uint32_t ELRS_TURNS_SEG_MS = 20000, ELRS_TURNS_SETTLE_MS = 3000, ELRS_TURNS_SKIP_MS = 2000, ELRS_TURNS_GAP_MS = 1000;
struct ElrsTurnsBook
{
    bool runs, held, turn;           // the cycle runs; its conditions hold (since heldMs); ElrsTurnsLook is asking (ElrsBuddyAsk: this call is the measure's own)
    uint8_t seg;                     // 0 quiet, 1 as now, 2.. the phases
    uint32_t heldMs, lookMs, segMs;  // (lookMs: the last look - a break in the looks begins the cycle afresh)
    uint16_t nStats;                 // the module's link-statistics frames seen (ElrsTelem.nStats)
    uint32_t phase;                  // ... and where in the timer's period that ask was decided, in microseconds
    uint32_t asks, answers, full, phaseSum, tookSum;
    uint32_t looks;                  // the looks of this segment: how far apart the passes of the link come (a twelfth of the period is 250 us)
    uint32_t n, upSum, downSum;      // the link figures of this segment, its first ELRS_TURNS_SKIP_MS left out
    int32_t rssiSum;
    uint8_t upMin, downMin;
};
static ElrsTurnsBook ElrsTurns = {};
#endif
// A PUPIL'S TRANSMITTER DOES NOT WANT ITS MODULE. The pupil's memory of the heli is set to ELRS as the master's is, with the same
// binding phrase: its module must never be powered or begun beside the master's. The transmitters talk on LDRC's radio.
static inline bool ElrsWants() { return ElrsModel && !BuddyPupilOnWireless; }
static bool ElrsLowSaid = false, ElrsLowShown = false; // (x16) the low-power warning: its sound has been made; the front page's red box has it
static uint16_t ElrsWeakLooks = 0;                     // (x17) the range walk: for how many seconds running the link has been found weak
static bool ElrsKeptWord = false; // (x13) "ELRS link kept" was written into the front page's box
static uint8_t ElrsMissingLooks = 0;                         // (x18) for how many seconds running the module has been found missing
static bool ElrsNoModuleWord = false, ElrsNoModuleSaid = false; // (x18) "No ELRS module" is in the front page's box; its sound and its log line have been made
static bool ElrsNoModuleFlip = false;                            // (x18b) the title's red: bright this second, dark the next
// (x18b; Malcolm at the bench, 20 Nov 2026: "it's small. In a field I think it needs to be bigger and more urgent looking") THE FRONT PAGE'S
// TITLE SAYS IT TOO: its top line, the page's bold face, on red - bright and dark turn about, once a second. The title is the page file's
// own text (FrontView's "Title", pages/13.json: no code of this board writes it), so its words are put back from here, and its colour by
// the page's own number for it (the screen gives that number the pilot's theme again).
#define ELRS_FRONT_TITLE "LockDownRadioControl V2"
// (x21, the second review's B1) THE TITLE IS OURS UNTIL IT HAS BEEN PUT BACK ON THE FRONT PAGE ITSELF. The screen keeps what was written
// to a box through every load of its page: a warning that ended while ANOTHER page showed (he went to put the number right; the link ended
// behind Model setup) left the title red, with its words, until the screen restarted - x18b's "NO ELRS MODULE" too. So: how often it is
// still to be put back (ElrsTitleOurs: twice, a second apart - the first may fall into the page's own loading); done here when a warning
// ends on the front page, and otherwise by ElrsTitleLook, from ElrsLink - every pass, link or no link - once the front page shows again.
static uint8_t ElrsTitleOurs = 0;
static uint32_t ElrsTitleLookMs = 0;
FLASHMEM __attribute__((noinline)) static void ElrsTitleSays(bool bright, const char *words = "NO ELRS MODULE") // (x21: ... or "WRONG MODEL NUMBER")
{
    SendCommand((char *)(bright ? "Title.bco=63488" : "Title.bco=40960"));
    SendText((char *)"Title", (char *)words);
    ElrsTitleOurs = 2;
}
// (x21) THE WRONG MODEL NUMBER (ElrsCrsf, above): the module's answers running that said "model mismatch"; its answers as last counted;
// the words stand in the front page's box and title; the sound and the log's line have been made; the title's red, turn about
static uint8_t ElrsMismatchLooks = 0, ElrsStatusUnanswered = 0; // (... and its askings running that got no answer)
static uint32_t ElrsStatusSeen = 0;
static bool ElrsMismatchWord = false, ElrsMismatchSaid = false, ElrsMismatchFlip = false;
static bool ElrsStatusDue = false; // (... one asking for the module's state is owed: set each second while a model is heard, taken when it goes)
static bool ElrsMismatchAir = false; // (... the first look while the model may fly has been made: the second review's S1)
// (x22) THE CONNECTION'S WORD WAITS FOR THE NUMBER (ElrsCrsf::wordWaits): a model was heard on the ground and has not been called connected yet;
// the module's answers running that said "no mismatch"; when the model was heard (the log's figure); since when the wait is counted (heard, or
// the number changed); when the module's state was last asked; when "Model memory found" was said (0: not for this link)
static bool ElrsWordPending = false;
// (x23) the link's number was changed on a live link, and when (ElrsCrsf::numberSettled); the search's title stands on until the found model is
// called connected; when the link's service last ran, and "it has not run" said (ElrsStuck)
static bool ElrsNumberChanged = false, ElrsAmsKeep = false, ElrsStuckSaid = false;
static uint32_t ElrsNumberMs = 0, ElrsServiceRanMs = 0;
// (x23, the third look) CONNECTED, AND NOTHING OF THE MODEL'S COMES: when it was called connected, how many of the flight controller's frames had
// come by then, and "looked at" (once a connection, ELRS_MUTE_MS behind it, on the ground)
static uint32_t ElrsSaidAtMs = 0, ElrsFcFramesThen = 0;
static bool ElrsMuteLooked = true;
static const uint32_t ELRS_MUTE_MS = 10000;
static uint32_t ElrsFcFrames() { return ElrsTelem.nBattery + ElrsTelem.nRpm + ElrsTelem.nTemp + ElrsTelem.nMode + ElrsTelem.nAttitude + ElrsTelem.customFrames; }
static bool ElrsWordOn = true; // (NOTHING IN THE TRANSMITTER WRITES THIS: it is the Mac's play's switch - its older scenes are run as they were written, the word not waiting)
static uint8_t ElrsCleanLooks = 0;
static int8_t ElrsStaleOwed = 0;                // (TEST 84) ... and its line for the log is owed (1 old from now, -1 no longer)
static ElrsCrsf::StaleWatch ElrsStale;          // (TEST 84) the module says "no receiver" time after time and its last figures go on: not the model heard (ElrsCrsf::StaleWatch)
static bool ElrsMismatchHeard = false;          // (x25) the module has said "model mismatch" under this number on this line, and has not taken it back
                                                // (ElrsCrsf::mismatchHeard): the word is not said by default. It outlives the hearing (the second round).
static bool ElrsMismatchHere = false;           // (x25, the third round) ... and an answer of THIS hearing said it (ElrsCrsf::mismatchHere): only then does the page say
                                                // "Wrong model number" on the strength of it
static bool ElrsModuleAnswers = false;          // (x25, the last review's S1) THIS MODULE HAS ANSWERED an asking on its state since the transmitter was switched on: its
                                                // unanswered askings are loss, not "it cannot answer" - no default by them (ElrsCrsf::wordWaits). IT OUTLIVES THE LINE
                                                // (written by no line's beginning or end); emptied only where the module says it is another (ElrsModuleLook)
static uint32_t ElrsModuleKeyWas = 0;           // ... what the module said it was - its name and its software (ElrsCrsf::moduleKey) - when last looked at; 0: not yet
static bool ElrsStateAnswered = false;          // (x25, the second round) the module has answered an asking on its state since this model was heard:
                                                // no default for it either - only its clean answers say the word (ElrsCrsf::wordWaits)
static bool ElrsWordHeld = false;               // ... THE WORD IS HELD: TEST 25-28's rule would have said it, this one does not (ElrsCrsf::wordHeld).
                                                // It stays so until the word is said, the hearing ends or the number changes: the log has its
                                                // line once, and the front page says so (ElrsMismatchSecond)
static bool ElrsUnsureWord = false, ElrsUnsureSaid = false; // ... the front page's box has "Number not confirmed" of ours (handed back when it ends), and
                                                // its one sound has been played (once for each time it comes, whatever the page - as x21's)
static uint32_t ElrsWordHeardMs = 0, ElrsWordMs = 0, ElrsStatusAskedMs = 0, ElrsAmsFoundMs = 0;
// (AMS FOR ELRS MODELS, stage 1 - 24 Nov 2026; the rule is with ElrsCrsf::rxModelId, the wiring with ElrsAmsPoll below) THE RECEIVER ASKED ITS NUMBER:
// the step (0 nothing; 1 it is being asked; 2 it has said, or will not: ElrsRxId); asked already for this connection, and with which memory in the
// board when that ended; since when no model is connected (0: one is); when the asking began; its words stand on the front page; the title's two
// blues, turn about; the reading of the receiver's parameters begun; a request of it lies in the timer's place; "who is there?" asked for its count
static uint8_t ElrsAmsStep = 0, ElrsRxId = ElrsCrsf::ID_NONE, ElrsRxPings = 0, ElrsAmsBroken = 0; // (... askings of this connection broken off before the receiver had said)
static bool ElrsAmsDone = false, ElrsAmsWord = false, ElrsAmsFlip = false, ElrsRxBegun = false, ElrsRxInBox = false;
static uint32_t ElrsAmsFor = 0, ElrsAmsGoneMs = 0, ElrsAmsBeganMs = 0, ElrsRxPingMs = 0;
static uint32_t ElrsConnects = 0, ElrsAmsConnect = 0; // (how many times a model has been heard for the first time - ElrsService; and the count when the asking began: an answer is only that connection's)
FLASHMEM static bool ElrsAmsHolds();
FLASHMEM static void ElrsAmsKeepEnd(); // (x23)
FLASHMEM static void ElrsAmsKeepLook(uint32_t now);
FLASHMEM static bool ElrsAmsSecond();
FLASHMEM static void ElrsRxAsk(uint32_t now, bool second);
static void ElrsTitleBack();
// (x22, the fourth review's S2) A BOX OF OURS HANDED BACK TO THE FRONT PAGE: its own writer writes "Connected" afresh at its next second - but only of a
// model that is CONNECTED (ShowComms asks LedWasGreen). Heard and not called connected, or no model at all: nobody would write it - emptied here.
FLASHMEM __attribute__((noinline)) static void ElrsBoxBack()
{
    if (LedWasGreen)
        LastConnectionQuality = 0xFFFF;
    else
        SendText((char *)"Connected", na);
}
static bool ElrsWifiWordStands(); // ("ELRS MODULE WIFI IS ON" has the title)
static bool ElrsBarTitle(); // (stage 2.1's review: "ELRS: SWITCH OFF AND ON" has the title - ElrsBarLook, below)
FLASHMEM __attribute__((noinline)) static void ElrsTitleLook(uint32_t now)
{   // (B1) a warning's title that could not be put back when it ended: put back now that the front page shows - twice, a second apart
    if (ElrsNoModuleWord || ElrsMismatchWord || ElrsAmsWord || ElrsWifiWordStands() || ElrsBarTitle() || CurrentView != FRONTVIEW || (uint32_t)(now - ElrsTitleLookMs) < 1000)
        return;
    ElrsTitleLookMs = now;
    const uint8_t left = (uint8_t)(ElrsTitleOurs - 1);
    ElrsTitleBack();
    ElrsTitleOurs = left;
}
FLASHMEM __attribute__((noinline)) static void ElrsTitleBack()
{
    SendCommand((char *)"Title.bco=2214");
    SendText((char *)"Title", (char *)ELRS_FRONT_TITLE);
    ElrsTitleOurs = 0; // (put back with the front page showing: every caller asks that first)
}
static bool ElrsStarted = false, ElrsPowered = false, ElrsLineHasRoom = false;
static bool ElrsWantLast = false;
static bool ElrsBusy = false;    // the link is being begun, ended or read: a wait inside it that comes back to ElrsLink() does not begin that again
static uint32_t ElrsNotRedMs = 0; // since when no model is heard and the light is not red (0 = not so)
static uint32_t ElrsWantSinceMs = 0, ElrsLastPassMs = 0, ElrsSecondMs = 0, ElrsRpmItemMs = 0, ElrsPingMs = 0;
static uint8_t ElrsPings = 0, ElrsNamesSaid = 0, ElrsLogNext = 4; // (ElrsLogNext: which of the bench's four lines is next; 4 = none due)
static uint8_t ElrsModulePings = 0, ElrsListLine = 0;             // the module asked how many settings it has; which line of the setting in hand the log gets next
static bool ElrsListBegun = false, ElrsListSaid = false;          // the reading of the module's settings: begun, and its last line written
static bool ElrsListInBox = false;                                // a request for a setting lies in the timer's place and has not gone out yet
// THE PAGE "ELRS settings" (ElrsView) AND A CHANGE ASKED OF THE MODULE. A change goes in three steps, each on the ground
// only: written (one frame, through the timer's place), a moment for the module to take it, and the list read again -
// what the module then says is what counts.
static ElrsCrsf::Setting ElrsSet[ElrsCrsf::SET_COUNT];            // the settings the page shows (x19: five - "Model Match" too), as the module last said them (NOT in RAM2: that is not given its initial values at the start)
static uint8_t ElrsChange = 255, ElrsChangeTo = 0;                // the setting a change is asked for, and the place of the choice wanted
static uint8_t ElrsChangeStep = 0;                                // 0 none; 1 to be written; 2 written, the module has its moment; 3 being read back
static uint8_t ElrsChangeResult = 0;                              // of the last change: 0 nothing to say; 1 taken; 2 the module kept what it had
static uint8_t ElrsChangeReads = 0;                               // how often it has been read back without the module saying the new value
static bool ElrsChangeInBox = false;                              // the frame that writes it lies in the timer's place and has not gone out yet
static bool ElrsListQuiet = false;                                // the reading in hand is a reading-back: its lines are not written to the log again
static bool ElrsListWanted = false;                               // the page was opened: the list is to be read again (the module may have been changed elsewhere)
static char ElrsModuleVersion[24] = {0};   // the module's software as its list says it ("3.6.4 CE_LBT"; ElrsCrsf::keepVersion), for the page; "" until read
static uint32_t ElrsChangeMs = 0, ElrsChangeAskedMs = 0, ElrsViewSig = 0; // when it was written; when it was asked for; what the page last showed (drawn again only when that changes)
static uint8_t ElrsPickFor = 255;                                 // the setting the picker is open for
static const uint32_t ELRS_CHANGE_SETTLE_MS = 400;                // the module's moment before the first reading-back (it tells the receiver and saves before it says the new value) ...
static const uint32_t ELRS_CHANGE_AGAIN_MS = 1000;                // ... and before each further one
static const uint8_t ELRS_CHANGE_READS = 3;                       // readings-back before "the module kept what it had" is said
static const uint32_t ELRS_CHANGE_ASK_MS = 5000;                  // a change not written within this of being asked for is dropped
// THE THROTTLE HELD. An LDRC model's throttle is channel 5, which ExpressLRS carries as ONE BIT in every switch mode but
// "16ch Rate/2" (carriesChannel5): the motor switch would be all or nothing. So for a model whose throttle is channel 5
// - or any other channel above 4: none of them goes whole in another mode's every packet (x6, ElrsCrsf::throttleHeld) -
// every frame carries "motor off" on it UNTIL THE MODULE HAS SAID that its switch mode is that one (ElrsCrsf::
// throttleHeld): from the moment the module takes the link (ElrsBegin), through every reading of its list, and whenever
// it says another mode. The front page says "Throttle held", the settings page says what to choose, and the motor
// switch put on while it is held is answered with the warning sound.
// IT CHANGES ON THE GROUND ONLY (ElrsOnTheGround): nothing here can take a running motor away, and nothing gives a
// throttle back in the air. One thing is carried over a restart IN FLIGHT (FlightGuard.h, the clock chip's stamp): that
// the module had said the one mode two seconds before - or the restart would stop the motor of a model that was flying.
// And one thing is done wherever the model is: when the model's THROTTLE CHANNEL itself changes (Model options; another
// of the module's models chosen) the rule is applied at once, in the copy (ElrsLink) - nothing runs on a throttle that
// has just moved, and a throttle moved ONTO channel 5 with the safety off would else be live on one bit.
// While a change of packet rate or switch mode is being written and read back, the module's word is "not known" (it
// may still say the old mode for a moment): held until the change is taken or kept.
// (Found by review, 14 Nov 2026: a change of packet rate turns "16ch Rate/2" into "Hybrid"; and, the same day: not known
// must mean held.)
static bool ElrsHeld = false;
static uint8_t ElrsCh5 = ElrsCrsf::CH5_UNKNOWN; // what the module last said of its switch mode (never forgotten while the list is read again)
static uint32_t ElrsBeganMs = 0;                // when the module took the link
static uint32_t ElrsLinkModel = 0;              // (x11, O2) WHOSE LINK IT IS: the number of the model in memory when the link began (on the ground it follows the model in memory)
// THE MODEL'S NUMBER (x19; the rule is with ElrsCrsf::idSaid). THE LINK'S OWN - never the model in memory's while it may fly: the id
// goes again in the air (the wire silent, the module restarted), and another memory may be read into memory behind a flying model.
static uint8_t ElrsLinkId = 0;                    // the number the module is told: the link's model's (kept where ElrsLinkModel is: at the link's beginning, and on the ground)
static uint8_t ElrsIdRead = ElrsCrsf::ID_NONE;    // the number the module SAID in the reading of its list in hand, or the last one (ID_NONE: it has not - or an id went meanwhile)
static uint32_t ElrsReadIdMs = 0;                 // the last id's moment (ElrsIdMs) as it stood when that reading began: another since, and the reading counts for nothing
static uint8_t ElrsIdOtherSaid = ElrsCrsf::ID_NONE; // the module said ANOTHER number than the link's: which (for the log's one line and the page's)
static uint8_t ElrsIdTries = 0;                   // readings in a row that did not prove the number: told and read again at once ELRS_ID_TRIES times, then every ELRS_ID_SLOW_MS
static uint32_t ElrsIdLaterMs = 0;                // ... the moment such a slow try was put off (0: none is)
static bool ElrsNumberSaid = false;               // the log's line "the module is on model number N" is written for this number
static uint8_t ElrsNumberLine = 0;                // a line about the number is owed to the log: 1 "the module is on model number N", 2 "the module says model number M ... told again"
static const uint8_t ELRS_ID_TRIES = 5;
static const uint32_t ELRS_ID_SLOW_MS = 10000;
static const uint8_t ELRS_PICK_NUMBER = 100;      // the picker is open for the model's number (not one of the module's settings)
// THE MODULE'S WIFI (16 Dec 2026; the rule is with ElrsCrsf::keepWifi): started and stopped from the page's button - asked on the picker's page, never by a
// box that waits; on the ground, the safety on, no model connected; written and read back by the one road a change has. The front page says that it is on.
static const uint8_t ELRS_PICK_WIFI_END = 102;    // ... "End the WiFi?"
static const uint8_t ELRS_PICK_WIFI = 101;        // the picker's page is open for this question (no wheel: the warning's words in its place)
// "SET IT NOW?" AT THE WRONG MODEL NUMBER (18 Dec 2026, Malcolm: "a newcomer would not know this"): one common cause is the module's own "Only this number"
// (Model Match) Off for this model while the receiver obeys this number alone. With "Wrong model number" standing on the front page, on the ground, and
// the module's word on that row PROVEN to be this number's and "Off": the question, once for each hearing of a model (and again behind a change of the
// number), on the picker's page - nothing waits in it. OK begins the row's own change to "On" (in the picker's OK, where every change of a row begins - no second place); Cancel is the front page again, the warning as it was.
static const uint8_t ELRS_PICK_MATCH = 103;       // ... the picker's page is open for "Wrong model number: switch 'Only this number' On?"
static uint32_t ElrsMatchAsked = 0;               // the hearing (ElrsConnects) the question was put up for (0: none)
static const uint32_t ELRS_WIFI_ANSWER_MS = 700;  // the module's moment to answer, before the same is asked again (ELRS_CHANGE_READS askings in all)
static const uint32_t ELRS_WIFI_START_MS = 3000;  // its WiFi starting: its line may fall silent, a last link-statistics frame may come - neither says that it is over
static const uint32_t ELRS_WIFI_GONE_MS = 2000;   // silent for longer than this later on: it has restarted or lost its power (shorter: a busy moment of its WiFi)
static const uint32_t ELRS_WIFI_DEAD_MS = 30000;  // silent for longer than this, whatever its version: there is no module to speak of ("No ELRS module" has the front page)
static const uint32_t ELRS_WIFI_STOP_MS = 15000;  // asked to stop, and no restart seen within this: not known
static uint8_t ElrsWifiNumber = 0;                // "Enable WiFi" in this module's list (0: not read since it last spoke up, or it has none)
static bool ElrsWifiOn = false;                   // asked to start, and no proof since that its radio is back
static bool ElrsWifiOut = false;                  // the frame of the asking in hand has gone out
static uint8_t ElrsWifiTries = 0;
static uint32_t ElrsWifiMs = 0;                   // when the start went out
static uint16_t ElrsWifiStats = 0;                // the module's link-statistics frames counted while it started
static bool ElrsWifiWord = false, ElrsWifiFlip = false; // the front page's box and title have it; the title's red, turn about
FLASHMEM static void ElrsWifiForget();
FLASHMEM static bool ElrsWifiSecond();
FLASHMEM static void ElrsWifiLook(uint32_t now);
FLASHMEM static void ElrsWifiPageLook();
FLASHMEM static void ElrsMatchLook(); // (18 Dec 2026: the question at the wrong model number - below, with the picker)
FLASHMEM bool ElrsWifiStands() { return ElrsWifiOn; }
FLASHMEM static bool ElrsWifiStill();
FLASHMEM static void ElrsWifiAir(uint32_t now);
static uint8_t ElrsTapRefused = 255;              // the row whose tap was refused just now (the page's line says why)
// THE DONGLE (x20; the story is with ElrsDongleTick): finding and pairing it, from the page - on the ground only, and never a box that waits
static uint8_t ElrsDongleStep = 0;                // 0 nothing; 4 the screen is letting an earlier bridge go; 1 it is joining the first bridge it hears; 2 its state asked; 3 found - the row tapped again pairs it
static uint8_t ElrsDongleResult = 0;              // of the last look: 0 nothing to say; 1 paired; 2 none found; 3 it did not answer
static uint32_t ElrsDongleMs = 0;                 // when the step in hand began
static int ElrsDongleReq = 0;                     // the request for its state (PipeHttp.h)
static uint8_t ElrsDongleMac[6];                  // ... and what it said: its board's address,
static char ElrsDongleName[24];                   // its name (the model's, as its owner called it),
static char ElrsDongleHint[64];                   // and the page's line while it stands found
static const uint32_t ELRS_DONGLE_JOIN_MS = 25000;  // the screen's own search is five rounds of 2.5 s, then the join
static const uint32_t ELRS_DONGLE_FOUND_MS = 30000; // found and not paired within this: let go
static const uint32_t ELRS_DONGLE_READ_MS = 1500;   // ... and not paired by a tap sooner than this behind "found": the row is to be READ first (the second review)
static uint16_t ElrsAlsoOff = 0;                // (x11, B3; x12: a mask, bit n = channel n + 1) EVERY channel that was the HELD throttle when the throttle channel was moved while it may fly: at motor-off too, until the ground
static bool ElrsWordStale = false;              // (x11, O3) the module was silent while we listened: what it said of its switch mode is to be asked again, on the ground
static uint32_t ElrsDeafMs = 0;                 // ... our own longest absence from its line since its last frame
// (x24) OUR ABSENCE'S ALLOWANCE, ONCE (the rule: ElrsCrsf::absenceAllowed; the routine: ElrsAwayLook) - and what the log says of it when a
// model falls silent or is given up: counted SINCE THE LINE LAST SAID A LINK-STATISTICS FRAME.
static bool ElrsAllowSpent = false;             // the allowance has been given since the line last said a link-statistics frame: not again until it does
static uint16_t ElrsAwayLinkN = 0;              // the count of such frames read (ElrsTelem.nLink) as our last return from an absence found it
static uint16_t ElrsAwayN = 0, ElrsAwayMostMs = 0; // our absences over LINE_STALE_MS since the line last said one, and the longest of them (ms; 65535: that or more)
static uint32_t ElrsAwaySaidMs = 0;             // when the line last said one, as our last return found it (the allowance writes its own time over the reader's)
// (x24, the review's S1) ... AND SINCE "Connected": the counts above begin again at every frame, so under the cure they cover the last two to
// four seconds only - a loop that stalls again and again reads x2 or x3 there, and one long absence reads the same. These say THE HABIT, at
// every disconnection: our absences over LINE_STALE_MS in the whole connection, their sum, the longest - and the channels frames that went.
static uint16_t ElrsConnAwayN = 0, ElrsConnAwayMostMs = 0; // our absences over LINE_STALE_MS since this model was called connected, and the longest (ms; 65535: or more)
static uint32_t ElrsConnAwayMs = 0, ElrsConnSent = 0;      // ... their sum (ms); and the timer's count of channels frames as it was called connected
static uint8_t ElrsThrottleWas = 255;           // the model's throttle channel as the rule last took it (255: none)
static bool ElrsHeldSaid = false, ElrsMotorWas = false;
static uint32_t ElrsSilentSoundMs = 0;          // when "no telemetry" last sounded (0: nothing to say again)
static uint32_t ElrsPowerOffMs = 0;             // THE POWER'S REST: when pin 10 last fell with the module powered, in this session (0: it has not - no rest is owed)
FLASHMEM static void ElrsViewShow();
static const uint8_t ElrsLinePin = 24; // Serial6's transmit pin: the one wire
// Serial6's own receive buffer is 64 bytes: one long frame of the module's. loop() can be away for some milliseconds
// (the screen, the card), so the port is given this as well - a full buffer would show in the log as bad CRCs that are
// not the wire's fault.
DMAMEM static uint8_t ElrsRxMore[512];

// MAY THE MODEL BE FLYING? Then nothing in this file writes to the card (a line of the log is tens of milliseconds in
// which loop() makes no new copy of the sticks) and nothing of ours takes a channel frame's place. "The motor switch is
// off" is NOT that test: an autorotation is a motor-off (LogFiles.h, B47/B48). Found by review on 14 Nov 2026, before
// any of this had flown: the bench's lines, "who is there?" and the reading of the module's settings all went by the
// motor switch alone. The transmitter's own test is the safety switch, which changes on the ground (RadiosMustBeOff,
// FlightGuard.h). Where no safety switch is defined the motor switch is all there is to go by: there, a model that is
// connected and has had its motor switch on since this link began may be flying until it is given up.
// x13: WITH A SAFETY SWITCH "may fly" IS: the safety off or the motor switch on - OR THE GROUND HAS NOT STOOD YET (ElrsCrsf::groundStood).
// Asked every pass (the door in ElrsLink). At switch-on with the safety on the ground stands at once: the safety has not been off since.
// (x13b: x13's own test) COUNTED FROM THE FIRST LOOK THAT SAW THE GROUND - not from the last that saw the air: loop() away for two seconds in
// the air and the safety on for a moment as it returned was "ground for two seconds". What was not looked at is not ground.
static bool ElrsAirSeen = false;    // the safety has been seen off (or the motor switch on) and the ground has not stood since
static bool ElrsGroundSeen = false; // ... and since then it has been seen on, without a break, from ElrsGroundMs
static uint32_t ElrsGroundMs = 0;
static bool ElrsSafetyFlies()
{
    const uint32_t now = millis();
    if (SafetyIsOff() || MotorEnabled)
    {
        ElrsAirSeen = true;
        ElrsGroundSeen = false;
        return true;
    }
    if (!ElrsAirSeen)
        return false;
    if (!ElrsGroundSeen)
    {
        ElrsGroundSeen = true;
        ElrsGroundMs = now; // the first look that saw the ground
    }
    if (ElrsCrsf::groundStood((uint32_t)(now - ElrsGroundMs)))
        ElrsAirSeen = false;
    return ElrsAirSeen;
}
FLASHMEM static void ElrsBuddySay(uint32_t now);
static bool ElrsMayFly()
{
    if (SafetyIsDefined())
        return ElrsSafetyFlies();
    return MotorEnabled || (ElrsState.green && ElrsState.motorEverOn);
}
// (TEST 84) "on the ground" for the service's one question about old figures (ElrsCrsf::StaleWatch) - in flash, and asked only while figures are
// called old: the fast memory's last block has little room (ElrsMayFly, asked there a second time, was copied into it whole: 256 bytes)
FLASHMEM __attribute__((noinline)) static bool ElrsStaleGround() { return !ElrsMayFly(); }
// One line into the log. On the ground it is written now (LogText empties the text it is given, so: a copy). While the
// model may be flying it is kept, with its time, for the transmitter's own quiet moment (DeferLogText: the safety's next
// change, the disconnection, power-off) - which keeps its first 36 characters: what may be said in the air begins with
// what matters. That store has 24 places for everything the transmitter has to say, and when it is full it writes them
// all at once, in the air: so this file takes ELRS_KEEP_MAX of them at most between two times on the ground, and counts
// what found no place (the count is said on the ground).
static const uint8_t ELRS_KEEP_MAX = 6;
static uint8_t ElrsKept = 0;
static uint16_t ElrsNotKept = 0;
FLASHMEM static void ElrsSay(const char *text, bool stamp = true)
{
    if (ElrsMayFly())
    {
        if (ElrsKept < ELRS_KEEP_MAX)
        {
            ++ElrsKept;
            DeferLogText(text, true);
        }
        else if (ElrsNotKept < 65535)
            ++ElrsNotKept;
        return;
    }
    char line[200];
    snprintf(line, sizeof(line), "%s", text);
    LogText(line, (uint16_t)strlen(line), stamp);
}

// What the rest of the transmitter asks (their prototypes are in 1Definitions.h, each use inside #ifdef ELRS_TEST):
// "is this model's link the module's?" - from the moment the model in memory is an ELRS one (before its link has begun
// too: LDRC must not ping, hold the model back for the safety switch, or count its packets in that tenth of a second).
// x11: NOT while an LDRC model is connected and may fly - then a model set to ELRS in memory changes nothing for LDRC's radio (it goes
// on, as for any other model read into memory behind a connected one), and the door does not begin (ElrsLink).
// x12: ... AND NOT ONLY WHILE IT IS CONNECTED (ElrsCrsf::ldrcHolds): a fade of three seconds is LDRC's "disconnected", and the door began
// the ELRS link behind it - LDRC silent, the heli in the air never looked for again. Looked at afresh at every asking (the door, ElrsCarries).
static bool ElrsLdrcHeld = false;      // an LDRC model has been connected and may still be flying
static uint32_t ElrsLdrcSeenMs = 0;    // when LDRC last had a model (while held)
static bool ElrsLdrcFlies()
{
    if (ElrsOn)
        return ElrsLdrcHeld = false; // (the module has the link: LDRC's radio says nothing, and has no model)
    const uint32_t now = millis();
    const bool connected = BoundFlag && ModelMatched;
    if (connected)
        ElrsLdrcSeenMs = now;
    ElrsLdrcHeld = ElrsCrsf::ldrcHolds(ElrsLdrcHeld, connected, SafetyIsDefined(), ElrsSafetyFlies() /* x13: let go when the ground has STOOD */, MotorEnabled, (uint32_t)(now - ElrsLdrcSeenMs));
    return ElrsLdrcHeld;
}
bool ElrsLowPowerShown() { return ElrsLowShown; } // (x16: Telemetry.h - neither the ESC temperature's line nor the battery check's hide writes over the red box)
bool ElrsCarries() { return ElrsOn || (ElrsWants() && !ElrsLdrcFlies()); } // (not on a pupil's transmitter: there LDRC's radio is the buddy's, as ever)
// A WAIT MAY FLY THE MODEL (DelayWithDog, a question box's loop: the sticks read and sent through it) - but not before setup()
// is over: the switches have not been read and the sticks' converter is not started (ElrsLink says the rest).
static bool ElrsSetupDone = false;
bool ElrsFlies() { return ElrsSetupDone && ElrsCarries(); }
// THE MODEL IS THERE: the module has a model on its link - heard, or silent and not yet given up (LinkState). NOT "the memory is an ELRS one"
// (ElrsCarries, ElrsFlies: true with the model switched off). 3 Dec 2026, his bench of TEST 35: "it complained that a model was connected, and
// therefore I could not change the modes. But a model is not connected" - the Options page's stick mode asked ElrsFlies(). It asks this.
FLASHMEM bool ElrsModelThere() { return ElrsState.green; }
void ElrsSetupOver() { ElrsSetupDone = true; }
// For the stamp of a model that is flying (FlightGuard.h): THE MODULE HAS SAID the one switch mode that carries channel 5. (Not
// "the throttle is not held": a throttle that is not channel 5 is never held, whatever the mode - and after a restart in flight
// that word was taken for the module's, so a throttle then moved onto channel 5 was live on one bit. The fourth review, 14 Nov 2026.)
bool ElrsModuleCarries() { return ElrsOn && ElrsCh5 == ElrsCrsf::CH5_CARRIED; }
// (x19) ... and the link's model number, plus one (0: the module has no link) - six bits of the same stamp. After a restart in flight
// the module is told THAT number again, whatever model is in memory (ElrsBegin).
FLASHMEM uint8_t ElrsStampNumber() { return ElrsOn ? (uint8_t)(ElrsLinkId + 1) : 0; }
// The front page's quality bar for such a model: the module's own figure - of the packets it sent, how many the receiver
// got, in per cent. Nothing heard: nothing.
uint16_t ElrsQuality() { return (ElrsState.green && !ElrsState.silent) ? (uint16_t)(ElrsTelem.upLq > 100 ? 100 : ElrsTelem.upLq) : 0; }
// (TEST 33) ... and its "packets per second": the packets the receiver got (ElrsCrsf::packetsGot has the rule and the reasons). Asked by
// GetFrameRate once a second, in the main loop - where the pacer's interval is written too (ElrsService): no timer reads or writes for it.
FLASHMEM uint16_t ElrsPacketsGot() { return ElrsCrsf::packetsGot(ElrsState.green && !ElrsState.silent, ElrsTelem.upLq, ElrsPacer.intervalUs); }
FLASHMEM bool ElrsPacketsKnown() { return ElrsState.green && !ElrsState.silent; } // (TEST 34) ... known only while the model is heard: a silent second is "not known", not "none got" - GetFrameRate's average leaves it out
// THE TELEMETRY PAGE OVER ELRS (x5, 17 Nov 2026; the pure part: ElrsCrsf::LinkTally and below). Telemetry.h PopulateDataView asks this
// once a second while the page shows (ShowComms): for an ELRS model the nine boxes are built here, into the page's one batch, and its
// own nine LDRC lines are skipped (no box written twice in a pass); for an LDRC model nothing - but the page's own labels put back when
// the screen may hold ours (it keeps every text through page loads). Nothing waits, nothing is read from the screen, nothing goes to
// the card. The labels go once per opening of the page (Nextion.h ScreenMarkCount: the count of this board's page commands); the
// figures every second, as LDRC's do (the screen draws only what has changed).
static ElrsCrsf::LinkTally ElrsTally;                     // since Clear: the lowest quality, the weakest signal, the link losses (ElrsService)
static uint8_t ElrsDataWords = ElrsCrsf::WORDS_UNKNOWN;  // the labels the screen holds for the page (not known at this board's start)
static uint16_t ElrsDataMark = 0;                        // ScreenMarkCount when the page was last filled
static uint16_t ElrsDataHidden = 0;                      // the number boxes hidden on it now (bit k: ElrsCrsf::DATA_BOXES[k]); a page load shows them all
FLASHMEM bool ElrsDataViewBuild()
{
    const bool elrs = ElrsCarries();
    const bool fresh = ElrsDataMark != ScreenMarkCount;
    char c[48];
    if (fresh)
        ElrsDataHidden = 0;
    ElrsDataMark = ScreenMarkCount;
    const uint8_t words = ElrsCrsf::wordsDue(elrs, fresh, ElrsDataWords);
    if (words)
    {
        for (uint8_t k = 0; k < ElrsCrsf::DV_BOXES; ++k)
            if (ElrsCrsf::wordsCommand(k, words, c, sizeof(c)))
                BuildNextionCommand(c);
        ElrsDataWords = words;
    }
    if (!elrs)
        return false; // (a box hidden for an ELRS model on this very page is shown behind LDRC's own lines: ElrsDataViewUnhide)
    ElrsCrsf::DataFigures f;
    ElrsCrsf::dataFigures(ElrsTelem, ElrsTally, ElrsState.green && !ElrsState.silent, f);
    for (uint8_t k = 0; k < ElrsCrsf::DV_BOXES; ++k)
    {
        const bool hide = (f.hide >> k) & 1, hidden = (ElrsDataHidden >> k) & 1;
        if (hide && !hidden)
        {
            ElrsCrsf::visCommand(k, false, c, sizeof(c));
            BuildNextionCommand(c);
        }
        if (hide)
            continue;
        ElrsCrsf::valueCommand(k, f, c, sizeof(c));
        BuildNextionCommand(c);
        if (hidden)
        {   // (the figure first, then the box shown with it)
            ElrsCrsf::visCommand(k, true, c, sizeof(c));
            BuildNextionCommand(c);
        }
    }
    ElrsDataHidden = f.hide;
    return true;
}
// ... and, for an LDRC model, at the end of the page's batch: a number box hidden for an ELRS model ON THIS VERY PAGE (the model changed
// under it, no page command between - a page load shows every box) is shown again - behind LDRC's own figure for it, which went in while
// it was hidden (the screen does not draw a hidden box): one drawing, with the right figure. Nothing at all in every other case.
FLASHMEM void ElrsDataViewUnhide()
{
    char c[16];
    for (uint8_t k = 0; ElrsDataHidden && k < ElrsCrsf::DV_BOXES; ++k)
        if ((ElrsDataHidden >> k) & 1)
        {
            ElrsCrsf::visCommand(k, true, c, sizeof(c));
            BuildNextionCommand(c);
            ElrsDataHidden &= (uint16_t)~(1u << k);
        }
}
// The page's Clear (main.cpp ZeroDataScreen): what is kept "since Clear" starts again - in the air too (it is three numbers).
FLASHMEM void ElrsDataViewClear() { ElrsTally.clear(); }
// Model options (MenuOptions.h): the page keeps the switch and its label hidden by itself (its own start-up lines), so a
// transmitter without this code shows nothing of it.
// (TEST 51: kept whole - without the lines that showed "Find model ..." it was small enough to be built into RXOptionsViewStart, in the fast memory.)
FLASHMEM __attribute__((noinline)) void ElrsOptionShow()
{
    SendCommand((char *)"vis l_t6,1");
    SendCommand((char *)"vis c4,1");
    SendValue((char *)"c4", ElrsModel ? 1 : 0);
    SendCommand((char *)(ElrsModel ? "vis bElrs,1" : "vis bElrs,0")); // "ELRS settings ..." (an older page file has none, and nothing happens)
    SendValue((char *)"elr", ElrsModel ? 2 : 1); // (17 Dec 2026) kept by the screen: it draws the page again by itself when its keyboard closes (Note, a number), and shows them by this
    // (TEST 51) "Find model ..." (bFind, hidden by the page itself) is no longer shown: the ELRS search is gone
}
FLASHMEM void ElrsOptionSet(uint32_t v) // (the box's answer, asked by Model options with its own last boxes: MenuOptions.h ReadRXOptionsView)
{
    if (v > 1) // (a reply that never came, 65535, keeps it as it was)
        return;
    const bool want = (v == 1);
    if (want == ElrsModel)
        return;
    // x7: NOT WHILE THE MODEL IN MEMORY MAY FLY. Off: the module would be given up (ElrsLink holds that door too - this keeps the
    // model's record true as well). On: LDRC's radio says nothing from the moment a model is set to ELRS (ElrsCarries) - a connected
    // LDRC model with its safety off, or its motor switch on (or with no safety switch at all), would be dropped.
    const bool ldrcMayFly = ElrsLdrcFlies(); // (x12b: the door's own word - an LDRC model that WAS connected may be flying through a fade; it asked "connected now")
    if (want ? ldrcMayFly : (ElrsOn && ElrsMayFly()))
    {
        if (want)
            DeferLogText(PSTR("ELRS: receiver kind KEPT (may fly)"), true); // (x8: an LDRC model that may fly - ElrsSay's own test knows only the module's link, and wrote to the card at once)
        else
            ElrsSay(PSTR("ELRS: receiver kind KEPT (may fly)")); // (kept for the log's quiet moment while it may fly: its first 36 characters)
        PlaySound(WHAHWHAHMSG); // (x8: a warning, not an announcement - whatever "announce connected" says, as "No telemetry" with the motor switch on)
        return;
    }
    ElrsModel = want;
}

FLASHMEM static void ElrsHearSay(); // (2.1a: below, with the hearing's counts)
// (TEST 31, 1 Dec 2026) THE MODULE'S POWER KEPT THROUGH A RESTART OF THE TRANSMITTER. The module's power now goes through the switch that pin 10
// works (fitted in the bench transmitter on 1 Dec 2026). When the Teensy restarts - its watchdog, a software reset, every firmware install -
// the pin is nobody's, the switch lets go about 0.13 s later, and until this day the pin went high again only in setup() (ElrsPowerEarly):
// over a second after the reset. So a restart IN FLIGHT restarted the module too - its own start, and the 0.4 s of "who is there?" it
// needs before it speaks to a handset it has not seen (a module that kept its power speaks in 4 to 5 ms: the bench, 27 Nov 2026).
// "PIN 10 IS HIGH FOR A MODULE" IS REMEMBERED IN A NOTE THAT OUTLASTS A RESTART and not a power cut. ONE STATE OF IT SAYS "HIGH"; ANYTHING ELSE
// SAYS NOT. THE NOTE FOLLOWS THE PIN - FOR A LINK:
//  - written "high" where pin 10 goes HIGH (ElrsPowerOn) - but not for a check of the search's settings: through a check it stays empty,
//    pin 10 high or not, and a restart there takes the module's power as it always did;
//  - emptied where pin 10 goes LOW (ElrsLineOff: the one place);
//  - emptied at a clean power-off (1Definitions.h CrumbClear: memory can keep its charge for seconds without power);
//  - emptied when a start finds it saying "high" for a model that is not an ELRS one (ElrsPowerEarly: a note can lie).
// It is NOT tied to "flying": every restart with an ELRS model in memory - each firmware install is one - takes the road a restart in flight
// takes. A road used only in a fault is a road nobody has tried. And a module that keeps its power through a restart on the ground is what
// every transmitter WITHOUT the switch has at every restart: the link's start already expects it (a start may be the Teensy's alone - the
// module was not switched off by it; the id told three times whatever the number, ElrsService).
// (TEST 32, 1 Dec 2026) WHERE THE NOTE LIVES. TEST 31 kept it in a register of the chip's clock domain (SNVS_LPGPR3) - and on the bench, the
// same evening, THE REGISTER DID NOT HOLD THROUGH A RESTART: installed twice with an ELRS model's link up, the second start said "module
// power ON" and "module spoke after 405 ms" (and in every log, 62 starts of 62 behind a software reset say "crumb 0": registers 0 to 2 had
// not come back either). So: TWO WORDS OF ORDINARY MEMORY THAT THE START DOES NOT CLEAR, as the Teensy's core keeps its own crash report -
// the one value, and beside it its complement: "high" = both words right, anything else = not (memory that lost its power for a
// moment, another program's leavings, half a write: not).
//  - THE PLACE: 0x2027FF60, the 32 bytes under the core's own block (its crash report is "the top 128 bytes" of this memory, 0x2027FF80 to
//    0x2027FFFF: what the core trusts to come through a reset is next door). The core's start copies the code to the fast memory at 0,
//    copies and zeroes the variables at 0x20000000 (its startup.c: memory_copy twice, memory_clear once) and no more: this memory, at
//    0x20200000, it leaves as the reset found it. NOT a variable of ours placed by the linker (DMAMEM), though the start leaves those
//    alone too: they stand at the BOTTOM of this memory (this file's own at 0x20200150 and 0x202039F0 in the build of 1 Dec 2026), and
//    the bottom 32 kB are the chip's own start-up program's (a program handed to it must stand at 0x20208000 or above - the core's usb.c
//    does so). Whether it writes there at an ordinary reset nobody here can say; the top is where the core's own note has always lived.
//  - THE HEAP has this memory from the end of the linker's variables up to its very top, the core's block and this place included. Its
//    break moves 4 kB at a time, so it passes this place with about 443 kB given out (the transmitter's own use is some kB: the card's
//    file objects, sscanf, printf - small and short-lived). From then on the place is the heap's, and ElrsPowerNote refuses a writing
//    AND an emptying: THE NOTE KEEPS THE LAST VALUE IT WAS GIVEN - nothing has written over the 8 bytes, and nothing does unless a
//    block's owner writes there. It does NOT say "not" by itself (the review of TEST 32, finding 1). What the next start then does:
//      left "high", and the link then ended on the ground (pin 10 low, the emptying refused - at a clean power-off too): the hook raises
//        pin 10 for a module that was off. An ELRS memory: taken over, and the log's "KEPT" is NOT TRUE of it - the module is cold, and
//        the start's own line says so ("module spoke after 400 ms", not 5). Any other memory: put off again in setup, and emptied
//        THERE - a start begins the heap afresh, far below this place - so the start after that is as before this day.
//      left "not", and a link then begun (the writing refused): a restart loses the module's power, as before this day.
//    None of it is worse than before this day; and with a number check in hand it is TEST 31's first finding again (ground only).
//  - THE CACHE: this memory is written through the processor's cache, and a reset does not empty the cache into it. Each write is
//    pushed out at once (as the core does for its crash report), so the memory itself holds what was last written.
//  - Its place is the same in every build: a note left by another build of this file is read as its own (a foreign build writes nothing
//    here). Whatever it says, a start has only the two roads of ElrsPowerEarly.
#ifndef ELRS_NOTE_AT // (on the Mac the play puts two words of its own here: dev/test_elrs)
#define ELRS_NOTE_AT 0x2027FF60u
#if defined(__IMXRT1062__)
static_assert(ELRS_NOTE_AT % 32 == 0 && ELRS_NOTE_AT + 32 == 0x2027FF80u, "the note has one row of the cache to itself, right under the core's crash report (the top 128 bytes of this memory)");
#endif
#endif
#define ELRS_NOTE ((volatile uint32_t *)ELRS_NOTE_AT)
extern "C" char *__brkval; // (the core's: how far up the heap has come)
static const uint32_t ELRS_POWER_KEPT = 0x454C5231; // ("ELR1") the note's first word for "pin 10 is high for a module" - its second is the complement
// THE NOTE WRITTEN - "high", or emptied: both words, and pushed out of the cache into the memory itself. Not where the heap has come up
// to it (above). Called where pin 10 changes, and at a clean power-off: never in a pass.
__attribute__((noinline)) FLASHMEM static void ElrsPowerNote(bool high)
{
    if ((uintptr_t)__brkval > (uintptr_t)ELRS_NOTE_AT)
        return;
    ELRS_NOTE[0] = high ? ELRS_POWER_KEPT : 0;
    ELRS_NOTE[1] = high ? ~ELRS_POWER_KEPT : 0;
    arm_dcache_flush_delete((void *)ELRS_NOTE_AT, 8);
}
FLASHMEM void ElrsPowerNoteClear() { ElrsPowerNote(false); } // (1Definitions.h CrumbClear: a clean power-off)
static uint32_t ElrsHookUs = 0;      // how far into this start the hook ran, by micros() - the core's clock, which begins a few ms behind the reset itself (the chip's own start is not in it)
static bool ElrsKeptAtStart = false; // the hook found the note saying "high" and raised pin 10 again: looked at ONCE, by ElrsPowerEarly
// THE HOOK: the Teensy's core calls this in its own start (startup.c: a weak routine of that name, empty until now, and nothing else in the
// transmitter or its libraries gives one) - when the memory, the clocks and the fast pins are set up, BEFORE its 300 ms wait for USB: some
// ms behind the reset, where the switch holds 0.13 s. (NOT MEASURED HERE: what the chip does between the reset and the core's clock - its
// own ROM, the copying of the code - is in no figure this file can take. The bench says whether the power was truly kept: the start's
// own line, "module spoke after 5 ms" - a module that lost it needs 400.) The note says "high": THE LEVEL FIRST, THEN THE PIN MADE AN
// OUTPUT - so it is never driven low, not for a microsecond. Nothing else: no object of C++ is built yet (the two words it writes are plain
// ones, zero from the start's own clearing of memory), and what the start then does about it is ElrsPowerEarly's, in setup(), when the
// model in memory is known. If the hook is ever too slow for the switch, the module has lost its power for a moment and starts again -
// EARLIER than ElrsPowerEarly would have started it: never worse than before this day.
extern "C" FLASHMEM void startup_middle_hook(void)
{
    ElrsHookUs = micros();
    if (ELRS_NOTE[0] == ELRS_POWER_KEPT && ELRS_NOTE[1] == ~ELRS_POWER_KEPT)
    {
        digitalWriteFast(ElrsCrsf::POWER_PIN, HIGH);
        pinMode(ElrsCrsf::POWER_PIN, OUTPUT);
        ElrsKeptAtStart = true;
    }
}
// ---- (STAGE 2.1's REVIEW, P1 (b), 4 Dec 2026 - the rule is with ElrsCrsf::barBlocks) "BARRED": A PREPARE HAS WRITTEN, AND IT IS NOT PROVEN THAT THE MODULE
// WAS NOT "CONNECTED" WHEN IT READ THE WRITE. The module may hold "obey number 62 only" for the next receiver that links to it, until it loses its power.
// WHERE THE MARK LIVES: ONE BYTE OF THE CHIP'S EEPROM, ELRS_BAR_ADDR - beside the one other byte this transmitter keeps there (FlightGuard.h
// OFF_REASON_ADDR, 4200: "why it went off"). It outlasts every restart AND every power cut; what tells the two apart is the chip's own record of what
// reset it (SRC_SRSR, read once a start by FlightGuard.h ReadWhyOff into LastResetCause - the "rst=0x1" of the log's "Started: power on"): a start that
// is a POWER-ON finds the mark and takes it down (the transmitter was switched off: the module's power went with it, pin-10 switch or none); any other
// start - an update's restart, a fault's, the watchdog's - leaves it up, because the module kept its power, or may have. NOT the power note's memory
// (it can keep its charge through a short power cut, and the heap can take it), and not the clock chip's (it outlasts a power cut and says nothing of one).
// (Whether pin 10 switches this module's power is known to nobody here - a slow first word behind the knock is also what a module that kept its power
// and turned its line over shows - so "cycle its power by pin 10 and go on" is NOT built: every transmitter is barred until it is switched off and on.
// With the switch the module has in truth forgotten already; the words ask for the same switching-off that every prepare asks for anyway.)
// (TEST 51, 10 Dec 2026: THE PREPARE IS GONE - NOTHING IN THIS BUILD PUTS THE MARK UP ANY MORE. Kept: the reading of it, for a transmitter that holds it
// from a prepare of TEST 43 to 49 that was broken off. Everything that reads it is as it was.)
// WHO WRITES IT: ElrsBarNow alone, once a start, where that start is a power-on: DOWN (read back). WHO ASKS IT: ElrsPowerOn's first line (every line of
// ours begins with the power's step: the link's - ElrsBegin, the service - and the start's own), ElrsPowerEarly (a module whose power the start's hook
// kept is NOT taken over while barred), ElrsViewHint and ElrsBarLook (its words). Not ElrsLink, not the service, not the timer.
#if defined(__IMXRT1062__) // (on the Mac the play has a chip of its own: dev/test_elrs)
#include <EEPROM.h>
#endif
extern uint32_t LastResetCause; // (FlightGuard.h, which stands behind this file: what reset the chip - bit 0 power-on)
#define ELRS_BAR_ADDR 4201
// (the second review's S1, 4 Dec 2026) EVERY WRITE OF THE MARK IS READ BACK, AND WHAT THIS BOARD BELIEVES IS WHAT THE CHIP THEN SAYS - never what was meant:
//  - a taking-down that did not hold (at a power-on start, at a prepare's ends): BARRED all the same, with the bar's words, and said (ElrsBarStuck);
//  - a putting-up that did not hold: the prepare ends there, before its write ("chip memory" - nothing written).
// THE INVARIANT THIS GIVES: IN A START WHOSE CHIP HOLDS THE MARK, NO LINE OF AN ELRS LINK IS EVER UP. For: such a start is barred from its first
// asking (the chip said the mark, or a clearing was read back as not taken), every line begins with ElrsPowerOn's step, and the mark goes up later only
// in a prepare - which has ended the link, and bars from there. AND SO A RESTART IN FLIGHT OF AN ELRS MODEL NEVER MEETS A MARK, whatever the flight's
// stamp says or fails to say: its link was up in the start before, so that start's chip held no mark, and nothing puts one up while a link is up. The
// stamp's exception (ElrsCrsf::barBlocks, asked with "the stamp says an ELRS link was flying") is therefore for a pair that cannot be - a chip that
// read back a clearing it then did not keep; there: control first.
static uint8_t ElrsBarState = 0;  // 0: not asked yet in this start; 1: not barred; 2: BARRED
static bool ElrsBarEnded = false; // this start found the mark and, being a power-on, took it down - read back: said once (ElrsPowerEarly)
static bool ElrsBarStuck = false; // ... or the chip did NOT take a taking-down (read back): barred, and said so (ElrsPowerEarly, ElrsBarLook)
FLASHMEM __attribute__((noinline)) static bool ElrsBarNow()
{
    if (!ElrsBarState)
    {   // ONCE A START: the mark as the chip kept it - and a power-on ends it, IF THE CHIP THEN SAYS SO
        const uint8_t stored = EEPROM.read(ELRS_BAR_ADDR);
        ElrsBarState = ElrsCrsf::barAtStart(stored, LastResetCause) ? 2 : 1;
        if (stored == ElrsCrsf::BAR_MARK && ElrsBarState == 1)
        {
            EEPROM.write(ELRS_BAR_ADDR, 0);
            if (EEPROM.read(ELRS_BAR_ADDR) == ElrsCrsf::BAR_MARK)
            {
                ElrsBarState = 2; // THE CLEARING DID NOT HOLD: the mark is in the chip - barred for this start as for any that finds it
                ElrsBarStuck = true;
            }
            else
                ElrsBarEnded = true;
        }
    }
    return ElrsBarState == 2;
}
// (the second review's M4) THE MARK ASKED RIGHT BEHIND THE CHIP'S RESET RECORD (setup: ReadWhyOff reads AND clears that record): a restart of this board
// later in setup - the watchdog, the firmware trial's way back - finds a record that is no power-on, and a mark not yet taken down would stand though
// the module had truly lost its power.
FLASHMEM void ElrsBarAtStart()
{
    ElrsBarNow();
}
// ITS WORDS, WHICH STAY: once a second while it is barred and the memory in the board is an ELRS one (an LDRC memory's link is LDRC's radio: nothing of
// this stands in its way, and its front page is its own) - the front page's box and, big and on red, its title; ONE sound and one line in the log for
// each start it is found barred in. The page "ELRS settings" has them on its line (ElrsViewHint). Called every pass of the main loop (ElrsAmsPoll - TEST 51: it was the check's poll's first line).
static bool ElrsBarWord = false, ElrsBarSaid = false, ElrsBarFlip = false;
static uint32_t ElrsBarLookMs = 0;
static bool ElrsBarTitle() { return ElrsBarWord; }
FLASHMEM __attribute__((noinline)) static void ElrsBarLook(uint32_t now)
{
    // (the second review's M1) ... AND NOTHING IS SAID OR SHOWN WHILE A MODEL MAY FLY, OR A LINE IS UP (the pair that cannot be - a mark and a flying link: the
    // pilot who is flown on is told nothing he cannot act on; an LDRC model flown with an ELRS memory read in behind it the same). The words it had put up go.
    if (!ElrsBarNow() || !ElrsModel || ElrsMayFly() || ElrsStarted)
    {
        if (ElrsBarWord)
        {   // no longer barred (never in one start: a power-on ends it) or the memory in the board is no ELRS one: the box and the title back
            if (CurrentView == FRONTVIEW)
            {
                ElrsBoxBack();
                ElrsTitleBack();
            }
            ElrsBarWord = false;
        }
        return;
    }
    if ((uint32_t)(now - ElrsBarLookMs) < 1000)
        return;
    ElrsBarLookMs = now;
    if (!ElrsBarSaid)
    {
        ElrsBarSaid = true;
        PlaySound(WHAHWHAHMSG);
        if (ElrsBarStuck) // (the second review's S1)
            ElrsSay(PSTR("ELRS: BARRED - THE CHIP DID NOT TAKE THE CLEARING of the mark (read back): NO ELRS LINK. Switch OFF and ON again; if this line comes again, do not fly an ELRS model"));
        else
        ElrsSay(PSTR("ELRS: BARRED - an older test build's prepare wrote to the module, not proven clean: NO ELRS LINK until the transmitter has been switched OFF and ON (the module must lose its power)"));
    }
    if (CurrentView != FRONTVIEW)
        return;
    char box[12], words[20]; // (the words from flash: RAM1 has no room to give)
    snprintf(box, sizeof(box), PSTR("Connected"));
    snprintf(words, sizeof(words), PSTR("Switch OFF and ON"));
    SendText(box, words);
    ElrsBarFlip = !ElrsBarFlip;
    ElrsTitleSays(ElrsBarFlip, PSTR("ELRS: SWITCH OFF AND ON"));
    ElrsBarWord = true;
}
// The module's power, on (pin 10 high works the switch; with no switch fitted nothing happens, and the module's own
// supply does the job). Said in the log, so the bench can see it.
FLASHMEM static void ElrsPowerOn()
{
    // (stage 2.1's review, P1 (b)) BARRED: NO POWER'S STEP, AND SO NO LINE - the link's, a check's, the start's own - until this board has started by a
    // power-on (ElrsBarNow). On the ground or not: nothing is flown from a module that is given no line. BUT NEVER AFTER A RESTART IN FLIGHT
    // (ElrsCrsf::barBlocks: a mark and a flying link cannot both be true - and if both ever stand, control first).
    if (ElrsCrsf::barBlocks(ElrsBarNow(), FlightRestart && FlightRestartElrsId != 0)) // (... an ELRS link's: the stamp says its number)
        return;
    // (stage 2.0) THE POWER'S REST, ON THE GROUND: not given again while its last fall is under POWER_REST_MS old - the module must have
    // forgotten all it knew (a channels frame it has had is what its radio may send). Whoever asked asks again: the link's service in its next
    // pass. NEVER A WAIT WHEN IT MAY FLY (asked only when a rest is owed), and none at a start of the transmitter itself - a restart in
    // flight too: nothing has fallen in this session. (TEST 51: the wire's rest behind a check went with the check - nothing owed it any more.)
    if (ElrsCrsf::powerRests(ElrsPowerOffMs, millis()) && !ElrsMayFly())
        return;
    pinMode(ElrsLinePin, INPUT_PULLDOWN); // the wire's rest - an inverted line's: LOW - from this moment (THE MODULE'S OWN START: it votes on what the wire does while it waits)
    pinMode(ElrsCrsf::POWER_PIN, OUTPUT);
    digitalWriteFast(ElrsCrsf::POWER_PIN, HIGH);
    // (TEST 31, 1 Dec 2026) THE NOTE FOLLOWS THE PIN: high - a restart of the Teensy from here on gives the module its power back in a few
    // ms (the hook, above). (TEST 51: always - the one exception was a check of the search's settings, and there is none now.)
    ElrsPowerNote(true);
    ElrsPowered = true;
    ElrsPowerOnMs = millis();
    ElrsHearSay(); // (2.1a: the line of a hearing that the link's end closed - here, beside a line that is said anyway)
    #ifdef ELRS_TEST_CHATTY
    ElrsSay(PSTR("ELRS: module power ON (pin 10 high); the serial line starts in 0.3 s - chatty log (ELRS test build)"));
#else // (TEST 14: the quiet build says which it is, once a switch-on - the version text is the release's)
      // (3 Dec 2026, his word: the log's lines begin "ELRS:", no longer "ELRS test:". THE TEST BUILD'S MARK IS NOW HERE ALONE - "ELRS test build", in both
      //  lines: the release tool refuses a package that holds "ELRS test" (dev/release_v1b.py TEST_BUILD_MARKS). A release says neither.)
    ElrsSay(PSTR("ELRS: module power ON (pin 10 high); the serial line starts in 0.3 s")); // (B215: the release's line - no test build's sign; dev/release_v1b.py knows a build WITH the driver by "ELRS: module power", and a test build by "ELRS test")
#endif
}
// setup(), as soon as the model in memory is known and the clock is read: THE POWER of a model set to ELRS, at once. The
// link itself waits for setup's end (ElrsLink says why), but the module takes a second or two of its own to start - and
// after a restart IN FLIGHT, with its power worked by pin 10, that time came on top of setup's (the sixth review, 14 Nov
// 2026). Nothing is sent to it meanwhile: a module with power and no frames does nothing.
// (TEST 31, 1 Dec 2026) ... AND A MODULE WHOSE POWER THE HOOK KEPT THROUGH THIS RESTART (ElrsKeptAtStart: pin 10 is high already, since a few
// ms behind the reset) IS TAKEN OVER AS IT STANDS, not switched on a second time:
//  - the model in memory is an ELRS one: the wire's pin as ElrsPowerOn sets it, "powered", and the power's moment is NOW - the line may
//    start POWER_SETTLE_MS from here as behind any power-on, and setup() lasts over two seconds from here, so it starts when setup ends, as
//    it always has. Neither rest is owed (nothing fell in this session). The note goes on saying "high": the pin is. If the hook was
//    too slow and the module did lose its power, it has been starting since the hook - sooner than from here - and the link's start asks
//    nothing of it by the clock: "who is there?" goes until it speaks (the knock), as to a module just switched on.
//  - the model in memory is NOT an ELRS one. The note follows the pin, and for such a model the pin is low - but for a link KEPT
//    because its model may fly while another memory was read in behind it (x7: pin 10 stays high), and for a note that lies (the power
//    gone for a moment and the memory's charge kept; another firmware in between). No link is begun for this memory either way, so: the power off again, by
//    the one routine that takes it (ElrsLineOff: pin 10 low, the note emptied, the fall noted - the power's rest is owed from here).
//    "May it fly?" is NOT asked: in setup() the switches are not read yet, and the answer would be the safety switch's first word, not
//    the model's. Nothing a model has is taken by it: before this day pin 10 was nobody's from the reset in such a start, and the
//    module's power gone 0.13 s behind it.
// The hook's word is used once. Without it: exactly as before this day.
// ONE LINE FOR THE LOG EITHER WAY, ITS FIGURE EARLY: how far into the start the hook ran. In setup() the safety switch has not been read yet, so a
// transmitter that has one "may fly" here, and the line is kept for the ground - cut to its first 36 characters ("module power ON (pin 10 h" is
// all the bench's logs have of a start's line: 27 Nov 2026). The figure stands inside those.
__attribute__((noinline)) FLASHMEM static void ElrsLineOff(); // (below)
FLASHMEM void ElrsPowerEarly()
{
    // (stage 2.1's review, P1 (b)) THE MARK, ASKED FIRST IN EVERY START (the chip's reset record has been read: setup's ReadWhyOff stands before this) -
    // a power-on has ended it: said. Still barred: a module whose power the hook kept is put off again, as for a memory that is no ELRS one
    const bool held = ElrsCrsf::barBlocks(ElrsBarNow(), FlightRestart && FlightRestartElrsId != 0);
    // (B215, the review's S2) A RESTART IN FLIGHT RESUMES THE LINK THE STAMP SAYS WAS FLYING, WHATEVER MEMORY IS IN THE BOARD. The stamp names
    // no ELRS link (FlightRestartElrsId 0): the model in the air is LDRC's. If a memory set to ELRS had been read in behind it (x11: the latch
    // ElrsLdrcHeld kept LDRC's radio), the restart forgot the latch - this start read the ELRS memory, the module had the link, and LDRC
    // said nothing more to a model in the air. So the latch starts HELD: LDRC's radio goes on from the first pass (ElrsLink, below),
    // the module is given no power and no line, and the latch lets go by its own rule (ldrcHolds: the ground has stood; with no safety
    // switch the motor switch off and no model for LDRC_GIVEN_UP_MS).
    // (Both of the stamp's ELRS words are asked: its number - 0 with no ELRS link, ElrsStampNumber - and "the module carried channel 5".)
    const bool ldrcWasFlying = FlightRestart && FlightRestartElrsId == 0 && !FlightRestartElrsCarried;
    if (ldrcWasFlying)
    {
        ElrsLdrcHeld = true;
        ElrsLdrcSeenMs = millis();
    }
    if (ElrsBarEnded)
    {
        ElrsBarEnded = false;
        ElrsSay(PSTR("ELRS: BARRED no longer - this start is a power-on: the module lost its power with the transmitter"));
    }
    if (ElrsKeptAtStart)
    {
        ElrsKeptAtStart = false;
        ElrsPowered = true; // (IT HAS ITS POWER: the hook gave it - whichever of the two follows)
        char l[190];
        if (ElrsWants() && !held && !ldrcWasFlying)
        {
            pinMode(ElrsLinePin, INPUT_PULLDOWN); // (the wire's rest, as ElrsPowerOn sets it)
            ElrsPowerOnMs = millis();
            snprintf(l, sizeof(l), PSTR("ELRS: module power KEPT (%lu.%lu ms into the start: pin 10 high again, through the restart)"), (unsigned long)(ElrsHookUs / 1000), (unsigned long)(ElrsHookUs % 1000 / 100));
        }
        else
        {
            ElrsLineOff();
            snprintf(l, sizeof(l), PSTR("ELRS: module power OFF (%lu.%lu ms into the start pin 10 was high again, through the restart - but the model in memory is not an ELRS one, or this is a buddy pupil)"), (unsigned long)(ElrsHookUs / 1000), (unsigned long)(ElrsHookUs % 1000 / 100));
            if (ElrsWants()) // (... or it is, and BARRED: stage 2.1's review)
                snprintf(l, sizeof(l), PSTR("ELRS: module power OFF (%lu.%lu ms into the start pin 10 was high again, through the restart - but BARRED: no line until a power-on)"), (unsigned long)(ElrsHookUs / 1000), (unsigned long)(ElrsHookUs % 1000 / 100));
        }
        ElrsSay(l);
    }
    if (ElrsWants() && !ElrsPowered && !ldrcWasFlying) // (not a pupil's)
        ElrsPowerOn();
}

// THE TIMER: one frame, from the finished copy only, and the period for the frame after next. A few microseconds; it
// never waits (a frame that would not fit the serial buffer whole is skipped and counted, not queued).
FASTRUN void ElrsSendIsr()
{
    ElrsTickUs = micros(); // (19 Dec 2026, taking turns) when this tick came: the pupil is asked at its own place in the period (ElrsBuddyAsk)
    const uint32_t p = ElrsPacer.nextPeriodUs();
    if (p != ElrsLoadedUs)
    {
        ElrsTimer.update(p); // the timer takes it up at its next reload
        ElrsLoadedUs = p;
    }
    const uint32_t ms = millis();
    if (!ElrsCrsf::sticksFresh(ElrsCopyMs, ms))
    {
        ++ElrsHeldBack; // loop() is away: nothing is sent, and the receiver's failsafe is left to act
        return;
    }
    uint8_t f[ElrsCrsf::RC_FRAME_LEN];
    uint8_t len;
    uint8_t kind = 0; // 0 the channels; 1 a frame loop() left ("who is there?", a setting, the model id); 2 the knock
    if (ElrsKnock)
    {   // THE KNOCK (THE MODULE'S OWN START): only while loop() makes its copies (the test above); ended here by the bytes unread or by the clock
        bool knocking = true, timedOut = false;
        kind = ElrsCrsf::knockStep(knocking, timedOut, Serial6.available(), ElrsKnocks, (uint32_t)(millis() - ElrsKnockVotesMs));
        if (timedOut)
            ElrsKnockTimedOut = true;
        if (!knocking)
            ElrsKnock = false;
    }
    if (kind == 2)
    {
        ElrsCrsf::buildPing(f);
        len = ElrsCrsf::PING_LEN;
    }
    else if ((len = ElrsOtherLen) != 0)
    {   // "who is there?", once, in place of this period's channels (loop() left it; the next period has the channels again)
        if (len > sizeof(ElrsOther))
            len = sizeof(ElrsOther);
        for (uint8_t i = 0; i < len; ++i)
            f[i] = ElrsOther[i];
        kind = 1; // (the place is emptied below, when the frame has been written: one that found no room is not booked as gone)
    }
    else
    {
        if (ElrsIdFirst)
        {   // (B215, M1) A NEW NUMBER'S ID GOES FIRST: no channels frame of the new memory until it has gone and the module has had its
            // moment. Counted down here whatever happens, so it ends by itself (ELRS_ID_FIRST_MOST periods at the most). Set on the ground
            // only (ElrsNewNumber); 0 at every start of a line - a restart in flight never meets it.
            --ElrsIdFirst;
            return;
        }
        uint16_t ch[16];
        for (uint8_t i = 0; i < 16; ++i)
            ch[i] = ElrsChannels[i];
        ElrsCrsf::buildRcFrame(ch, f);
        len = ElrsCrsf::RC_FRAME_LEN;
    }
    if (Serial6.availableForWrite() >= (int)len)
    {
        Serial6.write(f, len);
        if (ElrsWireMs != 0 && ElrsCrsf::idAgainDue((uint32_t)(ms - ElrsWireMs)))
            ElrsWireGap = true; // THE WIRE WAS SILENT (x8): whatever kept the frames back - loop() away, no copy made, no room - the module may have dropped its handset
        ElrsWireMs = ms ? ms : 1;
        if (kind == 2)
        {
            if (++ElrsKnocks == ElrsCrsf::KNOCK_VOTES)
                ElrsKnockVotesMs = millis();
        }
        else if (kind == 1)
        {
            ElrsOtherLen = 0; // gone: the place is free (loop() looks at it, and leaves the next one, only with the interrupts closed)
            ++ElrsOtherSent;
        }
        else
            ++ElrsSent;
    }
    else
        ++ElrsSkipped;
}

// The bench's lines, every 5 s: ONE LINE A PASS (a line is a write to the card, some milliseconds during which loop() makes
// no new copy of the channels). k = which of the four; false when that one has nothing to say.
FLASHMEM static bool ElrsLogLine(uint8_t k)
{
    using namespace ElrsCrsf;
    char line[300];
    const uint32_t now = millis();
    const bool link = linkHeard(ElrsTelem, now);
    if (k == 0)
        snprintf(line, sizeof(line), PSTR("ELRS: sent %lu (skipped %lu), bytes in %lu, frames back %lu (bad CRC %lu, bad length %lu, own echo %lu), %s LQ %u%% RSSI %d dBm power code %u, rate %ld us (offset %ld/10 us)"),
                 (unsigned long)ElrsSent, (unsigned long)ElrsSkipped, (unsigned long)ElrsBytesIn, (unsigned long)ElrsTelem.framesOk, (unsigned long)ElrsTelem.badCrc,
                 (unsigned long)ElrsTelem.badLength, (unsigned long)ElrsTelem.ownEcho,
                 link ? "LINK" : "no link", (unsigned)ElrsTelem.upLq, (int)ElrsTelem.upRssi1, (unsigned)ElrsTelem.txPower,
                 (long)(ElrsTelem.intervalTenthsUs / 10), (long)ElrsTelem.offsetTenthsUs);
    else if (k == 1)
    {   // in step or not: 25 timing frames in 5 s when our frames come as the module wants them, more when it had to send without us
        snprintf(line, sizeof(line), PSTR("ELRS: timing frames %lu (%lu in the last 5 s; 25 = in step), corrections %lu, held back %lu, ids again %lu"),
                 (unsigned long)ElrsTelem.timingFrames, (unsigned long)(ElrsTelem.timingFrames - ElrsLoggedTiming), (unsigned long)ElrsPacer.corrections,
                 (unsigned long)ElrsHeldBack, (unsigned long)ElrsIdsAgain);
        ElrsLoggedTiming = ElrsTelem.timingFrames;
    }
    else if (!link)
        return false;
    else if (k == 2) // what the model says, in the common units (whichever frames brought it) ...
        snprintf(line, sizeof(line), PSTR("ELRS: model battery %u.%02u V, %u.%02u A, %lu mAh, rpm %ld, ESC %d.%d C, mode %s, down LQ %u%% RSSI %d dBm"),
                 ElrsTelem.voltsCenti / 100, ElrsTelem.voltsCenti % 100, ElrsTelem.ampsCenti / 100, ElrsTelem.ampsCenti % 100,
                 (unsigned long)ElrsTelem.mah, (long)ElrsTelem.headRpm, ElrsTelem.escTempDeciC / 10, abs(ElrsTelem.escTempDeciC % 10), ElrsTelem.flightMode,
                 (unsigned)ElrsTelem.downLq, (int)ElrsTelem.downRssi);
    else // ... and which frames they were: what this flight controller really sends
        snprintf(line, sizeof(line), PSTR("ELRS: frames by kind: battery %lu, rpm %lu, temperature %lu, mode %lu, attitude %lu, names %lu, Rotorflight's own %lu (values %lu, cut short %lu), other %lu; our frames that were not the channels %lu"),
                 (unsigned long)ElrsTelem.nBattery, (unsigned long)ElrsTelem.nRpm, (unsigned long)ElrsTelem.nTemp, (unsigned long)ElrsTelem.nMode, (unsigned long)ElrsTelem.nAttitude,
                 (unsigned long)ElrsTelem.nInfo, (unsigned long)ElrsTelem.customFrames, (unsigned long)ElrsTelem.customSensors, (unsigned long)ElrsTelem.customUnknown,
                 (unsigned long)ElrsTelem.unknownType, (unsigned long)ElrsOtherSent);
#ifdef ELRS_TEST_CHATTY // (TEST 14, 19 Nov 2026, Malcolm: "remove diagnostic entries that go into the log files until you need these again" -
    LogText(line, strlen(line), false); //  ONLY THE WRITE is left out: the line is still made, the counts and the turn-taking go on as before)
#endif
    return true;
}

// One of the module's own settings into the log, a line a call (each is a write to the card): what it is, then what it
// says in pieces a log line can hold. True: it has more lines.
FLASHMEM static bool ElrsListLog(const ElrsCrsf::Param &q, uint8_t part)
{
    char line[200];
    const uint16_t textLen = (uint16_t)strlen(q.text);
    const uint16_t piece = 150;
    if (part == 0)
    {
        const char *kind = q.kind == ElrsCrsf::P_CHOICE ? "choice" : q.kind == ElrsCrsf::P_FOLDER ? "folder" : q.kind == ElrsCrsf::P_COMMAND ? "command"
                         : (q.kind == ElrsCrsf::P_INFO || q.kind == ElrsCrsf::P_STRING) ? "text" : q.kind <= ElrsCrsf::P_INT16 ? "number" : "other";
        snprintf(line, sizeof(line), PSTR("ELRS: setting %u '%s' (%s, kind %u, in %u%s%s): value %u, min %u, max %u, units '%s'"), (unsigned)q.number, q.name, kind,
                 (unsigned)q.kind, (unsigned)q.parent, q.hidden ? ", hidden" : "", q.cut ? ", CUT SHORT" : "", (unsigned)q.value, (unsigned)q.min, (unsigned)q.max, q.units);
#ifdef ELRS_TEST_CHATTY // (TEST 14: only the write is left out)
        LogText(line, strlen(line), false);
#endif
        return textLen > 0;
    }
    const uint16_t from = (uint16_t)((part - 1) * piece);
    if (from >= textLen)
        return false;
    snprintf(line, sizeof(line), PSTR("ELRS: setting %u says%s: %.150s"), (unsigned)q.number, from ? " (more)" : "", q.text + from);
#ifdef ELRS_TEST_CHATTY // (TEST 14: only the write is left out)
    LogText(line, strlen(line), false);
#endif
    return (uint16_t)(from + piece) < textLen;
}

// One of the transmitter's own telemetry items, to the code that reads an LDRC receiver's (transceiver.h): the same
// buffer, the same switch - as the Bluetooth pipe's items go (TelemetryFromPipe). LDRC's radio is silent meanwhile, so
// the buffer is ours.
static void ElrsItem(const ElrsCrsf::Item &it)
{
    AckPayload.Ack_Payload_byte[0] = it.id;
    for (uint8_t i = 0; i < 4; ++i)
        AckPayload.Ack_Payload_byte[1 + i] = it.b[i];
    ParseTelemetryItem();
}

// ---- (STAGE 2.1a, 27 Nov 2026) MEASURING, FOR THE BENCH: ONE LINE A HEARING ------------------------------------------------------------------
// What the plan's section E wants seen before the search is built on it: how many of our askings for the module's state it answered; EVERY CHANGE OF
// ITS FLAGS with three ages - ms since the model was heard, the age of the last link statistics, and ms since an asking of ours that the module
// FORWARDS to the receiver was last left ("who is there?", a request for one of the receiver's parameters: the guess to test is that these start the
// module's telemetry boost, its lost-connection time falls to half a second, and it drops and regains the link); and the receiver's asking - "who is
// there?" sent and answered, pieces of its parameters asked and come. Counted where those things happen anyway, said ONCE: where the model is given
// up - beside "given up"; a hearing that the LINK'S END ends is closed there and said beside the next line the driver says anyway (the module's power
// on; a check begun). ON THE GROUND ONLY, and only with a safety switch in use: when it may fly the line is NOT said and NOT kept for later (a kept
// line takes one of the few places of the lines kept for the ground, and is one more write when they are written - the Mac's play showed every
// frame behind such a write a moment later); with no safety switch nothing tells the ground from a glide.
// NOTHING HERE DECIDES ANYTHING: no rule reads these counts.
// The store is in the second memory (DMAMEM: not zeroed at a start - emptied here where a hearing begins; ElrsHearState says it is in use).
struct ElrsHearing
{
    uint32_t heardMs, forwardedMs;   // when the model was heard; when a forwarded asking was last left (0: none in this hearing)
    uint16_t endedSecs;              // (a hearing closed at the link's end) how long it lasted
    uint16_t asked, answered;        // askings for the module's state left for the timer; its answers of a model that is heard
    uint16_t rxPieces, rxPieceAns;   // the receiver's parameters: requests left, pieces come
    uint8_t rxPings, rxPingAns;      // "who is there?" left for the receiver's asking; askings in which it said how many parameters it has
    uint8_t changes, lastFlags;      // how many times the flags were another than the answer before (the first answer is one)
    struct { uint8_t flags; uint16_t atMs, statsAgeMs, sinceForwardedMs; } change[5]; // the first five of them (9999 / 99999: that or more; sinceForwarded 9999 also: none yet)
};
DMAMEM static ElrsHearing ElrsHear;
static uint8_t ElrsHearState = 0;    // 0: nothing; 1: a hearing is being counted (the store is emptied and in use); 2: it ended with the link - its line is owed
// A model is heard for the first time: everything from nothing
FLASHMEM __attribute__((noinline)) static void ElrsHearBegin(uint32_t now)
{
    memset(&ElrsHear, 0, sizeof(ElrsHear));
    ElrsHear.heardMs = now;
    ElrsHearState = 1;
}
// The link ends with a hearing open: closed - how long it lasted is kept; its line is said with the driver's next (ElrsHearSay)
FLASHMEM __attribute__((noinline)) static void ElrsHearEnd()
{
    if (ElrsHearState != 1)
        return;
    const uint32_t secs = (uint32_t)(millis() - ElrsHear.heardMs) / 1000;
    ElrsHear.endedSecs = (uint16_t)(secs > 9999 ? 9999 : secs);
    ElrsHearState = 2;
}
// An asking of ours that the module forwards to the receiver has been left for the timer
FLASHMEM __attribute__((noinline)) static void ElrsHearForwarded(uint32_t now)
{
    if (ElrsHearState == 1)
        ElrsHear.forwardedMs = now ? now : 1;
}
// The module has answered on its state, of a model that is heard: counted - and its flags, if they are another than before
FLASHMEM __attribute__((noinline)) static void ElrsHearAnswer(uint32_t now)
{
    if (ElrsHearState != 1)
        return;
    if (ElrsHear.answered < 65535)
        ++ElrsHear.answered;
    const uint8_t flags = ElrsTelem.statusFlags;
    if (ElrsHear.changes && flags == ElrsHear.lastFlags)
        return;
    ElrsHear.lastFlags = flags;
    if (ElrsHear.changes < 5)
    {
        const uint32_t at = (uint32_t)(now - ElrsHear.heardMs), stats = ElrsTelem.linkMs ? (uint32_t)(now - ElrsTelem.linkMs) : 9999, fwd = ElrsHear.forwardedMs ? (uint32_t)(now - ElrsHear.forwardedMs) : 9999;
        auto &c = ElrsHear.change[ElrsHear.changes];
        c.flags = flags;
        c.atMs = (uint16_t)(at > 65535 ? 65535 : at);
        c.statsAgeMs = (uint16_t)(stats > 9999 ? 9999 : stats);
        c.sinceForwardedMs = (uint16_t)(fwd > 9999 ? 9999 : fwd);
    }
    if (ElrsHear.changes < 255)
        ++ElrsHear.changes;
}
// An asking of the receiver has ended: its counts (the reader's own: requests sent, pieces taken) into the hearing's
FLASHMEM __attribute__((noinline)) static void ElrsHearRx()
{
    if (ElrsHearState != 1)
        return;
    const uint32_t pieces = ElrsHear.rxPieces + (ElrsRxBegun ? ElrsTelem.rx.asked : 0), came = ElrsHear.rxPieceAns + (ElrsRxBegun ? ElrsTelem.rx.chunks : 0);
    ElrsHear.rxPieces = (uint16_t)(pieces > 9999 ? 9999 : pieces);
    ElrsHear.rxPieceAns = (uint16_t)(came > 9999 ? 9999 : came);
    const uint16_t pings = (uint16_t)(ElrsHear.rxPings + ElrsRxPings);
    ElrsHear.rxPings = (uint8_t)(pings > 255 ? 255 : pings);
    if (ElrsRxBegun && ElrsHear.rxPingAns < 255)
        ++ElrsHear.rxPingAns;
}
// THE HEARING ENDS: its one line. (182 characters at its longest: every figure has its most.) flags as HEX@ms heard/statistics' age/ms since forwarded.
FLASHMEM static void ElrsHearSay()
{
    if (!ElrsHearState)
        return;
    const uint32_t lasted = ElrsHearState == 2 ? ElrsHear.endedSecs : (uint32_t)(millis() - ElrsHear.heardMs) / 1000;
    ElrsHearState = 0;
    if (!SafetyIsDefined() || ElrsMayFly())
        return; // (no safety switch in use, or it may fly: not said, and NOT KEPT for the ground either - the lines kept are few (ELRS_KEEP_MAX), and each is a write later)
    char line[200], list[100];
    list[0] = 0;
    size_t w = 0;
    for (uint8_t k = 0; k < ElrsHear.changes && k < 5 && w + 20 <= sizeof(list); ++k)
        w += (size_t)snprintf(list + w, sizeof(list) - w, PSTR(" %02X@%u/%u/%u"), (unsigned)ElrsHear.change[k].flags, (unsigned)ElrsHear.change[k].atMs, (unsigned)ElrsHear.change[k].statsAgeMs, (unsigned)ElrsHear.change[k].sinceForwardedMs);
    snprintf(line, sizeof(line), PSTR("ELRS: heard %lu s: state %u/%u; flags x%u%s; rx ping %u/%u piece %u/%u"), (unsigned long)(lasted > 9999 ? 9999 : lasted), (unsigned)ElrsHear.asked, (unsigned)ElrsHear.answered,
             (unsigned)ElrsHear.changes, list, (unsigned)ElrsHear.rxPings, (unsigned)ElrsHear.rxPingAns, (unsigned)ElrsHear.rxPieces, (unsigned)ElrsHear.rxPieceAns);
    ElrsSay(line);
}
// (TEST 85, the review's S1) THE POWER BUTTON, A MODEL STILL CALLED CONNECTED (main.cpp Close_TX_Down, beside its own line "powered off while still
// connected"): the hearing's line was written only at "given up" - so a session that stayed "Connected" to the end left none of what the module had
// answered. Said here too (ElrsHearSay's own rule stands: with a safety switch in use and not while it may fly - then nothing is written).
FLASHMEM __attribute__((noinline)) void ElrsPowerOffSay()
{
    if (ElrsOn)
        ElrsHearSay();
}
// (stage 2.0) THE LINE LET GO AND THE POWER OFF: the timer stopped, the line let go (a module with its power off must not be fed through its
// signal pin), pin 10 LOW - THE ONE PLACE THAT PUTS IT LOW. These are ElrsEnd's own lines, in a routine of their own (setup's early look
// calls it too); with them: when the power fell (THE POWER'S REST). (TEST 51: the check's ending, which shared it, and the wire's rest are gone.)
__attribute__((noinline)) FLASHMEM static void ElrsLineOff()
{
    noInterrupts(); // (the Teensy's IntervalTimer::end() forgets the routine BEFORE it stops the timer: a tick between the two would never be answered)
    ElrsTimer.end();
    interrupts();
    if (ElrsStarted)
    {
        Serial6.end();
        pinMode(ElrsLinePin, INPUT);
        // Serial6.end() also rewrites the function of ITS RECEIVE PIN, pin 25 (the Teensy's HardwareSerial.cpp: "= 5" on
        // both pins) - which this driver never used (half duplex), and which is a SWITCH's (SWITCH7). Put back exactly as
        // the transmitter set it at its start (InitSwitchesAndTrims).
        pinMode(SWITCH7, INPUT_PULLUP);
    }
    digitalWriteFast(ElrsCrsf::POWER_PIN, LOW);
    ElrsPowerNote(false); // (TEST 31, 1 Dec 2026) THE NOTE FOLLOWS THE PIN: low - a restart from here on leaves the module without its power, as it is now (whatever the note held: never left saying "high" behind this line)
    if (ElrsPowered)
        ElrsPowerOffMs = millis() ? millis() : 1; // (only a fall of a module that HAD its power: an ending with the power still resting does not begin the rest again)
    ElrsStarted = ElrsPowered = false;
}

// This model's link becomes the module: LDRC's "no model" first (the red light; "Disconnected" if an LDRC model was
// connected; the motor switch refused until a model is heard - RedLedOn's own rules), then the module's power.
__attribute__((noinline)) FLASHMEM static void ElrsBegin() // (x12: noinline - built into the FASTRUN ElrsLink it took RAM1 over its 32 kB step)
{
    ElrsOn = true;
    ElrsLinkModel = ModelNumber; // (x11, O2) this model's link
    // (x19) ... AND ITS NUMBER - but after a restart IN FLIGHT the number the flying link had (the stamp's, FlightGuard.h: the module is
    // told nothing new in the air, whatever model is in memory)
    ElrsLinkId = (FlightRestart && FlightRestartElrsId) ? (uint8_t)(FlightRestartElrsId - 1) : ElrsCrsf::modelIdOf(ElrsModelId);
    ElrsIdRead = ElrsIdOtherSaid = ElrsCrsf::ID_NONE;
    ElrsReadIdMs = 0;
    ElrsMismatchLooks = 0; // (x21: nothing is known of this link's receiver yet)
    ElrsCleanLooks = 0;    // (x22)
    ElrsMismatchHeard = ElrsMismatchHere = ElrsStateAnswered = ElrsWordHeld = false; // (x25: the line's end is the end of what was said on it - but not of what is known of THE MODULE: ElrsModuleAnswers)
    ElrsWordPending = false;
    ElrsAmsFoundMs = 0;
    ElrsAmsKeepEnd(); // (x23; the third look's T1: the search's kept title goes with the link - its flag alone put down left the title standing for ever)
    ElrsNumberChanged = false;
    ElrsStatusSeen = 0; // (the second review's N2: what the module says is emptied below - nothing of an earlier link's is "new")
    ElrsStatusUnanswered = 0;
    ElrsStatusDue = false;
    ElrsMismatchAir = false;
    ElrsMismatchSaid = false;
    ElrsIdTries = 0;
    ElrsIdLaterMs = 0;
    ElrsNumberSaid = false;
    ElrsNumberLine = 0;
    ElrsAlsoOff = 0;
    ElrsWordStale = false;
    ElrsDeafMs = 0;
    ElrsAllowSpent = false; // (x24: a new line - nothing of the old one's absences is owed or counted)
    ElrsAwayLinkN = ElrsAwayN = ElrsAwayMostMs = 0;
    ElrsAwaySaidMs = 0;
    ElrsModuleVersion[0] = 0;    // (x11, B5: another module may be in the bay)
    ElrsTelem = ElrsCrsf::Telemetry();
    ElrsTally.clear(); // (x5: the Telemetry page's "since Clear" begins with the module's link)
    ElrsParser.len = 0;
    ElrsState = ElrsCrsf::LinkState();
    ElrsStale = ElrsCrsf::StaleWatch(); // (TEST 84: a new line - nothing is called old on it yet)
    ElrsStaleOwed = 0;                  // (TEST 85, the review's M1: ... and no line of the last one's is owed)
    noInterrupts();
    ElrsPacer = ElrsCrsf::Pacer();
    ElrsCopyMs = 0;
    ElrsOtherLen = 0;
    ElrsIdFirst = 0;
    ElrsSent = ElrsSkipped = ElrsHeldBack = ElrsOtherSent = 0;
    interrupts();
    ElrsBytesIn = ElrsLoggedTiming = 0;
    ElrsPings = ElrsNamesSaid = 0;
    ElrsModulePings = ElrsListLine = 0;
    ElrsListBegun = ElrsListSaid = ElrsListInBox = false;
    for (uint8_t k = 0; k < ElrsCrsf::SET_COUNT; ++k)
        ElrsSet[k] = ElrsCrsf::Setting();
    ElrsChange = 255;
    ElrsChangeStep = ElrsChangeResult = ElrsChangeReads = 0;
    ElrsChangeInBox = ElrsListQuiet = ElrsListWanted = false;
    ElrsWifiForget(); // (a new line: its list says it afresh)
    // THE THROTTLE: held from this moment if it is channel 5 (the module has said nothing yet) - but for a restart in
    // flight of a transmitter whose module HAD said the one mode two seconds before (its stamp, FlightGuard.h): that one
    // flies on
    ElrsCh5 = (FlightRestart && FlightRestartElrsCarried) ? ElrsCrsf::CH5_CARRIED : ElrsCrsf::CH5_UNKNOWN;
    ElrsHeld = ElrsCrsf::throttleHeld(MotorChannel, ElrsCh5);
    ElrsThrottleWas = MotorChannel;
    ElrsHeldSaid = false;
    ElrsBeganMs = millis();
    ElrsLogNext = 4;
    ElrsLastLogMs = ElrsSecondMs = ElrsPingMs = millis();
    ElrsSay(PSTR("ELRS: model's receiver is ELRS - the module has the link, LDRC's radio is silent"));
    if (LedWasGreen || !LedWasRed)
        RedLedOn();
    BoundFlag = false; // (LDRC's search leaves this up half the time: until the module hears the model, no model is connected)
    ModelMatched = false;
    Connected = false;
    if (!ElrsPowered)
        ElrsPowerOn(); // (setup() has done it already for the model it found in memory: ElrsPowerEarly - its moment stands, and the line may start at once)
}

// ... and LDRC's radio again: no more frames, the line let go (a module with its power off must not be fed through its
// signal pin), the module's power off where pin 10 works its switch, and the ELRS model's connection ended.
static void ElrsLookOver(); // (20 Dec 2026: below, with the look for an LDRC model)
__attribute__((noinline)) FLASHMEM static void ElrsEnd() // (x12: noinline, as ElrsBegin)
{
    ElrsHearEnd(); // (2.1a: a hearing that the link's end ends is closed - its one line for the bench is said with the driver's next line)
    ElrsLineOff(); // (stage 2.0: the timer stopped, the line let go, the power off - its own lines, in the routine a check's ending shares)
    ElrsOn = false;
    ElrsBuddySet = false;
    ElrsBuddyHeardMs = 0;
    if (ElrsBuddyRadio)
    {   // LDRC's RADIO WAS TURNED TO THE PUPIL (2 Mbit/s, the pupil's pipe): put back as the transmitter set it at its start - LDRC's own
        // connecting sets the pipe and the channel, never the data rate, and an LDRC model chosen next could not connect. NOT when this
        // transmitter has just been made a PUPIL itself: its radio is listening for its master already (StartBuddyListen).
        ElrsBuddyRadio = false;
        if (!BuddyPupilOnWireless)
            ConfigureRadio();
        ElrsBuddySay(millis());
    }
    ElrsLookOver(); // (20 Dec 2026: LDRC's radio back on the default pipe, should the look still have it - LDRC's own search begins there)
    noInterrupts();
    ElrsCopyMs = 0;
    ElrsOtherLen = 0;
    ElrsIdFirst = 0;
    interrupts();
    ElrsState = ElrsCrsf::LinkState();
    ElrsHeld = false;
    ElrsCh5 = ElrsCrsf::CH5_UNKNOWN;
    ElrsThrottleWas = 255;
    ElrsChangeStep = 0;
    ElrsChangeInBox = ElrsListWanted = false;
    ElrsWifiForget();
    ElrsSay(PSTR("ELRS: model's receiver is LDRC - the module's line is let go, LDRC's radio has the link"));
    if (LedWasGreen || !LedWasRed || (BoundFlag && ModelMatched))
        RedLedOn(); // (the ELRS model's connection ends here, whatever state a mode of the transmitter's own left it in: LDRC begins from "no model")
    if (ElrsLowShown && CurrentView == FRONTVIEW)
    {   // (x16b, the review) the red "POWER 25mW" does not outlive the link: the box back as the safety's warning leaves it
        SendCommand((char *)"Warning.bco=4426");
        if (!BatteryWarningShown)
            SendCommand(WarnOff);
    }
    ElrsLowShown = ElrsLowSaid = false;
    ElrsWeakLooks = 0; // (x17)
    ElrsMissingLooks = 0; // (x18)
    ElrsNoModuleSaid = false;
    if (ElrsUnsureWord && CurrentView == FRONTVIEW && !ElrsNoModuleWord && !ElrsMismatchWord)
        SendText((char *)"Connected", na); // (x25: nor does "Number not confirmed" - the box as "no model" has it; below, when the others' words stood too)
    ElrsUnsureWord = ElrsUnsureSaid = false;
    if (ElrsNoModuleWord || ElrsMismatchWord)
    {   // (x18) "No ELRS module" does not outlive the line either (another model chosen, an LDRC one): the box as "no model" has it
        // (x21: nor does "Wrong model number")
        ElrsNoModuleWord = ElrsMismatchWord = false;
        if (CurrentView == FRONTVIEW)
        {
            SendText((char *)"Connected", na);
            ElrsTitleBack(); // (x18b)
            ElrsTitleOurs = 1; // (18 Dec 2026) ... and once more a second later (ElrsTitleLook): this one may fall into the front page's own loading - a transmitter
                               // made a pupil on the Buddy page comes here as the front page is put up, and "NO ELRS MODULE" stood on, red, over a pupil
        }
    }
    ElrsMismatchLooks = 0; // (x21)
    ElrsCleanLooks = 0;    // (x22)
    ElrsStale.clear();     // (TEST 84)
    ElrsStaleOwed = 0;     // (TEST 85, M1)
    ElrsMismatchHeard = ElrsMismatchHere = ElrsStateAnswered = ElrsWordHeld = false; // (x25: the line's end is the end of what was said on it - but not of what is known of THE MODULE: ElrsModuleAnswers)
    ElrsWordPending = false;
    ElrsAmsFoundMs = 0;
    ElrsAmsKeepEnd(); // (x23; the third look's T1: the search's kept title goes with the link - its flag alone put down left the title standing for ever)
    ElrsNumberChanged = false;
    ElrsMismatchSaid = false;
    if (ElrsKeptWord)
    {   // (x13; review E2, F2) "ELRS link kept" stood in the front page's box after the link had ended - RedLedOn writes the box only when a
        // model was connected, and the front page's own writer nothing while none is. Put back to the transmitter's "no model".
        ElrsKeptWord = false;
        if (CurrentView == FRONTVIEW)
            SendText((char *)"Connected", na);
    }
    Connected = false;
}

// THE FRAME OF AN ASKING HAS GONE OUT (one taken back by the safety never does: its step is 0 by then): from here a WiFi asked to start is ON.
FLASHMEM static void ElrsWifiGoneOut(uint32_t now)
{
    if (ElrsChange != ElrsCrsf::SET_WIFI || ElrsChangeStep != 2 || ElrsChangeInBox || ElrsWifiOut)
        return;
    ElrsWifiOut = true;
    if (ElrsChangeTo == ElrsCrsf::CMD_CLICK)
    {
        ElrsWifiOn = true;
        ElrsWifiMs = now;
        ElrsWifiStats = ElrsTelem.nStats;
    }
}
// May an asking still be written? Only from the page it was asked on, the safety on (and there to be on); no model: needsNoModel.
FLASHMEM static bool ElrsWifiStill() { return CurrentView == ELRSVIEW && SafetyIsDefined() && !ElrsMayFly() && !MotorEnabled; }
FLASHMEM static void ElrsWifiEnd(bool done, const char *how)
{
    char line[120];
    snprintf(line, sizeof(line), PSTR("ELRS: the module's WiFi asked %s: %s"), ElrsChangeTo == ElrsCrsf::CMD_CLICK ? "ON" : "OFF", how);
    ElrsSay(line);
    ElrsChangeResult = done ? 1 : 2;
    ElrsChangeStep = 0;
    ElrsTelem.wifiWatch = 0;
    ElrsListWanted = true;
    ElrsViewSig = 0;
}
// THE WIFI IS OVER. With no asking in hand it ended by itself (its own page restarted it): the settings page says so, not what an earlier asking came to.
FLASHMEM static void ElrsWifiOver()
{
    ElrsWifiOn = false;
    if (ElrsChangeStep || ElrsChange != ElrsCrsf::SET_WIFI)
        return;
    ElrsChangeResult = 1;
    ElrsChangeTo = ElrsCrsf::CMD_CANCEL;
}
// THE PROOF THAT ITS RADIO IS BACK: its link statistics, or a model. A silence is none on ExpressLRS 4 (writing an update can hold it up, and a "stop" is not
// always done) - and none is needed there: 4 sends its statistics always. 3 sends them only with a model, so its silence has to do (in the look, below).
FLASHMEM static void ElrsWifiProof(uint32_t now, bool stopping)
{
    if (!ElrsWifiOn)
        return;
    if ((uint32_t)(now - ElrsWifiMs) < ELRS_WIFI_START_MS && !stopping)
        ElrsWifiStats = ElrsTelem.nStats;
    else if (ElrsTelem.nStats != ElrsWifiStats || ElrsState.green)
        ElrsWifiOver();
}
// THE SAFETY IS OFF: an asking in hand is over, whatever came of it - never written again on the next ground. (What has gone out stands: on, until there is proof.)
FLASHMEM static void ElrsWifiAir(uint32_t now)
{
    ElrsWifiGoneOut(now);
    ElrsWifiProof(now, false);
    if (ElrsChange != ElrsCrsf::SET_WIFI || !ElrsChangeStep)
        return;
    ElrsChangeStep = 0;
    ElrsChangeResult = 2;
    ElrsTelem.wifiWatch = 0;
    ElrsListWanted = true;
}
// ONCE A PASS, ON THE GROUND: what the module answered, and whether its WiFi is over. (ElrsCrsf::SET_WIFI has what the module does.)
FLASHMEM __attribute__((noinline)) static void ElrsWifiLook(uint32_t now)
{
    const uint32_t quiet = now - ElrsHeardMs;
    const bool silent = ElrsHeardMs && ElrsCrsf::moduleWasSilent(quiet, ElrsDeafMs);
    if (silent || ElrsWordStale)
        ElrsWifiNumber = 0; // (it may be another software or another module when it speaks again: its list is read first)
    ElrsWifiGoneOut(now);
    const bool mine = ElrsChange == ElrsCrsf::SET_WIFI && ((ElrsChangeStep == 2 && ElrsWifiOut) || (ElrsChangeStep == 1 && ElrsWifiTries));
    const bool stopping = mine && ElrsChangeTo == ElrsCrsf::CMD_CANCEL;
    ElrsWifiProof(now, stopping);
    const bool three = ElrsModuleVersion[0] && atoi(ElrsModuleVersion) < 4; // (a version not read is taken for a 4)
    if (ElrsWifiOn && silent && ((three && (stopping || ((uint32_t)(now - ElrsWifiMs) >= ELRS_WIFI_START_MS && quiet - ElrsDeafMs > ELRS_WIFI_GONE_MS))) || quiet - ElrsDeafMs > ELRS_WIFI_DEAD_MS))
        ElrsWifiOver();
    if (!mine)
        return;
    const uint8_t said = ElrsTelem.wifiSaid;
    const bool waited = ElrsChangeStep == 2 && (uint32_t)(now - ElrsChangeMs) >= ELRS_WIFI_ANSWER_MS;
    if (stopping)
    {
        if (!ElrsWifiOn)
            ElrsWifiEnd(true, PSTR("it has restarted"));
        else if (said == ElrsCrsf::CMD_UNSAID && waited && ElrsWifiTries < ELRS_CHANGE_READS)
        {
            ElrsChangeStep = 1;
            ElrsChangeAskedMs = now;
        }
        else if (ElrsChangeStep == 2 && (uint32_t)(now - ElrsChangeMs) >= ELRS_WIFI_STOP_MS)
            ElrsWifiEnd(false, PSTR("NO RESTART SEEN"));
    }
    else if (said == ElrsCrsf::CMD_RUNNING)
        ElrsWifiEnd(true, PSTR("the module says it runs"));
    else if (said == ElrsCrsf::CMD_ASKS)
    {   // (a model is connected to it that is not counted here: it has not started)
        ElrsWifiOn = false;
        ElrsWifiEnd(false, PSTR("the module did NOT do it"));
    }
    else if (waited)
    {
        if (ElrsWifiTries < ELRS_CHANGE_READS && ElrsWifiNumber)
        {
            ElrsChangeStep = 1; // (the same again, through the same gate)
            ElrsChangeAskedMs = now;
        }
        else
            ElrsWifiEnd(false, PSTR("NO ANSWER - taken to be on")); // (it may have heard us: the front page says so until there is proof)
    }
}
// THE MODULE'S WIFI ON THE FRONT PAGE: once a second from the service. True: the box and the title are its.
static bool ElrsWifiWordStands() { return ElrsWifiWord; }
FLASHMEM __attribute__((noinline)) static bool ElrsWifiSecond()
{
    ElrsWifiGoneOut(millis()); // (the safety may have been put off in the very moment: the ground's routine does not look then)
    if (ElrsWifiOn && !ElrsState.green)
    {
        if (CurrentView == FRONTVIEW)
        {
            SendText((char *)"Connected", (char *)"Module WiFi on");
            ElrsWifiFlip = !ElrsWifiFlip;
            ElrsTitleSays(ElrsWifiFlip, "ELRS MODULE WIFI IS ON");
            ElrsWifiWord = true;
        }
        return true;
    }
    if (ElrsWifiWord)
    {
        ElrsWifiWord = false;
        if (CurrentView == FRONTVIEW)
        {
            ElrsBoxBack();
            ElrsTitleBack(); // (on another page: ElrsTitleLook puts it back when the front page shows)
        }
    }
    return false;
}
FLASHMEM static void ElrsWifiForget()
{
    ElrsWifiNumber = 0;
    ElrsTelem.wifiWatch = 0;
    ElrsWifiOn = ElrsWifiOut = false;
    ElrsWifiTries = 0;
    if (!ElrsWifiWord)
        return;
    ElrsWifiWord = false; // (its words do not outlive the line)
    if (CurrentView == FRONTVIEW)
    {
        SendText((char *)"Connected", na);
        ElrsTitleBack();
    }
}

// (x25, the last review's S1) IS IT THE MODULE IT WAS? Once a second on the ground, when its name and its software are both known on this line: another
// name or other software than at the last look - and whether it answers on its state is not known any more (said once, for the bench).
FLASHMEM __attribute__((noinline)) static void ElrsModuleLook()
{
    const uint32_t key = (ElrsTelem.moduleName[0] && ElrsModuleVersion[0]) ? ElrsCrsf::moduleKey(ElrsTelem.moduleName, ElrsModuleVersion) : 0;
    if (ElrsModuleAnswers && !ElrsCrsf::moduleStillAnswers(ElrsModuleAnswers, ElrsModuleKeyWas, key))
    {
        ElrsModuleAnswers = false;
        ElrsSay(PSTR("ELRS: the module says another name or other software than before: whether it answers on its state is not known again"));
    }
    if (key)
        ElrsModuleKeyWas = key;
}
// (x22) Does the word of a model heard on the ground still wait? (ElrsCrsf::wordWaits has the rule)
FLASHMEM __attribute__((noinline)) static bool ElrsWordWaits(uint32_t now)
{
    return ElrsCrsf::wordWaits(SendNoData, ElrsMayFly(), ElrsState.green && !ElrsState.silent, ElrsMismatchLooks, ElrsCleanLooks, ElrsStatusUnanswered, (uint32_t)(now - ElrsWordMs),
                               ElrsAmsFoundMs != 0 && (uint32_t)(now - ElrsAmsFoundMs) < ElrsCrsf::WORD_AFTER_FOUND_MS, ElrsMismatchHeard, ElrsStateAnswered, SafetyIsDefined(), ElrsTelem.statusFlags, ElrsModuleAnswers);
}
// (x25) THE WORD IS HELD FROM THIS PASS ON: TEST 25-28 would have said it just now (the time over, three askings unanswered, or an answer
// that did not say "mismatch") - and it is NOT said, because the module said "model mismatch" under this number, or answers and has not said
// "connected, no mismatch" CLEAN_LOOKS times running. Once for each hearing and number: the log's line, with what the module says now. What the
// pilot hears and sees of it is ElrsMismatchSecond's, at its next second.
FLASHMEM __attribute__((noinline)) static void ElrsWordHeldLook(uint32_t now)
{
    if (!ElrsWordPending || ElrsWordHeld)
        return;
    const bool found = ElrsAmsFoundMs != 0 && (uint32_t)(now - ElrsAmsFoundMs) < ElrsCrsf::WORD_AFTER_FOUND_MS;
    if (!ElrsCrsf::wordHeld(SendNoData, ElrsMayFly(), ElrsState.green && !ElrsState.silent, ElrsMismatchLooks, ElrsCleanLooks, ElrsStatusUnanswered, (uint32_t)(now - ElrsWordMs), found,
                            ElrsMismatchHeard, ElrsStateAnswered, SafetyIsDefined(), ElrsTelem.statusFlags, ElrsModuleAnswers))
        return;
    ElrsWordHeld = true;
    // why (the first that is so): "mismatch" said in this hearing; standing from an earlier one; the module answers, never clean; or it answered before on this line
    // (each in flash, PSTR: a bare text would stand in the fast memory's variables - and these crossed a kilobyte's edge there)
    const char *why = ElrsMismatchHere ? PSTR("the module said \"model mismatch\", not taken back") : ElrsMismatchHeard ? PSTR("\"model mismatch\" stands from an earlier hearing")
                      : ElrsStateAnswered ? PSTR("the module answers, never \"connected, no mismatch\" x4") : PSTR("this module answers on its state: 3 unanswered = loss");
    char line[200];
    const uint32_t heardMs = (uint32_t)(now - ElrsWordHeardMs), ageMs = (uint32_t)(now - ElrsTelem.statusMs);
    snprintf(line, sizeof(line), PSTR("ELRS: NOT CALLED CONNECTED (number %u) - %s: no word by default; safety off connects (heard %lu ms, %u unanswered, flags 0x%02X %lu ms old)"),
             (unsigned)ElrsLinkId, why,
             (unsigned long)(heardMs > 99999 ? 99999 : heardMs), (unsigned)ElrsStatusUnanswered, (unsigned)ElrsTelem.statusFlags, (unsigned long)(ageMs > 99999 ? 99999 : ageMs));
    ElrsSay(line);
}
// ---- (7 Dec 2026, his word "Yes do 1-5") THE END-OF-FLIGHT SUMMARY OF AN ELRS MODEL. The log's summary (LogFiles.h LogDisConnection) was
// LDRC's: "Receiver type: Unknown", RX swaps, both receivers' times, the gaps and the unacknowledged packets - all 0 under ELRS - and no RX
// volts. Of an ELRS connection it now says: the receiver and flight controller by the names they gave; the packets a second the receiver got
// (and the rate); the lowest link quality and the weakest signal of the connection; the module's power; the volts per cell.
// THE LINK'S FIGURES ARE TAKEN ONCE A SECOND (main.cpp's once-a-second chores: nothing here runs in ElrsService) while the model is heard and its
// link statistics are fresh, and A LOOK IS KEPT ONLY WHEN THE MODEL WAS STILL HEARD ELRS_FLIGHT_TRUST_LOOKS LOOKS LATER: the last seconds
// before a loss are not kept - a link that is going is not what the flight had. A link lost in a range walk is seen by the loss itself
// ("No telemetry", "given up"), not by its last figures. (Through the module's own wait its statistics are the receiver's last true ones, said
// again: ExpressLRS 3.6.4 tx_main.cpp 907-932, 1543-1551 - max(512, ratio x interval x 5 / 1000) + 2 ms: 1.3 s at 250 Hz 1:64, 12.8 s at 50 Hz 1:128.)
//
// THE VOLTS GO BY TIME, AND BY THE MODEL'S OWN WORD (9 Dec 2026: the summary's review M1, then TEST 49's review M1 - "heard" is the module's
// statistics, which go on through that wait, so a pulled pack's falling volts were kept; and a rule of one-second looks stood on how often the
// model's frames come, which at his rates is not once a second).
//  - EVERY BATTERY READING THAT ARRIVES is taken (ElrsFlightPoll, every pass of the main loop's chores - in flash, called from ElrsAmsPoll): the
//    reading itself (ElrsTelem.voltsCenti at a new ElrsTelem.battMs), made a figure per cell by the transmitter's own arithmetic (ElrsFlightPerCell:
//    takeItems' and Telemetry.h CheckRXVolts' lines, held beside them by the test). Not RXVoltsPerCell: that is made later, and held an earlier
//    model's (M4). Only a reading that came in THIS connection, from 2 V to under 100 V a cell (M6).
//  - it is PENDING: the lowest and the last of the readings since the bucket began, and when the last of them came. Two buckets: the one that
//    fills, and the one that waits.
//  - THE WAITING BUCKET IS KEPT (its lowest into "lowest", its last into "last") AT THE FIRST FRAME OF THE MODEL'S OWN that comes
//    ELRS_VOLTS_HOLD_MS OR MORE BEHIND ITS LAST READING: the model was still alive and speaking that long after everything in it. Then the filling
//    bucket becomes the waiting one. "The model's own": ElrsFcFrames ROSE (battery, head speed, temperature, flight mode, attitude, Rotorflight's
//    own) - not the module's statistics; a count that FELL (the link's memory emptied) is nobody's word (TEST 49's review, M7).
//  - BOTH BUCKETS ARE DROPPED AT THE LOSS: the model silent for over ELRS_SPOKE_GAP_MS (asked before anything else in every pass, and so
//    also in the first pass behind a light that was out); and a new connection begins with none (ElrsFlightClear). So a pulled pack's last
//    seconds never enter: whatever arrived in the last ELRS_VOLTS_HOLD_MS before the model's last word is never kept.
//    (C7's review, M2) "NOT HEARD" ALONE DROPS NOTHING: the module's statistics once over ELRS_FLIGHT_STATS_FRESH_MS old - a fade, the loop
//    away - and the flight going on took a true sag of the ten seconds before out of "lowest". The buckets stand aside meanwhile (no reading
//    is taken while not heard) and are the flight's again when the model itself speaks within ELRS_SPOKE_GAP_MS of its last word. Nothing
//    is weaker for it: a bucket is kept ONLY at a frame of the model's own ELRS_VOLTS_HOLD_MS behind its last reading, heard or not - that
//    rule never stood on "heard"; a pulled pack's model does not speak again.
//  - THE ERROR IN TIME, said: a reading is kept no sooner than ELRS_VOLTS_HOLD_MS behind its arrival and no later than twice that and one gap
//    between the model's frames. At the end of a flight the readings of the last 5 s are never in the line, those of the last 5 to 10 s (and
//    a frame's gap) may not be. "last" is the last KEPT reading; "lowest" the lowest KEPT one. A flight shorter than that has no volts line.
//  - NOTHING HERE ASKS HOW OFTEN THE MODEL SPEAKS, below ELRS_SPOKE_GAP_MS. The review's sum (ExpressLRS 3.6.4 common.cpp
//    TLMBurstMaxForRateRatio, rx_main.cpp 501-530): 333 Hz Full at 1:128 carries about 21 bytes a second of the model's own telemetry, 250 Hz at
//    1:64 about 10 - a 12-byte battery frame every 0.6 s or 1.2 s, a 25-byte frame every 1.2 s or 2.5 s, and CRSF's longest frame (64 bytes) 3.0 s
//    or 6.4 s. ELRS_SPOKE_GAP_MS is over the longest of these: a silence longer than that is not a gap between frames.
//  - ELRS_VOLTS_HOLD_MS: the receiver and the flight controller live on for a moment from the speed controller's capacitors when the pack is
//    pulled, and say falling volts meanwhile; the reviews reckoned "about a second" (ELRS_VOLTS_SAG_RECKONED_MS). Five times that: a margin,
//    NOT A MEASUREMENT - the bench says (pull the pack: read the volts line). NOT COVERED (the review's M9): a flight controller on a buffer
//    supply goes on speaking while the pulled pack's reading bleeds down - every figure from 2 V up is then kept.
//  - SMALL THINGS, known (C7's review, M4): two readings inside one pass - only the later is taken. "now" is the pass's beginning: were the
//    link ever served between ElrsAmsPoll's first line and this look, and its statistics stamped later than "now", the model would read
//    "not heard" for that one pass - one reading not taken, nothing dropped (no such road today).
constexpr uint8_t ELRS_FLIGHT_TRUST_LOOKS = 5;
constexpr uint32_t ELRS_FLIGHT_STATS_FRESH_MS = 1500; // link statistics older than this are not a look
constexpr uint32_t ELRS_VOLTS_SAG_RECKONED_MS = 1000; // (reckoned, not measured: above)
constexpr uint32_t ELRS_VOLTS_HOLD_MS = 5000;         // a pending reading is kept when the model itself still speaks this long behind it
constexpr uint32_t ELRS_SPOKE_GAP_MS = 6500;          // the model silent longer than this: not a gap between its frames - the pending readings are dropped
constexpr uint32_t ELRS_TLM_FRAME_MOST_BYTES = 64;    // CRSF's longest frame
constexpr uint32_t ELRS_TLM_SLOWEST_BYTES_A_SECOND = 10; // 250 Hz at 1:64, the slower of the pilot's two (333 Hz Full at 1:128: 21)
static_assert(ELRS_VOLTS_HOLD_MS >= 5 * ELRS_VOLTS_SAG_RECKONED_MS, "the hold is five times the reckoned time a pulled pack's model goes on speaking");
static_assert(ELRS_SPOKE_GAP_MS >= 3000 && ELRS_SPOKE_GAP_MS >= ELRS_TLM_FRAME_MOST_BYTES * 1000 / ELRS_TLM_SLOWEST_BYTES_A_SECOND, "the longest frame at the slowest telemetry the pilot uses is still a gap between frames, not a silence");
struct ElrsFlightLook
{
    uint8_t lq;
    int16_t dbm;
    uint16_t mw;
};
struct ElrsVoltsBucket
{
    float low, last; // the lowest and the last reading in it (volts per cell)
    uint32_t endMs;  // when its last reading came
    bool has;
};
struct ElrsFlightStore
{   // (in the second memory, which a start does not empty: everything here is written by ElrsFlightClear before it is read - ElrsSummaryDue, in the first, says so)
    ElrsFlightLook ring[ELRS_FLIGHT_TRUST_LOOKS];
    ElrsVoltsBucket fills, waits; // the pending readings
    uint32_t fromMs;   // when this connection began
    uint32_t frames;   // the model's own frames at the pass before (ElrsFcFrames)
    uint32_t spokeMs;  // when the model itself last spoke
    uint32_t battMs;   // the battery reading last looked at (ElrsTelem.battMs)
    float vpcLow;      // the lowest kept volts per cell (0 = none)
    float vpcLast;     // the last kept volts per cell (0 = none)
};
DMAMEM static ElrsFlightStore ElrsFlightS;
static uint8_t ElrsFlightRingN = 0;
static bool ElrsSummaryDue = false;                 // an ELRS model was called connected (ElrsConnected): the summary of this connection is ELRS's
static uint8_t ElrsFlightLowLq = ElrsCrsf::NO_LQ;   // kept looks only (above)
static int16_t ElrsFlightWeakDbm = 0;               // 0 = none
static uint16_t ElrsFlightMwLow = 0xFFFF, ElrsFlightMwHigh = 0;
FLASHMEM static void ElrsFlightClear()
{
    ElrsFlightRingN = 0;
    ElrsFlightLowLq = ElrsCrsf::NO_LQ;
    ElrsFlightWeakDbm = 0;
    ElrsFlightMwLow = 0xFFFF;
    ElrsFlightMwHigh = 0;
    ElrsFlightS.fills.has = ElrsFlightS.waits.has = false;
    ElrsFlightS.fromMs = ElrsFlightS.spokeMs = millis();
    ElrsFlightS.frames = ElrsFcFrames();
    ElrsFlightS.battMs = ElrsTelem.battMs; // (a reading that came before this connection is not its own)
    ElrsFlightS.vpcLow = ElrsFlightS.vpcLast = 0;
}
FLASHMEM static void ElrsFlightKeep(const ElrsFlightLook &k)
{
    if (k.lq < ElrsFlightLowLq) ElrsFlightLowLq = k.lq;
    if (k.dbm != 0 && (ElrsFlightWeakDbm == 0 || k.dbm < ElrsFlightWeakDbm)) ElrsFlightWeakDbm = k.dbm;
    if (k.mw != 0 && k.mw != 0xFFFF)
    {
        if (k.mw < ElrsFlightMwLow) ElrsFlightMwLow = k.mw;
        if (k.mw > ElrsFlightMwHigh) ElrsFlightMwHigh = k.mw;
    }
}
// The reading that has just arrived, per cell, as the transmitter itself makes the figure it shows. THE WHOLE ROAD, read (C7's review, S1 - the
// halving alone stood here, and a 12-cell memory had half the screen's figure): takeItems hands the pack's volts on HALVED for a memory of 12
// cells (an LDRC receiver's divider) - transceiver.h ParseTelemetryItem, item 5, DOUBLES RXModelVolts again for 12 cells - Telemetry.h CheckRXVolts
// adds the correction and divides by the cells. Halved and doubled is the pack's own volts: so the reading as it came, for every number of cells.
FLASHMEM static float ElrsFlightPerCell()
{
    if (!RXCellCount)
        return 0;
    const float pack = (float)ElrsTelem.voltsCenti / 100.0f;
    return (((pack * 100) + (RxVoltageCorrection * RXCellCount)) / RXCellCount) / 100;
}
FLASHMEM static bool ElrsFlightHeard(uint32_t now)
{
    return ElrsState.green && !ElrsState.silent && ElrsTelem.linkMs && (uint32_t)(now - ElrsTelem.linkMs) <= ELRS_FLIGHT_STATS_FRESH_MS;
}
// THE VOLTS, every pass (the rule is above). Reads and compares; no serial, no card, no wait.
FLASHMEM __attribute__((noinline)) static void ElrsFlightPoll(uint32_t now)
{
    if (!ElrsSummaryDue || !LedWasGreen)
        return;
    const uint32_t frames = ElrsFcFrames();
    const bool spoke = frames > ElrsFlightS.frames; // the model's own word since the pass before: the count ROSE
    ElrsFlightS.frames = frames;
    const bool heard = ElrsFlightHeard(now);
    if ((uint32_t)(now - ElrsFlightS.spokeMs) > ELRS_SPOKE_GAP_MS)
        ElrsFlightS.fills.has = ElrsFlightS.waits.has = false; // THE LOSS: nothing pending is kept
    if (spoke)
    {
        ElrsFlightS.spokeMs = now;
        if (ElrsFlightS.waits.has && (uint32_t)(now - ElrsFlightS.waits.endMs) >= ELRS_VOLTS_HOLD_MS)
        {   // the model still speaks ELRS_VOLTS_HOLD_MS behind the bucket's last reading: kept
            if (ElrsFlightS.vpcLow < 2 || ElrsFlightS.waits.low < ElrsFlightS.vpcLow)
                ElrsFlightS.vpcLow = ElrsFlightS.waits.low;
            ElrsFlightS.vpcLast = ElrsFlightS.waits.last;
            ElrsFlightS.waits.has = false;
        }
        if (!ElrsFlightS.waits.has && ElrsFlightS.fills.has)
        {
            ElrsFlightS.waits = ElrsFlightS.fills;
            ElrsFlightS.fills.has = false;
        }
    }
    const uint32_t batt = ElrsTelem.battMs;
    if (batt == ElrsFlightS.battMs)
        return;
    ElrsFlightS.battMs = batt; // A BATTERY READING HAS ARRIVED (behind the keeping above: it is never in a bucket kept by its own frame)
    if (!heard || batt == 0 || (uint32_t)(batt - ElrsFlightS.fromMs) >= 0x80000000u)
        return; // (M4) not this connection's
    const float v = ElrsFlightPerCell();
    if (!(v >= 2.0f && v < 100.0f))
        return; // (M6; not-a-number is neither)
    if (!ElrsFlightS.fills.has || v < ElrsFlightS.fills.low)
        ElrsFlightS.fills.low = v;
    ElrsFlightS.fills.last = v;
    ElrsFlightS.fills.endMs = now;
    ElrsFlightS.fills.has = true;
}
FLASHMEM void ElrsFlightSecond()
{
    if (!LedWasGreen)
    {   // no model connected: whatever connection there was has had its summary (RedLedOn writes it at once, and takes the flag down whether it wrote or not), or none was written - nothing is carried to the next
        ElrsSummaryDue = false;
        ElrsFlightRingN = 0;
        return;
    }
    if (!ElrsSummaryDue)
        return;
    if (!ElrsFlightHeard(millis()))
    {   // the looks of the last seconds are not kept (above)
        ElrsFlightRingN = 0;
        return;
    }
    ElrsFlightLook k;
    k.lq = ElrsTelem.upLq > 100 ? 100 : ElrsTelem.upLq;
    k.dbm = ElrsCrsf::strongerDbm(ElrsTelem);
    k.mw = ElrsCrsf::powerMw(ElrsTelem.txPower);
    if (ElrsFlightRingN == ELRS_FLIGHT_TRUST_LOOKS)
    {   // the oldest look was followed by ELRS_FLIGHT_TRUST_LOOKS more with the model heard: kept
        ElrsFlightKeep(ElrsFlightS.ring[0]);
        for (uint8_t i = 1; i < ELRS_FLIGHT_TRUST_LOOKS; ++i)
            ElrsFlightS.ring[i - 1] = ElrsFlightS.ring[i];
        --ElrsFlightRingN;
    }
    ElrsFlightS.ring[ElrsFlightRingN++] = k;
}
FLASHMEM bool ElrsSummaryTake()
{
    const bool due = ElrsSummaryDue;
    ElrsSummaryDue = false;
    ElrsFlightRingN = 0;
    return due;
}
// (TEST 50, 9 Dec 2026 - his bench of TEST 49: the second connection's "Connected to ..." block began with "RX Volts per cell: 3.83", the
// connection BEFORE's figure) THE CONNECTION IS OVER, its summary written (RedLedOn calls this behind LogDisConnection, in the place of its call of
// ElrsSummaryTake - the same instructions there): the summary's flag down as before, AND THE TRANSMITTER'S VOLTS PER CELL EMPTIED. RXVoltsPerCell
// was never emptied: LogFiles.h LogConnection prints it (LogRXVoltsPerCell: only from 2 V) at the next connection's very beginning, an LDRC model's
// too. Emptied here, a figure in that block is a reading of the new connection: Telemetry.h CheckRXVolts writes it only behind a reading that came
// since the loss (RedLedOn's ClearMostParameters takes RXVoltsDetected down). Nothing else reads the figure before CheckRXVolts has written it again
// (Telemetry.h: its warnings ask it in the lines behind its writing; the pages write it there too). In the test build only (the plain build's
// RedLedOn is not touched): the cure at the root is the one line in ClearMostParameters, for the release.
// (TEST 51: kept whole - built into RedLedOn it made that fast-memory routine three instructions longer; so, the call where the call was.)
FLASHMEM __attribute__((noinline)) void ElrsFlightOver()
{
    ElrsSummaryTake();
    RXVoltsPerCell = 0;
}
// (7 Dec 2026) the ELRS end-of-flight summary's lines (ElrsCrsf.h ElrsSummaryText; LogFiles.h writes them) - the same five here and in 1Definitions.h (a macro said twice the same is allowed)
#define ELRS_SUM_RECEIVER 0
#define ELRS_SUM_PACKETS 1
#define ELRS_SUM_QUALITY 2
#define ELRS_SUM_POWER 3
#define ELRS_SUM_VOLTS 4
// THE SUMMARY'S LINES AS TEXT (LogFiles.h LogElrsSummary writes them: nothing here writes to the card). which: ELRS_SUM_RECEIVER ... ELRS_SUM_VOLTS.
// Returns false when that line has nothing true to say (no look kept, no power reported, no volts of 2 V a cell or more).
FLASHMEM bool ElrsSummaryText(uint8_t which, char *buf, size_t room)
{
    if (!room)
        return false;
    buf[0] = 0;
    switch (which)
    {
    case ELRS_SUM_RECEIVER:
        if (ElrsTelem.rxName[0] && ElrsTelem.fcName[0])
            snprintf(buf, room, PSTR("Receiver type: ELRS, %s (%s)"), ElrsTelem.rxName, ElrsTelem.fcName);
        else if (ElrsTelem.rxName[0])
            snprintf(buf, room, PSTR("Receiver type: ELRS, %s"), ElrsTelem.rxName);
        else
            snprintf(buf, room, PSTR("Receiver type: ELRS"));
        return true;
    case ELRS_SUM_PACKETS:
    {
        const uint16_t hz = ElrsCrsf::settingRateHz(ElrsSet[ElrsCrsf::SET_RATE], ElrsIdRead, ElrsLinkId);
        const unsigned got = AverageFrameRate; // (the log's "Average frame rate" under ELRS: the packets the receiver got - GetFrameRate, TEST 33)
        if (hz)
            snprintf(buf, room, PSTR("ELRS packets per second: %u (rate %u Hz)"), got, (unsigned)hz);
        else
            snprintf(buf, room, PSTR("ELRS packets per second: %u"), got);
        return true;
    }
    case ELRS_SUM_QUALITY:
        if (ElrsFlightLowLq == ElrsCrsf::NO_LQ)
            return false;
        if (ElrsFlightWeakDbm)
            snprintf(buf, room, PSTR("Lowest link quality: %u%%; weakest signal: %d dBm"), (unsigned)ElrsFlightLowLq, (int)ElrsFlightWeakDbm);
        else
            snprintf(buf, room, PSTR("Lowest link quality: %u%%"), (unsigned)ElrsFlightLowLq);
        return true;
    case ELRS_SUM_POWER:
        if (!ElrsFlightMwHigh)
            return false;
        if (ElrsFlightMwLow == ElrsFlightMwHigh)
            snprintf(buf, room, PSTR("ELRS power: %u mW"), (unsigned)ElrsFlightMwHigh);
        else
            snprintf(buf, room, PSTR("ELRS power: %u to %u mW"), (unsigned)ElrsFlightMwLow, (unsigned)ElrsFlightMwHigh);
        return true;
    case ELRS_SUM_VOLTS:
    {
        // (9 Dec 2026, M1: the line says which) THE LAST KEPT READING - what the pack held ELRS_VOLTS_HOLD_MS or more before the model's last word -
        // AND THE LOWEST KEPT. (M6) Both are from 2 V to under 100 V by ElrsFlightPoll; asked again here.
        const float last = ElrsFlightS.vpcLast, low = ElrsFlightS.vpcLow;
        if (!(last >= 2.0f && last < 100.0f) || !(low >= 2.0f && low < 100.0f))
            return false;
        const unsigned c = (unsigned)(last * 100.0f + 0.5f), l = (unsigned)(low * 100.0f + 0.5f); // (hundredths: "3.74", as LDRC's line has it)
        snprintf(buf, room, PSTR("RX Volts per cell: %u.%02u last, %u.%02u lowest"), c / 100, c % 100, l / 100, l % 100);
        return true;
    }
    }
    return false;
}
// The model is heard - connected, by the transmitter's own code for it (GreenLedOn: the green light,
// "Connected", the log, the safety-off warning, the motor timer, the front page).
FLASHMEM static void ElrsConnected()
{
    BoundFlag = true;
    ModelMatched = true;
    UsingDefaultPipeAddress = false;
    Connect_MMmsg = 0; // (no "Model matched": nothing was searched for)
    snprintf(ReceiverVersionNumber, sizeof(ReceiverVersionNumber), "%.19s", ElrsTelem.rxName[0] ? ElrsTelem.rxName : "ELRS"); // the Telemetry page's "receiver" line
    GreenLedOn();
    ParametersToBeSentPointer = 0; // (GreenLedOn queued an LDRC receiver's settings: they have nowhere to go)
    if (!LedWasGreen)
    {   // (it did not take: the next pass tries again)
        ElrsState.green = ElrsState.silent = false;
        return;
    }
    LostContactFlag = false; // (the motor timer and its spoken minutes wait for this: LDRC's first good packet says it - SuccessfulPacket)
    if (!ElrsSummaryDue)
        ElrsFlightClear(); // (7 Dec 2026: this connection's summary figures from nothing - "connected again without having gone" keeps them)
    ElrsSummaryDue = true;
    ElrsSaidAtMs = millis(); // (x23: ... and ELRS_MUTE_MS from here it is looked at - has anything of the model's come but its link statistics?)
    ElrsConnAwayN = ElrsConnAwayMostMs = 0; // (x24, S1: this connection's own absences, and its frames, counted from here)
    ElrsConnAwayMs = 0;
    ElrsConnSent = ElrsSent;
    ElrsFcFramesThen = ElrsFcFrames();
    ElrsMuteLooked = !ElrsWordOn;
    ElrsPings = 0;
    ElrsPingMs = millis() - ElrsCrsf::PING_EVERY_MS + 1000; // the first "who is there?" a second from now
    if (RotorFlight_V == 1 || RotorFlight_V == 2)
    {   // Rotorflight at this model's last connection (its file): its head speed, amps and mAh are taken from the start
        ElrsCrsf::Item it;
        ElrsCrsf::itemU32(it, ElrsCrsf::ITEM_ROTORFLIGHT, RotorFlight_V);
        ElrsItem(it);
    }
    char line[190];
    snprintf(line, sizeof(line), PSTR("ELRS: LINK UP %lu ms after the line began (%lu ms after the model id) - connected (LQ %u%%, RSSI %d dBm, power code %u); said %lu ms after the model was heard"),
             (unsigned long)(millis() - ElrsLineBegunMs), (unsigned long)(ElrsIdMs ? millis() - ElrsIdMs : 0), (unsigned)ElrsTelem.upLq, (int)ElrsTelem.upRssi1, (unsigned)ElrsTelem.txPower,
             (unsigned long)(millis() - ElrsWordHeardMs));
    ElrsSay(line); // (a connection can come in the air - after the transmitter's own restart: kept for later then)
}

// (x24) BACK FROM AN ABSENCE of awayMs (over LINE_STALE_MS) - the service's own lines, moved here whole and in flash, with the rule that
// was missing: the old line is thrown away, not read as news - BUT LOOKED THROUGH for a link-statistics frame first; and the model that
// was heard when loop() left is given the line's time to say ONCE (ElrsCrsf::absenceAllowed), not again until the line has said such a
// frame - read as it came since our last return, or found in this old line. NOTHING THAT IS SENT DEPENDS ON ANY OF IT: the sticks go on
// heard or not; what follows from "not heard" is the page's word, the warning, and - the motor switch off - "Disconnected".
FLASHMEM __attribute__((noinline)) static void ElrsAwayLook(uint32_t now, uint32_t awayMs)
{
    ElrsCrsf::StatsScan scan;
    bool said = false;
    for (uint16_t k = 0; k < 2048 && Serial6.available(); ++k) // (the port holds 576 bytes at the most)
        if (scan.feed((uint8_t)Serial6.read()))
            said = true;
    Serial6.clear();
    ElrsParser.len = 0;
    const bool live = ElrsTelem.nLink != ElrsAwayLinkN; // one was read as it came, since our last return
    ElrsAwayLinkN = ElrsTelem.nLink;
    if (live || said)
    {   // THE LINE HAS SAID ONE: the allowance may be given again, and the log's counts begin again
        ElrsAllowSpent = false;
        ElrsAwayN = ElrsAwayMostMs = 0;
        ElrsAwaySaidMs = said ? (now ? now : 1) : ElrsTelem.linkMs; // (in the old line: some time in our absence - its end is what is known)
    }
    if (ElrsAwayN < 65535)
        ++ElrsAwayN;
    if (awayMs > ElrsAwayMostMs)
        ElrsAwayMostMs = awayMs > 65535 ? 65535 : (uint16_t)awayMs;
    // (S1) ... and of the whole connection: counted always, emptied where a model is called connected (ElrsConnected) - what "given up" then says
    // is that connection's own
    if (ElrsConnAwayN < 65535)
        ++ElrsConnAwayN;
    ElrsConnAwayMs += awayMs;
    if (awayMs > ElrsConnAwayMostMs)
        ElrsConnAwayMostMs = awayMs > 65535 ? 65535 : (uint16_t)awayMs;
    if (ElrsCrsf::absenceAllowed(ElrsState.green, ElrsState.silent, !ElrsAllowSpent))
    {
        ElrsTelem.linkMs = now ? now : 1; // the line's time to say: LINK_LOST_MS from here
        ElrsAllowSpent = true;
    }
}
// (x24) WHAT THE LOG SAYS WITH "NO TELEMETRY" AND WITH "given up" - for the bench: how long the line has said no link-statistics frame;
// our absences over LINE_STALE_MS since it last did, whether the one allowance was given, the longest of them; and the motor switch
// (the 30 s of MOTOR_OFF_GRACE_MS apply only when it has been on). (The review's S1) WITH "given up" ALSO THE WHOLE CONNECTION: how
// long it was called connected, our absences in it, their sum and the longest - and the channels frames a second that really went
// (the timer says nothing once loop()'s copy is a tenth of a second old: a loop that stalls sends fewer). Every figure has its most
// (cap), so that the line fits the log's 199 characters whatever they are: 67 characters, and 56 more for the connection.
// (TEST 34) byGround: given up because the ground had stood (ElrsCrsf::givenUpByGround) - "ground, off NN s" where "motor off NN s" stands (its
// seconds are under 30 then: capped at 99, the line's most is 199).
FLASHMEM __attribute__((noinline)) static void ElrsSilentFigures(char *out, size_t room, bool connection, bool byGround = false)
{
    const uint32_t now = millis();
    const bool lookedSince = ElrsTelem.nLink == ElrsAwayLinkN && ElrsAwayN; // (no frame read as it came since our last return: that return's figures stand)
    const uint32_t said = lookedSince ? ElrsAwaySaidMs : ElrsTelem.linkMs;
    const uint32_t silentMs = said ? (uint32_t)(now - said) : 0, offS = (uint32_t)(now - ElrsState.motorOffSinceMs) / 1000;
    char motor[24];
    if (!ElrsState.motorEverOn)
        snprintf(motor, sizeof(motor), PSTR("motor never on"));
    else if (!ElrsState.motorOff)
        snprintf(motor, sizeof(motor), PSTR("motor ON"));
    else if (byGround)
        snprintf(motor, sizeof(motor), PSTR("ground, off %lu s"), (unsigned long)(offS > 99 ? 99 : offS));
    else
        snprintf(motor, sizeof(motor), PSTR("motor off %lu s"), (unsigned long)(offS > 999 ? 999 : offS));
    const int n = snprintf(out, room, PSTR("silent %lu ms, away x%u (allowed %u, max %u); %s"), (unsigned long)(silentMs > 99999 ? 99999 : silentMs),
                           (unsigned)(lookedSince ? (ElrsAwayN > 999 ? 999 : ElrsAwayN) : 0), (unsigned)(lookedSince && ElrsAllowSpent ? 1 : 0),
                           (unsigned)(lookedSince ? (ElrsAwayMostMs > 9999 ? 9999 : ElrsAwayMostMs) : 0), motor);
    if (!connection || n < 0 || (size_t)n >= room)
        return;
    const uint32_t connMs = (uint32_t)(now - ElrsSaidAtMs), connS = connMs / 1000, sent = (uint32_t)(ElrsSent - ElrsConnSent);
    const uint32_t fps = connMs ? (uint32_t)((uint64_t)sent * 1000u / connMs) : 0; // (by the millisecond: a short connection's rate is not made of whole seconds)
    snprintf(out + n, room - (size_t)n, PSTR("; conn %lu s: away x%u sum %lu max %u ms; %lu fps"), (unsigned long)(connS > 9999 ? 9999 : connS), (unsigned)(ElrsConnAwayN > 999 ? 999 : ElrsConnAwayN),
             (unsigned long)(ElrsConnAwayMs > 99999 ? 99999 : ElrsConnAwayMs), (unsigned)(ElrsConnAwayMostMs > 9999 ? 9999 : ElrsConnAwayMostMs), (unsigned long)(fps > 9999 ? 9999 : fps));
}
// "NO TELEMETRY", for the log (the service's own line, in flash since x24 - with the figures)
FLASHMEM __attribute__((noinline)) static void ElrsSilentSay()
{
    char line[200], fig[72];
    ElrsSilentFigures(fig, sizeof(fig), false);
    snprintf(line, sizeof(line), PSTR("ELRS: NO TELEMETRY - nothing heard from the model; the sticks are still sent (%s)"), fig);
    ElrsSay(line);
}
// Silent, the motor switch off: given up, by the transmitter's own code for it (RedLedOn: "Disconnected", the log, the
// boxes cleared, the motor switch refused until a model is heard again).
FLASHMEM static void ElrsGivenUp(bool byGround)
{
    char line[200], fig[128];
    ElrsSilentFigures(fig, sizeof(fig), LedWasGreen, byGround); // (x24: for the bench - see there; the connection's figures only of a model that was CALLED connected)
    snprintf(line, sizeof(line), PSTR("ELRS: given up - nothing heard and the motor switch off (Disconnected); %s"), fig);
    ElrsSay(line);
    ElrsHearSay(); // (2.1a: the hearing's one line for the bench - behind "given up"; 7 Dec 2026: and BEFORE RedLedOn's summary, whose last line ends the flight's log)
    RedLedOn();
}
// (x22) WHAT FOLLOWS FROM LinkState::step, in flash (the fast memory's last 32 kB block has no room: ElrsService is in it).
// HEARD FOR THE FIRST TIME. (AMS: a receiver's word of its number is only believed of the connection in which it was asked.) On the ground its word
// waits for the module's on the number (ElrsCrsf::wordWaits); when it may fly - or after a restart in flight - it is connected here, as it always was.
FLASHMEM __attribute__((noinline)) static void ElrsHeardFirst(uint32_t now)
{
    ++ElrsConnects;
    ElrsHearBegin(now); // (2.1a: the bench's counts of this hearing, from nothing)
    ElrsWordHeardMs = ElrsWordMs = now;
    ElrsCleanLooks = 0;
    ElrsMismatchHere = ElrsStateAnswered = ElrsWordHeld = false; // (x25: another hearing - what the module answered in the one before is not this one's. BUT "mismatch", said
                                              // under this number on this line, STANDS (ElrsMismatchHeard): a link that comes and goes does not make the number right)
    ElrsStatusUnanswered = 0; // (the fourth review: askings unanswered before this hearing are not this one's)
    ElrsWordPending = ElrsWordOn && !ElrsMayFly() && !FlightRestart;
    if (!ElrsWordPending)
        ElrsConnected();
}
// GIVEN UP (LinkState's word, and nobody else's). (TEST 34) ground, now: what the pass gave step - for the log's word on why
FLASHMEM __attribute__((noinline)) static void ElrsGoneNow(bool ground, uint32_t now)
{
    const bool waited = ElrsWordPending;
    ElrsWordPending = false;
    ElrsAmsKeepEnd(); // (x23)
    ElrsGivenUp(ElrsCrsf::givenUpByGround(ElrsState, ground, now)); // (its hearing's line: inside, before the summary)
    if (waited && CurrentView == FRONTVIEW)
        SendText((char *)"Connected", na); // (S2: never called connected - RedLedOn empties the box only of a model that was; what stood in it was the wait's)
}
// CONNECTED: the word that waited, or connected again without having gone
FLASHMEM __attribute__((noinline)) static void ElrsSaidNow(uint32_t now)
{
    if (!ElrsWordPending)
        ElrsWordHeardMs = now; // (connected again without having gone: the log's figure is of this saying)
    ElrsWordPending = false;
    ElrsAmsKeepEnd(); // (x23: the search's title, first - GreenLedOn writes the front page's own)
    ElrsConnected();
}

// (x19) THE READING OF THE MODULE'S LIST AND THE MODEL'S NUMBER (the rule is with ElrsCrsf::idSaid). A reading begins only when every
// id owed has gone and the module has had its moment (ElrsIdQuietNow); it is "sound" while no id has gone since it began
// (ElrsReadSound) - only a sound reading's settings are kept, and only its "Model Match" row's number is the module's word.
// (x21) The front page's part, once a second (ElrsService; in flash - a second's work): true when its words have the box
FLASHMEM __attribute__((noinline)) static bool ElrsMismatchSecond(bool noModule, uint32_t now)
{
    // (x21) THE WRONG MODEL NUMBER: the receiver is connected and obeys another number than the module's - it hands the flight
    // controller nothing. Not heard any more: the count is nothing (in the air too, where nothing is asked). Said like "No ELRS
    // module": the box, the title on red, the sound and the log's line once for each time it comes.
    if (!ElrsState.green || ElrsState.silent)
        ElrsMismatchLooks = 0; // (... nor is it while no telemetry comes: "No telemetry" has the box then - the second review's S1)
    // (S1) THE FIRST LOOK WHILE THE MODEL MAY FLY: it is kept into the air only on a fresh answer that said it (mismatchKeptInAir)
    if (!ElrsMayFly())
        ElrsMismatchAir = false;
    else if (!ElrsMismatchAir)
    {
        ElrsMismatchAir = true;
        if (!ElrsCrsf::mismatchKeptInAir(ElrsTelem.statusFlags, (uint32_t)(now - ElrsTelem.statusMs)))
            ElrsMismatchLooks = 0;
    }
    // (AMS) ... AND NOT WHILE THE MEMORIES ARE SEARCHED FOR THIS RECEIVER, or are about to be (ElrsAmsHolds): the search first - found, and
    // there is nothing to warn of; not found, and the memory that was loaded is back, mismatched as before: said then, as it always was
    // (x25, the second round) ... AND IT STANDS WHILE THE WORD WAITS ON IT, and "Number not confirmed" where the word is held with no "mismatch"
    // said: ElrsCrsf::heldTold has the rule
    const bool waits = ElrsWordPending && ElrsState.green && !ElrsState.silent && SafetyIsDefined();
    const uint8_t told = ElrsCrsf::heldTold(noModule, ElrsCrsf::numberSettled(ElrsNumberChanged, (uint32_t)(now - ElrsNumberMs)), ElrsCrsf::mismatchDue(ElrsMismatchLooks), ElrsAmsHolds(), ElrsAmsStep != 0,
                                            waits && ElrsMismatchHere, waits && ElrsWordHeld, ElrsMismatchSaid, (uint32_t)(now - ElrsWordMs) >= ElrsCrsf::WORD_WAIT_MS);
    const bool mismatch = told == ElrsCrsf::TOLD_WRONG;
    if (!mismatch && (ElrsMismatchWord || ElrsMismatchSaid))
    {
        if (ElrsMismatchWord && CurrentView == FRONTVIEW)
        {
            ElrsBoxBack();
            ElrsTitleBack();
        }
        if (ElrsMismatchSaid && ElrsState.green) // (the model gone: its own lines say that)
            ElrsSay(PSTR("ELRS: \"wrong model number\" taken away (the module no longer says \"model mismatch\", or it is asked afresh)"));
        ElrsMismatchWord = ElrsMismatchSaid = false;
    }
    if (told != ElrsCrsf::TOLD_UNSURE && (ElrsUnsureWord || ElrsUnsureSaid))
    {   // (x25) "Number not confirmed" ends: the box handed back - unless x21's words take it in this same pass
        if (ElrsUnsureWord && !mismatch && CurrentView == FRONTVIEW)
            ElrsBoxBack();
        ElrsUnsureWord = ElrsUnsureSaid = false;
    }
    if (told == ElrsCrsf::TOLD_UNSURE && !ElrsUnsureSaid)
    {   // (x25) ONE sound for each time it comes, whatever the page (a warning, as x21's: he waits for "Connected", and it does not come). The log's line was ElrsWordHeldLook's.
        ElrsUnsureSaid = true;
        PlaySound(WHAHWHAHMSG);
    }
    if (mismatch && !ElrsMismatchSaid)
    {   // once for each time it comes, WHATEVER THE PAGE: heard (a warning, whatever "announce connected" says) and kept in the log
        ElrsMismatchSaid = true;
        PlaySound(WHAHWHAHMSG);
        char line[190];
        // (x25: "said" where it stands on a "mismatch" said earlier under this number - the flags are then its LAST answer's, which may say otherwise)
        snprintf(line, sizeof(line), PSTR("ELRS: WRONG MODEL NUMBER - the receiver is connected but obeys another number than %u (the module %s \"model mismatch\", flags 0x%02X): it takes no sticks"), (unsigned)ElrsLinkId,
                 ElrsCrsf::mismatchDue(ElrsMismatchLooks) ? PSTR("says") : PSTR("said"), (unsigned)ElrsTelem.statusFlags);
        ElrsSay(line);
    }
    if (mismatch && CurrentView == FRONTVIEW)
    {
        char box[] = "Connected", words[] = "Wrong model number";
        SendText(box, words);
        ElrsMismatchFlip = !ElrsMismatchFlip;
        ElrsTitleSays(ElrsMismatchFlip, "WRONG MODEL NUMBER");
        ElrsMismatchWord = true;
        return true;
    }
    if (told == ElrsCrsf::TOLD_UNSURE && CurrentView == FRONTVIEW)
    {   // (x25) the box only - no red title: nothing is known to be wrong
        char box[] = "Connected";
        SendText(box, (char *)PSTR("Number not confirmed")); // (in flash: a bare text stands in the fast memory's variables)
        ElrsUnsureWord = true;
        return true;
    }
    return false;
}
FLASHMEM static void ElrsDongleTick(uint32_t now); // (x20: below, with the page)
FLASHMEM static bool ElrsIdQuietNow(uint32_t now) { return ElrsCrsf::idQuiet(ElrsIdStep, ElrsIdsLeft, (uint32_t)(now - ElrsIdMs)); }
FLASHMEM static bool ElrsReadSound() { return ElrsIdStep == 2 && !ElrsIdsLeft && ElrsIdMs == ElrsReadIdMs; }
FLASHMEM static void ElrsReadBegin()
{
    // NOTHING OF A READING THAT DID NOT PROVE ITS NUMBER IS CARRIED INTO THE NEXT: its rows may be another number's (the module took
    // its id in the middle of it), and a row the module then does not answer would stand beside a proven number as if it were that
    // number's - the switch mode's above all. So: not proven now, and every row is "not said" before the first is asked for. (A
    // reading that begins proven keeps what it has: the module has been on this number since - the page's rows do not flicker.)
    if (ElrsIdRead != ElrsLinkId)
        for (uint8_t k = 0; k < ElrsCrsf::SET_COUNT; ++k)
            ElrsSet[k].known = false;
    ElrsTelem.params.start(ElrsTelem.moduleParams);
    ElrsIdRead = ElrsCrsf::ID_NONE; // (this reading has said no number yet: until it does, nothing new is taken of the switch mode)
    ElrsReadIdMs = ElrsIdMs;
}
// (x19) THE LINK'S NUMBER IS ANOTHER - ON THE GROUND ONLY (ElrsLink: another of the module's models chosen there, or this model's
// number changed on the page). The module is told (the id, ID_AGAIN_TIMES times, as behind a silence of the wire) and CHANGES TO
// THAT NUMBER'S OWN SET OF SETTINGS. So everything it said of its settings is another set's from this moment: forgotten, all of
// it - and with the switch mode's word the throttle is HELD at once (a throttle on channel 5 must not be sent into a set whose
// switch mode nobody has read), until a reading that says this number has said the one mode. A change asked of the module and
// not finished is dropped: it was meant for the other number's set.
__attribute__((noinline)) FLASHMEM static void ElrsNewNumber()
{
    ElrsLinkId = ElrsCrsf::modelIdOf(ElrsModelId);
    ElrsIdStep = 0;
    ElrsKnockEndSent = ElrsSent;
    ElrsIdsLeft = ElrsCrsf::ID_AGAIN_TIMES - 1;
    for (uint8_t k = 0; k < ElrsCrsf::SET_COUNT; ++k)
        ElrsSet[k].known = false;
    ElrsIdRead = ElrsIdOtherSaid = ElrsCrsf::ID_NONE;
    ElrsIdTries = 0;
    ElrsIdLaterMs = 0;
    ElrsNumberSaid = false;
    ElrsNumberLine = 0;
    ElrsMismatchLooks = 0; // (x21: another number - what the module said of the receiver was of the old one: asked afresh)
    ElrsCleanLooks = 0;    // (x22: ... and a word that waits, waits for the new number's answer - its time counted from here)
    ElrsMismatchHeard = ElrsMismatchHere = ElrsWordHeld = false; // (x25: ... and "mismatch" was said of the old number. ElrsStateAnswered stands: this module answers such askings,
                                              // and its word on the new number is waited for - no default)
    ElrsWordMs = millis();
    ElrsStatusUnanswered = 0;
    ElrsNumberChanged = true; // (x23: ... and the link settles on it: nothing is warned of meanwhile)
    ElrsNumberMs = ElrsWordMs;
    ElrsCh5 = ElrsCrsf::CH5_UNKNOWN;
    ElrsHeld = ElrsCrsf::throttleHeld(MotorChannel, ElrsCh5); // (held from this pass: ElrsLink makes its copy behind this)
    ElrsHeldSaid = false;
    if (ElrsChangeStep)
    {
        ElrsChangeStep = 0;
        ElrsChangeResult = 2;
    }
    ElrsListWanted = true;
    ElrsMatchAsked = 0; // (18 Dec 2026: the question at a wrong number was asked of the old number - of this one it may be asked once more)
    LastConnectionQuality = 0xFFFF; // (the front page writes its word afresh)
    char line[150];
    snprintf(line, sizeof(line), PSTR("ELRS: MODEL NUMBER %u - the module is told, and its settings for that number are read (until then the throttle rule has no word)"), (unsigned)ElrsLinkId);
    ElrsSay(line);
    if (ElrsFirstFrameMs && ElrsKnockEndedMs && !ElrsKnock)
    {   // (B215, the review's M1) THE ID FIRST, ON A LINE THAT SPEAKS. The ID_AFTER_FRAMES channels frames before an id are for a module's
        // own START (it must have our channels before its radio starts). Here the module has them, has a receiver, and is on the OLD
        // number: those eight frames carried the NEW memory's sticks to the OLD memory's receiver. So the id is due at once (the
        // service's own lines place it in this pass), and the timer sends no channels frame until it has gone and the module has had
        // ELRS_ID_MOMENT_PERIODS (ElrsSendIsr; bounded there). The module goes on sending the last channels it had: the old memory's own.
        ElrsKnockEndSent = ElrsSent - ElrsCrsf::ID_AFTER_FRAMES;
        ElrsIdFirst = ELRS_ID_FIRST_MOST;
    }
}

// (TEST 84) OLD FIGURES (ElrsCrsf::StaleWatch): the log's lines. what: 1 the figures are old from now; -1 no longer (a figure changed), -2 no longer (TEST 86: the bit, four times running); 0 only "they have stood still"
// (said whatever the module answers - so that a bench where the rule did NOT act still shows what the module said. TEST 85, the review's S1: said AGAIN
// every STALE_NOTE_MS while they stand, with what came since the last such line: the module's answers with "connected" and without, askings that
// brought no answer, link-statistics frames. On the ground only - ElrsOnTheGround alone calls this - and never two in STALE_NOTE_MS: the card.)
FLASHMEM __attribute__((noinline)) static void ElrsStaleSay(int what, uint32_t now)
{
    char line[200];
    const unsigned long stood = (unsigned long)(now - ElrsStale.sinceMs);
    if (what > 0)
        snprintf(line, sizeof(line), PSTR("ELRS: OLD FIGURES - the module says no receiver is connected (flags 0x%02X, %u answers running, %lu ms) and goes on saying LQ %u%% (unchanged %lu ms): not the model heard"),
                 (unsigned)ElrsTelem.statusFlags, (unsigned)ElrsStale.looks, (unsigned long)(now - ElrsStale.firstMs), (unsigned)ElrsTelem.upLq, stood > 999999 ? 999999 : stood);
    else if (what == -1)
        snprintf(line, sizeof(line), PSTR("ELRS: the module's figures are new again (flags 0x%02X, LQ %u%%): heard as they come"), (unsigned)ElrsTelem.statusFlags, (unsigned)ElrsTelem.upLq);
    else if (what < 0) // (TEST 86)
        snprintf(line, sizeof(line), PSTR("ELRS: the module says \"connected\" %u times running, its figures unchanged (flags 0x%02X, LQ %u%%): heard again"), (unsigned)ElrsCrsf::STALE_BACK_LOOKS, (unsigned)ElrsTelem.statusFlags, (unsigned)ElrsTelem.upLq);
    else
    {
        const unsigned answers = (unsigned)ElrsStale.yes + (unsigned)ElrsStale.no;
        snprintf(line, sizeof(line), PSTR("ELRS: figures stood still %lu s (LQ %u%%, %d dBm); since the last such line: %u answers 'connected', %u 'no receiver' (%u running), %u none; %u link frames; flags 0x%02X, %lu ms old"),
                 stood / 1000 > 99999 ? 99999 : stood / 1000, (unsigned)ElrsTelem.upLq, (int)ElrsTelem.upRssi1, (unsigned)ElrsStale.yes, (unsigned)ElrsStale.no, (unsigned)ElrsStale.looks,
                 (unsigned)ElrsStale.asks > answers ? (unsigned)ElrsStale.asks - answers : 0u, (unsigned)(uint16_t)(ElrsTelem.nStats - ElrsStale.statsThen), (unsigned)ElrsTelem.statusFlags,
                 (unsigned long)(now - ElrsTelem.statusMs) > 99999 ? 99999 : (unsigned long)(now - ElrsTelem.statusMs)); // (198 characters at its longest; 'none': askings that brought no answer)
        ElrsStale.counted(ElrsTelem.nStats);
    }
    ElrsSay(line);
}
// WHAT IS ONLY FOR THE GROUND (ElrsService calls it when the model cannot be flying - ElrsMayFly): "who is there?", the
// reading of the module's own settings, and the bench's lines for the log. A request of ours goes out in place of ONE
// channel frame, through the timer's one place for such a frame; a line of the log is a write to the card, and there is
// never more than one of those in a pass. And the one place where a setting of the module's is WRITTEN (a change asked
// for on the page), so that never happens while the model may fly either.
__attribute__((noinline)) FLASHMEM static void ElrsOnTheGround(uint32_t now, bool second) // (x12: noinline, as ElrsBegin)
{
    ElrsCrsf::ParamReader &list = ElrsTelem.params;
    bool wrote = false; // a line has gone to the card in this pass
    if (ElrsNotKept)
    {   // what had no place to be kept while the model could be flying: how many
        char line[96];
        snprintf(line, sizeof(line), PSTR("ELRS: %u more lines had no place to be kept while the model could be flying"), (unsigned)ElrsNotKept);
        LogText(line, strlen(line), false);
        wrote = true;
        ElrsNotKept = 0;
    }
    ElrsKept = 0;
    if (ElrsListInBox && !ElrsOtherLen)
    {   // the request has gone out: its half second for an answer runs from now, not from when it was left for the timer
        ElrsListInBox = false;
        list.sentAt(now);
    }
    if (second && !ElrsMuteLooked && LedWasGreen && (uint32_t)(now - ElrsSaidAtMs) >= ELRS_MUTE_MS)
    {   // (x23, the third look - the one bad run of TEST 24, 25 Nov 12:36: "Connected", the module saying "no mismatch" - and for two and a half minutes
        // not one frame of the flight controller's, no name, the ESC beeping: a receiver that is linked and hands nothing on. The quiet log had no word
        // for it.) Once a connection, on the ground: nothing but link statistics since it was called connected - said, with what stands.
        ElrsMuteLooked = true;
        if (ElrsFcFrames() == ElrsFcFramesThen && !ElrsState.silent)
        {
            char line[230];
            snprintf(line, sizeof(line), PSTR("ELRS: CONNECTED FOR %lu s AND NOTHING OF THE MODEL'S BUT ITS LINK STATISTICS: LQ %u%%, the module's flags 0x%02X (%lu ms old), 'who is there?' %u times, receiver '%s', flight controller '%s', frames back %lu, our longest absence %lu ms"),
                     (unsigned long)(ELRS_MUTE_MS / 1000), (unsigned)ElrsTelem.upLq, (unsigned)ElrsTelem.statusFlags, (unsigned long)(now - ElrsTelem.statusMs), (unsigned)ElrsPings, ElrsTelem.rxName, ElrsTelem.fcName,
                     (unsigned long)ElrsTelem.framesOk, (unsigned long)ElrsDeafMs);
            ElrsSay(line);
        }
    }
    if (second)
    {
        // "who is there?" - a few times: until the flight controller has said its name; and, model or no model, until the
        // module (once anything has come from it) has said how many settings it has.
        const bool askNames = Connected && !ElrsTelem.fcName[0] && ElrsPings < ElrsCrsf::PING_TRIES;
        const bool askModule = !ElrsTelem.nModuleInfo && ElrsTelem.framesOk && ElrsModulePings < ElrsCrsf::PING_TRIES;
        if ((askNames || askModule) && (uint32_t)(now - ElrsPingMs) >= ElrsCrsf::PING_EVERY_MS && !ElrsOtherLen)
        {
            uint8_t f[ElrsCrsf::PING_LEN];
            ElrsCrsf::buildPing(f);
            noInterrupts();
            for (uint8_t i = 0; i < ElrsCrsf::PING_LEN; ++i)
                ElrsOther[i] = f[i];
            ElrsOtherIsId = false;
            ElrsOtherLen = ElrsCrsf::PING_LEN;
            interrupts();
            ElrsHearForwarded(now); // (2.1a: the module hands "who is there?" on to a receiver it is connected to)
            if (askNames)
                ++ElrsPings;
            else
                ++ElrsModulePings;
            ElrsPingMs = now;
        }
        ElrsStatusDue = ElrsState.green && !ElrsState.silent; // (x21: one asking for the module's state is owed - it goes below, in the first pass that may)
        if (ElrsStale.stale)
            ElrsStatusDue = true; // (TEST 84: ... and while its figures are called old - its answer "connected" is one of the two ways back)
        ElrsModuleLook(); // (x25: ... and is the module the one it was?)
        const uint8_t names = (uint8_t)((ElrsTelem.moduleName[0] ? 1 : 0) | (ElrsTelem.rxName[0] ? 2 : 0) | (ElrsTelem.fcName[0] ? 4 : 0));
        if (names != ElrsNamesSaid && !wrote)
        {
            ElrsNamesSaid = names;
            char line[200];
            snprintf(line, sizeof(line), PSTR("ELRS: module '%s', receiver '%s', flight controller '%s'%s"), ElrsTelem.moduleName, ElrsTelem.rxName, ElrsTelem.fcName,
                     ElrsTelem.rotorflight ? " = Rotorflight" : "");
            LogText(line, strlen(line), false);
            wrote = true;
            if (ElrsTelem.rxName[0])
                snprintf(ReceiverVersionNumber, sizeof(ReceiverVersionNumber), "%.19s", ElrsTelem.rxName); // the Telemetry page's "receiver" line
        }
    }
    // (x21) THE WRONG MODEL NUMBER: the module's answer counted IN THE PASS IT CAME (the second review's S1: not at the next second - the
    // safety may be off by then, and nothing is counted in the air) ...
    {
        const bool heard = ElrsState.green && !ElrsState.silent;
        const bool fresh = ElrsTelem.nStatus != ElrsStatusSeen;
        ElrsStatusSeen = ElrsTelem.nStatus;
        if (fresh || !heard)
            ElrsStatusUnanswered = 0;
        ElrsMismatchLooks = ElrsCrsf::mismatchCount(ElrsMismatchLooks, heard, fresh, ElrsTelem.statusFlags, ElrsStatusUnanswered);
        ElrsCleanLooks = ElrsCrsf::cleanCount(ElrsCleanLooks, heard, fresh, ElrsTelem.statusFlags); // (x22)
        ElrsMismatchHeard = ElrsCrsf::mismatchHeard(ElrsMismatchHeard, heard, fresh, ElrsTelem.statusFlags, ElrsCleanLooks); // (x25: said under this number - no word by default)
        ElrsMismatchHere = ElrsCrsf::mismatchHere(ElrsMismatchHere, ElrsMismatchHeard, heard, fresh, ElrsTelem.statusFlags); // (the third round: ... by an answer of THIS hearing)
        if (fresh)
            ElrsModuleAnswers = true; // (x25: this module answers such askings - three unanswered are loss from now on, on this line and on every later one)
        if (heard && fresh)
        {
            ElrsStateAnswered = true; // (x25, the second round: this module answers on its state - only its clean answers say the word now)
            ElrsHearAnswer(now);      // (2.1a: counted for the bench - and its flags, if they have changed)
        }
        ElrsWordHeldLook(now);
        if (ElrsCrsf::wordAskDue(ElrsWordPending, heard, ElrsMismatchLooks, (uint32_t)(now - ElrsStatusAskedMs)))
            ElrsStatusDue = true; // (x22: the word waits for the module's - asked at once, and again without the second's wait)
        {   // (TEST 84) OLD FIGURES: the answer counted in the pass it came, as the mismatch's is; a model CALLED connected, a safety switch in use, no mismatch standing
            const bool mayBegin = ElrsCrsf::staleMayBegin(heard, LedWasGreen, SafetyIsDefined(), ElrsWordPending, ElrsMismatchHeard, ElrsMismatchLooks);
            const int st = ElrsStale.look(mayBegin, fresh, ElrsTelem.statusFlags, ElrsCrsf::upFigures(ElrsTelem), now, ElrsTelem.nStats);
            if (st != 0)
                ElrsStaleOwed = (int8_t)st; // (its line is a write to the card: never a second one in a pass - it is said in the first pass that has none)
            if (!wrote && (ElrsStaleOwed != 0 || ElrsStale.note(mayBegin, now)))
            {
                ElrsStaleSay(ElrsStaleOwed, now);
                ElrsStaleOwed = 0;
                wrote = true;
            }
        }
    }
    // ... AND THE MODULE ASKED FOR ITS STATE, when one asking is owed: while a model is heard, and when nothing else is in hand (no
    // reading of its list, no change, no id on its way or just gone, the timer's place free) - and only into a wire that is running,
    // behind a fresh copy of the sticks, the timer not having said "the wire was silent" (N1: the id's frames come first then)
    // (x22: while the word waits, never closer than WORD_ASK_EVERY_MS - the second's asking among them: CLEAN_LOOKS answers span what they are meant to)
    if (ElrsStatusDue && (!ElrsWordPending || (uint32_t)(now - ElrsStatusAskedMs) >= ElrsCrsf::WORD_ASK_EVERY_MS) && !ElrsWireGap && ElrsCrsf::statusAskMay((ElrsState.green && !ElrsState.silent) || ElrsStale.stale, ElrsTelem.nModuleInfo != 0, !ElrsOtherLen, (!ElrsListBegun || list.done) && !list.ready && !ElrsListWanted && !ElrsChangeStep, ElrsIdQuietNow(now), ElrsWireMs, ElrsCopyMs, now))
    {
        uint8_t f[ElrsCrsf::PARAM_FRAME_LEN];
        ElrsCrsf::buildStatusAsk(f);
        noInterrupts();
        for (uint8_t i = 0; i < ElrsCrsf::PARAM_FRAME_LEN; ++i)
            ElrsOther[i] = f[i];
        ElrsOtherIsId = false;
        ElrsOtherLen = ElrsCrsf::PARAM_FRAME_LEN;
        interrupts();
        ElrsStatusDue = false;
        ElrsStatusAskedMs = now;
        if (ElrsStatusUnanswered < 255)
            ++ElrsStatusUnanswered;
        ElrsStale.asked(); // (TEST 85: counted for the log's "stood still" line)
        if (ElrsHearState == 1 && ElrsHear.asked < 65535)
            ++ElrsHear.asked; // (2.1a: counted for the bench)
    }
    ElrsRxAsk(now, second); // (AMS for ELRS models: the receiver asked its own number, when a mismatch is to be resolved - a step a pass, ground only)
    // The bench's four lines every 5 s, one a pass (their counts go on in the air, and are said on the ground again).
    if (ElrsLogNext < 4)
    {
        if (!wrote)
            wrote = ElrsLogLine(ElrsLogNext++);
    }
    else if ((uint32_t)(now - ElrsLastLogMs) >= 5000)
    {
        ElrsLastLogMs = now;
        ElrsLogNext = 0;
    }
    // THE MODULE'S OWN SETTINGS: its list, read once after each beginning of the link and written to the log.
    if (ElrsTelem.moduleParams && !ElrsListBegun && ElrsIdQuietNow(now)) // (x19: not before the model id has gone and the module has had its moment - it reads the NUMBER'S set)
    {
        if (!wrote)
        {
            ElrsListBegun = true;
            ElrsReadBegin();
            char line[120];
            snprintf(line, sizeof(line), PSTR("ELRS: the module '%s' has %u settings - reading them (nothing is changed)"), ElrsTelem.moduleName, (unsigned)ElrsTelem.moduleParams);
            LogText(line, strlen(line), false);
        }
    }
    else if (list.ready)
    {   // a whole setting has come: kept if it is one of the page's four; its lines for the log, one a pass (not when it is read back)
        if (ElrsListLine == 0)
        {
            // (x19) kept only from a SOUND reading (no id has gone since it began: the module was on one number all through it) - and
            // the "Model Match" row's unit is the number the module is on
            if (ElrsReadSound() && ElrsCrsf::keepSetting(list.one, ElrsSet) && !strcmp(list.one.name, ElrsCrsf::setName(ElrsCrsf::SET_MATCH)))
                ElrsIdRead = ElrsCrsf::idSaid(ElrsSet[ElrsCrsf::SET_MATCH]);
            ElrsCrsf::keepWifi(list.one, ElrsWifiNumber); // (its number only: its step is put back by the reading itself)
            ElrsCrsf::keepVersion(list.one, ElrsModuleVersion, sizeof(ElrsModuleVersion)); // (16 Nov 2026: the page shows it)
        }
        if (ElrsListQuiet)
            list.ready = false;
        else if (!wrote && !ElrsListLog(list.one, ElrsListLine++))
        {
            ElrsListLine = 0;
            list.ready = false;
        }
    }
    else if (ElrsListBegun && !list.done && !ElrsOtherLen)
    {
        uint8_t f[ElrsCrsf::PARAM_FRAME_LEN];
        if (list.next(now, f))
        {
            noInterrupts();
            for (uint8_t i = 0; i < ElrsCrsf::PARAM_FRAME_LEN; ++i)
                ElrsOther[i] = f[i];
            ElrsOtherIsId = false;
            ElrsOtherLen = ElrsCrsf::PARAM_FRAME_LEN;
            interrupts();
            ElrsListInBox = true;
        }
    }
    else if (ElrsListBegun && list.done && !ElrsListSaid && !wrote)
    {
        ElrsListSaid = true;
        char line[200];
        line[0] = 0;
        if (ElrsListQuiet && ElrsChangeStep == 3 && ElrsChange < ElrsCrsf::SET_COUNT)
        {   // read back after a change: what the module now says is what counts
            const ElrsCrsf::Setting &st = ElrsSet[ElrsChange];
            const bool taken = st.known && st.value == ElrsChangeTo;
            if (!taken && ++ElrsChangeReads < ELRS_CHANGE_READS)
            {   // not (yet): the module says a new value only once it has told the receiver and saved it - read again in a moment
                ElrsChangeStep = 2;
                ElrsChangeMs = now;
            }
            else
            {
                char want[40], has[48];
                if (!ElrsCrsf::optionText(st.options, ElrsChangeTo, want, sizeof(want)))
                    snprintf(want, sizeof(want), "choice %u", (unsigned)ElrsChangeTo);
                ElrsCrsf::settingWords(st, has, sizeof(has));
                ElrsChangeResult = taken ? 1 : 2;
                snprintf(line, sizeof(line), PSTR("ELRS: '%s' asked to be '%s': the module %s '%s'"), ElrsCrsf::setName(ElrsChange), want,
                         taken ? "now says" : "KEPT", has[0] ? has : "(no answer)");
                ElrsChangeStep = 0;
            }
        }
        else if (!ElrsListQuiet)
            snprintf(line, sizeof(line), PSTR("ELRS: the module's settings: %u read, %u not answered (asked %lu times, %lu pieces came, %lu were not the piece awaited)"),
                     (unsigned)(list.count - list.failed), (unsigned)list.failed, (unsigned long)list.asked, (unsigned long)list.chunks, (unsigned long)list.stray);
        ElrsListQuiet = false;
        // (x19) THE READING'S NUMBER. It said the link's: proven (the log has it once for each number). It said ANOTHER: the module
        // has not taken the id - told again, and read again. It said none (the row not answered, or an id went meanwhile): read again.
        // At once ELRS_ID_TRIES times; after that every ELRS_ID_SLOW_MS (below). Until a reading proves it, the switch mode's word is
        // not taken (channel5Word below): a throttle above channel 4 stays held.
        if (ElrsIdRead == ElrsLinkId)
        {
            ElrsIdTries = 0;
            ElrsIdLaterMs = 0;
            ElrsIdOtherSaid = ElrsCrsf::ID_NONE;
            if (!ElrsNumberSaid)
            {
                ElrsNumberSaid = true;
                ElrsNumberLine = 1;
            }
        }
        else if (list.failed < list.count)
        {   // (... but not of a module that answered NOTHING of its list: that one is left, as it always was - until the page is opened)
            if (ElrsIdRead != ElrsCrsf::ID_NONE)
            {
                if (ElrsIdRead != ElrsIdOtherSaid)
                    ElrsNumberLine = 2;
                ElrsIdOtherSaid = ElrsIdRead;
                for (uint8_t k = 0; k < ElrsCrsf::SET_COUNT; ++k)
                    ElrsSet[k].known = false; // (another number's settings: not this model's - the page does not show them)
                ElrsIdRead = ElrsCrsf::ID_NONE;
                // (the second review's S1) ... AND WHAT WAS BELIEVED OF THE SWITCH MODE IS NOT THE MODULE'S WORD ANY MORE: it is on another
                // number's set NOW, whatever it said when it was on ours (it restarted cold behind one of our own waits, and the ids were
                // lost; or it never took the id of a restart in flight - found at the landing). Not known: held, by the rule below, in this pass.
                ElrsCh5 = ElrsCrsf::CH5_UNKNOWN;
                ElrsHeldSaid = false;
            }
            if (ElrsIdTries < ELRS_ID_TRIES)
            {
                ++ElrsIdTries;
                ElrsIdLaterMs = 0;
                if (ElrsIdOtherSaid != ElrsCrsf::ID_NONE)
                {   // told again: the id, three times, as behind a silence of the wire
                    ElrsIdStep = 0;
                    ElrsKnockEndSent = ElrsSent;
                    ElrsIdsLeft = ElrsCrsf::ID_AGAIN_TIMES - 1;
                }
                ElrsListWanted = true;
            }
            else
                ElrsIdLaterMs = now ? now : 1;
        }
        if (line[0])
        {
            LogText(line, strlen(line), false);
            wrote = true;
        }
    }
    // (x19) ... a number still not proven after ELRS_ID_TRIES readings: once more every ELRS_ID_SLOW_MS (told again if the module said
    // another; read again) - the wire is not kept busy, and a module that takes its number later is found by itself
    if (ElrsIdLaterMs && (uint32_t)(now - ElrsIdLaterMs) >= ELRS_ID_SLOW_MS && !ElrsListWanted && !ElrsChangeStep)
    {
        ElrsIdLaterMs = 0;
        ElrsIdTries = ELRS_ID_TRIES - 1;
        ElrsListWanted = true;
    }
    // (x19) ... and the number's line for the log: its own pass (the list's last line may have gone in the one that proved it)
    if (ElrsNumberLine && !wrote)
    {
        char line[170], match[48];
        line[0] = 0;
        if (ElrsNumberLine == 1)
        {
            ElrsCrsf::settingWords(ElrsSet[ElrsCrsf::SET_MATCH], match, sizeof(match));
            snprintf(line, sizeof(line), PSTR("ELRS: the module is on model number %u (model match '%s')"), (unsigned)ElrsLinkId, match);
        }
        else if (ElrsIdOtherSaid != ElrsCrsf::ID_NONE)
            snprintf(line, sizeof(line), PSTR("ELRS: the module says model number %u, this link's is %u - told again; its settings are not believed until it says %u"),
                     (unsigned)ElrsIdOtherSaid, (unsigned)ElrsLinkId, (unsigned)ElrsLinkId);
        ElrsNumberLine = 0;
        if (line[0])
        {
            LogText(line, strlen(line), false);
            wrote = true;
        }
    }
    ElrsWifiLook(now); // (the module's WiFi: before the silence is taken as read, below)
    // THE THROTTLE HELD OR NOT (see ElrsHeld): changed here and nowhere else - on the ground. What the module last said of
    // its switch mode stays while its list is read again (channel5Said), and "it has not said" holds.
    {
        // (a change of packet rate or switch mode written and not yet read back to its end: the module may still say the old
        //  mode for a moment - no word is taken until the change is taken or kept)
        if (ElrsWordStale)
        {   // (x11, the review's O3) THE MODULE WAS SILENT WHILE WE LISTENED: it may have restarted behind our back, in another switch mode (its
            // own WiFi page, an update). What it said is not its word any more: not known - so held, below - and its list is read again.
            ElrsWordStale = false;
            ElrsSet[ElrsCrsf::SET_SWITCH].known = false;
            ElrsCh5 = ElrsCrsf::CH5_UNKNOWN;
            ElrsHeldSaid = false;
            ElrsListWanted = true;
            ElrsIdRead = ElrsCrsf::ID_NONE; // (x19: ... nor is its number - a module that has restarted is on its own number until it has ours)
            ElrsIdTries = 0;
        }
        else if (ElrsHeardMs && ElrsCrsf::moduleWasSilent((uint32_t)(now - ElrsHeardMs), ElrsDeafMs)
                 && (ElrsSet[ElrsCrsf::SET_SWITCH].known || ElrsCh5 != ElrsCrsf::CH5_UNKNOWN))
        {   // (x13; review E2, reviewer A's M1) ... AND WHILE IT IS SILENT, its word is not believed EITHER. The word went stale only when the module
            // SPOKE AGAIN: gone on the ground (its WiFi page, an update, another module in the bay), the safety put off while it was away, back in
            // a one-bit mode - "in the air" by then, the stale word waiting for a landing, and the throttle live on one bit for that whole flight.
            // Forgotten here, on the ground, as soon as it is silent: not known, so held (below). Its list is asked for when it has spoken again
            // (ElrsWordStale, above) - not now: nobody is there to answer.
            ElrsSet[ElrsCrsf::SET_SWITCH].known = false;
            ElrsCh5 = ElrsCrsf::CH5_UNKNOWN;
            ElrsHeldSaid = false;
            ElrsIdRead = ElrsCrsf::ID_NONE; // (x19: as above)
        }
        const bool changing = (ElrsChangeStep == 2 || ElrsChangeStep == 3) && (ElrsChange == ElrsCrsf::SET_RATE || ElrsChange == ElrsCrsf::SET_SWITCH);
        const uint8_t said = changing ? ElrsCh5 : ElrsCrsf::channel5Word(ElrsSet[ElrsCrsf::SET_SWITCH], ElrsCh5, ElrsIdRead, ElrsLinkId); // (x19: the word WITH ITS NUMBER)
        if (said != ElrsCh5)
        {
            ElrsCh5 = said;
            ElrsHeldSaid = false; // (held for another reason than before: said again)
        }
        const bool held = ElrsCrsf::throttleHeld(MotorChannel, ElrsCh5);
        if (held != ElrsHeld)
        {
            ElrsHeld = held;
            ElrsHeldSaid = false;
            LastConnectionQuality = 0xFFFF; // (the front page writes its word afresh)
        }
        // Said in the log once: at once when the module has said a mode that does not carry channel 5; when it has said
        // nothing, only once its list has been read to the end without it, or it has not answered at all - on an
        // ordinary start the hold ends by itself a few seconds after the module wakes
        const bool noWord = ElrsCh5 == ElrsCrsf::CH5_UNKNOWN;
        const bool listOver = (ElrsListBegun && list.done) || (ElrsTelem.nModuleInfo && !ElrsTelem.moduleParams) || (!ElrsTelem.nModuleInfo && ElrsModulePings >= ElrsCrsf::PING_TRIES);
        if (ElrsHeld && !ElrsHeldSaid && !wrote && (!noWord || listOver))
        {
            ElrsHeldSaid = true;
            char line[200], mode[40];
            ElrsCrsf::settingWords(ElrsSet[ElrsCrsf::SET_SWITCH], mode, sizeof(mode));
            if (noWord)
                snprintf(line, sizeof(line), PSTR("ELRS: THROTTLE HELD - this model's throttle is channel %u, and the module has not said its switch mode (it must be '16ch Rate/2')"), (unsigned)MotorChannel + 1);
            else
                snprintf(line, sizeof(line), PSTR("ELRS: THROTTLE HELD - this model's throttle is channel %u, and switch mode '%s' does not carry it whole (it needs '16ch Rate/2')"), (unsigned)MotorChannel + 1, mode);
            LogText(line, strlen(line), false);
            wrote = true;
        }
    }
    // The page was opened: the list once more, quietly (the module may have been changed elsewhere - its own WiFi page).
    if (ElrsListWanted && ElrsListBegun && list.done && !list.ready && ElrsListSaid && !ElrsChangeStep && ElrsTelem.moduleParams && ElrsIdQuietNow(now)) // (x19: ... when the ids are quiet)
    {
        ElrsListWanted = false;
        ElrsReadBegin();
        ElrsListSaid = false;
        ElrsListQuiet = true;
        ElrsListLine = 0;
    }
    // A CHANGE ASKED OF THE MODULE (the page's picker). THE ONE PLACE IN THIS FILE WHERE A SETTING OF THE MODULE'S IS
    // WRITTEN: one frame, when no reading is in hand, through the timer's place.
    if (ElrsChangeInBox && !ElrsOtherLen)
    {   // it has gone out: the module has its moment from now
        ElrsChangeInBox = false;
        ElrsChangeMs = now;
    }
    if (ElrsChangeStep == 1 && ((uint32_t)(now - ElrsChangeAskedMs) > ELRS_CHANGE_ASK_MS || (ElrsChange >= ElrsCrsf::SET_COUNT && (ElrsChange != ElrsCrsf::SET_WIFI || !ElrsWifiStill())) || (ElrsCrsf::needsNoModel(ElrsChange) && ElrsState.green)
                                || (ElrsCrsf::needsModel(ElrsChange) && !(ElrsState.green && !ElrsState.silent))))
    {   // not written within its time (the module was being read, or says nothing), or a model has connected since it was asked for (x19: or, for
        // "Model Match", is no longer heard): dropped
        ElrsChangeStep = 0;
        ElrsChangeResult = 2;
    }
    else if (ElrsChangeStep == 1 && !ElrsOtherLen && !list.ready && (!ElrsListBegun || list.done)
             && (ElrsChange == ElrsCrsf::SET_WIFI ? ElrsWifiNumber != 0 : (ElrsSet[ElrsChange].known && ElrsIdRead == ElrsLinkId)) && ElrsIdQuietNow(now))
    {   // (x19: ... and only into the set that is PROVEN to be this model number's, with no id on its way)
        uint8_t f[ElrsCrsf::PARAM_FRAME_LEN];
        const uint8_t number = ElrsChange == ElrsCrsf::SET_WIFI ? ElrsWifiNumber : ElrsSet[ElrsChange].number; // (the WiFi is no number's setting: it wants no proof of one)
        if (ElrsChange == ElrsCrsf::SET_WIFI)
        {
            ElrsTelem.wifiWatch = number;
            ElrsTelem.wifiSaid = ElrsCrsf::CMD_UNSAID; // (only what it says from here on is an answer)
            ElrsWifiOut = false;
            ++ElrsWifiTries;
        }
        if (ElrsChange == ElrsCrsf::SET_RATE || ElrsChange == ElrsCrsf::SET_SWITCH)
        {   // a packet rate brings another switch mode with it: what was read of the switch mode is no longer the module's word -
            // not known, so held (the rule above, from the next pass) until it has said what it now has
            ElrsSet[ElrsCrsf::SET_SWITCH].known = false;
            ElrsCh5 = ElrsCrsf::CH5_UNKNOWN;
            ElrsHeld = ElrsCrsf::throttleHeld(MotorChannel, ElrsCh5); // (held from this pass, not the next)
        }
        ElrsCrsf::buildParamWrite(f, number, ElrsChangeTo);
        noInterrupts();
        for (uint8_t i = 0; i < ElrsCrsf::PARAM_FRAME_LEN; ++i)
            ElrsOther[i] = f[i];
        ElrsOtherIsId = false;
        ElrsOtherLen = ElrsCrsf::PARAM_FRAME_LEN;
        interrupts();
        ElrsChangeInBox = true;
        ElrsChangeStep = 2;
        ElrsChangeReads = 0;
        ElrsChangeMs = now;
        ElrsMismatchLooks = 0; // (x21, the second review's S1: a change of ours - "Only this number" above all - and what the module said of the receiver is of before it: asked afresh)
        ElrsCleanLooks = 0;    // (x22)
        ElrsWordHeld = false; // (x25: the time begins again. "Mismatch" said under this number STANDS - four clean answers take it back, a change of ours does not)
        ElrsWordMs = millis();
        ElrsStatusUnanswered = 0;
    }
    else if (ElrsChangeStep == 2 && !ElrsChangeInBox && ElrsChange != ElrsCrsf::SET_WIFI && (uint32_t)(now - ElrsChangeMs) >= (ElrsChangeReads ? ELRS_CHANGE_AGAIN_MS : ELRS_CHANGE_SETTLE_MS) && ElrsTelem.moduleParams
             && (!ElrsListBegun || list.done) && !list.ready && ElrsIdQuietNow(now))
    {   // ... and the whole list is read again, quietly: a packet rate brings other switch modes and another telemetry figure with it
        for (uint8_t k = 0; k < ElrsCrsf::SET_COUNT; ++k)
            ElrsSet[k].known = false;
        ElrsReadBegin();
        ElrsListBegun = true;
        ElrsListSaid = false;
        ElrsListQuiet = true;
        ElrsListLine = 0;
        ElrsChangeStep = 3;
    }
    ElrsDongleTick(now); // (x20: the look for the dongle, a step at a time - on the ground only, as everything here)
    if ((second || !ElrsViewSig) && CurrentView == ELRSVIEW)
        ElrsViewShow(); // (drawn again only when what it shows has changed; x20: at once when the dongle's look has moved on)
}

// ---- AMS FOR ELRS MODELS, STAGE 1: THE WIRING (24 Nov 2026, Fable; the design, its two reviews and the bench list: elrs_tx23/AMS_ELRS_DESIGN.md) ----
// Malcolm, 20 Nov: "AMS should include ELRS models when the module is in place". The decisions are ElrsCrsf::rxModelId and amsMemoryFor
// (above, tested by themselves); this is where they meet the transmitter.
// WHAT STARTS IT: x21's own detection - the loaded memory's model is heard and the module says "model mismatch" - with AMS on, on the
// ground, on the front page. Once for each connection (again when no model has been connected for AMS_AGAIN_MS, or the pilot has chosen
// another memory).
// WHAT IS DONE: THE RECEIVER IS ASKED ITS OWN NUMBER (ElrsRxAsk, in the ground's routine: its parameters read over the air until "Model
// Id" has come). ALL THE WHILE THE LOADED MEMORY STAYS IN THE BOARD and the module on its number - under which this receiver takes
// nothing, as before there was a search. Nothing is tried.
// WHAT FOLLOWS (ElrsAmsDecide, from the main loop's own chores - ManageTransmitter - never from inside a wait): the receiver said a
// number, and ONE other memory set to ELRS has it: the loaded memory is saved as it stands, and that memory is read into the board -
// once, as LDRC's search loads the one it found: "Model memory found", saved, the front page drawn afresh. The link's own ground rule
// (ElrsLink) then tells the module that memory's number, and the throttle is held until that number's switch mode is read.
// SO THE RECEIVER IS ONLY EVER SENT ITS OWN MEMORY'S STICKS: it obeys the number it said, and the memory loaded is the one with that
// number. (The safety put off around the load changes nothing in that: on the ground the link follows the memory and tells its number;
// when it may fly the link keeps the number it had - of a memory that is no longer in the board, so no copy is made at all: O2.)
// ANYTHING ELSE - "Off", no answer, no "Model Id", no memory or two with that number, this memory's own number - loads nothing: the
// log says which, and x21's warning says "Wrong model number" as it always did.
FLASHMEM static bool ElrsAmsMay()
{
    return AutoModelSelect && ElrsOn && ElrsModel && ModelNumber == ElrsLinkModel && !ElrsMayFly() && CurrentView == FRONTVIEW && CurrentMode == NORMAL && !BuddyPupilOnWireless;
}
// (x25, the third round) Has the search ground to ask the receiver? (ElrsCrsf::amsGround: two "mismatch" answers running, as ever - or the word HELD)
FLASHMEM __attribute__((noinline)) static bool ElrsAmsGround(uint32_t now)
{
    return ElrsCrsf::amsGround(ElrsCrsf::mismatchDue(ElrsMismatchLooks), ElrsWordPending && ElrsWordHeld && SafetyIsDefined(), ElrsMismatchHeard, (uint32_t)(now - ElrsWordMs) >= ElrsCrsf::WORD_WAIT_MS);
}
// x21's warning waits: the receiver is being asked, or is about to be (this connection has not been asked, and it may be)
FLASHMEM static bool ElrsAmsHolds() { return ElrsAmsStep != 0 || (!ElrsAmsDone && ElrsAmsMay()); }
// The front page's part, once a second (ElrsService): true when its words have the box
// (x23, Malcolm 25 Nov: "the searching message appeared rather late and only briefly") THE TITLE STANDS ON behind "Model memory found" until
// the found model is called connected - or is given up, or NUMBER_SETTLE_MS have gone (what the module then says is said: x21's warning).
FLASHMEM __attribute__((noinline)) static void ElrsAmsKeepEnd()
{
    if (!ElrsAmsKeep)
        return;
    ElrsAmsKeep = false;
    if (ElrsAmsWord)
    {
        ElrsAmsWord = false;
        if (CurrentView == FRONTVIEW)
        {   // (not the front page: the title is put back when it shows again - ElrsTitleLook)
            ElrsTitleBack();
            ElrsBoxBack();
        }
    }
}
// ... looked at every second, BEFORE the warnings have their turn (a warning that has the box would leave the search's title standing for ever)
FLASHMEM __attribute__((noinline)) static void ElrsAmsKeepLook(uint32_t now)
{
    if (ElrsAmsKeep && (!ElrsWordPending || (uint32_t)(now - ElrsAmsFoundMs) >= ElrsCrsf::NUMBER_SETTLE_MS))
        ElrsAmsKeepEnd();
}
FLASHMEM __attribute__((noinline)) static bool ElrsAmsSecond()
{
    if ((!ElrsAmsStep && !ElrsAmsKeep) || CurrentView != FRONTVIEW)
        return false;
    char box[] = "Connected";
    SendText(box, (char *)(ElrsAmsStep ? "Asking the receiver ..." : "Model memory found"));
    ElrsAmsFlip = !ElrsAmsFlip;
    SendCommand((char *)(ElrsAmsFlip ? "Title.bco=1055" : "Title.bco=31")); // (two blues, turn about: it is at work - red is for warnings)
    SendText((char *)"Title", (char *)"Searching model memories");           // (Malcolm's words, 24 Nov 2026; the title's box has no room for their three dots)
    ElrsTitleOurs = 2;
    ElrsAmsWord = true;
    return true;
}
// THE RECEIVER ASKED, a step a pass - ON THE GROUND ONLY (ElrsOnTheGround calls it; a request goes out in place of ONE channels frame, through
// the timer's one place, when nothing else is in hand - as a request for one of the module's own settings does). First "who is there?" for
// how many parameters it has (asked afresh for every asking: another receiver may have another count); then its parameters in turn until
// "Model Id" has come - or the list is at its end. Nothing here loads anything: it ends with a number, "Off", or nothing (ElrsRxId), at step 2.
FLASHMEM __attribute__((noinline)) static void ElrsRxAsk(uint32_t now, bool second)
{
    ElrsCrsf::ParamReader &rx = ElrsTelem.rx;
    if (ElrsRxInBox && !ElrsOtherLen)
    {   // the request has gone out: its time for an answer runs from now
        ElrsRxInBox = false;
        rx.sentAt(now);
    }
    if (ElrsAmsStep != 1)
        return;
    const ElrsCrsf::ParamReader &list = ElrsTelem.params;
    const bool free = ElrsState.green && !ElrsState.silent && !ElrsOtherLen && !ElrsWireGap && (!ElrsListBegun || list.done) && !list.ready && !ElrsListWanted && !ElrsChangeStep && ElrsIdQuietNow(now);
    if (!ElrsRxBegun)
    {
        if (ElrsTelem.rxParams)
        {
            rx.lastFirst = rx.triesAPiece = true; // ("Model Id" stands last but one: asked first)
            rx.start(ElrsTelem.rxParams);
            rx.dest = ElrsCrsf::ADDR_RX;
            rx.answerMs = ElrsCrsf::RX_ANSWER_MS;
            rx.triesMost = ElrsCrsf::RX_TRIES;
            ElrsRxBegun = true;
        }
        else if (free && (uint32_t)(now - ElrsRxPingMs) >= ElrsCrsf::PING_EVERY_MS)
        {
            if (ElrsRxPings >= ElrsCrsf::RX_PINGS)
                ElrsAmsStep = 2; // (it has not said how many parameters it has: nothing is known - ElrsRxId stays ID_NONE)
            else
            {
                uint8_t f[ElrsCrsf::PING_LEN];
                ElrsCrsf::buildPing(f);
                noInterrupts();
                for (uint8_t i = 0; i < ElrsCrsf::PING_LEN; ++i)
                    ElrsOther[i] = f[i];
                ElrsOtherIsId = false;
                ElrsOtherLen = ElrsCrsf::PING_LEN;
                interrupts();
                ElrsHearForwarded(now); // (2.1a)
                ++ElrsRxPings;
                ElrsRxPingMs = now;
            }
        }
        return;
    }
    if (rx.ready)
    {   // a whole parameter of the receiver's: is it "Model Id"?
        const uint8_t id = ElrsCrsf::rxModelId(rx.one);
        if (id != ElrsCrsf::ID_NONE)
        {
            ElrsRxId = id;
            ElrsAmsStep = 2;
            return;
        }
        rx.ready = false;
    }
    if (rx.done)
    {   // read to its end, or left unanswered: no "Model Id" was said
        ElrsAmsStep = 2;
        return;
    }
    if (free)
    {
        uint8_t f[ElrsCrsf::PARAM_FRAME_LEN];
        if (rx.next(now, f))
        {
            noInterrupts();
            for (uint8_t i = 0; i < ElrsCrsf::PARAM_FRAME_LEN; ++i)
                ElrsOther[i] = f[i];
            ElrsOtherIsId = false;
            ElrsOtherLen = ElrsCrsf::PARAM_FRAME_LEN;
            interrupts();
            ElrsHearForwarded(now); // (2.1a)
            ElrsRxInBox = true;
        }
    }
}
// A memory into the board, as LDRC's search does it. False: the card did not give it.
FLASHMEM static bool ElrsAmsLoad(uint32_t m)
{
    ModelNumber = m;
    return ReadOneModel(m);
}
// THE ASKING IS OVER; the front page's title and box given back. `decided`: the receiver has said (or will not), and what follows from it is
// done - this connection is not asked again. Not decided - broken off (it may fly, another page): asked afresh when it may be, ELRS_AMS_BREAKS
// times at most in one connection (a line of the log each time: a state that comes and goes must not fill the card).
static const uint8_t ELRS_AMS_BREAKS = 3;
FLASHMEM __attribute__((noinline)) static void ElrsAmsEnd(const char *words, bool decided)
{
    ElrsHearRx(); // (2.1a: this asking's counts, for the bench's line)
    ElrsAmsStep = 0;
    ElrsAmsFor = ModelNumber;
    if (decided || ++ElrsAmsBroken >= ELRS_AMS_BREAKS)
        ElrsAmsDone = true;
    ElrsAmsGoneMs = 0;
    if (ElrsAmsWord && !ElrsAmsKeep) // (x23: found, and the model not yet called connected - the title stands on: ElrsAmsKeepEnd takes it away)
    {
        ElrsAmsWord = false;
        if (CurrentView == FRONTVIEW)
        {   // (not the front page: the title is put back when it shows again - ElrsTitleLook)
            ElrsTitleBack();
            ElrsBoxBack(); // (the front page writes its box afresh at its next second - or, no model connected, it is emptied)
        }
    }
    ElrsSay(words); // (kept for the ground when it may fly)
}
// THE RECEIVER HAS SAID ITS NUMBER, OR WILL NOT (step 2): which memory has it? From the main loop's chores only (ElrsAmsPoll).
FLASHMEM __attribute__((noinline)) static void ElrsAmsDecide(uint32_t now)
{
    const uint8_t id = ElrsRxId;
    const uint32_t tookMs = (uint32_t)(now - ElrsAmsBeganMs);
    char line[200];
    uint8_t found = 0, howMany = 0;
    if (id <= ElrsCrsf::MODEL_ID_MAX && id != ElrsLinkId)
    {   // every other memory's ELRS flag and number, from the card (ElrsSlotPeek: nothing is read into the board for it)
        bool isElrs[MAXMODELNUMBER];
        uint8_t number[MAXMODELNUMBER];
        for (uint32_t m = 0; m < MAXMODELNUMBER; ++m)
        {
            bool e = false;
            uint8_t n = 0;
            isElrs[m] = m >= 1 && m != ModelNumber && ElrsSlotPeek(m, &e, &n) && e;
            number[m] = n;
        }
        found = ElrsCrsf::amsMemoryFor(isElrs, number, 1, MAXMODELNUMBER - 1, (uint8_t)ModelNumber, id, &howMany);
    }
    if (!found)
    {
        if (id == ElrsCrsf::ID_NONE)
            snprintf(line, sizeof(line), PSTR("ELRS: AMS - the receiver did not say its number (%u of its %u parameters read, %u not answered; %lu ms): nothing is loaded"),
                     (unsigned)(ElrsRxBegun ? ElrsTelem.rx.asked ? ElrsTelem.rx.number ? ElrsTelem.rx.number - 1 : ElrsTelem.rx.count : 0 : 0), (unsigned)ElrsTelem.rxParams, (unsigned)ElrsTelem.rx.failed, (unsigned long)tookMs);
        else if (id == ElrsCrsf::RX_ID_OFF)
            snprintf(line, sizeof(line), PSTR("ELRS: AMS - the receiver's Model Match is OFF: it has no number (%lu ms): nothing is loaded"), (unsigned long)tookMs);
        else if (id == ElrsLinkId)
            snprintf(line, sizeof(line), PSTR("ELRS: AMS - the receiver obeys number %u, THIS memory's own (%lu ms): %s; nothing is loaded"), (unsigned)id, (unsigned long)tookMs,
                     ElrsCrsf::mismatchDue(ElrsMismatchLooks) ? PSTR("this number's 'Only this number' must be On") : PSTR("the module's own word on it is still awaited")); // (x25: asked on a held word - its answer connects nothing)
        else
            snprintf(line, sizeof(line), PSTR("ELRS: AMS - the receiver obeys number %u (%lu ms): %u other ELRS memories have that number - nothing is loaded"), (unsigned)id, (unsigned long)tookMs, (unsigned)howMany);
        ElrsAmsEnd(line, true);
        return;
    }
    // FOUND: the loaded memory saved as it stands (its trims are kept in the board until a save - not a board that holds no sound memory:
    // LinkMode.h's own rule), then the one memory with that number
    const uint32_t was = ModelNumber;
    if (strcmp(ModelName, "Not in use") != 0 && strcmp(ModelName, "File error?") != 0)
        SaveAllParameters();
    if (!ElrsAmsLoad(found) || !ElrsModel || ElrsCrsf::modelIdOf(ElrsModelId) != id)
    {   // the card did not give it - or what it gave is not an ELRS memory with the number the receiver said (the card's list and the memory
        // disagree): the memory that was loaded, back - and THAT reading is looked at too
        const bool back = ElrsAmsLoad(was);
        snprintf(line, sizeof(line), PSTR("ELRS: AMS - memory %u (number %u) COULD NOT BE READ AS THAT: memory %u %s"), (unsigned)found, (unsigned)id, (unsigned)was,
                 back ? "is back in the board" : "COULD NOT BE READ BACK EITHER - choose the model again on the Models page");
        if (!back)
            PlaySound(WHAHWHAHMSG);
        UpdateModelsNameEveryWhere();
        ElrsAmsEnd(line, true);
        return;
    }
    snprintf(line, sizeof(line), PSTR("ELRS: AMS - MODEL FOUND: the receiver obeys number %u = memory %u '%.30s' (was memory %u; asked %lu ms)"), (unsigned)id, (unsigned)ModelNumber, ModelName, (unsigned)was, (unsigned long)tookMs);
    ElrsAmsKeep = ElrsWordPending; // (x23: its title stands on until this model is called connected)
    ElrsAmsEnd(line, true);
    if (AnnounceConnected)
        PlaySound(MMFOUND); // "Model memory found", LDRC's own word for it
    ElrsAmsFoundMs = now ? now : 1; // (x22: ... heard out before "Connected" is said, if this model's word still waits)
    if (UseLog)
        LogModelFound();
    SaveAllParameters(); // (as LDRC's search: this memory is the transmitter's from now on)
    // ... and WHAT THE LINK BELIEVES OF THE FLIGHT CONTROLLER IS FORGOTTEN AND ASKED AFRESH, as at a connection (the third review, S1: it may be
    // an EARLIER model's - the link's knowledge is emptied only where the link begins - and "it is Rotorflight" told to this memory would put its
    // arming channel under the safety switch for good). What this memory's own file says goes at once, as ElrsConnected sends it.
    ElrsTelem.rotorflight = false;
    ElrsTelem.rfMajor = ElrsTelem.rfMinor = 0;
    ElrsTelem.fcName[0] = 0;
    ElrsTelem.fresh &= ~ElrsCrsf::F_KIND;
    ElrsPings = 0;
    ElrsPingMs = now - ElrsCrsf::PING_EVERY_MS + 1000;
    if (RotorFlight_V == 1 || RotorFlight_V == 2)
    {
        ElrsCrsf::Item it;
        ElrsCrsf::itemU32(it, ElrsCrsf::ITEM_ROTORFLIGHT, RotorFlight_V);
        ElrsItem(it);
    }
    GotoFrontView(); // (the front page for the memory now in the board: its name, its picture, its bank, its timer)
    ElrsAmsSecond(); // (x23: ... and the search's title on it at once, while the found model's word waits)
}
// Is the receiver to be asked? (nothing in hand)
FLASHMEM __attribute__((noinline)) static void ElrsAmsLookToBegin(uint32_t now)
{
    if (!ElrsState.green)
        ElrsAmsBroken = 0; // (no model: the next one's askings are counted from nothing)
    if (ElrsAmsDone)
    {   // asked already: again only for another connection, or when the pilot has chosen another memory since
        if (ModelNumber != ElrsAmsFor)
            ElrsAmsDone = false;
        else if (ElrsState.green)
            ElrsAmsGoneMs = 0;
        else if (!ElrsAmsGoneMs)
            ElrsAmsGoneMs = now ? now : 1;
        else if ((uint32_t)(now - ElrsAmsGoneMs) >= ElrsCrsf::AMS_AGAIN_MS)
            ElrsAmsDone = false;
        if (ElrsAmsDone)
            return;
        ElrsAmsGoneMs = 0;
        ElrsAmsBroken = 0;
    }
    if (!ElrsAmsMay() || !ElrsState.green || ElrsState.silent || !ElrsAmsGround(now) || ElrsChangeStep || ElrsDongleStep
        || !ElrsCrsf::numberSettled(ElrsNumberChanged, (uint32_t)(now - ElrsNumberMs))) // (x23: not on what the module still says of the number before)
        return;
    ElrsAmsStep = 1;
    ElrsAmsBeganMs = now;
    ElrsAmsConnect = ElrsConnects;
    ElrsRxId = ElrsCrsf::ID_NONE;
    ElrsRxBegun = false;
    ElrsRxPings = 0;
    ElrsRxPingMs = now - ElrsCrsf::PING_EVERY_MS; // (the first "who is there?" at once)
    ElrsTelem.rxParams = 0;                       // (its count asked afresh: this receiver's, not the one before's)
    ElrsTelem.rx.start(0);
    char line[150];
    if (ElrsCrsf::mismatchDue(ElrsMismatchLooks))
        snprintf(line, sizeof(line), PSTR("ELRS: AMS - the receiver obeys another number than %u (memory %u): it is asked which (nothing is changed)"), (unsigned)ElrsLinkId, (unsigned)ModelNumber);
    else // (x25, the third round: begun on a word that is HELD - nothing says the number is another; the receiver is asked all the same)
        snprintf(line, sizeof(line), PSTR("ELRS: AMS - the word is held, number %u not confirmed (memory %u): the receiver is asked its number (nothing is changed)"), (unsigned)ElrsLinkId, (unsigned)ModelNumber);
    ElrsSay(line);
    ElrsAmsSecond(); // (its words at once)
}
// THE SEARCH'S LOOK, every pass of the main loop (ManageTransmitter) - and only there
// ---- THE LOOK FOR AN LDRC MODEL (20 Dec 2026; the rule and its times: ElrsCrsf::lookDue, above) ------------------------------------------------------
// WHEN (ElrsLookMay): the module has the link of the memory in the board (ElrsAmsMay: the automatic choice on, the front page, the normal mode, no pupil's
// transmitter, NOT WHILE IT MAY FLY - ElrsMayFly, the door's own test: the safety on and the motor switch off and the ground stood, or with no safety switch
// the motor switch off) AND NO ELRS MODEL HAS IT OR HAS HAD IT (not heard, not silent-and-not-given-up: ElrsState.green; AND NONE HAS BEEN HEARD ON THIS LINK AT ALL -
// the review's S2, 20 Dec 2026, for every transmitter: a model given up "on the ground" - the safety on, or with no safety switch the motor switch off -
// may be GLIDING out of range, and the look's find would switch its module off. Once an ELRS model has been heard, no look until the link BEGINS AFRESH:
// ElrsBegin - the transmitter switched off and on, or an LDRC memory in the board and then one set to ELRS again. A fade of any length begins nothing;
// nor does another memory set to ELRS chosen on the ground: the link follows it, and is the same link), nothing connected or matched on LDRC's side, no "not this one" standing
// (ModelMatchFailed), LDRC's radio nobody else's (no buddy either way, no model file on it, no receiver update, no binding, no motor-switch box), no wait
// (the main loop's chores only: ElrsAmsPoll), no asking of an ELRS receiver in hand, no restart in flight.
// WHAT GOES: Radio1.write of two zero bytes - what SimplePing and TryToReconnect send a connected receiver - on the transmitter's own pipe, SET AFRESH BEFORE
// EVERY PACKET (SetThePipe, M3 of the review: whoever moved the radio meanwhile; never the default pipe: TryOtherPipe is not used, and no stranger's receiver - nor a V1 receiver waiting unbound - is spoken to).
// AN ANSWER is read as SuccessfulPacket reads it and handed to LDRC's own ParseAckPayload: the hop it may order, and - nothing matched, the light not green -
// GetModelsMacAddress, which calls CompareModelsIDs when both halves of the ID have come twice. THAT ROUTINE DOES THE REST, as for any LDRC receiver:
//  - an LDRC memory holds the ID: it is loaded (memories set to ELRS passed over), named everywhere, saved as the one in use. THE MATCH ITSELF IS NOT KEPT
//    (ElrsLookPoll puts LDRC's flags back to "no model" at once). The model in the board is then no ELRS one: THE DOOR ends the module's link (ElrsLink,
//    MODEL_SETTLE_MS on - never while it may fly) and LDRC CONNECTS AS FOR ANY FRESH CONNECTION, with its own packets from the memory now loaded - its own
//    hearing of the ID and its own match, the safety hold of a Rotorflight model, the motor switch's rule, the announcements, the log. None of that is here.
//  - no LDRC memory holds it: the memory set to ELRS is read back, nothing is stored, nothing bound (ModelMatch.h: ElrsLookRefused in the place of the box) -
//    ONE "not found" sound for that ID in this session (the log: the search's own "not found" line and one of the driver's), and THE LOOK IS OVER until a model is chosen by hand (the Models page's OK
//    takes ModelMatchFailed down) or the transmitter is switched off: that receiver is not spoken to again.
//  - NO WHOLE ID COMES (S1; the numbers and their reasons: ElrsCrsf::lookIdLate, above): the look rests, LOOK_REST_MS silent - the receiver fails safe -
//    and after LOOK_ROUNDS such rounds it is over as for an ID no memory holds (one line in the log, no sound).
// WHAT OF LDRC's OWN SENDING IS NOT DONE HERE, on purpose (SendData, SuccessfulPacket and FailedPacket are not called: they are a connection's):
//  - no channels are worked out or packed, no parameter is taken from the queue (EncodeTheChangedChannels, GetExtraParameters): the packet is empty;
//  - SendData's clock, its timing report, "Connected" (the flag), the count of packets, the packet history, the lost packets, the gaps: a connection's figures;
//  - GreenLedOn and the pipe's hold behind an answer: the connection is LDRC's own, made behind the door;
//  - TryToConnect / TryOtherPipe behind a packet not answered: the own pipe only, the recovery channel moved on here (HopToNextChannel itself);
//  - CheckGap's RedLedOn (it empties SendBuffer, which the module's copy is made from - and no LDRC model is lost here): what it is FOR, "no match outlives
//    its model", is ElrsLookForget - the ID's halves alone - and the rest (S1): a receiver that gives no ID is let fail safe; CheckInactivityTimeout: under a memory set to ELRS nothing asks it, and the look does not either.
// Kept: FlushFifos before the packet, the reading of the answer with its guard on the length, StartInactvityTimeout at an answer.
// NOTHING OF THE MODULE'S IS TOUCHED: its frames are the timer's, from the copy ElrsLink makes - of the memory set to ELRS only.
extern uint32_t MacHalfSeen[2]; // (transceiver.h)
static bool ElrsLookPipe = false;      // LDRC's radio stands on the transmitter's own pipe for the look (put back to the default pipe when it is over)
static bool ElrsLookNow = false;       // an answer of the look's is being read (CompareModelsIDs may be running for it: ElrsLookRefused)
static bool ElrsLookFound = false;     // the look has loaded an LDRC memory; until LDRC has connected it, or it is taken back
static uint32_t ElrsLookSentMs = 0, ElrsLookHeardMs = 0, ElrsLookFirstMs = 0, ElrsLookFoundMs = 0; // the last packet; the last answer and the first of this receiver's (0: none); the found one's first answer
static uint32_t ElrsLookBase = 0;      // the count of models heard when this link began (the look only while none has been heard since: S2)
static uint32_t ElrsLookRestMs = 0;    // S1: silent since then, a round with no whole ID behind it (0: not resting)
static uint8_t ElrsLookRounds = 0;     // S1: such rounds in this link, since the last whole ID
static uint16_t ElrsLookPipeUs = 0;    // M3: what SetThePipe took before the look's last packet - the next is asked for that much before its place
static uint16_t ElrsLookPackets = 0, ElrsLookAnswers = 0; // since the first answer of this receiver's
static uint8_t ElrsLookChannel = 0;    // which of the three recovery channels is next
static uint64_t ElrsLookRefusedId = 0; // the ID no LDRC memory held, said once in this session
static inline void ElrsLookPipeTook(uint32_t us) { ElrsLookPipeUs = us < 2000 ? (uint16_t)us : 2000; } // (never more than two thirds of a period: a wait that was not the pipe's)
FLASHMEM __attribute__((noinline)) static bool ElrsLookMay()
{
    return ElrsAmsMay() && !ElrsState.green && !LedWasGreen && !ModelMatched && !ModelMatchFailed && ElrsConnects == ElrsLookBase &&
           !BuddyMasterOnWireless && !ElrsBuddySet && !ElrsBuddyRadio && !BuddyRadioBusy && !BindingEnabled && !SendNoData && !ReceiverUpdateQuiet && !ReceiverUpdateBusy() &&
           !ModalWaits && !InsideDelayWithDog && !ModelMemoryBusy && !ElrsAmsStep && !FlightRestart;
}
// The halves of an ID heard are forgotten (as ClearMostParameters forgets them - and nothing else of that routine)
FLASHMEM __attribute__((noinline)) static void ElrsLookForget()
{
    MacHalfSeen[0] = MacHalfSeen[1] = 0;
    MacHalfStable = 0;
    ModelsMacUnion.Val64 = 0;
    ModelIdentified = false;
    ElrsLookHeardMs = ElrsLookFirstMs = 0;
    ElrsLookPackets = ElrsLookAnswers = 0;
}
// THE LOOK IS OVER (it may no longer be made, or the link ends): LDRC's radio back on the default pipe, where the transmitter's start left it and where
// LDRC's own search expects it - UNLESS THE RADIO IS SOMEBODY ELSE'S BY NOW (M3 of the review): turned to the pupil (ElrsBuddyRadio: ElrsEnd puts all of it
// back, ConfigureRadio), listening for a master (a pupil's transmitter), or carrying a model file (BuddyRadioBusy). Their pipe is not touched. NONE OF LDRC's FLAGS IS THE LOOK'S (BoundFlag, the pipe's two, the lights): they say "no model" throughout, as under any
// memory set to ELRS - but for the one moment an answer is read (below).
FLASHMEM __attribute__((noinline)) static void ElrsLookOver()
{
    if (!ElrsLookPipe)
        return;
    ElrsLookPipe = false;
    if (!ElrsBuddyRadio && !BuddyPupilOnWireless && !BuddyRadioBusy)
        SetThePipe(DefaultPipe);
    if (!ElrsLookNow) // (an answer being read may be a find in the making - the door can end the link inside its save's wait: the find forgets for itself)
        ElrsLookForget(); // (also where an ELRS model has just been called connected, 'matched' its own word: no half of an LDRC receiver's ID stands beside it)
}
// S1: A ROUND IS OVER WITH NO WHOLE ID. Silent for LOOK_REST_MS (the receiver's failsafe is its own again); the round counted, and the last one said.
// (M1 of the re-review) ... OR THE LOOK WAS STOPPED WITH ANSWERS BEHIND IT: the same round, the rest counted from the last packet that receiver took.
FLASHMEM __attribute__((noinline)) static void ElrsLookRound(uint32_t from)
{
    char l[150];
    const uint16_t answers = ElrsLookAnswers;
    ElrsLookOver(); // (the radio back on the default pipe, the halves forgotten)
    ElrsLookRestMs = from ? from : 1;
    if (ElrsLookRounds < 255)
        ++ElrsLookRounds;
    if (ElrsCrsf::lookGivesUp(ElrsLookRounds))
    {
        ModelMatchFailed = true; // (as an ID no memory holds: until a model is chosen by hand, or the transmitter is switched off)
        ElrsLookRounds = 0;      // (... and a model chosen by hand begins the count again)
        ElrsSay(PSTR("ELRS: an LDRC receiver answers the look and gives no whole ID - NOT connected, not asked again (choose its model by hand)"));
        return;
    }
    snprintf(l, sizeof(l), PSTR("ELRS: an LDRC receiver answered the look %u times and gave no whole ID: silent for %lu s (it fails safe, and its ID begins again)"), (unsigned)answers, (unsigned long)(ElrsCrsf::LOOK_REST_MS / 1000));
    ElrsSay(l);
}
// ModelMatch.h asks, where a receiver's ID is in no LDRC memory and the memory in the board is set to ELRS: was it the look that heard it? Then no box
// (a box holds the switches, and an ELRS model may be switched on at any moment): as the pilot's "No" - not matched, not bound, no further try - and
// one sound, one line, once for that ID.
FLASHMEM bool ElrsLookRefused()
{
    if (!ElrsLookNow)
        return false;
    ModelMatchFailed = true;
    ModelMatched = false;
    BoundFlag = false;
    UsingDefaultPipeAddress = true;
    ElrsLookRounds = 0;
    if (ModelsMacUnion.Val64 != ElrsLookRefusedId)
    {
        ElrsLookRefusedId = ModelsMacUnion.Val64;
        PlaySound(NOTFOUND);
        ElrsSay(PSTR("ELRS: an LDRC receiver answered whose ID is in no LDRC memory - NOT connected, not asked again (choose its model by hand)"));
    }
    return true;
}
FLASHMEM __attribute__((noinline)) static void ElrsLookPoll(uint32_t now)
{
    if (!ElrsOn)
    {
        ElrsLookBase = ElrsConnects; // (S2: THE ONLY PLACE - no link: the next one begins afresh, with no ELRS model heard on it)
        ElrsLookSentMs = now; // (a link that begins: the module first - the first look LOOK_SEEK_MS behind it)
        ElrsLookRestMs = 0;
        ElrsLookRounds = 0;
    }
    if (ElrsLookFound)
    {   // AN LDRC MEMORY WAS LOADED BY THE LOOK. LDRC has connected it (behind the door, by its own match): the bench's line, once. (Not within a
        // minute - the safety off, the model switched off again: the line is not owed any more. The memory stays loaded, as one chosen by hand.)
        if (!ElrsOn && LedWasGreen && !ElrsModel)
        {
            char l[110];
            snprintf(l, sizeof(l), PSTR("ELRS: the LDRC model found by the look is connected, %lu ms after its first answer"), (unsigned long)(now - ElrsLookFoundMs));
            ElrsLookFound = false;
            ElrsSay(l);
        }
        else if (ElrsCrsf::lookForgets((uint32_t)(now - ElrsLookFoundMs)) || ElrsModel)
            ElrsLookFound = false;
        return;
    }
    if (!ElrsLookMay())
    {   // (M1 of the re-review) STOPPED - and if this receiver has answered, that was a round: counted, the rest owed from its last answer
        if (ElrsLookFirstMs)
            ElrsLookRound(ElrsLookHeardMs);
        else
            ElrsLookOver();
        return;
    }
    if (ElrsLookRestMs)
    {   // S1: RESTING - nothing is sent, the radio is on the default pipe (ElrsLookOver), the halves are forgotten
        if (!ElrsCrsf::lookRested((uint32_t)(now - ElrsLookRestMs)))
            return;
        ElrsLookRestMs = 0;
        ElrsLookSentMs = now;
    }
    if (ElrsLookFirstMs && ElrsCrsf::lookIdLate(ElrsLookAnswers, (uint32_t)(now - ElrsLookFirstMs)))
    {   // S1: IT ANSWERS (or answered, and went away) AND NO WHOLE ID HAS COME: not kept alive
        ElrsLookRound(now);
        return;
    }
    if (!ElrsLookPipe)
    {   // THE LOOK TAKES THE RADIO: what stood half-heard before is nobody's now (M2 of the review: an ID's halves left by LDRC's own search under
        // the memory before this one), a recovery channel, and the pipe once for its time - THE FIRST PACKET A PACE LATER, as the buddy's first ask
        if ((uint32_t)(now - ElrsLookSentMs) < ElrsCrsf::LOOK_SEEK_MS)
            return;
        ElrsLookSentMs = now;
        ElrsLookForget();
        ElrsLookPipe = true;
        const uint32_t t0 = micros();
        SetThePipe(TeensyMACAddPipe);
        ElrsLookPipeTook((uint32_t)(micros() - t0));
        NextChannel = FHSS_data::Used_Recovery_Channels[ElrsLookChannel];
        HopToNextChannel();
        return;
    }
    // (M3: the packet's place among the module's is the WRITE's - so it is asked for SetThePipe's own time earlier, as that was found the last time)
    if (!ElrsCrsf::lookDue(ElrsLookHeardMs != 0, ElrsCrsf::buddyTurns(ElrsPacer.intervalUs), (uint32_t)(micros() - ElrsTickUs) + ElrsLookPipeUs, (uint32_t)(now - ElrsLookSentMs)))
        return;
    ElrsLookSentMs = now;
    {   // THE OWN PIPE, BEFORE EVERY PACKET (M3 of the review; TryOtherPipe's own-pipe half, without its flags): never the default pipe, never the
        // pupil's, whoever set LDRC's radio since the last one
        const uint32_t t0 = micros();
        SetThePipe(TeensyMACAddPipe);
        ElrsLookPipeTook((uint32_t)(micros() - t0));
    }
    uint16_t Empty = 0; // NO CHANNEL, NO PARAMETER: the mask alone, and it says "none"
    FlushFifos();
    if (ElrsLookHeardMs && ElrsLookPackets < 65535)
        ++ElrsLookPackets;
    if (!Radio1.write(&Empty, 2))
    {
        if (!ElrsLookHeardMs)
        {   // nothing answers: the next of the three recovery channels, turn about (as TryToConnect), set now for the next packet; one that has answered
            // is followed where its answers say (ParseAckPayload)
            if (++ElrsLookChannel >= 3)
                ElrsLookChannel = 0;
            NextChannel = FHSS_data::Used_Recovery_Channels[ElrsLookChannel];
            HopToNextChannel();
        }
        return;
    }
    if (!ElrsLookHeardMs)
    {
        ElrsLookFirstMs = now ? now : 1;
        ElrsLookPackets = 1;
        ElrsLookAnswers = 0;
    }
    ElrsLookHeardMs = now ? now : 1;
    ++ElrsLookAnswers;
    StartInactvityTimeout();
    if (!Radio1.available())
        return;
    {   // (as SuccessfulPacket reads it: an answer longer than the six bytes is cut, not written over what stands behind them)
        uint8_t PayloadSize = Radio1.getDynamicPayloadSize();
        if (PayloadSize > sizeof(AckPayload))
        {
            uint8_t Oversize[32];
            Radio1.read(Oversize, PayloadSize);
            memcpy(&AckPayload, Oversize, sizeof(AckPayload));
        }
        else
            Radio1.read(&AckPayload, PayloadSize);
    }
    const uint32_t first = ElrsLookFirstMs;
    const uint16_t packets = ElrsLookPackets, answers = ElrsLookAnswers;
    ElrsLookNow = true;
    UsingDefaultPipeAddress = false; // (an ID counts on the transmitter's own pipe only - GetModelsMacAddress: and that is where this answer came from)
    ParseAckPayload(); // (LDRC's own: the hop, and - not matched, not green - GetModelsMacAddress and CompareModelsIDs: the search of the memories and the load are theirs)
    ElrsLookNow = false;
    if (!ModelMatched)
        UsingDefaultPipeAddress = true; // ("no model", as it stood)
    if (ModelMatched && !ElrsModel)
    {   // AN LDRC MEMORY HOLDS THIS RECEIVER'S ID AND IS LOADED. That is all the look does: THE MATCH IS NOT KEPT - LDRC's flags back to "no model"
        // (ClearMostParameters' words for these, and nothing else of it), the halves of the ID forgotten, the radio on the default pipe. LDRC's own
        // radio hears the receiver again behind the door, with its own packets from the memory now loaded, and matches and connects it itself
        // ("Model matched", "Connected"). And where the door does not end the module's link (the safety off, the motor switch on in this very
        // moment: not ended while it may fly), nothing stands "matched" meanwhile: the memory is loaded as if chosen by hand, no more.
        const uint32_t done = millis();
        char l[150];
        snprintf(l, sizeof(l), PSTR("ELRS: an LDRC receiver answered the look: memory %u loaded %lu ms after its first answer (%u empty packets, %u answered)"),
                 (unsigned)ModelNumber, (unsigned long)(done - first), (unsigned)packets, (unsigned)answers);
        ElrsLookFound = true;
        ElrsLookRounds = 0;
        ElrsLookFoundMs = first;
        ModelMatched = false;
        BoundFlag = false;
        UsingDefaultPipeAddress = true;
        Connect_MMmsg = 0;
        ElrsLookOver();
        ElrsLookForget(); // (NOT a second forgetting: where the save's wait let the door end the link, ElrsEnd's ElrsLookOver ran while the match still stood, and kept the halves)
        ElrsSay(l);
    }
    else if (ModelMatchFailed)
        ElrsLookOver(); // (no LDRC memory holds it: said in ElrsLookRefused - silent from here on)
}
FLASHMEM void ElrsAmsPoll()
{
    const uint32_t now = millis();
    ElrsBarLook(now); // (TEST 51: the bar's words, every pass - it was the first line of the check's poll, which is gone with the ELRS search)
    ElrsFlightPoll(now); // (TEST 49) the end-of-flight summary's volts: every battery reading that arrives (in flash; reads and compares)
    ElrsWifiPageLook(); // (17 Dec 2026) the red page while the module's WiFi is on: a page command waits, so it is sent from here, never from the link's service
    ElrsMatchLook();    // (18 Dec 2026) the question at the wrong model number: a page command too - from here, as that one
    ElrsLookPoll(now);  // (20 Dec 2026) the look for an LDRC model while no ELRS model has the link: the main loop's chores only, never in a wait
    if (!ElrsAmsStep)
    {
        ElrsAmsLookToBegin(now);
        return;
    }
    if (!ElrsAmsMay() || !ElrsState.green || ElrsConnects != ElrsAmsConnect)
    {   // it may fly, the front page left, AMS off, another memory chosen, the model gone (or gone and another come - the third review, S3: an
        // answer is only believed of the connection it was asked in): over - nothing was changed, nothing is to put back
        ElrsAmsEnd(PSTR("ELRS: AMS - the asking ended (it may fly, the front page left, or the model gone): nothing is loaded"), false);
        return;
    }
    if (ElrsAmsStep == 1)
    {
        if ((uint32_t)(now - ElrsAmsBeganMs) >= ElrsCrsf::AMS_ASK_MS)
            ElrsAmsStep = 2; // (too long: what has been said by now is all there is - nothing)
        return;
    }
    if (ElrsState.silent || !ElrsAmsGround(now))
    {   // ... and nothing is loaded for a model that is not heard just now, or of which the module no longer says "mismatch" (S3) - (x25) nor is its word held any more
        ElrsAmsEnd(PSTR("ELRS: AMS - the asking ended (the model is not heard, or no longer mismatched): nothing is loaded"), false);
        return;
    }
    ElrsAmsDecide(now);
}

// Every pass: the line started when the module has had its power for a moment, what the module says read, its timing
// word to the pacer, the model heard or not, its telemetry into the transmitter's own boxes. Never waits.
// The start's line for the log, once a start (kept out of the fast code): when the module spoke, and when its id went
FLASHMEM __attribute__((noinline)) static void ElrsSayStart()
{
    char l[200];
    if (ElrsFirstFrameMs)
        snprintf(l, sizeof(l), PSTR("ELRS: module spoke after %lu ms (%lu 'who is there?' first; its first byte at %lu ms); model id sent at %lu ms"),
                 (unsigned long)(ElrsFirstFrameMs - ElrsLineBegunMs), (unsigned long)ElrsKnocks, (unsigned long)(ElrsFirstByteMs ? ElrsFirstByteMs - ElrsLineBegunMs : 0), (unsigned long)(ElrsIdMs ? ElrsIdMs - ElrsLineBegunMs : 0));
    else
        snprintf(l, sizeof(l), PSTR("ELRS: module SILENT to %lu 'who is there?' (bytes in %lu) - the channels since %lu ms after the line began"),
                 (unsigned long)ElrsKnocks, (unsigned long)ElrsBytesIn, (unsigned long)(ElrsKnockEndedMs - ElrsLineBegunMs));
    ElrsSay(l);
}
FASTRUN static void ElrsService()
{
    const uint32_t now = millis(); // (its own look at the clock: the power's moment was stamped after ElrsLink() looked)
    if (!ElrsStarted)
    {
        if (!ElrsPowered)
            ElrsPowerOn(); // power first ...
        if (!ElrsCrsf::lineMayStart(ElrsPowered, ElrsPowerOnMs, now))
            return; // ... and the line only when the module has had it for a moment (never a wait: the next pass looks again)
        if (!ElrsLineHasRoom)
        {
            Serial6.addMemoryForRead(ElrsRxMore, sizeof(ElrsRxMore));
            ElrsLineHasRoom = true;
        }
        Serial6.begin(400000, SERIAL_8N1_RXINV_TXINV | SERIAL_HALF_DUPLEX); // (inverted: THE MODULE'S OWN START)
        ElrsLineBegunMs = now ? now : 1;
        ElrsFirstByteMs = ElrsFirstFrameMs = ElrsKnockEndedMs = ElrsKnockEndSent = ElrsIdMs = 0;
        ElrsIdStep = 0;
        // THE ID GOES THREE TIMES AT THE LINE'S START, WHATEVER THE NUMBER (x19, the second review's B1: every number but 0; 2.0w, 26 Nov
        // 2026: number 0 too). B1's reason: a module that does not hear the one id goes on after its 2.5 s with the set of the number IT IS
        // ON - another packet rate and switch mode under a throttle the stamp says is free, and with model match a receiver that obeys
        // nothing. Number 0 was left at once because "a module fresh from its power-on is on number 0": true where pin 10 switches its
        // power - and NO TRANSMITTER HAS SUCH A SWITCH. A module that keeps its power sits on the number it was last told: behind another
        // memory on that memory's, behind a check of the search's settings on 62. So number 0 is told as every number is (the play, C14).
        ElrsIdsLeft = ElrsCrsf::ID_AGAIN_TIMES - 1;
        ElrsStartSaid = false;
        ElrsKnocks = 0;
        ElrsKnockVotesMs = 0;
        ElrsKnockTimedOut = false;
        ElrsHeardMs = 0; // (x10) a new line: the module has not spoken on it
        ElrsHeardFrames = ElrsTelem.framesOk;
        ElrsDeafMs = 0;
        ElrsWireMs = 0; // (x8) a new line: no frame of ours on it yet, no silence to answer
        ElrsWireGap = false;
        ElrsKnock = true; // the knock begins with the line (the timer is not running yet)
        ElrsLoadedUs = ElrsCrsf::DEFAULT_PERIOD_US;
        if (!ElrsTimer.begin(ElrsSendIsr, ElrsCrsf::DEFAULT_PERIOD_US))
            ElrsSay(PSTR("ELRS: NO TIMER FREE - no frame will be sent")); // (the Teensy has four such timers and the transmitter uses none: this should never be seen)
        ElrsStarted = true;
        ElrsLastPassMs = now;
    }
    if ((uint32_t)(now - ElrsLastPassMs) > ElrsCrsf::LINE_STALE_MS)
        ElrsAwayLook(now, (uint32_t)(now - ElrsLastPassMs)); // loop() has been away (another mode, a box on the screen): what the line holds is old - thrown away,
                                                             // not read as news. And a model that was heard when loop() left is not called silent for the absence: the
                                                             // line gets its time to say - (x24) ONCE, not at every return: ElrsAwayLook, in flash, has the rule
    if (ElrsWireGap)
    {   // ... AND THE MODEL ID AGAIN (ID_AGAIN_AWAY_MS): THE WIRE WAS SILENT - the timer says so itself, at the first frame it writes behind
        // the silence (x8: asked of the wire, not of this service's own absence - no copy of the sticks is made while the model in memory
        // is another, in a box's wait, in a mode that sends nothing, and this service runs through all of them). The module may have
        // dropped its handset - it would wait for an id as at its start. ID_AFTER_FRAMES channels frames from now, in the air too -
        // whatever the id's step was (one that lay in the timer's place went before the silence, or goes first and counts for nothing),
        // and ID_AGAIN_TIMES times in all (below): the module may not hear the first.
        ElrsWireGap = false; // (the timer sets it again only behind another half second of silence)
        ElrsIdStep = 0;
        ElrsKnockEndSent = ElrsSent;
        ElrsIdsLeft = ElrsCrsf::ID_AGAIN_TIMES - 1;
        ++ElrsIdsAgain;
    }
    if ((uint32_t)(now - ElrsLastPassMs) > ElrsDeafMs)
        ElrsDeafMs = (uint32_t)(now - ElrsLastPassMs); // (x11, O3) our own longest absence from the line since the module's last frame
    ElrsLastPassMs = now;
    for (uint16_t k = 0; k < 512 && Serial6.available(); ++k)
    {
        ++ElrsBytesIn;
        if (!ElrsFirstByteMs)
            ElrsFirstByteMs = now ? now : 1;
        ElrsParser.feed((uint8_t)Serial6.read(), ElrsTelem, now);
    }
    if (ElrsTelem.framesOk != ElrsHeardFrames)
    {   // THE MODULE HAS SPOKEN in this pass ... AND THE MODEL ID AGAIN WHEN IT HAD BEEN SILENT (x10, MODULE_QUIET_MS): it may have restarted by
        // itself - no silence of ours - and be waiting for an id as at its start. The same three ids, in the air too. (Not the line's
        // first word: ElrsHeardMs is 0 until then, and the line's own id is on its way.)
        if (ElrsCrsf::moduleSpokeAgain(ElrsHeardMs, now))
        {
            ElrsIdStep = 0;
            ElrsKnockEndSent = ElrsSent;
            ElrsIdsLeft = ElrsCrsf::ID_AGAIN_TIMES - 1;
            ++ElrsIdsAgain;
            if (ElrsCrsf::moduleWasSilent((uint32_t)(now - ElrsHeardMs), ElrsDeafMs))
                ElrsWordStale = true; // (x11, the review's O3: taken on the ground - ElrsOnTheGround)
        }
        ElrsHeardFrames = ElrsTelem.framesOk;
        ElrsHeardMs = now ? now : 1;
        ElrsDeafMs = 0;
    }
    // THE KNOCK'S END (THE MODULE'S OWN START): the module's first good frame ends it - the timer may have ended it already
    if (ElrsTelem.framesOk && !ElrsFirstFrameMs)
    {
        ElrsFirstFrameMs = now ? now : 1;
        ElrsKnock = false;
    }
    if (!ElrsKnock && !ElrsKnockEndedMs)
    {   // (ended here just now, or by the timer since the last pass)
        ElrsKnockEndedMs = now ? now : 1;
        ElrsKnockEndSent = ElrsSent;
    }
    // ... AND THE MODEL ID, once: the module has spoken, and ID_AFTER_FRAMES channels frames have gone since the knock ended (it has our
    // channels before its radio starts). In the air too - after a restart in flight this is what brings the model back seconds sooner:
    // one frame in place of one channels frame.
    if (ElrsIdStep == 0 && ElrsFirstFrameMs && ElrsKnockEndedMs && !ElrsOtherLen && (uint32_t)(ElrsSent - ElrsKnockEndSent) >= ElrsCrsf::ID_AFTER_FRAMES)
    {
        uint8_t f[ElrsCrsf::MODEL_ID_LEN];
        ElrsCrsf::buildModelId(ElrsLinkId, f); // (x19: THE LINK'S number - 0 to MODEL_ID_MAX, never above)
        noInterrupts();
        for (uint8_t i = 0; i < ElrsCrsf::MODEL_ID_LEN; ++i)
            ElrsOther[i] = f[i];
        ElrsOtherIsId = true;
        ElrsOtherLen = ElrsCrsf::MODEL_ID_LEN;
        interrupts();
        ElrsIdStep = 1;
    }
    else if (ElrsIdStep == 1 && !ElrsOtherLen)
    {
        ElrsIdStep = 2;
        ElrsIdMs = now ? now : 1;
        if (ElrsIdFirst > ELRS_ID_MOMENT_PERIODS)
            ElrsIdFirst = ELRS_ID_MOMENT_PERIODS; // (B215, M1: a new number's id has gone - the module's moment, then the new memory's channels; one byte, and the timer only counts it down)
    }
    else if (ElrsCrsf::idRepeatDue(ElrsIdStep, ElrsIdsLeft, (uint32_t)(now - ElrsIdMs)))
    {   // ... and behind an absence it is owed again (ID_AGAIN_EVERY_MS after the one before, by the clock): the same road as the first
        --ElrsIdsLeft;
        ElrsIdStep = 0;
        ElrsKnockEndSent = ElrsSent;
    }
    else if (ElrsKnockEndedMs && !ElrsStartSaid && (ElrsIdStep == 2 || (!ElrsFirstFrameMs && (uint32_t)(now - ElrsKnockEndedMs) >= 500)))
    {   // the start's line - a write to the card, so: when the id has gone (or, the module silent, half a second after the knock ended)
        ElrsStartSaid = true;
        ElrsSayStart();
    }
    noInterrupts();
    ElrsPacer.onTiming(ElrsTelem, now);
    interrupts();

    // heard or not, and what follows from it (THE MODEL'S OWN LINK above)
    bool heard = ElrsCrsf::linkHeard(ElrsTelem, now);
    if (!ElrsState.green && SendNoData)
        heard = false; // The motor switch was refused ("please turn it off") and has not been seen off since. LDRC connects no model
                       // until it has (it sends nothing); here the sticks go on, the throttle held low, but no model is CONNECTED
                       // until then either - or the switch, still on, would start the motor at the connection.
    if (ElrsStale.stale && ElrsStaleGround())
        heard = false; // (TEST 84) the module says "no receiver" and repeats its last figures (ElrsCrsf::StaleWatch): ON THE GROUND they are not the model heard (it is set only with a safety switch in use)
    const bool wasHeard = ElrsState.green && !ElrsState.silent; // (x5: the Telemetry page's tally - below, behind "Connected")
    const bool wasSilent = ElrsState.silent;
    const bool ground = SafetyIsDefined() && !ElrsMayFly(); // (TEST 34: the ground has stood - with no safety switch, never: ElrsMayFly there reads ElrsState itself)
    const int change = ElrsState.step(heard, MotorEnabled && !ElrsHeld, ground, now); // (a held throttle's motor switch starts nothing: it has not "been on")
    if (change > 0)
        ElrsHeardFirst(now); // (x22: on the ground its word waits for the module's on the number; when it may fly it is connected there, as it always was)
    else if (change < 0)
        ElrsGoneNow(ground, now);
    else if (ElrsState.green && !LedWasGreen && !(ElrsWordPending && ElrsWordWaits(now)))
        ElrsSaidNow(now); // The transmitter put its own light out (a setting redrawn, a mode of its own): connected again, as LDRC's next
                          // packet would say. Never "no model" from here: only LinkState gives a model up, and never with the motor running.
                          // (x22) ... or a word that waited, waits no longer.
    else if (ElrsState.silent != wasSilent)
    {
        if (ElrsState.silent)
        {
            ElrsSilentSay(); // ("ELRS: NO TELEMETRY - nothing heard from the model; the sticks are still sent" - x24: with the figures, in flash)
            if (AnnounceConnected || MotorEnabled) // (with the motor switch on it is a WARNING, whatever "announce connected" says)
                PlaySound(WHAHWHAHMSG);
            ElrsSilentSoundMs = now ? now : 1;
        }
        else
        {
            ElrsSay(PSTR("ELRS: telemetry back"));
            LastConnectionQuality = 0xFFFF; // (the front page writes "Connected" and its bar afresh at its next second, whatever the figure)
            ElrsSilentSoundMs = 0;
        }
    }
    else if (ElrsSilentSoundMs && ElrsCrsf::silentSoundDue(ElrsState.green, ElrsState.silent, MotorEnabled, (uint32_t)(now - ElrsSilentSoundMs)))
    {   // ... AND AGAIN, while nothing is heard and the motor switch is on (SILENT_AGAIN_MS above). A sound is a word to the screen: nothing waits.
        ElrsSilentSoundMs = now ? now : 1;
        PlaySound(WHAHWHAHMSG);
    }
    if (!ElrsState.green)
        ElrsSilentSoundMs = 0; // (given up, or never connected: nothing to say again)
    Connected = ElrsState.green && !ElrsState.silent; // (the battery warnings ask this: no warning from old figures)
    ElrsTally.look(wasHeard, Connected, ElrsTelem);   // (x5) the lowest quality, the weakest signal, a link lost: in the air and on the ground alike
    // No model, and the light not red (a mode of the transmitter's own put it out - a calibration, the link to the Mac):
    // red after RED_LED_ON_TIME, as LDRC has it (CheckGap) - red is what refuses the motor switch while there is no model.
    if (!ElrsState.green && !LedWasRed && !LedWasGreen)
    {
        if (!ElrsNotRedMs)
            ElrsNotRedMs = now ? now : 1;
        else if ((uint32_t)(now - ElrsNotRedMs) >= RED_LED_ON_TIME)
        {
            ElrsNotRedMs = 0;
            RedLedOn();
        }
    }
    else
        ElrsNotRedMs = 0;

    // the model's telemetry, as the items an LDRC receiver would send
    if (ElrsState.green)
    {
        ElrsCrsf::Item items[ElrsCrsf::MAX_ITEMS];
        const uint8_t n = ElrsCrsf::takeItems(ElrsTelem, RXCellCount == 12, RotorFlight_V, items);
        for (uint8_t i = 0; i < n; ++i)
            ElrsItem(items[i]);
        // The head speed again ten times a second while it is fresh: the transmitter smooths it for an LDRC receiver,
        // which sends it about that often - ELRS brings it once or twice a second, and the figure would crawl.
        if (RotorFlight_Version && ElrsTelem.rpmMs && (uint32_t)(now - ElrsTelem.rpmMs) < 3000 && (uint32_t)(now - ElrsRpmItemMs) >= 100)
        {
            ElrsRpmItemMs = now;
            ElrsCrsf::Item it;
            ElrsCrsf::itemU32(it, ElrsCrsf::ITEM_RPM, ElrsCrsf::rpmForItem(ElrsTelem.headRpm));
            ElrsItem(it);
        }
    }

    ParametersToBeSentPointer = 0; // an LDRC receiver's settings: nowhere to send them
    // (TEST 33: the front page's frame rate is not counted here any more - it was the frames SENT while the model was heard; it is the packets the receiver GOT: ElrsPacketsGot)

    if (MotorEnabled && !ElrsMotorWas && ElrsHeld)
    {   // the motor switch put on while the throttle is held: nothing starts - and that is said and heard
        ElrsSay(ElrsCh5 == ElrsCrsf::CH5_UNKNOWN ? PSTR("ELRS: THROTTLE HELD (not read)") : PSTR("ELRS: THROTTLE HELD (not 16ch Rate/2)"));
        if (AnnounceConnected)
            PlaySound(WHAHWHAHMSG);
    }
    ElrsMotorWas = MotorEnabled;
    bool second = false;
    if ((uint32_t)(now - ElrsSecondMs) >= 1000)
    {
        ElrsSecondMs = now;
        second = true;
        // (x18) NO MODULE: looked at every second, whatever the page
        if (!ElrsCrsf::moduleMissing(ElrsState.green, ElrsHeardMs, ElrsLineBegunMs, now))
            ElrsMissingLooks = 0;
        else if (ElrsMissingLooks < 255)
            ++ElrsMissingLooks;
        const bool noModule = ElrsCrsf::noModuleDue(ElrsMissingLooks);
        if (!noModule && (ElrsNoModuleWord || ElrsNoModuleSaid))
        {   // the module is heard (or a model is connected): the words leave the box. No model connected: the box as the transmitter's
            // "no model" has it. Connected: the front page writes "Connected" afresh at its next second (as behind "No telemetry").
            if (ElrsNoModuleWord && CurrentView == FRONTVIEW)
            {
                ElrsBoxBack();
                ElrsTitleBack(); // (x18b)
            }
            ElrsNoModuleWord = ElrsNoModuleSaid = false;
        }
        ElrsAmsKeepLook(now); // (x23: the search's title, kept behind "Model memory found", ends first - connected, or the link's settling time gone)
        if (ElrsMismatchSecond(noModule, now))
            ; // (x21: "Wrong model number" has the box and the title)
        else if (ElrsWifiSecond())
            ; // (the module's WiFi is on: no model can connect - the box and the title say so)
        else if (noModule && CurrentView == FRONTVIEW)
        {
            char box[] = "Connected", words[] = "No ELRS module";
            SendText(box, words);
            ElrsNoModuleFlip = !ElrsNoModuleFlip;
            ElrsTitleSays(ElrsNoModuleFlip); // (x18b) ... and BIG, on red, at the top of the page
            ElrsNoModuleWord = true;
            if (!ElrsNoModuleSaid)
            {   // once for each time it goes missing: heard (a warning, whatever "announce connected" says) and kept in the log
                ElrsNoModuleSaid = true;
                PlaySound(WHAHWHAHMSG);
                ElrsSay(PSTR("ELRS: NO MODULE - not one good frame from it since its line began, 3 s and more ago (the front page says \"No ELRS module\")"));
            }
        }
        else if (ElrsAmsSecond())
            ; // (AMS: "Searching model memories" has the title, and the box says which try)
        else if ((!ElrsModel || ModelNumber != ElrsLinkModel) && CurrentView == FRONTVIEW)
        {   // (x11) THE LINK IS KEPT (x7: it may fly) and the model in memory is not an ELRS one - or (x12) not THE LINK'S OWN: that model has no radio until the safety is on - said, where the pilot looks
            char box[] = "Connected", words[] = "ELRS link kept";
            SendText(box, words);
            ElrsKeptWord = true; // (x13: taken away when the link ends, ElrsEnd)
        }
        else if (ElrsState.green && ElrsState.silent && CurrentView == FRONTVIEW)
        {
            char box[] = "Connected", words[] = "No telemetry";
            SendText(box, words);
        }
        else if (ElrsState.green && LedWasGreen && ElrsHeld && CurrentView == FRONTVIEW // (S2: of a model that is connected - the front page's writer puts the box right afterwards)
                 && (ElrsCh5 != ElrsCrsf::CH5_UNKNOWN || MotorEnabled || (uint32_t)(now - ElrsBeganMs) > 10000))
        {   // (held for want of the module's word: said only when the motor switch is on, or after ten seconds - on an ordinary
            //  start the word comes within a few)
            char box[] = "Connected", words[] = "Throttle held";
            SendText(box, words);
        }
        // (x16) THE SAFETY OFF ON A RANGE-CHECK POWER: the front page's red box says so, every second while it is so (the motor running too),
        // and the warning sound once. The box is the one "SAFETY OFF!!" uses (Motor_sign.h): a battery warning keeps it; when this ends it
        // goes back as that warning leaves it.
        const ElrsCrsf::Setting &maxPower = ElrsSet[ElrsCrsf::SET_POWER];
        const uint16_t mwSet = ElrsPowerChoiceMw(maxPower, maxPower.value);
        // (x17) THE RANGE WALK: on a range-check power the warning sound says "the link is weak" - he is walking away from the screen. Nothing
        // is written on it. (At a flying power the rule's first word is false: none of this.)
        if (ElrsCrsf::rangeLinkWeak(ElrsState.green, ElrsState.silent, mwSet, ElrsPowerTopMw(maxPower), ElrsTelem.upLq, ElrsCrsf::strongerDbm(ElrsTelem)))
        {
            if (ElrsWeakLooks < 65535)
                ++ElrsWeakLooks;
            if (ElrsCrsf::rangeSoundDue(ElrsWeakLooks))
                PlaySound(WHAHWHAHMSG);
        }
        else
            ElrsWeakLooks = 0;
        if (ElrsCrsf::lowPowerWarn(ElrsState.green /* x16b: through "No telemetry" too - at a range-check power that is the first sign of trouble */, RadiosMustBeOff(), mwSet, ElrsPowerTopMw(maxPower)))
        {
            if (!ElrsLowSaid)
            {
                ElrsLowSaid = true;
                PlaySound(WHAHWHAHMSG);
            }
            if (CurrentView == FRONTVIEW && !BatteryWarningShown && !SafetyOffWarning && !CurrentWarningShownAt)
            {   // (x16b, the review: ... nor while the safety's own red words have the box - "SAFETY OFF!!" on a fresh connection, written on
                // another clock: chance decided which was seen - nor in the current warning's six seconds. These words come when those end.)
                char words[20];
                snprintf(words, sizeof(words), "POWER %umW", (unsigned)mwSet);
                SendCommand((char *)"Warning.bco=63488"); // bright red
                SendCommand(WarnNow);
                SendText((char *)"Warning", words);
                ElrsLowShown = true;
            }
        }
        else
        {
            ElrsLowSaid = false;
            if (ElrsLowShown)
            {
                ElrsLowShown = false;
                if (CurrentView == FRONTVIEW)
                {
                    SendCommand((char *)"Warning.bco=4426"); // (the box's own navy: the theme maps it back)
                    if (!(RotorFlight_V && LedWasGreen) && !BatteryWarningShown)
                        SendCommand(WarnOff); // (a Rotorflight model's box goes back to the ESC temperature at its next second)
                }
            }
        }
    }
    // FROM HERE, WHAT IS ONLY FOR THE GROUND: "who is there?", the reading of the module's own settings, the bench's
    // lines for the log. While the model may be flying none of it happens - and a frame of ours still waiting in the
    // timer's place is taken back: from that moment nothing takes a channel frame's place. BUT ONE: THE START'S MODEL ID
    // (above) - it was taken back with the rest, in the very pass that left it, and after a restart in flight the module
    // waited its two and a half seconds for it (found by the simulation of its own start). The frame says what it is.
    if (ElrsMayFly())
    {
        noInterrupts();
        const bool tookBack = ElrsOtherLen != 0 && !ElrsOtherIsId; // (looked at and emptied in one piece: the timer may be about to take it)
        if (!ElrsOtherIsId)
            ElrsOtherLen = 0;
        interrupts();
        if (ElrsListInBox)
        {
            ElrsListInBox = false;
            if (tookBack)
                ElrsTelem.params.notSent(); // (asked again on the ground; it was no try)
            else
                ElrsTelem.params.sentAt(now); // (it had gone: its answer is taken when it comes)
        }
        if (ElrsRxInBox)
        {   // (AMS: a request for one of the receiver's parameters, as the list's above)
            ElrsRxInBox = false;
            if (tookBack)
                ElrsTelem.rx.notSent();
            else
                ElrsTelem.rx.sentAt(now);
        }
        if (ElrsChangeStep == 1 || (ElrsChangeInBox && tookBack))
        {   // a change asked for and NOT YET WRITTEN: dropped - it is not done later, behind the pilot's back
            if (ElrsChangeInBox)
                ElrsListWanted = true; // (its frame was made and never went: what was forgotten for it - the switch mode - is read again on the ground)
            ElrsChangeStep = 0;
            ElrsChangeResult = 2;
        }
        else if (ElrsChangeInBox)
            ElrsChangeMs = now; // (its frame HAD gone: the module has the change, and it is read back on the ground - found by review: it was called "kept" unread)
        ElrsChangeInBox = false;
        ElrsWifiAir(now); // (an asking about the module's WiFi ends here: never written again on the next ground)
        ElrsStale.stale = false; // (TEST 84: nothing is called old while it may fly - nothing is asked there; back on the ground the count begins again)
        ElrsStale.looks = 0;
        ElrsStaleOwed = 0; // (TEST 85, M1: a line owed and not yet said is not said after the flight)
        if (second && CurrentView == ELRSVIEW)
            ElrsViewShow(); // (its line says why nothing can be changed)
        return;
    }
    ElrsOnTheGround(now, second);
}

// SendData's part for a model set to ELRS (transceiver.h calls this first, every time). True: the module has this
// model's link, and SendData sends nothing on LDRC's radio. False: an LDRC model - SendData goes on as it always has.
// (x23, 25 Nov 2026 - the one bad run on the bench: "Connected", and then for two and a half minutes no telemetry, no flight controller's name,
// and the model's going not seen; never again in seven repeats, and the quiet log could not say why) THE LINK'S SERVICE HAS NOT RUN. It runs
// once a call of ElrsLink - but not while one of its own calls is still on its way (ElrsBusy: the transmitter's "connected" and "no model" code
// may wait, and its waits come back to ElrsLink). A wait there that does not end leaves the link's state standing as it was: nothing read,
// nothing asked, nobody given up. Said once when it has lasted ELRS_STUCK_MS with a model called connected, with what stands (in the quiet build
// too; kept for the ground when it may fly, as every line of the driver's); and when it ends.
static const uint32_t ELRS_STUCK_MS = 3000;
FLASHMEM __attribute__((noinline)) static void ElrsStuck(uint32_t now, bool begun)
{
    if (begun && (ElrsStuckSaid || !LedWasGreen || !ElrsOn || !ElrsStarted))
        return; // (said already - or no model is called connected: the transmitter's own box "The motor switch is ON" is such a wait, and is meant to be)
    ElrsStuckSaid = begun;
    char line[230];
    if (begun)
        snprintf(line, sizeof(line), PSTR("ELRS: THE LINK'S SERVICE HAS NOT RUN FOR %lu ms (a wait inside it): page %u, mode %u, send-nothing %d, motor switch %d, safety on %d, green %d red %d, the link heard %d silent %d, its word waits %d, search step %u"),
                 (unsigned long)(now - ElrsServiceRanMs), (unsigned)CurrentView, (unsigned)CurrentMode, (int)SendNoData, (int)MotorEnabled, (int)SafetyON, (int)LedWasGreen, (int)LedWasRed,
                 (int)ElrsState.green, (int)ElrsState.silent, (int)ElrsWordPending, (unsigned)ElrsAmsStep);
    else
        snprintf(line, sizeof(line), PSTR("ELRS: the link's service runs again"));
    ElrsSay(line);
}
// THE PUPIL (ElrsCrsf::buddyAskDue, buddyRunBroken, buddyTrusted above). LDRC's own routine asks (BuddyWireless.h DoTheSpecialPacket: the
// packet, the hop, PupilDetected, NeedToRecover) - only its target is never turned back to a receiver: there is none on LDRC's radio.
void DoTheSpecialPacket();
// "Are the pupil's channels to be taken?" (BuddyWireless.h GetBuddyData asks, once a pass, for a model set to ELRS.) Only while they are
// trusted. Not taken: THE MASTER IS TOLD, once, as LDRC's buddy tells him ("Master") - he has the model.
FLASHMEM bool ElrsBuddyFresh()
{
    const uint32_t now = millis();
    // (PupilIsAlive is the front page's word, and not asked: every return to that page puts it to 0 - the review: the pupil lost the model for 0.8 s)
    if (ElrsOn && BuddyMasterOnWireless && ElrsCrsf::buddyTrusted(ElrsBuddyRunMs, ElrsBuddyHeardMs, now) && ElrsCrsf::buddyWhole(ElrsBuddySeen, BuddyControlled, ElrsBuddyDataMs, now))
        return true;
    if (BuddyMasterOnWireless && CurrentBuddyState != MASTER_HAS_CONTROL)
    {
        ++ElrsBuddyLost;
        PlaySound(MASTERMSG);
        CurrentBuddyState = MASTER_HAS_CONTROL;
    }
    return false;
}
FLASHMEM uint64_t ElrsBuddyMark(uint64_t savedId) { return ElrsCrsf::buddyMarked(savedId); }
FLASHMEM bool ElrsBuddyIsMarked(uint64_t sentId) { return ElrsCrsf::buddyIsMarked(sentId); }
FLASHMEM uint64_t ElrsBuddyBare(uint64_t sentId) { return ElrsCrsf::buddyBare(sentId); }
FLASHMEM void ElrsBuddyGot(uint16_t mask) { ElrsBuddyGotMask |= mask; } // (GetPupilAck: these channels have just been put into BuddyBuffer)
// THE INSTRUCTOR TAKES THE MODEL BACK IN A WAIT TOO (the second review, A): the pupil's sticks are flown through every wait, and no wait reads the
// switches. So the buddy switch itself is looked at there - ONLY TO TAKE THE MODEL BACK, never to give it (nor to go from "nudge" to "on"): loop()'s
// own reading (ReadBuddySwitch) does that when the wait is over.
FLASHMEM static void ElrsBuddyTakeBack()
{
    static const uint32_t BUDDY_TAKE_MS = 20; // (as long as this, seen without a break: a switch on its way through a position, or one bad reading, takes nothing)
    static uint32_t since = 0, looked = 0;
    static bool off = false;
    if (BuddyState == BUDDY_OFF)
    {
        off = false;
        return;
    }
    const uint32_t now = millis();
    if (off && now == looked)
        return; // (once a millisecond is enough)
    // THE SWITCHES THEMSELVES: GetSwitchPosition works from what was last read, and in a wait nobody reads (ReadTheSwitchesAndTrims is the main loop's,
    // and has the trims' business in it as well)
    if (BuddySwitch > 4)
        ReadFrontSwitches();
    else
        for (uint8_t i = 0; i < 8; ++i)
            Switch[i] = !digitalRead(SwitchNumber[i]);
    const uint8_t p = GetSwitchPosition(BuddySwitch);
    const bool offNow = (p == 1 && Buddy_Low_Position == BUDDY_OFF) || (p == 2 && Buddy_Mid_Position == BUDDY_OFF) || (p == 3 && Buddy_Hi_Position == BUDDY_OFF);
    if (offNow && (!off || (uint32_t)(now - looked) > 50))
        since = now; // (a new one - or a look from an earlier wait)
    off = offNow;
    looked = now;
    if (off && (uint32_t)(now - since) >= BUDDY_TAKE_MS)
        BuddyState = BUDDY_OFF;
}
FLASHMEM void ElrsPupilTitle() { if (ElrsTitleOurs) ElrsTitleLook(millis()); } // (18 Dec 2026) a pupil's pass: ElrsLink is not called there once the link has ended, and it alone looked
FLASHMEM bool ElrsMayBePupil() { return !(ElrsOn && ElrsMayFly()); }    // (the Buddy page: not made a pupil while its own ELRS model may fly - its sticks would stop)
// The log's line of a buddy session: on the ground only, once a minute while there is something to say, and at the link's end
FLASHMEM static void ElrsBuddySay(uint32_t now)
{
    ElrsBuddySaidMs = now;
    if (!ElrsBuddyAnswers)
        return;
    char l[190];
    snprintf(l, sizeof(l), PSTR("ELRS buddy: asked %lu, answered %lu, with channels %lu, longest without them %lu ms, let go %lu times"), (unsigned long)ElrsBuddyAsks, (unsigned long)ElrsBuddyAnswers,
             (unsigned long)ElrsBuddyFull, (unsigned long)ElrsBuddyGapMs, (unsigned long)ElrsBuddyLost);
    ElrsSay(l);
    ElrsBuddyAsks = ElrsBuddyAnswers = ElrsBuddyFull = ElrsBuddyGapMs = ElrsBuddyLost = 0;
}
#ifdef ELRS_TURNS_MEASURE
// (18 Dec 2026) the turns' measure: its conditions - whenever one of them fails the pupil is asked as in a build without the measure
FLASHMEM __attribute__((noinline)) static bool ElrsTurnsHolds() { return ElrsOn && BuddyMasterOnWireless && !BuddyRadioBusy && ElrsState.green && !ElrsState.silent && !ElrsMayFly(); }
FLASHMEM __attribute__((noinline)) static void ElrsTurnsCount(uint32_t phase, uint32_t took, bool answered, bool channels)
{
    ++ElrsTurns.asks;
    ElrsTurns.phaseSum += phase;
    ElrsTurns.tookSum += took;
    if (answered)
        ++ElrsTurns.answers;
    if (answered && channels)
        ++ElrsTurns.full;
}
#endif
FLASHMEM __attribute__((noinline)) static void ElrsBuddyAsk(uint32_t now)
{
    if (!ElrsOn || !BuddyMasterOnWireless || BuddyRadioBusy)
    {   // (BuddyRadioBusy: a model file is being sent or received on this radio - ModelExchange.h; its waits come here)   // (the master's switch in the transmitter's own setup is off: nothing is asked, nothing is trusted. The radio stays as it is: the link's end puts it back)
        ElrsBuddySet = false;
        ElrsBuddyHeardMs = 0;
        return;
    }
#ifdef ELRS_TURNS_MEASURE
    const bool measured = ElrsTurns.runs && ElrsTurnsHolds(); // (18 Dec 2026) a segment of the measure is running (in the air, or with any condition gone: never)
    const bool turn = ElrsTurns.turn;                         // ... and this is the measure's own ask, from ElrsTurnsLook: its phase is tested there; the pace is tested here, as for every ask
    if (measured && !turn && ElrsTurns.seg != 1)
        return; // ... "quiet" asks nothing and leaves the radio as it is; a phase's segment asks from ElrsTurnsLook alone - the call behind the copy does not ask as well
    if (measured)
        ElrsBuddySaidMs = now; // ... and no "ELRS buddy:" line meanwhile (a write to the card in the middle of a segment): its counts are said a minute behind the measure
#endif
    if (!ElrsBuddySet)
    {
        SetUpTargetForBuddy();
        ElrsBuddySet = ElrsBuddyRadio = true;
        ElrsBuddyAskMs = now;
        ElrsBuddyHeardMs = 0;
        return; // (the first ask a pace later: the radio has had its moment)
    }
    if (!ElrsCrsf::buddyAskDue(ElrsCrsf::buddyAnswers(ElrsBuddyHeardMs, now), (uint32_t)(now - ElrsBuddyAskMs), PACEMAKER_BUDDY))
        return;
    const bool turns = ElrsCrsf::buddyTurns(ElrsPacer.intervalUs); // (19 Dec 2026) TAKING TURNS with the module's radio (ElrsCrsf::buddyTurnNow, above): at 333 Hz the ask that is due
    bool notYet = turns && !ElrsCrsf::buddyTurnNow((uint32_t)(micros() - ElrsTickUs), (uint32_t)(now - ElrsBuddyAskMs)); // waits for its place in the timer's period - at most TURNS_LATEST_MS behind the last one
#ifdef ELRS_TURNS_MEASURE
    if (measured && turn)
        notYet = false; // (the instrument's own ask: its place was chosen in ElrsTurnsLook)
#endif
    if (notYet)
        return;
    ElrsBuddyAskMs = now;
    if ((uint32_t)(now - ElrsBuddySaidMs) >= 60000 && !ElrsMayFly())
        ElrsBuddySay(now);
    ++ElrsBuddyAsks;
    ElrsBuddyGotMask = 0;
#ifdef ELRS_TURNS_MEASURE
    const uint32_t phase = turn ? ElrsTurns.phase : (uint32_t)(micros() - ElrsTickUs); // (18 Dec 2026) the turns' measure: where in the timer's period this ask was decided (asked as ever: wherever it fell)
#endif
    FlushFifos(); // (as LDRC's SendData does before its packets: no old answer is read for this one's)
#ifdef ELRS_TURNS_MEASURE
    const uint32_t turnsUs = micros(); // ... and how long LDRC's routine takes with it
    const uint8_t turnsPace = FHSS_data::PaceMaker; // (19 Dec 2026) THE PUPIL'S PATIENCE. It leaves for its recovery channel when no ask has come for the time the master's packet names
    if (measured && turn)                           // (BuddyWireless.h GetSpecialPacket: MasterPaceMaker, 4-5 ms) - and a phase's asks come every SECOND period, 6 ms apart at 333 Hz: the first
        FHSS_data::PaceMaker = ELRS_TURNS_PACE_MS;  // measure had half of them unanswered, at every phase alike. A phase's ask names a longer time; LDRC's own sending, which reads this too, is silent here
#endif
    const uint8_t pace = FHSS_data::PaceMaker; // (19 Dec 2026, taking turns) THE PUPIL'S PATIENCE: LDRC's routine names this in its packet (MasterPaceMaker). An ask in its turn names
    FHSS_data::PaceMaker = ElrsCrsf::buddyPatience(turns, pace); // a longer time - and at once it is as it was (LDRC's own sending reads it too: silent while the module has the link)
    DoTheSpecialPacket(); // (it waits for the pupil's acknowledgement, a millisecond or so: the module's frames are the timer's, and this pass's copy is made)
    FHSS_data::PaceMaker = pace;
#ifdef ELRS_TURNS_MEASURE
    FHSS_data::PaceMaker = turnsPace; // (... and at once as it was)
    if (measured)
        ElrsTurnsCount(phase, (uint32_t)(micros() - turnsUs), !NeedToRecover, ElrsBuddyGotMask != 0);
#endif
    if (!NeedToRecover)
    {   // this very ask was answered (DoTheSpecialPacket: the pupil's channels are in BuddyBuffer, PupilDetected(true))
        uint32_t heard = millis();
        if (!heard)
            heard = 1;
        if (ElrsCrsf::buddyRunBroken(ElrsBuddyHeardMs, heard))
        {   // a new run of answers begins with this one: trusted when it is BUDDY_BACK_MS long, and every channel has come in it
            ElrsBuddyRunMs = heard;
            ElrsBuddySeen = 0;
            ElrsBuddyDataMs = 0;
        }
        if (ElrsBuddyGotMask)
        {
            if (ElrsBuddyDataMs && (uint32_t)(heard - ElrsBuddyDataMs) > ElrsBuddyGapMs)
                ElrsBuddyGapMs = heard - ElrsBuddyDataMs;
            ElrsBuddyDataMs = heard;
            ElrsBuddySeen |= ElrsBuddyGotMask;
            ++ElrsBuddyFull;
        }
        ElrsBuddyHeardMs = heard;
        ++ElrsBuddyAnswers;
    }
}
#ifdef ELRS_TURNS_MEASURE
// (18 Dec 2026) the turns' measure: a segment begins - its counts emptied
FLASHMEM __attribute__((noinline)) static void ElrsTurnsFresh(uint32_t now)
{
    ElrsTurnsBook &t = ElrsTurns;
    t.segMs = now;
    t.nStats = ElrsTelem.nStats;
    t.asks = t.answers = t.full = t.phaseSum = t.tookSum = t.looks = t.n = t.upSum = t.downSum = 0;
    t.rssiSum = 0;
    t.upMin = t.downMin = 255;
}
// ... and a segment's ONE line for the log (on the ground: written at once), from its book as it stood at its end
FLASHMEM __attribute__((noinline)) static void ElrsTurnsLine(const ElrsTurnsBook &t)
{
    const uint32_t period = ElrsLoadedUs, n = t.n ? t.n : 1, a = t.asks ? t.asks : 1;
    char l[190], f[80], q[64], w[48];
    snprintf(f, sizeof(f), PSTR("up LQ avg %lu min %u (n %lu), down LQ avg %lu min %u, RSSI %ld"), (unsigned long)(t.upSum / n), (unsigned)(t.n ? t.upMin : 0), (unsigned long)t.n,
             (unsigned long)(t.downSum / n), (unsigned)(t.n ? t.downMin : 0), (long)(t.rssiSum / (int32_t)n));
    snprintf(w, sizeof(w), PSTR("passes %lu us"), (unsigned long)(ELRS_TURNS_SEG_MS * 1000u / (t.looks ? t.looks : 1))); // (the segment's length by its looks: how far apart the passes came, on average)
    snprintf(q, sizeof(q), PSTR("asked %lu answered %lu ch %lu"), (unsigned long)t.asks, (unsigned long)t.answers, (unsigned long)t.full);
    if (t.seg == 0)
        snprintf(l, sizeof(l), PSTR("ELRS turns: quiet: %s; %s"), f, w);
    else if (t.seg == 1)
        snprintf(l, sizeof(l), PSTR("ELRS turns: as now: %s; %s; at %lu us, took %lu us; %s"), q, f, (unsigned long)(t.phaseSum / a), (unsigned long)(t.tookSum / a), w);
    else
        snprintf(l, sizeof(l), PSTR("ELRS turns: phase %u (%lu-%lu us of %lu): %s; %s; at %lu us, took %lu us; %s"), (unsigned)(t.seg - 2), (unsigned long)((uint32_t)(t.seg - 2) * period / ELRS_TURNS_BINS),
                 (unsigned long)((uint32_t)(t.seg - 1) * period / ELRS_TURNS_BINS), (unsigned long)period, q, f, (unsigned long)(t.phaseSum / a), (unsigned long)(t.tookSum / a), w);
    ElrsSay(l);
}
// ... and THE LOOK, at every pass of ElrsLink while the link is on (not only where a copy is made: a twelfth of the period is 250 us long). It keeps the
// cycle's book, reads the module's link figures - every new link-statistics frame (ElrsTelem.nStats: each one, a quality of 0 too) - and, in a phase's
// segment, asks the pupil when the moment lies in that twelfth. Nothing waits: a moment that does not fit is let go, and the next pass looks again.
FLASHMEM __attribute__((noinline)) static void ElrsTurnsLook(uint32_t now)
{
    ElrsTurnsBook &t = ElrsTurns;
    const bool gap = (uint32_t)(now - t.lookMs) > ELRS_TURNS_GAP_MS, holds = ElrsTurnsHolds();
    t.lookMs = now;
    if (!holds || gap)
    {   // a condition gone (the air above all), or no look for a second (a wait, the link ended and begun): from segment 0 again, ELRS_TURNS_SETTLE_MS behind their return
        const bool ran = t.runs;
        t.runs = t.held = false; // (first the book, then the log: a write to the card may wait, and a wait comes back here)
        if (ran && holds)
            ElrsSay(PSTR("ELRS turns: measuring stopped (a break) - it begins afresh"));
        if (!holds)
            return;
    }
    if (!t.held)
    {
        t.held = true;
        t.heldMs = now;
    }
    if (!t.runs)
    {
        if ((uint32_t)(now - t.heldMs) < ELRS_TURNS_SETTLE_MS)
            return;
        char l[100];
        snprintf(l, sizeof(l), PSTR("ELRS turns: measuring begins (period %lu us, %u x %lu s)"), (unsigned long)ElrsLoadedUs, (unsigned)ELRS_TURNS_SEGS, (unsigned long)(ELRS_TURNS_SEG_MS / 1000));
        t.runs = true;
        t.seg = 0;
        ElrsTurnsFresh(now);
        ElrsSay(l);
        return;
    }
    ++t.looks;
    if (ElrsTelem.nStats != t.nStats)
    {   // a new link-statistics frame of the module's
        t.nStats = ElrsTelem.nStats;
        if ((uint32_t)(now - t.segMs) >= ELRS_TURNS_SKIP_MS)
        {
            ++t.n;
            t.upSum += ElrsTelem.upLq;
            t.downSum += ElrsTelem.downLq;
            t.rssiSum += ElrsCrsf::strongerDbm(ElrsTelem);
            if (ElrsTelem.upLq < t.upMin)
                t.upMin = ElrsTelem.upLq;
            if (ElrsTelem.downLq < t.downMin)
                t.downMin = ElrsTelem.downLq;
        }
    }
    if ((uint32_t)(now - t.segMs) >= ELRS_TURNS_SEG_MS)
    {
        const ElrsTurnsBook was = t; // (first the book, then the log - as above)
        t.seg = (uint8_t)((t.seg + 1) % ELRS_TURNS_SEGS);
        ElrsTurnsFresh(now);
        ElrsTurnsLine(was);
        return;
    }
    if (t.seg < 2)
        return; // (quiet: nothing; as now: the call behind the copy asks, as ever)
    const uint32_t period = ElrsLoadedUs, phase = (uint32_t)(micros() - ElrsTickUs);
    if (!period || phase >= period || phase * ELRS_TURNS_BINS / period != (uint32_t)(t.seg - 2))
        return; // (not this segment's twelfth of the period - or a tick that is late: no ask)
    t.phase = phase;
    t.turn = true;
    ElrsBuddyAsk(now); // (... which asks when the pace allows it: buddyAskDue, as for every ask)
    t.turn = false;
}
#endif
FASTRUN bool ElrsLink()
{
    if (!ElrsSetupDone)
    {   // NOT BEFORE setup() IS OVER (ElrsSetupOver, its last line). Setup's waits call this (DelayWithDog flies an ELRS model
        // through every wait), and until then the motor switch and the arming are at their power-on "off" - the switches are
        // read, and after a restart IN FLIGHT taken as they stand (FlightRestartArm), in setup's last lines - and the sticks'
        // converter is not started. A model that was flying had every frame "motor off, disarmed" for the length of setup
        // (the fifth review, 14 Nov 2026). LDRC says nothing either: the model is the module's from the first pass.
        if (!ElrsWants() || ElrsLdrcHeld) // (B215, S2: ... unless this start is a restart in flight of an LDRC model - ElrsPowerEarly: LDRC's radio as it always was)
            return false;
        NewCompressNeeded = false;
        return true;
    }
    const uint32_t now = millis();
    if (ElrsTitleOurs)
        ElrsTitleLook(now); // (x21, B1: a warning's red title is put back once the front page shows again - link or no link)
    const bool want = ElrsWants(); // (the model in memory is set to ELRS - and this is not a pupil's transmitter)
    if (want != ElrsWantLast)
    {
        ElrsWantLast = want;
        ElrsWantSinceMs = now;
    }
    // (17 Dec 2026, the tester's run) ON A PUPIL THE LINK ENDS AT ONCE: it can only be made one on the ground (ElrsMayBePupil), and from then on its safety
    // switch may be its MASTER'S, in the air - its own module stood powered beside the master's until the master had landed
    if (!ElrsBusy && ElrsCrsf::linkMayChange(want, ElrsOn, (uint32_t)(now - ElrsWantSinceMs) >= ElrsCrsf::MODEL_SETTLE_MS, ElrsMayFly() && !BuddyPupilOnWireless, ElrsLdrcFlies())) // (x7: not ended while it may fly; x11: not begun while an LDRC model may)
    {
        ElrsBusy = true; // (RedLedOn in either may wait for the motor switch: its waits come back here, and find the change already in hand)
        if (want)
            ElrsBegin();
        else
            ElrsEnd();
        ElrsBusy = false;
        NewCompressNeeded = false; // (RedLedOn has just emptied the channels: they are worked out afresh before anything is copied or sent)
        return true;               // nothing more on either radio in this pass
    }
    if (!ElrsOn)
    {
        if (!want || ElrsLdrcFlies())
            return false; // an LDRC model (or a pupil's transmitter) - or (x11) one that is connected and may fly, whatever was read into memory behind it: SendData goes on as it always has
        // A model set to ELRS whose link has not begun yet (its setting has not stood MODEL_SETTLE_MS): LDRC'S RADIO SAYS
        // NOTHING MEANWHILE. (The yellow, 14 Nov 2026: in that tenth of a second at switch-on the heli's own LDRC
        // receiver, in the same model, answered - "Model memory matched", a connection, and at once "Disconnected" as
        // the module took over. Malcolm: "I heard model memory matched! That's pretty impressive, I think, if it's
        // true". It was LDRC's match, not the module's.)
        NewCompressNeeded = false; // (the channels go on being worked out, as in every pass of an ELRS model)
        return true;
    }
    // THE COPY, on every call - with these few exceptions, none of them about what is heard:
    //  - binding (LDRC's; while it is on the motor switch does not hold the throttle low, and its bytes are put among the
    //    channels): switched off here, and THIS pass's channels are not used;
    //  - the model in memory is not an ELRS one just now (another is being read, or the defaults for a calibration);
    //  - a mode in which loop() itself sends nothing (calibration, the scan, the game, a buddy pupil);
    //  - the channels have not been worked out since the last copy (GetNewChannelValues does it once NewCompressNeeded is
    //    cleared, as LDRC's own SendData clears it with each packet: a copy is only ever of channels made in this pass);
    //  - the transmitter's own box "The motor switch is ON. Switch it off" (EnsureMotorIsOff, main.cpp: no model, and the
    //    motor switch found on - the throttle would be live and the pilot is reading a box). LDRC sends nothing there
    //    (SendNoData), nor does this. With the motor switch refused (MotorEnabled false: throttle held low) the sticks go on.
    // No copy, and the timer says nothing within STICKS_STALE_MS.
    const bool sendingMode = CurrentMode == NORMAL || CurrentMode == SAVE_RF_SETTINGS || CurrentMode == RESTORE_RF_SETTINGS;
    if (!ElrsMayFly())
    {   // ON THE GROUND (x11): the link follows the model in memory (O2: another memory set to ELRS, chosen on the ground, is flown from
        // its own settings from here on), and a channel kept at motor-off for the air (B3) is let go
        if (ElrsModel)
        {
            ElrsLinkModel = ModelNumber;
            if (ElrsCrsf::modelIdOf(ElrsModelId) != ElrsLinkId)
                ElrsNewNumber(); // (x19) ... and so does its NUMBER: the module is told, and what it said of its settings is forgotten (held, in this pass's copy)
        }
        ElrsAlsoOff = 0;
    }
    if (BindingEnabled)
    {
        BindingEnabled = false;
        LedIsBlinking = false;
    }
    else if (ElrsModel && ModelNumber == ElrsLinkModel && sendingMode && NewCompressNeeded && !(SendNoData && MotorEnabled))
    {   // (x11, O2: ... and the model in memory is THE LINK'S OWN - another memory set to ELRS has other channels, another throttle: no copy from it either)
        if (MotorChannel != ElrsThrottleWas)
        {   // THE MODEL'S THROTTLE CHANNEL HAS CHANGED: the rule at once, wherever the model is (see ElrsHeld)
            if (ElrsHeld && ElrsThrottleWas < 16 && ElrsMayFly())
                ElrsAlsoOff |= (uint16_t)(1u << ElrsThrottleWas); // (x11, B3) moved OFF a held channel while it may fly: that channel is not given back in the air (x12: none of them)
            ElrsThrottleWas = MotorChannel;
            if (MotorChannel < 16)
                ElrsAlsoOff &= (uint16_t)~(1u << MotorChannel); // (x12) the throttle's own channel has the hold's own rule (moved back onto it: held or free as the module's word says)
            ElrsHeld = ElrsCrsf::throttleHeld(MotorChannel, ElrsCh5);
            ElrsHeldSaid = false;
            LastConnectionQuality = 0xFFFF; // (the front page writes its word afresh)
        }
        if (BuddyMasterOnWireless)
        {
            if (InsideDelayWithDog || ModalWaits || CurrentMode != NORMAL)
                ElrsBuddyTakeBack(); // (no wait reads the switches, nor does a Rotorflight backup or restore: the instructor takes the model back all the same)
            GetBuddyData(); // (the review) THE PUPIL'S STICKS IN EVERY WAIT TOO: a wait works the channels out afresh and loop()'s own asking is not in it - the
                            // model jumped to the master's sticks and back. (Twice in a pass of loop(): the same values again)
        }
        FixMotorChannel();  // (the motor switch's word on the throttle: loop() says it only in its normal mode)
        FixArmingChannel(); // (as SendData does before every packet: the safety switch's word on the arming channel)
        const uint16_t motorOff = IntoHigherRes(MotorChannelZero);
        noInterrupts();     // (a few dozen nanoseconds: the timer must see a whole copy, with its time)
        for (uint8_t i = 0; i < 16; ++i)
            ElrsChannels[i] = ((ElrsAlsoOff >> i) & 1) ? motorOff : SendBuffer[i]; // (x11, B3; x12: every such channel)
        if ((ElrsHeld || !MotorEnabled) && MotorChannel < 16)
            ElrsChannels[MotorChannel] = motorOff; // THE THROTTLE HELD (ElrsHeld) - and MOTOR OFF WHENEVER THE MOTOR SWITCH IS OFF: FixMotorChannel leaves the throttle
                                                   // alone on a buddy master whose buddy switch is on (the pupil's channels are flown): the master's own stick flew
                                                   // the motor with its switch off (review, 14 Nov 2026). With a pupil too: THE MASTER'S MOTOR SWITCH ALWAYS RULES
        ElrsCopyMs = now ? now : 1;
        interrupts();
        if (BuddyMasterOnWireless || ElrsBuddySet)
            ElrsBuddyAsk(now); // THE PUPIL, asked behind the copy: what it answers is flown from the next pass on, while it is trusted
    }
#ifdef ELRS_TURNS_MEASURE
    ElrsTurnsLook(now); // (18 Dec 2026) the turns' measure: looked at on EVERY pass (in a phase's segment the ask is made there, and the call behind the copy declines - ElrsBuddyAsk)
#endif
    NewCompressNeeded = false; // the next GetNewChannelValues works the channels out afresh (LDRC's SendData says so with each packet;
                               // without this the sticks would be read once and never again)
    LastPacketSentTime = now;  // (SendData's clock, moved as its own silences move it: the transmitter's chores go on - see there)
    PerfSilent();              // (LDRC is silent on purpose: no late packet for its timing report)
    if (!ElrsBusy)
    {   // (the transmitter's own "connected" and "no model" code may wait, and its waits come back here for the copy above: the reading is never begun twice)
        ElrsBusy = true;
        ElrsService();
        ElrsBusy = false;
        ElrsServiceRanMs = now;
        if (ElrsStuckSaid)
            ElrsStuck(now, false);
    }
    else if ((uint32_t)(now - ElrsServiceRanMs) >= ELRS_STUCK_MS)
        ElrsStuck(now, true); // (x23: a wait inside the service has lasted this long - ElrsStuck says it once, of a model that is called connected)
    return true;
}
// ---- THE PAGE "ELRS settings" (ElrsView) AND ITS PICKER (ElrsPickView) ---------------------------------------------------
// (14 Nov 2026. Malcolm: "should we not perhaps finish our configuration of ELRS".) Model setup > Options > "ELRS
// settings ..." (shown for a model set to ELRS). Four rows, each the module's own word for what it is set to; a row
// tapped opens the picker with the choices the module offers; OK there asks the module for the change, and the row
// then shows what the module says it has. One line under the rows says what stands in the way of a change, if
// anything does. Nothing is asked of the module while the model may be flying.
// (x19, 21 Nov 2026) SIX ROWS. The first is THIS MODEL'S NUMBER (box tn5; kept in the model's record, changed with no model
// connected); the last (tn4) the module's "Model Match": whether the RECEIVER obeys this number only - changed with the model
// connected, because the module tells the receiver only then. The four between are the module's settings FOR THIS NUMBER.
// ---- THE DONGLE: FOUND AND PAIRED FROM THIS PAGE (x20, 21 Nov 2026) -----------------------------------------------------------
// A helicopter flown by ELRS has no LDRC receiver; its Rotorflight pages reach the flight controller through a DONGLE - a receiver
// board in dongle mode on the controller's spare port, with the Bluetooth bridge every Version 2 receiver has. The screen joins a
// bridge by its board's address; an LDRC receiver says its address over the radio at binding, a dongle cannot. So it is paired here,
// once for each model, with the model switched on beside the transmitter:
//   the row tapped  -> the screen is asked to join a bridge with no address given ("ldrcpipe on" alone): THE FIRST ONE IT HEARS - any Version 2
//                      board with its Bluetooth up, a receiver in another model too. So: only this model switched on, and the row says whose it is.
//   joined          -> its state is asked (/api/state.json): its name and its board's address
//   found           -> the row and the line say whose it is: its name and the end of its address ("Bthundr 1 ..9E:7C: tap")
//   the row tapped AGAIN (not sooner than ELRS_DONGLE_READ_MS) -> the address is kept as this model's stored Model ID, with the pairing's mark
//                      (Parameters.h PIPE_DONGLE_MARK), and saved. (No box that waits: the page's own road.)
// While the look is in hand NOTHING ELSE USES THE PIPE (BankSync.h asks ElrsDongleLooking: the board joined is nobody's yet). A bridge that was up
// when the row was tapped is let go first, and the screen given its time (Parameters.h PipeRested: an "on" behind an "off" in one breath is lost).
// From then on Model setup and the Rotorflight pages join it by that address, as they join an LDRC model's receiver (Parameters.h
// PipeCan, PipeOn). Everything here is on the ground: the tick is called from the ground's routine only, the screen itself lets the
// pipe go the moment the safety is off, and a look still in hand then ends by its own clock. The pipe used for the look is let go
// when it ends - paired or not.
void PipeOff();                                // Parameters.h
int PipeRequest(const char *path);             // PipeHttp.h
FLASHMEM bool ElrsDongleLooking() { return ElrsDongleStep != 0; }
FLASHMEM static void ElrsDongleEnd(uint8_t result)
{
    if (ElrsDongleStep)
        PipeOff(); // (the screen lets the bridge go: "ldrcpipe off")
    ElrsDongleStep = 0;
    ElrsDongleResult = result;
    ElrsViewSig = 0;
}
FLASHMEM static void ElrsDongleTick(uint32_t now) // (the ground's routine, every pass - nothing but a look while no step is in hand)
{
    if (!ElrsDongleStep)
        return;
    if (CurrentView != ELRSVIEW)
    {   // (the page has gone - Help, the screen saver's way back is the page itself: anything else ends the look)
        ElrsDongleEnd(0);
        return;
    }
    if (ElrsDongleStep == 4)
    {   // the screen has had its time to let the earlier bridge go: now the first one it hears
        if (PipeRested())
        {
            PipeWanted = true; // (so that the safety going off lets it go at once: PipeTick)
            PipeAskedMs = now;
            SendCommand((char *)"ldrcpipe on"); // NO ADDRESS: the first bridge heard
            PipeState = 1;
            ElrsDongleStep = 1;
            ElrsDongleMs = now;
        }
    }
    else if (ElrsDongleStep == 1)
    {
        if (PipeState == 2)
        {
            ElrsDongleReq = PipeRequest("/api/state.json");
            ElrsDongleStep = 2;
            ElrsDongleMs = now;
        }
        else if ((PipeState != 1 && (uint32_t)(now - ElrsDongleMs) > 1500) || (uint32_t)(now - ElrsDongleMs) > ELRS_DONGLE_JOIN_MS)
            ElrsDongleEnd(2); // (the screen says failed, or off - its answer to "on" has had its moment - or says nothing at all)
    }
    else if (ElrsDongleStep == 2)
    {
        if (PipeReplyReady(ElrsDongleReq))
        {
            char mac[24];
            if (PipeRepCode == 200 && ElrsCrsf::jsonText(PipeRepBody, "mac", mac, sizeof(mac)) && ElrsCrsf::macFromText(mac, ElrsDongleMac))
            {
                if (!ElrsCrsf::jsonText(PipeRepBody, "name", ElrsDongleName, sizeof(ElrsDongleName)))
                    ElrsDongleName[0] = 0;
                snprintf(ElrsDongleHint, sizeof(ElrsDongleHint), "Found '%.15s' ..%02X:%02X. Tap its row again to pair it.", ElrsDongleName[0] ? ElrsDongleName : "a dongle", (unsigned)ElrsDongleMac[4], (unsigned)ElrsDongleMac[5]);
                ElrsDongleStep = 3;
                ElrsDongleMs = now;
                ElrsViewSig = 0;
            }
            else
                ElrsDongleEnd(3);
        }
        else if (PipeState != 2 || PipeReqId != ElrsDongleReq || PipeReplyLate())
            ElrsDongleEnd(3); // (the bridge went, another request went behind ours, or no answer in its time)
    }
    else if ((uint32_t)(now - ElrsDongleMs) > ELRS_DONGLE_FOUND_MS)
        ElrsDongleEnd(0); // (found, and the row not tapped again: let go)
}
// The row: the first tap looks, the second - while one stands found - pairs. On the ground only; not while a change of the
// module's is in hand.
FLASHMEM void ElrsRow6Tapped()
{
    if (CurrentView != ELRSVIEW)
        return;
    ElrsChangeResult = 0;
    ElrsTapRefused = 255;
    if (ElrsMayFly() || ElrsChangeStep || !ElrsOn)
    {   // nothing to do just now: the line under the rows says why (not ElrsOn: the look's steps are the ground's routine's, which runs with the link)
        ElrsViewSig = 0;
        ElrsViewShow();
        return;
    }
    if (ElrsDongleStep == 3)
    {   // PAIRED: the address as the screen's "ldrcpipe on" wants it back (PipeOn: its bytes in this order), into the model's record - with the pairing's mark
        if ((uint32_t)(millis() - ElrsDongleMs) < ELRS_DONGLE_READ_MS)
            return; // (a second tap in the moment it was found: not read yet)
        ModelsMacUnionSaved.Val64 = 0;
        for (uint8_t i = 0; i < 6; ++i)
            ModelsMacUnionSaved.Val8[i] = ElrsDongleMac[i];
        ModelsMacUnionSaved.Val8[7] = PIPE_DONGLE_MARK;
        SaveOneModel(ModelNumber);
        char line[120];
        snprintf(line, sizeof(line), PSTR("ELRS: DONGLE PAIRED for this model: '%.20s', %02X:%02X:%02X:%02X:%02X:%02X"), ElrsDongleName, (unsigned)ElrsDongleMac[0], (unsigned)ElrsDongleMac[1],
                 (unsigned)ElrsDongleMac[2], (unsigned)ElrsDongleMac[3], (unsigned)ElrsDongleMac[4], (unsigned)ElrsDongleMac[5]);
        ElrsSay(line);
        ElrsDongleEnd(1);
    }
    else if (!ElrsDongleStep)
    {
        if (PipeState)
            PipeOff(); // (a join by the stored address may be in hand, from Model options: let go first - and the screen given its time, step 4)
        ElrsDongleStep = 4;
        ElrsDongleResult = 0;
        ElrsDongleMs = millis();
    }
    ElrsViewSig = 0;
    ElrsViewShow();
}
static const char *const ElrsRowTitle[ElrsCrsf::SET_COUNT] = {"Stick updates a second", "Telemetry share", "Channel detail", "Most power", "Only this number"};
FLASHMEM static const char *ElrsViewHint()
{
    if (ElrsChangeStep)
        return "Asking the module ...";
    // (stage 2.1's review, P1 (b)) BARRED: the line says so for as long as it is
    if (ElrsBarNow())
        return PSTR("No ELRS link: switch the transmitter OFF and ON first."); // (from flash: RAM1 has no room to give)
    if (ElrsMayFly())
        return "Safety on first: nothing is changed while the model may fly.";
    // (x20) the dongle's row has the line while it is looked for, found, or has just been answered
    if (ElrsDongleStep == 1 || ElrsDongleStep == 2 || ElrsDongleStep == 4)
        return "Looking for the dongle ... (model on, phone app closed)";
    if (ElrsDongleStep == 3)
        return ElrsDongleHint;
    if (ElrsDongleResult == 1)
        return "Dongle paired: the Rotorflight pages use it from now on.";
    if (ElrsDongleResult == 2)
        return "No dongle found: is the model on, and the phone app closed?";
    if (ElrsDongleResult == 3)
        return "A board was found, but it did not answer. Try again.";
    if (!ElrsOn || !ElrsTelem.nModuleInfo)
        return "The module has not answered yet.";
    if (ElrsChangeResult == 2 && ElrsChange == ElrsCrsf::SET_WIFI)
        return ElrsChangeTo == ElrsCrsf::CMD_CANCEL ? PSTR("The module's WiFi is off.") : PSTR("The module did not start its WiFi.");
    if (ElrsChangeResult == 2)
        return "The module kept what it had.";
    if (ElrsTapRefused == ElrsCrsf::SET_WIFI && ElrsState.green)
        return PSTR("Module WiFi: switch the model off first.");
    if (ElrsTapRefused == ElrsCrsf::SET_WIFI && !SafetyIsDefined())
        return PSTR("Module WiFi: only with a safety switch, and it on.");
    if (ElrsTapRefused == ElrsCrsf::SET_WIFI)
        return ElrsListBegun && !ElrsTelem.params.done ? PSTR("Reading the module: try again in a moment.") : PSTR("This module offers no WiFi from here.");
    if (ElrsTapRefused == ElrsCrsf::SET_MATCH && !(ElrsState.green && !ElrsState.silent))
        return "Only this number: set it with the model switched on."; // (x19: the module tells the receiver only while it is connected)
    if (ElrsIdOtherSaid != ElrsCrsf::ID_NONE)
        return "The module has not taken this model's number yet."; // (x19: it said another - told again, read again)
    if (ElrsCrsf::mismatchDue(ElrsMismatchLooks))
        return "WRONG NUMBER: the receiver obeys another. No control."; // (x21; the second review's N5: below the lines that say why)
    if (ElrsHeld && ElrsCh5 == ElrsCrsf::CH5_UNKNOWN)
        return "Throttle held: the module has not said its channel detail.";
    if (ElrsHeld)
        return MotorChannel == 4 ? "Throttle is channel 5: it needs 333Hz Full, then 16ch Rate/2."
                                 : "Throttle above channel 4: needs 333Hz Full, then 16ch Rate/2.";
    {
        char o[40];
        const ElrsCrsf::Setting &tl = ElrsSet[ElrsCrsf::SET_TELEM];
        if (tl.known && ElrsCrsf::optionText(tl.options, tl.value, o, sizeof(o)) && !strcmp(o, "Off"))
            return "Telemetry is off: the model cannot be heard. Choose a share.";
    }
    if (ElrsChangeResult == 1 && ElrsChange == ElrsCrsf::SET_WIFI && ElrsChangeTo == ElrsCrsf::CMD_CANCEL)
        return PSTR("The module's WiFi is off.");
    if (ElrsState.green)
        return "Model connected: number, rate, channel detail need it off.";
    return "";
}
// (x20) The dongle's row, as words: found and waiting for the second tap; paired (the end of its address - the Model ID page has it whole); or none.
FLASHMEM static void ElrsDongleWords(char *dst, size_t room)
{
    if (ElrsDongleStep == 1 || ElrsDongleStep == 2 || ElrsDongleStep == 4)
        snprintf(dst, room, "looking ...");
    else if (ElrsDongleStep == 3) // (whose it is: its name AND the end of its address - the screen joined the first board it heard, not "the nearest")
        snprintf(dst, room, "%.12s ..%02X:%02X: tap", ElrsDongleName[0] ? ElrsDongleName : "found", (unsigned)ElrsDongleMac[4], (unsigned)ElrsDongleMac[5]);
    else if (PipeDonglePaired()) // (the pairing's own mark - an id left from the memory's days as an LDRC model is no dongle)
        snprintf(dst, room, "Paired (..%02X:%02X)", (unsigned)ModelsMacUnionSaved.Val8[4], (unsigned)ModelsMacUnionSaved.Val8[5]);
    else
        snprintf(dst, room, "None: tap to find");
}
// THE RED PAGE (17 Dec 2026, Malcolm: "a very large obvious red banner declaring Wi-Fi is on, how to connect, and to do nothing until it's off again"): the
// screen's page ElrsWifiView stands in the settings' place - the view is ELRSVIEW all the same - while the module's WiFi is on. Its words are its own; from
// here come its title and one line. No way out of it but its button (code 274), a WiFi that has ended, or the power.
// While it is being ENDED (17 Dec 2026, Malcolm: "the bright red screen returned for a moment ... which confused me") the question's box stays, without its
// buttons, and says so; then the settings page - or the red page again, if the WiFi did not end.
static const uint8_t ELRS_PAGE_SETTINGS = 0, ELRS_PAGE_RED = 1, ELRS_PAGE_ENDING = 2;
static uint8_t ElrsRedPage = ELRS_PAGE_SETTINGS; // which of the three the screen has, with ELRSVIEW
FLASHMEM static uint8_t ElrsPageDue()
{
    if (!ElrsWifiOn)
        return ELRS_PAGE_SETTINGS;
    return ElrsChangeStep && ElrsChange == ElrsCrsf::SET_WIFI && ElrsChangeTo == ElrsCrsf::CMD_CANCEL ? ELRS_PAGE_ENDING : ELRS_PAGE_RED;
}
FLASHMEM static const char *ElrsRedHint()
{
    if (!ElrsWifiOn) // (it ended with the safety off: the page is changed on the ground)
        return ElrsMayFly() ? PSTR("Put the safety on.") : ""; // (safety on: the settings page comes at the main loop's next pass)
    if (ElrsChangeStep)
        return ElrsChangeTo == ElrsCrsf::CMD_CANCEL ? PSTR("Ending the WiFi ...") : PSTR("Starting the WiFi ...");
    if (ElrsMayFly())
        return PSTR("Put the safety on first.");
    if (ElrsChangeResult == 2)
        return ElrsChangeTo == ElrsCrsf::CMD_CANCEL ? PSTR("Still on. Let any update finish, then try again or switch off.") : PSTR("Not sure it started. If you cannot join, tap End WiFi now.");
    if (ElrsTapRefused == ElrsCrsf::SET_WIFI)
        return PSTR("Reading the module: try again in a moment.");
    return "";
}
FLASHMEM static void ElrsRedShow()
{
    const char *hint = ElrsRedHint();
    uint32_t sig = (ElrsWifiOn ? 2166136261u : 2166136262u) + ElrsRedPage * 4u;
    for (const char *c = hint; *c; ++c)
        sig = (sig ^ (uint8_t)*c) * 16777619u;
    if (!sig)
        sig = 1;
    if (sig == ElrsViewSig)
        return;
    ElrsViewSig = sig;
    if (ElrsRedPage == ELRS_PAGE_ENDING)
    {
        SendText((char *)"warn", (char *)(ElrsMayFly() && !(ElrsWifiOn && ElrsChangeStep) ? hint : PSTR("Ending the WiFi ...\r\nPlease wait.")));
        return;
    }
    SendText((char *)"t0", (char *)(ElrsWifiOn ? "ELRS module WiFi is on" : "ELRS module WiFi is off"));
    SendText((char *)"hint", (char *)hint);
}
FLASHMEM static void ElrsViewShow()
{
    if (ElrsRedPage)
    {
        ElrsRedShow();
        return;
    }
    char words[ElrsCrsf::SET_COUNT][48];
    const char *hint = ElrsViewHint();
    uint32_t sig = 2166136261u; // what will be shown, as one number: drawn only when it differs from what is on the screen
    for (uint8_t k = 0; k < ElrsCrsf::SET_COUNT; ++k)
    {
        ElrsCrsf::settingWords(ElrsSet[k], words[k], sizeof(words[k]));
        if (ElrsIdOtherSaid != ElrsCrsf::ID_NONE)
            words[k][0] = 0; // (x19: the module is known to be on ANOTHER number - what a reading in hand has of its rows is that number's: not shown)
        if (!words[k][0])
            snprintf(words[k], sizeof(words[k]), "%s", (ElrsListBegun && !ElrsTelem.params.done) ? "reading ..." : "-");
        for (const char *c = words[k]; *c; ++c)
            sig = (sig ^ (uint8_t)*c) * 16777619u;
        sig = (sig ^ 0xFF) * 16777619u;
    }
    for (const char *c = hint; *c; ++c)
        sig = (sig ^ (uint8_t)*c) * 16777619u;
    for (const char *c = ElrsTelem.moduleName; *c; ++c)
        sig = (sig ^ (uint8_t)*c) * 16777619u;
    for (const char *c = ElrsModuleVersion; *c; ++c)
        sig = (sig ^ (uint8_t)*c) * 16777619u;
    sig = (sig ^ ElrsCrsf::modelIdOf(ElrsModelId)) * 16777619u; // (x19: the number's row)
    char dongle[40]; // (x20: the dongle's row)
    ElrsDongleWords(dongle, sizeof(dongle));
    for (const char *c = dongle; *c; ++c)
        sig = (sig ^ (uint8_t)*c) * 16777619u;
    if (!sig)
        sig = 1;
    if (sig == ElrsViewSig)
        return;
    ElrsViewSig = sig;
    for (uint8_t k = 0; k < ElrsCrsf::SET_COUNT; ++k)
    {
        char box[8];
        snprintf(box, sizeof(box), "tn%u", (unsigned)k);
        SendText(box, words[k]);
    }
    char line[64];
    snprintf(line, sizeof(line), "%u", (unsigned)ElrsCrsf::modelIdOf(ElrsModelId)); // (x19: the model's number, from its record - not the module's word)
    SendText((char *)"tn5", line);
    SendText((char *)"tn6", dongle); // (x20)
    snprintf(line, sizeof(line), "%s", ElrsTelem.moduleName[0] ? ElrsTelem.moduleName : "ELRS module");
    SendText((char *)"t9", line);
    snprintf(line, sizeof(line), "%s", hint);
    SendText((char *)"hint", line);
    if (ElrsModuleVersion[0])
        snprintf(line, sizeof(line), "ELRS %s", ElrsModuleVersion); // (16 Nov 2026: the module's software, as it says it)
    else
        line[0] = 0;
    SendText((char *)"ver", line);
}
FLASHMEM static void ElrsPageWhose()
{
    char whose[24];
    snprintf(whose, sizeof(whose), "Model number %u", (unsigned)ElrsCrsf::modelIdOf(ElrsModelId));
    SendText((char *)"t11", whose);
}
FLASHMEM static void ElrsEndingBox() // the picker's page as the box "Ending the WiFi ...": no wheel, no buttons
{
    SendCommand((char *)"vis list,0");
    SendCommand((char *)"vis b1,0");
    SendCommand((char *)"vis b3,0");
    SendCommand((char *)"vis warn,1");
    SendText((char *)"t0", (char *)"End the module's WiFi?");
}
FLASHMEM static void ElrsViewOpen()
{
    ElrsRedPage = ElrsPageDue();
    SendCommand((char *)(ElrsRedPage == ELRS_PAGE_RED ? "page ElrsWifiView" : ElrsRedPage == ELRS_PAGE_ENDING ? "page ElrsPickView" : "page ElrsView"));
    CurrentView = ELRSVIEW;
    if (ElrsRedPage == ELRS_PAGE_ENDING) // (the screen woken in the middle of it: otherwise the box is there already, ElrsPickOk)
        ElrsEndingBox();
    if (ElrsRedPage == ELRS_PAGE_SETTINGS)
        ElrsPageWhose(); // (x19: the settings are the module's FOR THIS MODEL NUMBER - every model given the same number shares them)
    ElrsViewSig = 0;
    ElrsViewShow();
}
// Every pass of the main loop: the page the screen has is the one that is due. Never changed while the model may fly (a page command waits).
FLASHMEM static void ElrsWifiPageLook()
{
    if (CurrentView == ELRSVIEW && ElrsRedPage != ElrsPageDue() && !ElrsMayFly())
        ElrsViewOpen();
}
FLASHMEM void StartElrsView() // Model options' "ELRS ..."
{
    // ONLY FROM MODEL OPTIONS. A second tap on the button is kept by the transmitter while the first is being obeyed and
    // served afterwards - when another page is showing: its boxes read from that page come back as 0, and Model options'
    // values (the motor kill switch, the stop-flying volts, six banks, this very switch) would be zeroed in memory and
    // saved by its OK. (Found by review, 14 Nov 2026, before this ran.)
    if (CurrentView != RXSETUPVIEW1)
        return;
    ReadRXOptionsView(); // what was typed on Model options goes with us, and is saved - as its other ways out do (Servo types, Model picture)
    SaveOneModel(ModelNumber);
    if (!ElrsModel)
    {   // (the switch was put off just now: there is nothing to set)
        RXOptionsViewStart();
        return;
    }
    ElrsChangeResult = 0;
    ElrsTapRefused = 255;
    ElrsDongleEnd(0); // (x20: nothing of an earlier look stands)
    ElrsListWanted = true; // (the module may have been changed elsewhere since its list was read: read again, quietly)
    ElrsIdTries = 0;       // (x19: ... and a number not yet proven is tried afresh)
    ElrsIdLaterMs = 0;
    ElrsViewOpen();
}
FLASHMEM void ElrsViewBack() // Help's way back (main.cpp): the page is kept - its rows and its line drawn again from what the module says now
{
    if (CurrentView != ELRSVIEW)
        return;
    ElrsRedPage = ELRS_PAGE_SETTINGS; // (Help, and the screen's waking, bring back ElrsView ...)
    if (ElrsWifiOn && !ElrsMayFly())
    {   // (... the red page in its place; with the safety off: when it is on again, ElrsWifiPageLook)
        ElrsViewOpen();
        return;
    }
    ElrsPageWhose();
    ElrsViewSig = 0;
    ElrsViewShow();
}
FLASHMEM void EndElrsView() // its OK: back to Model options, drawn afresh
{
    if (CurrentView != ELRSVIEW)
        return; // (a second tap, served when the page has gone)
    ElrsDongleEnd(0); // (x20: a look for the dongle in hand is let go with the page)
    RXOptionsViewStart();
}
// May the module's WiFi be asked on or off now? The ground (the safety on), the line there, no model connected, nothing else asked, and the module has said the command's number.
FLASHMEM static bool ElrsWifiMay() { return ElrsOn && ElrsWifiNumber && SafetyIsDefined() && !ElrsMayFly() && !MotorEnabled && !ElrsState.green && !ElrsChangeStep; }
FLASHMEM static void ElrsRowTapped(uint8_t k)
{
    if (CurrentView != ELRSVIEW || k >= ElrsCrsf::SET_COUNT)
        return;
    ElrsChangeResult = 0;
    ElrsTapRefused = 255;
    ElrsDongleResult = 0;
    const ElrsCrsf::Setting &st = ElrsSet[k];
    if (ElrsMayFly() || ElrsChangeStep || ElrsWifiOn || !st.known || st.cut || (ElrsCrsf::needsNoModel(k) && ElrsState.green) || (ElrsCrsf::needsModel(k) && !(ElrsState.green && !ElrsState.silent)))
    {   // nothing to pick just now: the line under the rows says why
        ElrsTapRefused = k;
        ElrsViewSig = 0;
        ElrsViewShow();
        return;
    }
    // the picker: this setting's choices - those the module offers, in its order
    char cmd[420];
    uint16_t w = (uint16_t)snprintf(cmd, sizeof(cmd), "list.path=\"");
    uint8_t shown = 0;
    for (uint8_t r = 0; r < 40; ++r)
    {
        const uint8_t place = ElrsCrsf::pagePlace(k, st.options, r);
        if (place == 255)
            break;
        char o[40];
        if (!ElrsCrsf::optionText(st.options, place, o, sizeof(o)) || w + strlen(o) + 4 >= sizeof(cmd))
            break;
        w += (uint16_t)snprintf(cmd + w, sizeof(cmd) - w, "%s%s", shown ? "\r\n" : "", o);
        ++shown;
    }
    if (!shown)
        return;
    snprintf(cmd + w, sizeof(cmd) - w, "\"");
    ElrsPickFor = k;
    SendCommand((char *)"page ElrsPickView");
    CurrentView = ELRSPICKVIEW;
    char title[32];
    snprintf(title, sizeof(title), "%s", ElrsRowTitle[k]);
    SendText((char *)"t0", title);
    ElrsPageWhose();
    SendCommand(cmd);
    const uint8_t rank = ElrsCrsf::pageRank(k, st.options, st.value);
    SendValue((char *)"list", rank == 255 ? 0 : rank);
}
// (x19) THE NUMBER'S ROW: the picker with 0 to MODEL_ID_MAX. On the ground, and with NO MODEL CONNECTED: the module changes to the
// new number's own settings the moment it is told (and a receiver told to obey one number would be left behind, connected).
FLASHMEM void ElrsRow5Tapped()
{
    if (CurrentView != ELRSVIEW)
        return;
    ElrsChangeResult = 0;
    ElrsTapRefused = 255;
    ElrsDongleResult = 0;
    if (ElrsMayFly() || ElrsChangeStep || ElrsWifiOn || ElrsState.green)
    {   // nothing to pick just now: the line under the rows says why
        ElrsViewSig = 0;
        ElrsViewShow();
        return;
    }
    char cmd[420];
    uint16_t w = (uint16_t)snprintf(cmd, sizeof(cmd), "list.path=\"");
    for (uint8_t n = 0; n <= ElrsCrsf::MEMORY_ID_MAX && w + 8 < sizeof(cmd); ++n) // (stage 2: 62 was the search's own - TEST 51: still not offered, his modules hold a prepared set 62)
        w += (uint16_t)snprintf(cmd + w, sizeof(cmd) - w, "%s%u", n ? "\r\n" : "", (unsigned)n);
    snprintf(cmd + w, sizeof(cmd) - w, "\"");
    ElrsPickFor = ELRS_PICK_NUMBER;
    SendCommand((char *)"page ElrsPickView");
    CurrentView = ELRSPICKVIEW;
    SendText((char *)"t0", (char *)"This model's number");
    ElrsPageWhose();
    SendCommand(cmd);
    SendValue((char *)"list", ElrsCrsf::modelIdOf(ElrsModelId));
}
FLASHMEM void ElrsRow0Tapped() { ElrsRowTapped(ElrsCrsf::SET_RATE); }
FLASHMEM void ElrsRow1Tapped() { ElrsRowTapped(ElrsCrsf::SET_TELEM); }
FLASHMEM void ElrsRow2Tapped() { ElrsRowTapped(ElrsCrsf::SET_SWITCH); }
FLASHMEM void ElrsRow3Tapped() { ElrsRowTapped(ElrsCrsf::SET_POWER); }
FLASHMEM void ElrsRow4Tapped() { ElrsRowTapped(ElrsCrsf::SET_MATCH); } // (x19)
// "SET IT NOW?" AT THE WRONG MODEL NUMBER (18 Dec 2026; the rule is with ELRS_PICK_MATCH). MAY "Only this number" BE SWITCHED ON NOW - and where is "On"?
// Its rank on the row's own wheel (ElrsCrsf::pagePlace: the module's own list of that row's choices), found by its word (255: not now). Asked before the question is put up AND AGAIN AT ITS OK -
// the model may have gone, the safety come off or the warning ended while the question stood: nothing is changed then. Everything the row's own tap and
// OK ask (ElrsRowTapped, ElrsPickOk), and: the warning stands (ElrsMismatchSaid - kept every second, whatever the page), the row was read under THIS
// number (ElrsIdRead) and says "Off", the memory in the board is the link's, no pupil, no search of the memories in hand - and the receiver has not said
// ANOTHER number to that search in this hearing (switched On, the module tells the receiver its number: a receiver of another memory is not taught this one's by a question).
FLASHMEM __attribute__((noinline)) static uint8_t ElrsMatchOnRank()
{
    const ElrsCrsf::Setting &st = ElrsSet[ElrsCrsf::SET_MATCH];
    char o[40];
    if (!ElrsOn || !ElrsMismatchSaid || !st.known || st.cut || ElrsIdRead != ElrsLinkId || ModelNumber != ElrsLinkModel || ElrsMayFly() || ElrsChangeStep || ElrsWifiOn || !(ElrsState.green && !ElrsState.silent)
        || BuddyPupilOnWireless || ElrsAmsStep || ElrsAmsKeep || (ElrsAmsConnect == ElrsConnects && ElrsRxId < 64 && ElrsRxId != ElrsLinkId)
        || !ElrsCrsf::optionText(st.options, st.value, o, sizeof(o)) || strcmp(o, PSTR("Off")))
        return 255;
    for (uint8_t r = 0; r < 40; ++r)
    {
        const uint8_t place = ElrsCrsf::pagePlace(ElrsCrsf::SET_MATCH, st.options, r);
        if (place == 255)
            break;
        if (ElrsCrsf::optionText(st.options, place, o, sizeof(o)) && !strcmp(o, PSTR("On")))
            return r;
    }
    return 255;
}
// ... its words on the picker's page: the box "warn" in the wheel's place, as the WiFi's question has it. The screen's waking draws the page afresh: said again then (ElrsWifiQuestion).
FLASHMEM __attribute__((noinline)) static void ElrsMatchQuestion()
{
    SendCommand((char *)"vis list,0");
    SendCommand((char *)"vis warn,1");
    SendText((char *)"t0", (char *)PSTR("Wrong model number"));
    ElrsPageWhose();
    SendText((char *)"warn", (char *)PSTR("This receiver obeys one\r\nmodel number only.\r\n\r\n'Only this number' is Off\r\nfor this model.\r\n\r\nOK: switch it On."));
}
// ... put up: every pass of the main loop (ElrsAmsPoll - a page command waits: never from the link's service), when "Wrong model number" stands on the
// FRONT page, nothing else has it, and it has not been asked in this hearing. The link's service runs on under the page.
FLASHMEM static void ElrsMatchLook()
{
    if (!ElrsMismatchWord || CurrentView != FRONTVIEW || CurrentMode != NORMAL || ElrsMatchAsked == ElrsConnects || ElrsAmsHolds() || ElrsMatchOnRank() == 255)
        return;
    ElrsMatchAsked = ElrsConnects;
    ElrsSay(PSTR("ELRS: wrong number - asked: 'Only this number' On?"));
    ElrsPickFor = ELRS_PICK_MATCH;
    SendCommand((char *)"page ElrsPickView");
    CurrentView = ELRSPICKVIEW;
    ElrsMatchQuestion();
}
// ... its OK (ElrsPickOk): "On"'s rank on the wheel, as if the wheel had been turned to it - the row's own change follows there, under the row's own conditions.
// Asked afresh here (ElrsMatchOnRank); not any more: 255 - nothing is changed, and the ELRS page is opened as Model options opens it (its rows read again).
FLASHMEM __attribute__((noinline)) static uint8_t ElrsMatchTaken()
{
    const uint8_t rank = ElrsMatchOnRank();
    ElrsChangeResult = 0; // (the ELRS page is entered from the FRONT page: nothing of an earlier visit's stands in its line - StartElrsView)
    ElrsTapRefused = 255;
    if (rank == 255)
    {
        ElrsListWanted = true;
        ElrsIdTries = 0;
        ElrsIdLaterMs = 0;
    }
    return rank;
}
// A question about the module's WiFi on the picker's page: the box "warn" in the wheel's place. The screen's waking draws the page afresh: said again then.
FLASHMEM void ElrsWifiQuestion()
{
    if (CurrentView == ELRSPICKVIEW && ElrsPickFor == ELRS_PICK_MATCH)
    {   // (18 Dec 2026) the question at the wrong model number: the screen woken under it
        ElrsMatchQuestion();
        return;
    }
    if (CurrentView != ELRSPICKVIEW || (ElrsPickFor != ELRS_PICK_WIFI && ElrsPickFor != ELRS_PICK_WIFI_END))
        return;
    const bool end = ElrsPickFor == ELRS_PICK_WIFI_END;
    SendCommand((char *)"vis list,0");
    SendCommand((char *)"vis warn,1");
    SendText((char *)"t0", (char *)(end ? "End the module's WiFi?" : "Start the module's WiFi?"));
    ElrsPageWhose();
    SendText((char *)"warn", (char *)(end ? PSTR("Is an update still running?\r\nThen Cancel, and let it finish.\r\n\r\nOK: the WiFi ends and the\r\nmodule starts again.")
                                          : PSTR("ON THE GROUND ONLY,\r\nSAFETY ON, MODEL OFF.\r\n\r\nWhile the WiFi is on, no ELRS\r\nmodel can be controlled.\r\nTo end it: End WiFi now, or\r\nswitch the transmitter off and on.")));
}
FLASHMEM static void ElrsWifiAskPage(uint8_t which)
{
    ElrsPickFor = which;
    SendCommand((char *)"page ElrsPickView");
    CurrentView = ELRSPICKVIEW;
    ElrsWifiQuestion();
}
// THE BUTTON "Module WiFi" (16 Dec 2026): the question with its warning - to start it only: the red page's button ends it - on the picker's page - nothing waits in it. Asked only when it could be done now.
FLASHMEM void ElrsWifiTapped()
{
    if (CurrentView != ELRSVIEW || ElrsWifiOn)
        return;
    ElrsChangeResult = 0;
    ElrsTapRefused = 255;
    ElrsDongleResult = 0;
    if (!ElrsWifiMay())
    {   // the line under the rows says why
        ElrsTapRefused = ElrsCrsf::SET_WIFI;
        ElrsViewSig = 0;
        ElrsViewShow();
        return;
    }
    ElrsDongleEnd(0);
    ElrsWifiAskPage(ELRS_PICK_WIFI);
}
// The module's WiFi asked on or off: written by the ground's routine, through its one gate.
FLASHMEM static void ElrsWifiAskNow(uint8_t to)
{
    ElrsChange = ElrsCrsf::SET_WIFI;
    ElrsChangeTo = to;
    ElrsWifiTries = 0;
    ElrsWifiOut = false;
    ElrsChangeStep = 1;
    ElrsChangeResult = 0;
    ElrsChangeAskedMs = millis();
}
// THE RED PAGE'S BUTTON "End WiFi now" (code 274; 17 Dec 2026, Malcolm: "needs confirmation ... in case it was touched by mistake"): the question; Cancel
// brings the red page back. It never starts anything.
FLASHMEM void ElrsWifiEndTapped()
{
    if (CurrentView != ELRSVIEW || ElrsRedPage != ELRS_PAGE_RED || !ElrsWifiOn || ElrsChangeStep)
        return;
    ElrsChangeResult = 0;
    ElrsTapRefused = 255;
    if (ElrsWifiMay())
    {
        ElrsWifiAskPage(ELRS_PICK_WIFI_END);
        return;
    }
    if (!ElrsMayFly()) // (the safety off: the page says that by itself, for as long as it is)
    {
        ElrsTapRefused = ElrsCrsf::SET_WIFI;
        ElrsListWanted = true; // (the command's number was forgotten in a silence, and a busy module may not have said it again: its list is read once more)
    }
    ElrsViewSig = 0;
    ElrsViewShow();
}
FLASHMEM void ElrsPickCancel()
{
    if (CurrentView == ELRSPICKVIEW && ElrsPickFor == ELRS_PICK_MATCH)
    {   // (18 Dec 2026) the question at the wrong model number came from the FRONT page: back to it, nothing changed - its warning stands as before
        ElrsPickFor = 255;
        GotoFrontView();
        return;
    }
    if (CurrentView == ELRSPICKVIEW)
        ElrsViewOpen();
}
FLASHMEM void ElrsPickOk()
{
    if (CurrentView != ELRSPICKVIEW)
        return;
    const bool match = ElrsPickFor == ELRS_PICK_MATCH; // (18 Dec 2026) the question at the wrong model number: its OK is the row "Only this number" taken to "On" - below, as any row's
    const uint8_t k = match ? ElrsCrsf::SET_MATCH : ElrsPickFor;
    ElrsPickFor = 255;
    if (k == ELRS_PICK_WIFI || k == ELRS_PICK_WIFI_END)
    {   // THE PAGE FIRST: its change waits 20 ms, the link's service runs in that wait, and an asking not from the ELRS page is dropped there.
        // Then everything asked again: the safety may have gone off, a model come, or the WiFi ended by itself, while the question stood
        const bool end = k == ELRS_PICK_WIFI_END;
        if (end && ElrsWifiMay() && ElrsWifiOn)
        {   // (no page command: the question's box stays and says what goes on)
            CurrentView = ELRSVIEW;
            ElrsWifiAskNow(ElrsCrsf::CMD_CANCEL);
            ElrsRedPage = ELRS_PAGE_ENDING;
            ElrsViewSig = 0;
            ElrsEndingBox();
            ElrsViewShow();
            return;
        }
        ElrsViewOpen();
        if (end && !ElrsWifiOn)
            return;
        if (!end && !ElrsWifiOn && ElrsWifiMay())
            ElrsWifiAskNow(ElrsCrsf::CMD_CLICK);
        else if (!end || !ElrsMayFly())
        {
            ElrsTapRefused = ElrsCrsf::SET_WIFI;
            ElrsListWanted = true; // (as behind a refused tap: the command's number may be wanting)
        }
        ElrsViewSig = 0;
        ElrsViewShow();
        return;
    }
    uint32_t raw = match ? ElrsMatchTaken() : 65535; // (18 Dec 2026: the question's "On", its rank on the wheel - 255 when it may no longer be; the wheel is not asked for it)
    if (!match)
        raw = GetValue((char *)"list"); // (a reply that never came is 65535: nothing is changed)
    if (k == ELRS_PICK_NUMBER)
    {   // (x19) THE MODEL'S NUMBER: into the model's record, and saved. The link's part follows by itself in the next pass on the ground
        // (ElrsLink -> ElrsNewNumber: the module told, its settings forgotten and read again, the throttle held meanwhile).
        // (TEST 51) NOTHING BUT A NUMBER 0 TO MEMORY_ID_MAX IS TAKEN: the two lines behind the numbers ("Check the ELRS search", "Prepare the ELRS search")
        // are no longer offered, and a list value of 62 or 63 - from an old page, or a stray reply - changes nothing and begins nothing.
        if (raw <= ElrsCrsf::MEMORY_ID_MAX && raw != ElrsCrsf::modelIdOf(ElrsModelId) && !ElrsMayFly() && !ElrsChangeStep && !ElrsState.green)
        {
            ElrsModelId = (uint8_t)raw;
            SaveOneModel(ModelNumber);
        }
    }
    else if (k < ElrsCrsf::SET_COUNT && raw < 250)
    {
        const ElrsCrsf::Setting &st = ElrsSet[k];
        const uint8_t place = ElrsCrsf::pagePlace(k, st.options, (uint8_t)raw);
        // (the second review's S2: "Model Match" is written even when the choice is the one it has - ExpressLRS tells the RECEIVER its number, or
        //  "none", at every write (tx_devLUA.cpp), and that is the cure for a receiver that holds another number than the row says)
        if (st.known && !st.cut && place != 255 && (place != st.value || k == ElrsCrsf::SET_MATCH) && !ElrsMayFly() && !ElrsChangeStep && !(ElrsCrsf::needsNoModel(k) && ElrsState.green)
            && !(ElrsCrsf::needsModel(k) && !(ElrsState.green && !ElrsState.silent)))
        {
            ElrsChange = k;
            ElrsChangeTo = place;
            ElrsChangeStep = 1;
            ElrsChangeResult = 0;
            ElrsChangeAskedMs = millis();
            if (match)
                ElrsSay(PSTR("ELRS: OK - 'Only this number' is switched On")); // (18 Dec 2026)
        }
    }
    ElrsViewOpen();
}
#endif
