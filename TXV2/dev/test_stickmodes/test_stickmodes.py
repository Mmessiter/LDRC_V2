#!/usr/bin/env python3
"""Host test of STICK MODES 3 AND 4 (Malcolm, 3 Dec 2026: Christoph in Germany flies mode 4 - "We support only one and two ...
I wonder if we can add stick mode three and four"). The real routines - the stick pins, the reading's sense, the trim levers'
map, "Set trim directions", the trim a channel gets, the Trims page's sliders and buttons, the lit trim box, a received
model's trims - are lifted out of the source and run on the Mac, twice over:
 A. IN MODES 1 AND 2 against the routines as they were (as_b211.h, word for word): the same pins, numbers, sounds and screen
    words, case for case - nothing a mode 1 or mode 2 pilot has is changed.
 B. IN ALL FOUR MODES against what a stick mode IS: which stick axis each of aileron, elevator, throttle, rudder is read from;
    each axis keeps its pin, its sense, its trim lever and its trim; a lever trims the stick it stands beside, the same way
    round as in mode 1 (modes 1 and 3) or mode 2 (modes 2 and 4); a page button moves the slider it stands beside; a model
    received from a transmitter in any mode keeps each control's trim.
Then the source as text: the Options page takes 1 to 4, nothing else names a mode by number.
   python3 dev/test_stickmodes/test_stickmodes.py"""
import os, re, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
TC = os.path.join(ROOT, 'TransmitterCode')
def src(rel): return open(os.path.join(TC, rel), encoding='utf-8', errors='replace').read()
def lift(text, head):
    lines = text.split('\n')
    for i, l in enumerate(lines):
        if l.startswith(head):
            if l.rstrip().endswith('}') and '{' in l:
                return l + '\n'
            for j in range(i + 1, len(lines)):
                if lines[j] == '}':
                    return '\n'.join(lines[i:j + 1]) + '\n'
    raise SystemExit('cannot lift %s' % head)
main = src('src/main.cpp'); defs1 = src('include/1Definitions.h'); util = src('include/Utilities.h'); trims = src('include/Trims.h')
mx = src('include/ModelExchange.h'); menu = src('include/MenuOptions.h'); pong = src('include/ZPong.h')
WAS = open(os.path.join(HERE, 'as_b211.h'), encoding='utf-8').read()
a = defs1.index('static inline bool SticksUpDownSwapped()'); b = defs1.index('static_assert(TRIM1B == TRIM1A + 1', a)
RULE = defs1[a:b]
assert RULE.count('static inline') == 3, RULE
TRIMPINS = '\n'.join(l for l in defs1.split('\n') if re.match(r'#define TRIM[1-4][AB] ', l)) + '\n'
assert TRIMPINS.count('#define') == 8
a = mx.index('    const bool FileModeKnown'); b = mx.index('    CloseModelsFile();', a)
IMPORT = 'static void ImportTrims()\n{\n' + mx[a:b] + '}\n'
NOW = ''.join(lift(t, h) for t, h in (
    (util, 'FLASHMEM void ConfigureStickMode()'), (main, 'int AnalogueReed(uint8_t InputChannel)'), (trims, 'FLASHMEM void ResetAllTrims()'), (trims, 'FLASHMEM void SetATrimDefinition(int i)'),
    (trims, 'int GetTrimAmount(uint8_t InputChannel)'), (trims, 'FLASHMEM static char *TrimMovesName(uint8_t slot)'), (trims, 'void UpdateTrimView()'), (trims, 'void MoveaTrim(uint8_t i)'),
    (trims, 'FLASHMEM static uint8_t TrimSlotOfChannel(uint8_t c)'), (trims, 'static void MoveLeverTrim(uint8_t lever, bool more)'),
    (trims, 'void RudderLeftTrim()'), (trims, 'void RudderRightTrim()'), (trims, 'void AileronRightTrim()'), (trims, 'void AileronLeftTrim()'),
    (trims, 'void ElevatorUpTrim()'), (trims, 'void ElevatorDownTrim()'), (trims, 'void ThrottleUpTrim()'), (trims, 'void ThrottleDownTrim()'),
    (main, 'static uint8_t TrimOfButton(uint8_t i)'), (main, 'int CheckRange(int v, int min, int max)'), (menu, 'FLASHMEM static bool TakeSticksMode(uint32_t gv)'))) + IMPORT
PROG = r'''
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#include <vector>
#include <type_traits>
#define FLASHMEM
#define FASTRUN
#define CRUMB(x)
static int checks = 0, fails = 0;
#define CHECK(c) do { ++checks; if (!(c)) { if (++fails < 40) fprintf(stderr, "FAIL line %d: %s\n", __LINE__, #c); } } while (0)
template <class T, class A, class B, class C, class D>
long map(T _x, A _in_min, B _in_max, C _out_min, D _out_max, typename std::enable_if<std::is_integral<T>::value>::type * = 0)
{   // Teensy 4's map(): the whole-number one rounds
    long x = _x, in_min = _in_min, in_max = _in_max, out_min = _out_min, out_max = _out_max;
    long in_range = in_max - in_min, out_range = out_max - out_min;
    if (in_range == 0) return out_min + out_range / 2;
    long num = (x - in_min) * out_range;
    if (out_range >= 0) num += in_range / 2; else num -= in_range / 2;
    long result = num / in_range + out_min;
    if (out_range >= 0) { if (in_range * num < 0) return result - 1; } else { if (in_range * num >= 0) return result + 1; }
    return result;
}
''' + TRIMPINS + r'''
#define CHANNELSUSED 16
#define BANKS_USED 6
#define BEEPCOMPLETE 7
#define FRONTVIEW 1
#define TRIM_VIEW 2
static const uint8_t A0 = 14, A1 = 15, A2 = 16, A3 = 17, A6 = 20, A7 = 21, A8 = 22, A9 = 23;   // Teensy 4.1's
static uint8_t SticksMode = 2, SavedSticksMode = 2, Bank = 1, TrimMultiplier = 5, CurrentView = TRIM_VIEW;
static uint16_t AnalogueInput[8];
static uint16_t ChannelMin[17], ChannelMax[17];
static uint8_t TrimNumber[8];
static bool TrimDefined[4];
static uint8_t Trims[BANKS_USED + 1][CHANNELSUSED + 1], LastTrim[BANKS_USED + 1][CHANNELSUSED + 1];
static uint8_t InputTrim[4] = {0, 1, 2, 3};
static uint8_t InPutStick[17] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
static bool CopyTrimsToAll = false;
static uint8_t banks = 4;
static uint8_t BanksCount() { return banks; }
static char ChannelNames[CHANNELSUSED][11] = {{"Aileron"}, {"Elevator"}, {"Throttle"}, {"Rudder"}, {"Ch5"}, {"Ch6"}, {"Ch7"}, {"Ch8"}, {"Ch9"}, {"Ch10"}, {"Ch11"}, {"Ch12"}, {"Ch13"}, {"Ch14"}, {"Ch15"}, {"Ch16"}};
static int raw[40];                                        // what each pin reads
struct FakeADC { int analogRead(int pin) { return raw[pin]; } };
static FakeADC theAdc, *adc = &theAdc;
static std::string said;                                   // everything sent to the screen and the speaker, in order
static void SendValue(char *box, int v) { said += std::string(box) + "=" + std::to_string(v) + ";"; }
static void SendText(char *box, char *t) { said += std::string(box) + "=\"" + t + "\";"; }
static void PlaySound(int s) { said += "sound" + std::to_string(s) + ";"; }
static void IncTrim(uint8_t t) { ++Trims[Bank][t]; said += "inc" + std::to_string(t) + ";"; }
static void DecTrim(uint8_t t) { --Trims[Bank][t]; said += "dec" + std::to_string(t) + ";"; }
static bool modelThere = false;
static bool SticksModeMustStay() { return modelThere; }
''' + RULE + r'''
namespace was {
''' + WAS + r'''
}
namespace now {
''' + NOW + r'''
}
// ---- the state both are run from, and what they leave
struct State {
    uint16_t in[8]; uint8_t tn[8]; bool td[4]; uint8_t tr[BANKS_USED + 1][CHANNELSUSED + 1], lt[BANKS_USED + 1][CHANNELSUSED + 1]; std::string said;
    bool operator==(const State &o) const { return !memcmp(in, o.in, sizeof(in)) && !memcmp(tn, o.tn, sizeof(tn)) && !memcmp(td, o.td, sizeof(td)) && !memcmp(tr, o.tr, sizeof(tr)) && !memcmp(lt, o.lt, sizeof(lt)) && said == o.said; }
};
static State keep() { State s; memcpy(s.in, AnalogueInput, sizeof(s.in)); memcpy(s.tn, TrimNumber, sizeof(s.tn)); memcpy(s.td, TrimDefined, sizeof(s.td)); memcpy(s.tr, Trims, sizeof(s.tr)); memcpy(s.lt, LastTrim, sizeof(s.lt)); s.said = said; return s; }
static void put(const State &s) { memcpy(AnalogueInput, s.in, sizeof(s.in)); memcpy(TrimNumber, s.tn, sizeof(s.tn)); memcpy(TrimDefined, s.td, sizeof(s.td)); memcpy(Trims, s.tr, sizeof(s.tr)); memcpy(LastTrim, s.lt, sizeof(s.lt)); said = s.said; }
static unsigned rnd = 12345;
static unsigned r() { rnd = rnd * 1103515245u + 12345u; return (rnd >> 8) & 0xffff; }
static void fresh()   // power-up's arrays, and trims that are all different
{
    const uint16_t in0[8] = {A0, A1, A2, A3, A6, A7, A8, A9}; memcpy(AnalogueInput, in0, sizeof(in0));
    const uint8_t tn0[8] = {TRIM1A, TRIM1B, TRIM2A, TRIM2B, TRIM3A, TRIM3B, TRIM4A, TRIM4B}; memcpy(TrimNumber, tn0, sizeof(tn0));
    for (int i = 0; i < 4; ++i) { TrimDefined[i] = true; InputTrim[i] = i; }
    for (int i = 0; i < 17; ++i) InPutStick[i] = i < 16 ? i : 16;
    for (int b = 0; b <= BANKS_USED; ++b) for (int c = 0; c <= CHANNELSUSED; ++c) { Trims[b][c] = 50 + (b * 7 + c * 3) % 60; LastTrim[b][c] = 0; }
    Bank = 1; TrimMultiplier = 5; CurrentView = TRIM_VIEW; CopyTrimsToAll = false; banks = 4; SavedSticksMode = 2; said.clear();
    for (int p = 0; p < 40; ++p) raw[p] = 1000 + 37 * p;
    for (int i = 0; i < 17; ++i) { ChannelMin[i] = 300 + 11 * i; ChannelMax[i] = 3700 - 13 * i; }
}
static std::string noNames(const std::string &s)   // what was sent, less the four name boxes (c1 to c4)
{
    std::string o; size_t i = 0;
    while (i < s.size()) { const size_t e = s.find(';', i); const std::string one = s.substr(i, e - i + 1); if (!(one.size() > 3 && one[0] == 'c' && one[2] == '=' && one[3] == '"')) o += one; i = e + 1; }
    return o;
}
#define BOTH(call) do { const State s0 = keep(); was::call; const State a = keep(); put(s0); now::call; const State b = keep(); CHECK(a == b); } while (0)
static const uint8_t AXIS[5][4] = {{0, 0, 0, 0}, {0, 1, 2, 3}, {0, 2, 1, 3}, {3, 1, 2, 0}, {3, 2, 1, 0}};   // [mode][aileron, elevator, throttle, rudder] = the axis read: what a stick mode IS
static int leverOfPin(uint8_t pin) { return (pin - TRIM1A) / 2; }

int main() {
    // =================== A. MODES 1 AND 2 (and a mode that is none of 1 to 4: mode 1's), the new against the old ===================
    const uint8_t oldModes[] = {1, 2, 0, 5, 255};
    for (uint8_t m : oldModes) {
        const bool real = m == 1 || m == 2;
        SticksMode = m;
        // the pins
        fresh(); BOTH(ConfigureStickMode());
        // the reading: every input, readings across and beyond the calibration
        fresh(); now::ConfigureStickMode();
        for (int ch = 0; ch < 8; ++ch) for (int k = 0; k < 400; ++k) { for (int p = 0; p < 40; ++p) raw[p] = r() % 4096; CHECK(was::AnalogueReed(ch) == now::AnalogueReed(ch)); }
        // the levers' map (a mode that is none of them left the map alone: mode 1's now - from power-up's map, the same)
        fresh(); BOTH(ResetAllTrims());
        if (real) { fresh(); for (int i = 0; i < 8; ++i) TrimNumber[i] = TRIM4B - i; BOTH(ResetAllTrims()); }
        // "Set trim directions": every order of three pushes, from the page's start
        if (real) for (int i = -1; i < 9; ++i) for (int j = 0; j < 8; ++j) for (int k = 0; k < 8; ++k) {
            fresh(); now::ResetAllTrims(); for (int q = 0; q < 4; ++q) TrimDefined[q] = false;
            const State s0 = keep();
            was::SetATrimDefinition(i); was::SetATrimDefinition(j); was::SetATrimDefinition(k); was::SetATrimDefinition(j ^ 1); const State a = keep();
            put(s0);
            now::SetATrimDefinition(i); now::SetATrimDefinition(j); now::SetATrimDefinition(k); now::SetATrimDefinition(j ^ 1); const State b = keep();
            CHECK(a == b);
        }
        // the trim an input gets; the slot of a channel; the lit box
        for (int t = 0; t < 30; ++t) {
            fresh(); Bank = 1 + r() % 6; TrimMultiplier = 1 + r() % 9;
            for (int c = 0; c < 16; ++c) InPutStick[c] = t ? r() % 16 : c;
            for (int in = 0; in < 16; ++in) CHECK(was::GetTrimAmount(in) == now::GetTrimAmount(in));
            for (int c = 0; c < 16; ++c) CHECK(was::TrimSlotOfChannel(c) == now::TrimSlotOfChannel(c));
        }
        for (int i = 0; i < 8; ++i) CHECK(was::TrimOfButton(i) == now::TrimOfButton(i));
        // a lever pushed, a page button pressed: every one, with "Trim out" as it comes and changed about, copied to all banks or not
        for (int t = 0; t < 40; ++t) for (int i = 0; i < 9; ++i) {
            fresh(); if (t) for (int q = 0; q < 4; ++q) InputTrim[q] = r() % 16;
            CopyTrimsToAll = t & 1; banks = (t & 2) ? 6 : 4; Bank = 1 + r() % banks;
            BOTH(MoveaTrim(i));
            BOTH(RudderLeftTrim()); BOTH(RudderRightTrim()); BOTH(AileronRightTrim()); BOTH(AileronLeftTrim());
            BOTH(ElevatorUpTrim()); BOTH(ElevatorDownTrim()); BOTH(ThrottleUpTrim()); BOTH(ThrottleDownTrim());
        }
        // the Trims page and the front page: what is sent, and in what order (two levers on one trim: the first sent is the one sent)
        //  - the sliders and numbers always; the names too in mode 1 with the sticks on their own channels (elsewhere the names are now the channels the
        //  trims MOVE: section B, 12)
        for (int t = 0; t < 40; ++t) {
            fresh(); if (t > 1) for (int q = 0; q < 4; ++q) InputTrim[q] = r() % (t & 1 ? 4 : 16);
            CurrentView = t % 3 == 0 ? FRONTVIEW : t % 3 == 1 ? TRIM_VIEW : 9;
            const State s0 = keep(); was::UpdateTrimView(); was::UpdateTrimView(); State a = keep(); put(s0); now::UpdateTrimView(); now::UpdateTrimView(); State b = keep();
            if (m == 2) { a.said = noNames(a.said); b.said = noNames(b.said); }
            CHECK(a == b);
        }
        // a model received: from mode 1, from mode 2, from a file with no mode
        if (real) for (int from : {1, 2, 0, 7, 255}) { fresh(); SavedSticksMode = from; BOTH(ImportTrims()); }
    }

    // =================== B. ALL FOUR MODES, against what a stick mode is ===================
    State lever0[5];   // (the levers' map of each mode, for the comparisons between modes)
    for (uint8_t m = 1; m <= 4; ++m) {
        SticksMode = m; fresh(); now::ConfigureStickMode(); now::ResetAllTrims(); lever0[m] = keep();
        // 1. the rule itself, both ways, and the two halves of it
        for (int j = 0; j < 4; ++j) { CHECK(StickAxis(j) == AXIS[m][j]); CHECK(StickAxis(StickAxis(j)) == j); }
        for (int n = 4; n < 256; ++n) CHECK(StickAxis(n) == n);
        CHECK(SticksUpDownSwapped() == (m == 2 || m == 4)); CHECK(SticksLeftRightSwapped() == (m == 3 || m == 4));
        // 2. each input reads its axis's pin; the knobs' and switches' pins never move
        const uint8_t pin[4] = {A0, A1, A2, A3};
        for (int j = 0; j < 4; ++j) CHECK(AnalogueInput[j] == pin[AXIS[m][j]]);
        CHECK(AnalogueInput[4] == A6 && AnalogueInput[5] == A7 && AnalogueInput[6] == A8 && AnalogueInput[7] == A9);
        // 3. the sense belongs to the axis: with one calibration for all, an axis reads the same number through whichever input has it in this mode as
        //    through the input that has it in mode 1 - axes 0 and 1 turned over, 2 and 3 as read
        for (int i = 0; i < 17; ++i) { ChannelMin[i] = 400; ChannelMax[i] = 3600; }
        for (int k = 0; k < 300; ++k) {
            for (int p = 0; p < 40; ++p) raw[p] = r() % 4096;
            for (int j = 0; j < 4; ++j) { const int ax = AXIS[m][j], v = now::AnalogueReed(j); CHECK(v == (ax < 2 ? 4000 - raw[pin[ax]] : raw[pin[ax]])); }
            for (int j = 4; j < 8; ++j) CHECK(now::AnalogueReed(j) == raw[AnalogueInput[j]]);
        }
        // 4. each input's two trim buttons are the lever beside its stick; no lever serves two
        for (int j = 0; j < 4; ++j) { CHECK(leverOfPin(TrimNumber[2 * j]) == AXIS[m][j]); CHECK(leverOfPin(TrimNumber[2 * j + 1]) == AXIS[m][j]); CHECK(TrimNumber[2 * j] != TrimNumber[2 * j + 1]); }
        // 5. a lever pushed moves the trim of ITS input and of no other; the lit box is that lever's
        for (int i = 0; i < 8; ++i) {
            fresh(); int before[16], moved = 0;
            for (int in = 0; in < 16; ++in) before[in] = now::GetTrimAmount(in);
            now::MoveaTrim(i);
            for (int in = 0; in < 16; ++in) if (now::GetTrimAmount(in) != before[in]) { ++moved; CHECK(in == i / 2); CHECK(abs(now::GetTrimAmount(in) - before[in]) == TrimMultiplier); }
            CHECK(moved == 1);
            CHECK(now::TrimOfButton(i) == AXIS[m][i / 2]);
            CHECK(said == std::string(i == 0 || i == 2 || i == 5 || i == 6 ? "inc" : "dec") + std::to_string(AXIS[m][i / 2]) + ";");
        }
        // 6. a channel's trim slot is its input's axis (what "Move these trims into subtrim" goes by)
        for (int c = 0; c < 16; ++c) { fresh(); for (int q = 0; q < 16; ++q) InPutStick[q] = (q * 5 + c) % 16; for (int q = 0; q < 16; ++q) CHECK(now::TrimSlotOfChannel(q) == (InPutStick[q] < 4 ? AXIS[m][InPutStick[q]] : InPutStick[q])); }
        // 7. the Trims page: slider p (ch1 right stick left-right, ch4 left up-down, ch2 right up-down, ch3 left left-right) shows lever p's trim, and the
        //    two buttons beside it move that slider and no other, + up and - down
        struct { void (*f)(); int lever, way; } btn[8] = {{now::RudderLeftTrim, 3, -1}, {now::RudderRightTrim, 3, 1}, {now::AileronRightTrim, 0, 1}, {now::AileronLeftTrim, 0, -1},
                                                         {now::ElevatorUpTrim, 1, 1}, {now::ElevatorDownTrim, 1, -1}, {now::ThrottleDownTrim, 2, 1}, {now::ThrottleUpTrim, 2, -1}};
        const char *slider[4] = {"ch1", "ch4", "ch2", "ch3"};
        for (auto &b : btn) {
            fresh(); uint8_t t0[4]; for (int p = 0; p < 4; ++p) t0[p] = Trims[Bank][p];
            b.f();
            for (int p = 0; p < 4; ++p) CHECK(Trims[Bank][p] == t0[p] + (p == b.lever ? b.way : 0));
            said.clear(); now::UpdateTrimView();
            for (int p = 0; p < 4; ++p) CHECK(said.find(std::string(slider[p]) + "=" + std::to_string(Trims[Bank][p]) + ";") != std::string::npos);
        }
        // 8. "Set trim directions": the switch pushed becomes its lever's asked-for button (aileron 0, elevator 3, throttle 4, rudder 6), once
        for (int j = 0; j < 4; ++j) for (int which = 0; which < 2; ++which) {
            fresh(); now::ResetAllTrims(); for (int q = 0; q < 4; ++q) TrimDefined[q] = false;
            const uint8_t asked = j == 0 ? 0 : j == 1 ? 3 : j == 2 ? 4 : 6, pushedPin = TrimNumber[2 * j + which], otherPin = TrimNumber[2 * j + (which ^ 1)];
            const State s0 = keep();
            now::SetATrimDefinition(2 * j + which);
            CHECK(TrimNumber[asked] == pushedPin && TrimNumber[asked ^ 1] == otherPin);
            for (int q = 0; q < 8; ++q) if (q / 2 != j) CHECK(TrimNumber[q] == s0.tn[q]);
            const char *word[4] = {"ail=\"Aileron trim: done\";", "ele=\"Elevator trim: done\";", "thr=\"Throttle trim: done\";", "rud=\"Rudder trim: done\";"};
            CHECK(said == std::string("sound7;") + word[j]);
            int done = 0; for (int q = 0; q < 4; ++q) done += TrimDefined[q]; CHECK(done == 1 && TrimDefined[AXIS[m][j]]);
            const State s1 = keep(); now::SetATrimDefinition(2 * j); now::SetATrimDefinition(2 * j + 1); CHECK(keep() == s1);   // a second push of that lever: nothing
        }
        fresh(); { const State s1 = keep(); now::SetATrimDefinition(-1); now::SetATrimDefinition(8); CHECK(keep() == s1); }
    }
    // 9. between the modes, by the PIN pushed (what the pilot's hand does): modes 1 and 3 are one transmitter as to the levers, and so are 2 and 4 -
    //    each pin moves the same trim the same way; and the two left-right levers do so in all four
    for (int pinNo = TRIM1A; pinNo <= TRIM4B; ++pinNo) {
        std::string did[5];
        for (uint8_t m = 1; m <= 4; ++m) { SticksMode = m; fresh(); now::ResetAllTrims(); for (int i = 0; i < 8; ++i) if (TrimNumber[i] == pinNo) { said.clear(); now::MoveaTrim(i); did[m] += said; } CHECK(did[m].size() == 5); }
        CHECK(did[1] == did[3]); CHECK(did[2] == did[4]);
        if (leverOfPin(pinNo) == 0 || leverOfPin(pinNo) == 3) CHECK(did[1] == did[2]);
        CHECK(did[1].substr(3, 1) == std::to_string(leverOfPin(pinNo)));   // a lever writes its own trim
    }
    // 10. a model received from a transmitter in any mode: every control keeps its trim, in every bank; and modes that share a pair of axes leave it alone
    for (uint8_t from = 1; from <= 4; ++from) for (uint8_t to = 1; to <= 4; ++to) {
        fresh(); int was_[BANKS_USED + 1][4];
        SticksMode = from; for (int b = 1; b <= BANKS_USED; ++b) { Bank = b; for (int j = 0; j < 4; ++j) was_[b][j] = now::GetTrimAmount(j); }
        const State s0 = keep();
        SticksMode = to; SavedSticksMode = from; now::ImportTrims();
        for (int b = 1; b <= BANKS_USED; ++b) { Bank = b; for (int j = 0; j < 4; ++j) CHECK(now::GetTrimAmount(j) == was_[b][j]); }
        const State s1 = keep();
        for (int b = 0; b <= BANKS_USED; ++b) for (int c = 0; c <= CHANNELSUSED; ++c) if (b == 0 || c > 3) CHECK(s1.tr[b][c] == s0.tr[b][c]);   // nothing else touched
        if (from == to) CHECK(s1 == s0);
    }
    // 11. a file whose stick mode is none of 1 to 4 (no file written since the mode was kept): as it always was - the up-down pair changes places, and
    //     nothing else - in the new modes too
    for (uint8_t to = 1; to <= 4; ++to) for (int from : {0, 5, 7, 255}) {
        fresh(); const State s0 = keep(); SticksMode = to; SavedSticksMode = from; now::ImportTrims(); const State s1 = keep();
        for (int b = 0; b <= BANKS_USED; ++b) for (int c = 0; c <= CHANNELSUSED; ++c) CHECK(s1.tr[b][c] == s0.tr[b][b && (c == 1 || c == 2) ? 3 - c : c]);
    }
    // 12. the Trims page's names: over each slider, the channel its trim MOVES - proved by moving it: the slider's + button is pressed, and the one channel
    //     among the first four whose trim changes is the one named there (c1 is ch1's box, c2 ch4's, c3 ch2's, c4 ch3's: lever 0, 1, 2, 3)
    for (uint8_t m = 1; m <= 4; ++m) for (int t = 0; t < 6; ++t) {
        SticksMode = m; fresh();
        const uint8_t maps[6][4] = {{0, 1, 2, 3}, {0, 1, 2, 3}, {1, 0, 3, 2}, {3, 2, 1, 0}, {2, 3, 0, 1}, {0, 2, 1, 3}};
        for (int c = 0; c < 4; ++c) InPutStick[c] = maps[t][c];
        if (t == 1) { strcpy(ChannelNames[2], "Collective"); InPutStick[4] = 2; strcpy(ChannelNames[4], "Motor"); }   // a helicopter: channels 3 and 5 from one stick - the first is named
        struct { void (*f)(); int lever; } plus[4] = {{now::AileronRightTrim, 0}, {now::ElevatorUpTrim, 1}, {now::ThrottleDownTrim, 2}, {now::RudderRightTrim, 3}};
        for (auto &b : plus) {
            int before[4], named = -1; for (int c = 0; c < 4; ++c) before[c] = now::GetTrimAmount(InPutStick[c]);
            b.f();
            for (int c = 0; c < 4; ++c) if (now::GetTrimAmount(InPutStick[c]) != before[c]) { CHECK(named < 0); named = c; }
            CHECK(named >= 0);
            for (int q = 0; q <= BANKS_USED; ++q) memset(LastTrim[q], 0, sizeof(LastTrim[q]));
            said.clear(); now::UpdateTrimView();
            CHECK(said.find(std::string("c") + std::to_string(b.lever + 1) + "=\"" + ChannelNames[named] + "\";") != std::string::npos);
        }
        strcpy(ChannelNames[2], "Throttle"); strcpy(ChannelNames[4], "Ch5");
    }
    // mode 2 as the pilot has it: "Throttle" over the left up-down slider (c2), "Elevator" over the right (c3); mode 4: "Aileron" left (c4), "Rudder" right (c1)
    SticksMode = 2; fresh(); now::UpdateTrimView(); CHECK(said.find("c1=\"Aileron\";") != std::string::npos && said.find("c2=\"Throttle\";") != std::string::npos && said.find("c3=\"Elevator\";") != std::string::npos && said.find("c4=\"Rudder\";") != std::string::npos);
    SticksMode = 4; fresh(); now::UpdateTrimView(); CHECK(said.find("c1=\"Rudder\";") != std::string::npos && said.find("c2=\"Throttle\";") != std::string::npos && said.find("c3=\"Elevator\";") != std::string::npos && said.find("c4=\"Aileron\";") != std::string::npos);
    SticksMode = 3; fresh(); now::UpdateTrimView(); CHECK(said.find("c1=\"Rudder\";") != std::string::npos && said.find("c2=\"Elevator\";") != std::string::npos && said.find("c3=\"Throttle\";") != std::string::npos && said.find("c4=\"Aileron\";") != std::string::npos);
    // a "Trim out" no channel reads: the name as before; on the front page no name is sent
    SticksMode = 1; fresh(); for (int c = 0; c < 16; ++c) InPutStick[c] = 0; InputTrim[1] = 9; now::UpdateTrimView(); CHECK(said.find("c2=\"Ch10\";") != std::string::npos);
    SticksMode = 2; fresh(); CurrentView = FRONTVIEW; now::UpdateTrimView(); CHECK(said.find("=\"") == std::string::npos && said.find("ch4=") != std::string::npos);
    // 13. A VALUE THAT IS NONE OF 1 TO 4 IS MODE 1, in every routine (the old ones agreed but for the levers' map, "Set trim directions" and the pins,
    //     which they left as they found them - and a received model, whose trims they exchanged against a mode 1 file)
    for (int bad : {0, 5, 6, 77, 255}) for (int which = 0; which < 14; ++which) {
        State got[2];
        for (int pass = 0; pass < 2; ++pass) {
            SticksMode = pass ? 1 : bad; fresh(); for (int i = 0; i < 8; ++i) TrimNumber[i] = TRIM4B - i;
            for (int p = 0; p < 40; ++p) raw[p] = 500 + 61 * p;
            switch (which) {
            case 0: now::ConfigureStickMode(); break;
            case 1: now::ResetAllTrims(); break;
            case 2: now::ResetAllTrims(); for (int q = 0; q < 4; ++q) TrimDefined[q] = false; for (int i = 0; i < 8; ++i) now::SetATrimDefinition(7 - i); break;
            case 3: for (int i = 0; i < 8; ++i) now::MoveaTrim(i); break;
            case 4: now::UpdateTrimView(); break;
            case 5: now::RudderLeftTrim(); now::AileronRightTrim(); now::ElevatorUpTrim(); now::ThrottleUpTrim(); break;
            case 6: now::RudderRightTrim(); now::AileronLeftTrim(); now::ElevatorDownTrim(); now::ThrottleDownTrim(); break;
            case 7: for (int in = 0; in < 16; ++in) said += std::to_string(now::GetTrimAmount(in)) + ","; break;
            case 8: for (int c = 0; c < 16; ++c) { InPutStick[c] = (c * 7 + 3) % 16; said += std::to_string(now::TrimSlotOfChannel(c)) + ","; } break;
            case 9: for (int i = 0; i < 8; ++i) said += std::to_string(now::TrimOfButton(i)) + ","; break;
            case 10: now::ConfigureStickMode(); for (int ch = 0; ch < 8; ++ch) said += std::to_string(now::AnalogueReed(ch)) + ","; break;
            case 11: SavedSticksMode = 1; now::ImportTrims(); break;
            case 12: SavedSticksMode = 2; now::ImportTrims(); break;
            case 13: SavedSticksMode = 4; now::ImportTrims(); break;
            }
            got[pass] = keep();
        }
        CHECK(got[0] == got[1]);
    }
    // 14. THE OPTIONS PAGE'S STICK MODE (TakeSticksMode): no answer is not a mode; the mode there already: nothing touched (not even the levers' map);
    //     a new mode with no model connected: the mode, the levers' map and the pins, together; with a model connected: refused, nothing touched
    for (uint8_t from = 1; from <= 4; ++from) for (uint32_t typed : {1u, 2u, 3u, 4u, 0u, 5u, 9u, 250u, 65535u}) for (int there = 0; there < 2; ++there) {
        SticksMode = from; fresh(); now::ConfigureStickMode(); for (int i = 0; i < 8; ++i) TrimNumber[i] = TRIM4B - i;   // (a lever map of the pilot's own)
        modelThere = there; const State s0 = keep();
        const bool refused = now::TakeSticksMode(typed);
        const uint8_t wanted = typed == 65535u ? from : typed < 1 ? 1 : typed > 4 ? 4 : (uint8_t) typed;
        if (wanted == from) { CHECK(!refused && SticksMode == from && keep() == s0); }
        else if (there) { CHECK(refused && SticksMode == from && keep() == s0); }
        else {
            CHECK(!refused && SticksMode == wanted);
            const State got = keep(); fresh(); now::ConfigureStickMode(); now::ResetAllTrims(); CHECK(got == keep());   // as a transmitter set up in that mode from the start
        }
    }
    modelThere = false;
    printf("test_stickmodes: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    open(os.path.join(d, 't.cpp'), 'w').write(PROG)
    if '--keep' in sys.argv: open(os.path.join(HERE, 'last_t.cpp'), 'w').write(PROG)
    r = subprocess.run(['clang++', '-std=c++17', '-O1', '-Wall', '-Wno-unused-function', '-Wno-unused-const-variable', '-o', os.path.join(d, 't'), os.path.join(d, 't.cpp')], capture_output=True, text=True)
    if r.returncode: sys.exit(r.stdout + r.stderr)
    r = subprocess.run([os.path.join(d, 't')], capture_output=True, text=True)
    sys.stdout.write(r.stdout); sys.stderr.write(r.stderr)
    bad = r.returncode != 0
# ---- the source, as text
fl = 0; flfail = False
def check(ok, what):
    global fl, flfail
    fl += 1
    if not ok: flfail = True; print('FAIL:', what)
allsrc = {f: src(f) for f in ('src/main.cpp', 'include/Utilities.h', 'include/Trims.h', 'include/ModelExchange.h', 'include/MenuOptions.h', 'include/ZPong.h', 'include/Calibrate.h', 'include/Switches.h', 'include/RF_Adjust.h')}
byNumber = [(f, l.strip()) for f, t in allsrc.items() for l in t.split('\n') if re.search(r'(?<!Saved)SticksMode\s*[=!]=\s*\d', l)]
check(byNumber == [], 'no routine asks for a stick mode by its number (the rule in 1Definitions.h is asked): %r' % byNumber)
check(len(re.findall(r'SticksMode\s*[=!]=\s*\d', defs1)) == 4, 'the rule names modes 2, 4 and 3, 4 - once each, in 1Definitions.h')
check('const uint8_t wanted = CheckRange(gv, 1, 4);' in menu and 'CheckRange(gv, 1, 2)' not in menu, 'the Options page takes stick modes 1 to 4')
take = lift(menu, 'FLASHMEM static bool TakeSticksMode(uint32_t gv)'); page = lift(menu, 'void SystemPage1End()'); stay = lift(menu, 'FLASHMEM static bool SticksModeMustStay()')
check(take.index('if (SticksModeMustStay())\n        return true;') < take.index('SticksMode = wanted;\n    ResetAllTrims();') < take.index('ConfigureStickMode();\n    return false;'), 'a new stick mode: refused first; then the mode, the levers map and the pins with nothing between them')
check('gv = GetValue(n0);  if (gv != 65535) SticksModeRefused = TakeSticksMode(gv);' in page and len(re.findall(r'SticksMode\s*=[^=]', page)) == 0 and len(re.findall(r'[^!=<>]=\s*SticksMode|SticksMode\s*=[^=]', menu.replace(take, ''))) == 0, 'the page changes the stick mode through that routine only')
elrs = src('include/ElrsCrsf.h')
check(stay.count('BoundFlag && ModelMatched') == 2 and '(BoundFlag && ModelMatched) || ElrsModelThere();' in stay and stay.index('#ifdef ELRS_TEST') < stay.index('ElrsModelThere()') < stay.index('#else') and 'ElrsFlies' not in stay.replace('it was ElrsFlies()', '') and 'ElrsCarries' not in stay and 'FLASHMEM bool ElrsModelThere() { return ElrsState.green; }' in elrs, 'a model CONNECTED keeps the stick mode - LDRC has its model, or (a test build) the module has one on its link; an ELRS memory whose model is off does not (his bench of TEST 35)')
tail = page[page.index('if (SticksModeRefused)'):]
check(tail.index('PlaySound(WHAHWHAHMSG);') < tail.index('if (!RadiosMustBeOff())\n            MsgBox(pTXSetupView,') and 'The stick mode was not changed.' in tail and page.index('SendCommand(pTXSetupView);') < page.index('if (SticksModeRefused)'), 'refused: the sound always; the box (it holds the switches) only when the model cannot be flying; after the page has gone back')
reset = lift(main, 'void ResetTransmitterSettings()')
check('SticksMode = 2;' in reset and reset.index('SticksMode = 2;') < reset.index('ResetAllTrims();\n    ConfigureStickMode();'), 'Reset transmitter: mode 2, its levers map AND its pins')
check('if (SticksUpDownSwapped()) swap(&lstk, &rstk);' in pong, "Pong's bats: the up-down sticks, changed over in modes 2 and 4")
check('static_assert(A1 == A0 + 1 && A2 == A0 + 2 && A3 == A0 + 3' in util and 'static_assert(TRIM1B == TRIM1A + 1 && TRIM2A == TRIM1A + 2 && TRIM2B == TRIM1A + 3 && TRIM3A == TRIM1A + 4 && TRIM3B == TRIM1A + 5 && TRIM4A == TRIM1A + 6 && TRIM4B == TRIM1A + 7' in defs1, 'the pins in a row are asserted where they are counted on')
check('TrimmedValue += GetTrimAmount(InputChannel);' in main and 'uint16_t InputChannel = InPutStick[OutputChannel];' in main, "a channel's trim is its input's (main.cpp)")
tbl = main[main.index('RudderLeftTrim,           // 30'):][:400]
check([w for w in re.findall(r'(\w+Trim),\s+// (\d+)', tbl)] == [('RudderLeftTrim', '30'), ('RudderRightTrim', '31'), ('AileronRightTrim', '32'), ('AileronLeftTrim', '33'), ('ElevatorUpTrim', '34'), ('ElevatorDownTrim', '35'), ('ThrottleDownTrim', '36'), ('ThrottleUpTrim', '37')], "the Trims page's eight buttons call the eight routines (30 to 37)")
fp = src('include/FlightGuard.h')
check('    Fp(SticksMode == 3 || SticksMode == 4 ? 0x5300 + SticksMode : SticksMode);\n    for (i = 0; i < 8; ++i)\n        Fp(SwitchNumber[i]);' in fp and 'Fp(SticksMode);' not in fp and len(re.findall(r'Fp\([^;]*SticksMode', fp)) == 1, 'the fingerprint: modes 1 and 2 (and any other value) the number as ever; modes 3 and 4 a number no older firmware gives; one number in the same place')
print('source: %d checks%s' % (fl, ', FAILED' if flfail else ''))
sys.exit(1 if (bad or flfail) else 0)
