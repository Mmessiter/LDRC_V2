#!/usr/bin/env python3
"""8 Dec 2026: "MATCHED" NINE TIMES AND NEVER "CONNECTED" (Blue, 5 and 6 Dec 2026, binding enabled). The blink of the red LED called RedLedOn - the whole
"link lost" routine - 20 times a second while binding was enabled and no model connected: the ID heard, the match, "bound" and the pipe's hold wiped every 50 ms.
 T.  the text: ManageTransmitter's blink sets the red LED's brightness and calls nothing; RedLedOn is not named in ManageTransmitter at all.
 The REAL CheckGap (transceiver.h), lifted, with stand-ins that count:
 G1. a first gap: begun, nothing else.
 G2. connected, three seconds without an answer: RedLedOn once (the loss in flight, as ever).
 G3. red already, the pipe NOT held: nothing - however long (as ever: RedLedOn is not called again and again).
 G4. red already, a match and the pipe's hold standing (a model answered on our pipe, was matched, and went away): after three seconds of silence RedLedOn
     ONCE - the match and the ID wiped once, not 20 times a second - and never again while nothing answers.
 G4b. the same with the match alone (made on the default pipe while binding, the pipe not held): wiped once too.
 G5. connected (green) with the pipe held - every flight: nothing before the three seconds, RedLedOn at them (the loss, as ever)."""
import os, re, sys
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'dev', 'test_wholepage'))
import lib
m = lib.m
MAIN = m.src('src/main.cpp'); TRX = m.release(m.src('include/transceiver.h'))
mt = MAIN[MAIN.index('void FASTRUN ManageTransmitter()'):]; mt = mt[:mt.index('\n}\n')]
mtc = re.sub(r'//[^\n]*', '', mt)
bad = []
if not re.search(r'if \(LedIsBlinking && LedWasRed\)\s*analogWrite\(REDLED, GetLEDBrightness\(\)\);', mtc): bad.append('the blink does not set the red LED alone')
if 'RedLedOn' in mtc or 'ClearMostParameters' in mtc: bad.append('ManageTransmitter names RedLedOn or ClearMostParameters')
print('T. ManageTransmitter: the blink is the LED\'s alone -', 'FAIL: ' + '; '.join(bad) if bad else 'ok')
EXTRA = r'''namespace bb {
static uint32_t GapStart = 0; static bool LedWasRed = false, LedWasGreen = false, DontChangePipeAddress = false, GapStartedDisarmed = false, GapStartedUnlinked = false, Armed = false;
static bool ModelMatched = false; static uint64_t Mac = 0; static int reds = 0;
static bool ArmingManaged() { return false; }
static void RedLedOn() { ++reds; ModelMatched = false; Mac = 0; DontChangePipeAddress = false; GapStart = 0; LedWasRed = true; LedWasGreen = false; }
#undef RED_LED_ON_TIME
#define RED_LED_ON_TIME 3000
''' + m.lift(TRX, 'void CheckGap()') + '\n}\n'
SCENES = r"""
    {
        // G1
        bb::GapStart = 0; bb::reds = 0; bb::LedWasGreen = true; bb::LedWasRed = false; bb::CheckGap();
        printf("G1. a first failed packet: the gap begun %s, RedLedOn %d\n", bb::GapStart ? "yes" : "NO", bb::reds); CHECK(bb::GapStart != 0 && bb::reds == 0);
        // G2
        nowUs += 2999000ull; bb::CheckGap(); const int before = bb::reds; nowUs += 2000ull; bb::CheckGap(); bb::CheckGap();
        printf("G2. connected, 3 s without an answer: RedLedOn %d (before the time: %d)\n", bb::reds, before); CHECK(before == 0 && bb::reds == 1 && bb::LedWasRed);
        // G3
        bb::reds = 0; bb::DontChangePipeAddress = false; for (int i = 0; i < 4000; ++i) { nowUs += 5000ull; bb::CheckGap(); }
        printf("G3. red, the pipe not held, 20 s of failed packets: RedLedOn %d\n", bb::reds); CHECK(bb::reds == 0 && !bb::DontChangePipeAddress);
        // G4
        bb::GapStart = 0; bb::DontChangePipeAddress = true; bb::ModelMatched = true; bb::Mac = 0x4451FAA172E0ull; bb::LedWasRed = true; bb::LedWasGreen = false; bb::reds = 0; uint32_t at = 0; const uint32_t t0 = millis();
        for (int i = 0; i < 4000; ++i) { nowUs += 5000ull; const int r = bb::reds; bb::CheckGap(); if (bb::reds != r && !at) at = millis() - t0; }
        printf("G4. red, matched, the pipe held, 20 s of failed packets: RedLedOn %d time(s), the first %u ms in; the match %s\n", bb::reds, (unsigned) at, bb::ModelMatched ? "STANDS" : "wiped");
        CHECK(bb::reds == 1 && at > 3000 && at < 3020 && !bb::ModelMatched && !bb::Mac && !bb::DontChangePipeAddress);
        // G4b
        bb::GapStart = 0; bb::DontChangePipeAddress = false; bb::ModelMatched = true; bb::LedWasRed = true; bb::LedWasGreen = false; bb::reds = 0;
        for (int i = 0; i < 4000; ++i) { nowUs += 5000ull; bb::CheckGap(); }
        printf("G4b. red, matched on the default pipe, 20 s of failed packets: RedLedOn %d time(s)\n", bb::reds); CHECK(bb::reds == 1 && !bb::ModelMatched);
        // G5
        bb::GapStart = 0; bb::DontChangePipeAddress = true; bb::LedWasGreen = true; bb::LedWasRed = false; bb::reds = 0; bb::CheckGap(); nowUs += 2900000ull; bb::CheckGap();
        printf("G5. green, the pipe held, 2.9 s without an answer: the hold %s, RedLedOn %d\n", bb::DontChangePipeAddress ? "kept" : "LET GO", bb::reds); CHECK(bb::DontChangePipeAddress && bb::reds == 0);
        nowUs += 200000ull; bb::CheckGap(); printf("    ... and at 3.1 s: RedLedOn %d (the loss, as ever)\n", bb::reds); CHECK(bb::reds == 1);
    }
"""
if __name__ == '__main__':
    rc = lib.build_run('bind_blink', SCENES, extra=EXTRA, args=['--show'])
    sys.exit(1 if bad else rc)
