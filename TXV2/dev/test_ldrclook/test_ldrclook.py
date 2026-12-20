#!/usr/bin/env python3
"""THE LOOK FOR AN LDRC MODEL UNDER A MEMORY SET TO ELRS (20 Dec 2026), run on the Mac with a BOOK.
Malcolm: "If the transmitter is switched on with an ELRS model loaded, and then a model that uses LDRC is turned on, the transmitter should
find it, connect to it and turn off ELRS."
The firmware's own routines are lifted word for word (LDRC's sending and connecting - transceiver.h; the lights and the binding - main.cpp; the
model match - ModelMatch.h; the Rotorflight safety hold - Motor_sign.h; the door of ElrsLink, "may fly" and the look itself - ElrsCrsf.h) and
built around a made-up radio, made-up receivers of both kinds, a made-up module and card (sim.cpp says what is made up). THE BOOK holds every
frame a receiver of either kind takes, and which memory each of its channels was worked out from.
  scenes     each a run of its own, the book's figures checked
  as it was  an LDRC memory's session, and an ELRS memory's with its model connected, line for line against the firmware before the look
             (the commit named WAS, read with git)
  mutants    faults planted in COPIES of the firmware (never in place); each must be caught
   python3 dev/test_ldrclook/test_ldrclook.py            (LDRCLOOK_TC=<a TransmitterCode folder> runs the scenes on that copy)
   python3 dev/test_ldrclook/test_ldrclook.py --book found       prints one scene's book"""
import os, re, shutil, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
TC = os.environ.get('LDRCLOOK_TC') or os.path.join(ROOT, 'TransmitterCode')
WAS = '7c65dc5'   # TEST 78: the firmware before the look
def read(root, f): return open(os.path.join(root, f), encoding='utf-8', errors='replace').read()
def lift(text, head, must=True):
    lines = text.split('\n')
    for i, l in enumerate(lines):
        if l.startswith(head):
            if l.rstrip().endswith('}') and '{' in l: return l + '\n'
            for j in range(i + 1, len(lines)):
                if lines[j] == '}': return '\n'.join(lines[i:j + 1]) + '\n'
    if must: raise SystemExit('cannot lift ' + head)
    return ''
def block(t, a, z): i = t.index(a); return t[i:t.index(z, i) + len(z)] + '\n'
def assemble(root):
    d, e, t, m, mm, ms, u = (read(root, f) for f in ('include/1Definitions.h', 'include/ElrsCrsf.h', 'include/transceiver.h', 'src/main.cpp', 'include/ModelMatch.h', 'include/Motor_sign.h', 'include/Utilities.h'))
    has = 'static void ElrsLookPoll(uint32_t now)' in e
    names = ['PACEMAKER', 'CHANNELSUSED', 'COMPRESSEDWORDS', 'MAXMODELNUMBER', 'NORMAL', 'SCANWAVEBAND', 'SAVE_RF_SETTINGS', 'RESTORE_RF_SETTINGS', 'STOPLISTENINGDELAY', 'RED_LED_ON_TIME', 'PAYLOADSIZE', 'FRONTVIEW', 'MODELSVIEW',
             'REDLED', 'GREENLED', 'BLUELED', 'CONNECTEDMSG', 'DISCONNECTEDMSG', 'WHAHWHAHMSG', 'BINDSUCCEEDED', 'MMFOUND', 'MMMATCHED', 'NOTFOUND']
    df = [re.sub(r'\s*//.*', '', l) for l in d.split('\n') if re.match(r'#define (' + '|'.join(names) + r')\s', l)]
    miss = [n for n in names if not any(re.match(r'#define ' + n + r'\s', l) for l in df)]
    if miss: raise SystemExit('1Definitions.h: no #define ' + ', '.join(miss))
    defines = '\n'.join(df) + '\n' + ('#define HAS_LOOK\n' if has else '')
    types = block(d, 'struct CD\n', '};') + block(d, 'struct Payload', '};') + block(d, 'namespace FHSS_data', '} // namespace FHSS_data')
    rules = [l for l in e.split('\n') if re.match(r'(constexpr uint\w+ (MODEL_SETTLE_MS|GROUND_STOOD_MS|LDRC_GIVEN_UP_MS|TURNS_\w+|LOOK_\w+)\b.*;|inline \w+ (groundStood|linkMayChange|buddyTurns|lookForgets|lookIdLate|lookRested|lookGivesUp)\(.*\}\s*(//.*)?$)', l)]
    rules_h = 'namespace ElrsCrsf {\n' + '\n'.join(rules) + '\n' + lift(e, 'inline bool ldrcHolds(') + lift(e, 'inline bool lookDue(', False) + 'inline uint8_t modelIdOf(uint8_t s) { return s; } inline bool throttleHeld(uint8_t, uint8_t) { return false; }   // (made up: the module\'s own matters)\n}\n'
    vars_h = '\n'.join(l for l in e.split('\n') if re.match(r'(static bool ElrsOn = |static bool Elrs(AirSeen|GroundSeen|LdrcHeld|SetupDone|Look\w+) = |static uint32_t Elrs(GroundMs|LdrcSeenMs|Look\w+) = |static uint16_t ElrsLook\w+ = |static uint8_t ElrsLook\w+ = |static uint64_t ElrsLook\w+ = )', l)) + '\n'
    vars_h += '\n'.join(l for l in t.split('\n') if re.match(r'(uint32_t MacHalfSeen\[2\]|uint8_t MacHalfStable) = ', l)) + '\n'
    one = lambda head: [l for l in e.split('\n') if l.startswith(head)][0] + '\n'
    link = lift(e, 'FASTRUN bool ElrsLink()'); k = link.index('#ifdef ELRS_TURNS_MEASURE')
    link = link[:k] + '    NewCompressNeeded = false;\n    LastPacketSentTime = now;\n    if (!ElrsBusy)\n    {\n        ElrsBusy = true;\n        ElrsService();   // (made up: sim.cpp)\n        ElrsBusy = false;\n    }\n    return true;\n}\n'
    # ElrsEnd's and ElrsBegin's effects on LDRC's side are made up in sim.cpp AS THE FIRMWARE HAS THEM: held here
    E = re.sub(r'//[^\n]*', '', lift(e, '__attribute__((noinline)) FLASHMEM static void ElrsEnd()')); Bg = re.sub(r'//[^\n]*', '', lift(e, '__attribute__((noinline)) FLASHMEM static void ElrsBegin()'))
    held = []
    if not re.search(r'ElrsOn = false;.*' + (r'ElrsLookOver\(\);.*' if has else '') + r'ElrsState = ElrsCrsf::LinkState\(\);.*if \(LedWasGreen \|\| !LedWasRed \|\| \(BoundFlag && ModelMatched\)\)\s*RedLedOn\(\);', E, re.S) or len(re.findall(r'ElrsLookOver\(\)', E)) != (1 if has else 0): held.append('ElrsEnd is not as sim.cpp makes it up')
    if not re.search(r'\)\s*\{\s*ElrsOn = true;\s*ElrsLinkModel = ModelNumber;.*if \(LedWasGreen \|\| !LedWasRed\)\s*RedLedOn\(\);\s*BoundFlag = false;\s*ModelMatched = false;\s*Connected = false;', Bg, re.S): held.append('ElrsBegin is not as sim.cpp makes it up')
    if not re.search(r'if \(\(\(ModelMatched && BoundFlag\) \|\| ElrsFlies\(\)\) && !ModelMemoryBusy\)\s*\n#else', u): held.append("DelayWithDog's condition for sending is not as sim.cpp makes it up")
    C = re.sub(r'//[^\n]*', '', lift(e, 'FLASHMEM __attribute__((noinline)) static void ElrsConnected(', False) or lift(e, 'FLASHMEM static void ElrsConnected(', False) or '')
    if C and not all(x in C for x in ('BoundFlag = true;', 'ModelMatched = true;', 'UsingDefaultPipeAddress = false;', 'GreenLedOn();')): held.append('ElrsConnected is not as sim.cpp makes it up')
    if has:
        P = re.sub(r'//[^\n]*', '', lift(e, 'FLASHMEM void ElrsAmsPoll()'))
        if not re.search(r'ElrsMatchLook\(\);\s*ElrsLookPoll\(now\);\s*if \(!ElrsAmsStep\)', P) or len(re.findall(r'\bElrsLookPoll\(', re.sub(r'//[^\n]*', '', e))) != 2: held.append('the look is not called from ElrsAmsPoll alone (the main loop\'s chores)')
        if 'ElrsAmsPoll();' not in lift(m, 'void FASTRUN ManageTransmitter()') or any('ElrsLook' in read(root, f) for f in ('include/Utilities.h', 'include/transceiver.h', 'include/Nextion.h')): held.append('the look has another caller than the chores')
    end = 'static void ElrsEnd() { ElrsEndSim1(); ElrsOn = false;' + (' ElrsLookOver();' if has else '') + ' if (LedWasGreen || !LedWasRed || (BoundFlag && ModelMatched)) RedLedOn(); }\nstatic void ElrsOnSet(bool v) { ElrsOn = v; }\n'
    look = ''.join(lift(e, h) for h in ('FLASHMEM static bool ElrsAmsMay()',))
    if has: look += ''.join(l + '\n' for l in e.split('\n') if l.startswith('static inline void ElrsLookPipeTook('))
    if has: look += ''.join(lift(e, h) for h in ('FLASHMEM __attribute__((noinline)) static bool ElrsLookMay()', 'FLASHMEM __attribute__((noinline)) static void ElrsLookForget()', 'FLASHMEM __attribute__((noinline)) static void ElrsLookOver()', 'FLASHMEM __attribute__((noinline)) static void ElrsLookRound(uint32_t from)', 'FLASHMEM bool ElrsLookRefused()', 'FLASHMEM __attribute__((noinline)) static void ElrsLookPoll(uint32_t now)'))
    motor = ms[ms.index('bool SafetyOffWarning = false;'):]; motor = motor[:motor.index('void SafetyOffWarningTick()')]
    red = lift(m, 'void RedLedOn()').replace('void RedLedOn() // heer\n{\n', 'void RedLedOn() // heer\n{\n    ++redCalls; tr("RED");\n', 1)
    green = lift(m, 'void GreenLedOn()').replace('        LedWasGreen = true;\n        const uint8_t mm', '        ++greenCalls; tr("GREEN (connected), memory %u", ModelNumber);\n        LedWasGreen = true;\n        const uint8_t mm', 1)
    assert '++redCalls' in red and '++greenCalls' in green
    bind = lift(m, 'void BindNow()'); bind = re.sub(r'LogFrontPageReason\([^;]*;', '', bind)
    body = mm[mm.index('#define MACS_MATCHED'):mm.rindex('#endif')]
    routines = motor + one('static inline bool ElrsWants()') + lift(e, 'static bool ElrsSafetyFlies()') + lift(e, 'static bool ElrsMayFly()') + lift(e, 'static bool ElrsLdrcFlies()') + one('bool ElrsCarries()') + one('bool ElrsFlies()') \
        + ('static void ElrsLookOver();\n' if has else '') + end + link \
        + ''.join(lift(t, h) for h in ('void Decompress(', 'FASTRUN void Compress(', 'void CheckGap()', 'FASTRUN void FailedPacket()', 'FASTRUN void TryOtherPipe()', 'void TryToConnect()', 'void TryToReconnect()', 'void FlushFifos()', 'void SuccessfulPacket()',
                                         'FASTRUN uint8_t EncodeTheChangedChannels()', 'FASTRUN void SendData()', 'FASTRUN void HopToNextChannel()', 'void SetThePipe(uint64_t WhichPipe)', 'FASTRUN uint32_t GetIntFromAckPayload()', 'void GetModelsMacAddress()', 'FASTRUN void ParseAckPayload()')) \
        + lift(m, 'void ClearMostParameters()') + red + lift(m, 'FLASHMEM __attribute__((noinline)) static void AnnounceConnection(uint8_t mm)').replace('ConnectedSayAt', 'connectedSayAt') + green + bind + lift(m, 'void FixArmingChannel()') + body + look
    routines = 'static uint32_t connectedSayAt = 0;\n' + routines
    return {'defines': defines, 'types': types, 'rules': rules_h, 'vars': vars_h, 'routines': routines, 'held': held, 'has': has}
def build(root, out, d):
    p = assemble(root); t = open(os.path.join(HERE, 'sim.cpp'), encoding='utf-8').read()
    for k in ('defines', 'types', 'rules', 'vars', 'routines'): t = t.replace('@' + k.upper() + '@', p[k])
    src = os.path.join(d, os.path.basename(out) + '.cpp'); open(src, 'w', encoding='utf-8').write(t)
    r = subprocess.run(['clang++', '-std=c++17', '-O1', '-w', '-DELRS_TEST', '-o', out, src], capture_output=True, text=True)
    if r.returncode: return None, (r.stderr or '')[-3000:], p
    return out, '', p
def play(exe, scene, *opt):
    r = subprocess.run([exe, scene] + [str(o) for o in opt], capture_output=True, text=True, timeout=600)
    if r.returncode: raise SystemExit('scene %s: %s' % (scene, r.stderr[-500:]))
    res = {}; viol, book, trace = [], [], []
    for l in r.stdout.split('\n'):
        if l.startswith('RESULT '): k, v = l[7:].split('='); res[k] = float(v)
        elif l.startswith('VIOLATION '): viol.append(l[10:])
        elif l.startswith('BOOK '): book.append(l[5:])
        elif l.startswith('TRACE '): trace.append(l[6:])
    return res, viol, book, trace
fails = 0; lines = []
def check(ok, text):
    global fails
    if not ok: fails += 1
    lines.append(('PASS ' if ok else 'FAIL ') + text); print(lines[-1]); sys.stdout.flush()
    return ok
MODES = ['the waveband scan', "a receiver update's quiet", 'a model file on the radio (BuddyRadioBusy)', 'binding', 'off the front page', 'a box or question open', "the motor switch's box (SendNoData)", 'inside a wait', "an ELRS receiver's number being asked", 'a restart in flight', 'a memory being read', 'a receiver update in hand (ReceiverUpdateBusy)', 'the radio left turned to the pupil, the buddy off again (ElrsBuddyRadio alone)']
TODAYS = r"receiver \w took (LDRC )?channels (of memory \d+ \(its own: \d+\)|worked out from a memory set to ELRS \(\d+\))$|an LDRC receiver is CONNECTED under a memory set to ELRS$"   # (what LDRC does today, with no look: shown on the firmware before it, in main)
def todays(v): return all(re.search(TODAYS, l) for l in v)
def scenes(exe, say=True):
    """every scene on one firmware; returns the list of (ok, text)"""
    out = []
    def ck(ok, text): out.append((bool(ok), text))
    def clean(v, r, extra=True): return not v and r['violations'] == 0 and r['lookNotEmpty'] == 0 and r['lookWrongPipe'] == 0 and r['defaultPipeUnderElrs'] == 0 and r['S.emptiesUnderElrs'] == 0 and r['T.heard'] == 0 and r['moduleWrong'] == 0 and r['boxes'] == 0 and r['questions'] == 0 and r['powerOffs'] == 0 and r['motorBoxes'] == 0 and extra
    def found(r, rx='A', memory=7): return r['ModelNumber'] == memory and r['ElrsModel'] == 0 and r['ElrsOn'] == 0 and r['modulePower'] == 0 and r['LedWasGreen'] == 1 and r[rx + '.frames'] > 100 and r[rx + '.wrong'] == 0 and r[rx + '.emptiesUnderElrs'] >= 4
    # 1. found
    for sc, word in (('found', 'the timer at 250 Hz (no turns)'), ('found-turns', 'the timer at 333 Hz: TAKING TURNS'), ('found-slowcard', 'a card 13 times slower (40 ms a memory)'), ('found-save150', "the save's wait 150 ms: the door ends the link inside it"), ('found-save60', "the save's wait 60 ms"), ('found-loss', '40 % of the packets lost')):
        r, v, b, _ = play(exe, sc)
        ck(clean(v, r) and found(r) and r['matchedSounds'] == 1 and r['foundSounds'] == 0 and r['connectedSounds'] == 1 and r['notFoundSounds'] == 0 and r['lookWritesBefore'] > 100 and r['A.emptiesUnderElrs'] <= (6 if sc != 'found-loss' else 40) and r['moduleTaken'] == 0 and r['greenCalls'] == 1
           and (sc != 'found-turns' or (r['lookLate'] <= 0.02 * r['lookWrites'] and r['lookInWindow'] > 200)) and (sc == 'found-turns' or r['lookInWindow'] < r['lookWrites']),
           "FOUND (%s): %d look packets in 5 s with nobody there (never closer than %d ms); the LDRC model switched on - %d EMPTY packets answered, its memory 7 loaded, the module's link ended, LDRC CONNECTED as a fresh connection, by its own hearing of the ID ('Model matched', 'Connected' once each). "
           "FIRST ANSWERED EMPTY PACKET TO FIRST CHANNELS OF ITS OWN MEMORY: %.0f ms; alive on held values %.0f ms; %d channel frames, none of another memory; the module sent %d frames, all of the ELRS memory, none after the find from the LDRC memory%s"
           % (word, r['lookWritesBefore'], r['lookGapMinMs'], r['A.emptiesUnderElrs'], r['A.emptyToFrameMs'], r['A.staleMsMax'], r['A.frames'], r['moduleFrames'], ('; %d of %d look packets in the place behind the timer\'s tick (2250..2700 us), %d late' % (r['lookInWindow'], r['lookWrites'], r['lookLate'])) if sc == 'found-turns' else ''))
    # 2. unknown
    r, v, b, _ = play(exe, 'unknown')
    ck(clean(v, r) and r['ModelNumber'] == 3 and r['ElrsModel'] == 1 and r['ElrsOn'] == 1 and r['LedWasGreen'] == 0 and r['U.frames'] == 0 and r['saves'] == 1 and 4 <= r['U.emptiesFirst'] <= 6 and r['U.emptiesSecond'] == r['U.emptiesFirst'] and r['A.emptiesWhileRefused'] == 0
       and r['notFoundSounds'] == 1 and r['U.emptiesThird'] > r['U.emptiesSecond'] and r['U.emptiesThird'] <= 2 * r['U.emptiesFirst'] + 2 and r['ModelMatchFailed'] == 1 and r['BoundFlag'] == 0 and r['ModelMatched'] == 0,
       "AN ID NO LDRC MEMORY HOLDS: %d empty packets answered, then SILENCE - none in the 20 s after, none when that receiver is switched off and on again (%d), none to another LDRC model switched on meanwhile (%d); nothing connected, nothing stored, no box, 'not found' ONCE; "
       "the ELRS memory by hand on the Models page: the look again (%d more to that receiver, then silence again), no second sound for the same ID" % (r['U.emptiesFirst'], r['U.emptiesSecond'] - r['U.emptiesFirst'], r['A.emptiesWhileRefused'], r['U.emptiesThird'] - r['U.emptiesSecond']))
    # 3. the ELRS model first
    r, v, b, _ = play(exe, 'elrs-first')
    ck(clean(v, r) and r['A.empties'] == 0 and r['A.frames'] == 0 and r['lookWrites'] == r['writesAtGreen'] and r['writesAtGreen'] > 10 and r['ModelNumber'] == 3 and r['moduleTaken'] > 4000 and r['elrsGreen'] == 1 and r['ldrcWrites'] == 0,
       "THE ELRS MODEL CONNECTS FIRST: the look stops (%d packets before, 0 after - through a flight and the landing: 31 s); the LDRC model switched on beside it takes NOTHING; the ELRS receiver took %d frames, all of its own memory" % (r['writesAtGreen'], r['moduleTaken']))
    r, v, b, _ = play(exe, 'elrs-word-waits')
    ck(clean(v, r) and r['greenAtHeard'] == 1 and r['ledAtHeard'] == 0 and r['writesWaiting'] == r['writesAtHeard'] and r['lookWrites'] == r['writesAtHeard'] and r['A.empties'] == 0 and r['LedWasGreen'] == 1 and r['ModelNumber'] == 3,
       "THE ELRS MODEL IS HEARD AND NOT YET CALLED CONNECTED (its word waits for the module's on its number, 6 s): the look has stopped already (0 packets from the hearing on; the LDRC model beside it takes nothing)")
    # 4. both together
    r, v, b, _ = play(exe, 'together')
    ck(clean(v, r) and found(r) and r['moduleTaken'] == 0, "BOTH SWITCHED ON TOGETHER (the ELRS link needs 0.6 s): LDRC WINS - found %.0f ms after its first answer, the module off before its receiver had the link (it took %d frames)" % (r['A.emptyToFrameMs'], r['moduleTaken']))
    worst = None
    for ms in range(2000, 2060, 3):
        r, v, b, _ = play(exe, 'elrs-mid-id', ms)
        ok = clean(v, r) and r['A.frames'] == 0 and ((r['ModelNumber'] == 3 and r['elrsGreen'] == 1 and r['ElrsOn'] == 1) or (r['ModelNumber'] == 7 and r['ElrsOn'] == 0))
        if r['ModelNumber'] == 7: ok = clean(v, r) and r['A.wrong'] == 0
        if not ok and worst is None: worst = (ms, r, v)
    ck(worst is None, "THE ELRS LINK COMES BETWEEN THE ANSWERS OF THE ID (20 timings, 3 ms apart): the look stops at once, the half-heard ID is forgotten, the LDRC receiver takes no channels - or the find was whole first and LDRC has it; never both" + ('' if worst is None else ' - FIRST BAD: link at %d ms %s' % (worst[0], worst[2][:2])))
    r, v, b, _ = play(exe, 'elrs-at-find')
    ck(clean(v, r) and found(r) and r['moduleWrong'] == 0, "THE ELRS LINK COMES IN THE PASS OF THE FIND: the LDRC memory is in the board - the module is sent nothing from it (%d frames taken by the ELRS receiver, each of the ELRS memory's last copy, none fresh), the door ends the link 0.1 s on, LDRC connects: LDRC WINS" % r['moduleTaken'])
    # 5. the safety
    r, v, b, _ = play(exe, 'safety-during')
    ck(clean(v, r) and r['A.emptiesWhileOff'] == 0 and r['A.emptiesBeforeStood'] == 0 and found(r), "THE SAFETY OFF during the look: not one packet in 7 s (%d to the LDRC model switched on meanwhile); safety on - still none for a second (the ground must have STOOD 1.5 s) - then found and connected" % r['A.emptiesWhileOff'])
    r, v, b, _ = play(exe, 'safety-mid-id')
    ck(clean(v, r) and r['A.emptiesWhileOff'] <= 3 and r['ModelNumberWhileOff'] == 3 and found(r), "THE SAFETY OFF between the answers of the ID: the look stops (%d answered in all, no memory loaded, the receiver back in failsafe 3 s on); safety on: asked afresh, found, connected" % r['A.emptiesWhileOff'])
    for sc, word in (('safety-at-find', 'THE SAFETY OFF'), ('motor-at-find', 'THE MOTOR SWITCH ON')):
        r, v, b, _ = play(exe, sc)
        ck(clean(v, r) and r['ModelNumberWhileOff'] == 7 and r['ElrsOnWhileOff'] == 1 and r['matchedWhileOff'] == 0 and r['A.framesWhileOff'] == 0 and r['A.aliveWhileOff'] == 0 and found(r) and r['A.revives'] == 2,
           "%s IN THE PASS OF THE FIND: the LDRC memory is loaded, the door does NOT end the module's link (it may fly), LDRC's radio says NOTHING (0 channel frames in 6 s; the receiver back in failsafe), the match is taken back at once, the module is sent nothing from the LDRC memory; back on the ground: the door ends the link, LDRC connects fresh" % word)
    r, v, b, _ = play(exe, 'half-then-other')
    ck(clean(v, r) and found(r, 'B', 9) and r['notFoundSounds'] == 0 and r['A.frames'] == 0, "A HALF-HEARD ID AND THEN ANOTHER RECEIVER (the first answers three times and goes as the safety goes off; back on the ground another answers within 3 s, its first answers lost): the first one's halves were forgotten when the look stopped - no mixture of two IDs; the second is found under its own memory 9")
    # 6. AMS off
    r, v, b, _ = play(exe, 'ams-off')
    ck(clean(v, r) and r['lookWrites'] == 0 and r['A.empties'] + r['U.empties'] == 0 and r['ModelNumber'] == 3, "AUTOMATIC MODEL SELECT OFF: no look at all (0 packets in 10 s, two LDRC receivers on)")
    # 7. fade after the swap
    r, v, b, _ = play(exe, 'fade')
    ck(clean(v, r) and r['greenBefore'] == 1 and r['greenAfterShort'] == 1 and r['greenDuringLong'] == 0 and r['ElrsOnDuringLong'] == 0 and r['LedWasGreen'] == 1 and r['ModelNumber'] == 7 and r['modulePower'] == 0 and r['A.wrong'] == 0,
       "A FADE AFTER THE SWAP (1 s, then 6 s): LDRC's own, as under any LDRC memory - reconnected both times, the module stays off")
    worst = (0, 0, 0); n = 0
    for ms in range(0, 160, 7):
        r, v, b, _ = play(exe, 'reconnect', ms); n += 1
        if r['A.staleMsLast'] > worst[0]: worst = (r['A.staleMsLast'], r['A.framesToFresh'], r['A.emptiesToFresh'])
    ck(0 < worst[0] <= 160, "TODAY'S OWN FIGURE, for comparison (an LDRC memory, a loss of 5 s, the model back; %d timings): from the first packet the receiver takes again until EVERY channel has been written afresh: at most %.0f ms (%d channel frames, %d empty packets between them) - the channels come as their repeat times fall due (50 ms the first six, 150 ms the rest: transceiver.h EncodeTheChangedChannels), the receiver alive on its held values meanwhile" % (n, worst[0], worst[1], worst[2]))
    # 8. Rotorflight
    r, v, b, _ = play(exe, 'rotorflight')
    ck(clean(v, r) and found(r, 'B', 9) and r['SafetyHold'] == 0, "THE FOUND MEMORY IS A ROTORFLIGHT ONE (safety on): found, connected, %d frames (the arming channel 'disarmed' in each: the book reads it)" % r['B.frames'])
    r, v, b, _ = play(exe, 'rotorflight-hold')
    ck(clean(v, r) and r['holdWhileOff'] == 1 and r['greenWhileOff'] == 0 and r['B.framesWhileOff'] == 0 and found(r, 'B', 9), "... AND THE SAFETY GOES OFF AS THE MODULE'S LINK ENDS: the Rotorflight safety hold has it - NOT CONNECTED, 0 frames in 6 s; safety on: connected")
    # 9. buddy
    r, v, b, _ = play(exe, 'buddy')
    ck(clean(v, r) and r['writesBuddyMaster'] == 0 and r['writesBuddySet'] == 0 and r['writesRadioBusy'] == 0 and found(r), "THE BUDDY ON (master on wireless; the radio turned to the pupil; a model file on the radio): 0 look packets in 14 s; all off again: found")
    r, v, b, _ = play(exe, 'pupil')
    ck(clean(v, r) and r['lookWrites'] == 0 and r['A.empties'] == 0 and r['modulePower'] == 0, "A PUPIL'S TRANSMITTER: no module link, no look (0 packets)")
    # 10. the ID kept by memories set to ELRS
    r, v, b, _ = play(exe, 'kept-id')
    ck(clean(v, r) and r['ModelNumber'] == 3 and r['ElrsOn'] == 1 and r['K.frames'] == 0 and r['LedWasGreen'] == 0 and r['notFoundSounds'] == 1 and 4 <= r['K.empties'] <= 6 and r['saves'] == 0,
       "THE ID IS KEPT BY MEMORIES SET TO ELRS ONLY (the one in the board, and another): PASSED OVER - nothing loaded, nothing connected, nothing stored; %d empty packets, then silence" % r['K.empties'])
    r, v, b, _ = play(exe, 'kept-id-and-ldrc')
    ck(clean(v, r) and found(r, 'K', 30), "... AND BY AN LDRC MEMORY TOO: that one is loaded and connected (memory 30)")
    # 11. power-on
    r, v, b, _ = play(exe, 'power-on')
    ck(clean(v, r) and found(r) and r['A.firstEmptyMs'] > 1500, "SWITCHED ON WITH THE LDRC MODEL ALREADY ON: nothing before setup is over and the link has begun; the first empty packet %.0f ms after switch-on, channels of its own memory %.0f ms later" % (r['A.firstEmptyMs'], r['A.emptyToFrameMs']))
    # 12. the transmitter's other states
    bad = []
    for i, w in enumerate(MODES):
        r, v, b, _ = play(exe, 'modes', i)
        if not (clean(v, r, True) or (i == 6 and not v)) or r['writesInMode'] != 0 or r['A.emptiesInMode'] != 0 or (i == 12 and r['pipeKept'] != 1): bad.append(w)
    ck(not bad, "NO LOOK IN: " + ', '.join(MODES) + ' (0 packets in 4 s each, an LDRC model on)' + (' - BUT IN: ' + ', '.join(bad) if bad else ''))
    # 13./14. nobody there; the module's sticks; no red light
    r, v, b, _ = play(exe, 'nobody')
    ck(clean(v, r) and r['redCallsLooking'] == 1 and r['redCallsAfter'] == 1 and r['halvesKept'] == 0 and r['moduleWrong'] == 0 and r['moduleFrames'] > 15000 and r['ModelNumber'] == 3 and 2500 < r['writesMinute'] < 3100,
       "A MINUTE OF LOOKING, NOBODY THERE; then a receiver that answers twice and goes: %d look packets (one every 20 ms, 1.9 ms each), RedLedOn never called (the start's own once) - SendBuffer is never emptied under the module's copy: %d module frames, every one the ELRS memory's sticks; the two answers forgotten with the round (0.6 s on)" % (r['writesMinute'], r['moduleFrames']))
    r, v, b, _ = play(exe, 'idle-then-found')
    ck(clean(v, r) and r['powerOffsIdle'] == 0 and found(r), "HALF AN HOUR UNDER THE ELRS MEMORY (the inactivity time: 10 min), then the LDRC model: no power-off under the ELRS memory (as it was: nothing asks), none at the swap (an answer restarts the clock), found and connected")
    r, v, b, _ = play(exe, 'no-safety-switch')
    ck(clean(v, r) and r['A.emptiesMotorOn'] == 0 and found(r), "NO SAFETY SWITCH DEFINED: the motor switch on - no look (0 answered in 4 s); off: found and connected")
    r, v, b, _ = play(exe, 'no-safety-elrs-gone')
    ck(clean(v, r) and r['writesAfterGone'] == 0 and r['A.empties'] == 0, "NO SAFETY SWITCH, an ELRS model heard on this link and gone (it may be gliding): no look for the rest of the link (0 packets in 8 s)")
    # 15. THE REVIEW OF 20 DEC 2026. S1: a receiver that answers and gives no whole ID is not kept alive
    r, v, b, _ = play(exe, 's1-round')
    ck(clean(v, r) and r['A.acksAtChoice'] > 200 and r['answersRound1'] == 24 and r['A.emptiesRound1'] == 24 and r['A.aliveInRest'] == 0 and r['A.keptAliveMs'] < 700 and r['ModelInRest'] == 3 and found(r) and r['lookAnswered'] == 28 and r['notFoundSounds'] == 0,
       "S1 - AN LDRC MODEL CONNECTED (past the %d answers that carry its ID), the safety on, THE ELRS MEMORY CHOSEN BY HAND: 24 empty packets answered and no ID - the look goes silent (the last packet it took: %.0f ms after the choice); 3.9 s after the choice it HAS FAILED SAFE; behind the rest its ID begins again: 4 answers, ITS OWN MEMORY 7 LOADED AGAIN and connected (the pilot's choice of the ELRS memory does not stand while that model is on)" % (r['A.acksAtChoice'], r['A.keptAliveMs']))
    for o, word in ((0, 'every packet answered'), (1, 'one packet in five answered')):
        r, v, b, _ = play(exe, 's1-noid', o)
        ck(clean(v, r) and (r['answersFirst30s'] == 72 if o == 0 else 3 <= r['answersFirst30s'] <= 72) and r['writesLast30s'] == 0 and r['failedFirst'] == 1 and r['A.longestAliveMs'] <= 3000 + 600 + 60 and r['A.aliveEnd'] == 0 and r['notFoundSounds'] == 0 and r['ModelNumber'] == 3 and r['A.frames'] == 0 and 1 <= r['answersAfterHand'] <= 24 and (r['answersAfterHand30s'] == 72 if o == 0 else 3 <= r['answersAfterHand30s'] <= 72) and r['writesAfterSecondGiveUp'] == 0,
           "S1 - A RECEIVER THAT NEVER GIVES AN ID (%s): three rounds (%d answered in all), each followed by 4 s of silence - it was never alive for longer than %.0f ms on end (its own failsafe: 3000 ms behind the last packet); then NOT ASKED AGAIN (0 packets in the next 30 s; no sound, one line in the log); the ELRS memory chosen by hand: the look again, three rounds again (%d answered), then silence again" % (word, r['answersFirst30s'], r['A.longestAliveMs'], r['answersAfterHand30s']))
    r, v, b, _ = play(exe, 'r-two')
    ck(clean(v, r) and r['ModelMatchFailed'] == 1 and r['lookAnswered'] == 72 and r['A.frames'] == 0 and r['B.frames'] == 0 and r['ModelNumber'] == 3 and r['ElrsOn'] == 1 and r['saves'] == 0,
       "S1 - TWO OF THE PILOT'S LDRC RECEIVERS ANSWER TURN ABOUT (the reviewer's scene): no half comes twice the same, no ID - three rounds of 24, both fail safe in every rest, then not asked again; nothing loaded, nothing connected")
    r, v, b, _ = play(exe, 'half-flags')
    ck(clean(v, r) and r['usingDefaultAfterHalf'] == 1 and r['boundAfterHalf'] == 0 and r['halvesAfterRound'] == 0 and r['usingDefaultAfterRound'] == 1 and r['writesInRest'] == 0 and r['writesAfterRest'] > 20,
       "M5 - HALF AN ID HEARD (three answers, the receiver gone): LDRC's flags say 'no model' as before (default pipe 1, bound 0 - looked at behind every call of the look in every scene); 0.6 s on the halves are forgotten, 0 packets in the 3 s after (the rest), the look again behind it")
    # S2: once an ELRS model has been heard on this link, no look until the link begins afresh
    bad = []; n = 0
    for ms in (3000, 60000, 600000):
        r, v, b, _ = play(exe, 'r-glide', ms); n = r['writesWhileConnected']
        if not (clean(v, r) and r['greenFlying'] == 1 and r['greenAfterFade'] == 0 and r['writesAfterFade'] == r['writesWhileConnected'] == r['lookWritesEnd'] and r['A.empties'] == 0 and r['ModelAfterFind'] == 3 and r['modulePowerAfterFind'] == 1 and r['elrsBack'] == 1 and r['ModelNumber'] == 3): bad.append('%d s' % (ms // 1000))
    ck(not bad, "S2 - THE GLIDE (the reviewer's scene): an ELRS model flown with the safety ON, its link fades (3 s, 1 min, 10 min) and is given up 'on the ground'; an LDRC model of the pilot's is switched on in the pits: NO LOOK (0 packets behind the first hearing; the %d before it), the ELRS memory stays, the module stays on, THE ELRS MODEL CONNECTS AGAIN when it is back" % n + (' - BUT NOT AFTER: ' + ', '.join(bad) if bad else ''))
    ra, va, _, _ = play(exe, 'afresh', 0); rb, vb, _, _ = play(exe, 'afresh', 1); rc, vc, _, _ = play(exe, 'afresh', 2)
    ck(clean(va, ra) and clean(vb, rb) and clean(vc, rc) and ra['writesBeforeA'] == 0 and ra['A.empties'] == 0 and ra['ModelNumber'] == 3 and rb['writesBeforeA'] == 0 and rb['A.empties'] == 0 and rb['ModelNumber'] == 5 and rc['writesBeforeA'] > 50 and found(rc),
       "S2 - WHAT 'THE LINK BEGINS AFRESH' IS (a safety switch defined; an ELRS model heard, switched off on the ground, then an LDRC model on): nothing more done - no look; ANOTHER memory set to ELRS chosen by hand - no look (the same link); AN LDRC MEMORY chosen by hand and the ELRS one again - the look again (found, memory 7)")
    # M2, M3
    for o in (0, 1):
        r, v, b, _ = play(exe, 'r-stale', o)
        ck(todays(v) and r['halvesAtChoice'] == 3 and r['halvesUnderElrs'] == 0 and found(r) and r['lookAnswered'] <= 8 and r['notFoundSounds'] == 1 and r['questions'] == 1 and r['moduleWrong'] == 0 and r['lookWrongPipe'] == 0,
           "M2 - STALE HALVES (the reviewer's scene%s): an unknown receiver refused under an LDRC memory (its question, its 'No': LDRC's own), both halves of its ID left standing; the ELRS memory by hand - forgotten as the look takes the radio; the pilot's own model switched on: found by ITS ID (%d answers), memory 7" % (', its first answer lost' if o else '', r['lookAnswered']))
    r, v, b, _ = play(exe, 'r-pipe')
    ck(clean(v, r) and r['lookWrites'] > 200 and r['S.heard'] == 0 and r['pipeFlag'] == 1, "M3 - ANOTHER ROUTINE PUTS THE RADIO ON THE DEFAULT PIPE while the look has it (the reviewer's scene): the own pipe is set before every packet - %d look packets, none on the default pipe (a stranger's receiver listening there heard 0)" % r['lookWrites'])
    ra, va, _, _ = play(exe, 'buddy-takes'); rb, vb, _, _ = play(exe, 'pupil-flag'); rc, vc, _, _ = play(exe, 'busy-takes')
    ck(clean(va, ra) and clean(vb, rb) and clean(vc, rc) and ra['writesBuddy'] == 0 and ra['writesRadioAlone'] == 0 and ra['pipeKept'] == 1 and ra['pipeKeptAlone'] == 1 and rb['writesAsPupil'] == 0 and rb['pipeKept'] == 1 and rc['pipeKept'] == 1 and found(rc),
       "M3 - THE RADIO TAKEN FROM THE LOOK: by the buddy (turned to the pupil) - the look lets go and DOES NOT TOUCH ITS PIPE, nor when the buddy is off again and the radio still stands turned (ElrsBuddyRadio alone: 0 packets); made a pupil's transmitter - the same; a model file on the radio - the same, and behind it the look sets its own pipe again and finds the model")
    # the reviewer's other scenes
    bad = []
    for sc, o in (('r-handchoice', 0), ('r-hand3', 300), ('r-hand3', 3000), ('r-hand3', 20000)):
        r, v, b, _ = play(exe, sc, o)
        if not (clean(v, r) and found(r) and r['lookAnswered'] in (4, 28)): bad.append('%s %d' % (sc, o))
    ck(not bad, "THE ELRS MEMORY CHOSEN BY HAND WITH THE LDRC MODEL STILL ON (the reviewer's scenes: at once, and 0.3 s, 3 s, 20 s on the Models page first): never kept alive beyond a round; found again and connected under its own memory" + (' - BUT: ' + ', '.join(bad) if bad else ''))
    r, v, b, _ = play(exe, 'r-hand2')
    ck(todays(v) and r['A.wrong'] > 0 and r['lookAnswered'] == 28 and r['ModelNumber'] == 7 and r['LedWasGreen'] == 1 and r['moduleWrong'] == 0 and r['lookWhileFly'] == 0,
       "THE SAME WITH THE SAFETY OFF (the reviewer's scene): LDRC goes on under the ELRS memory while it may fly (TODAY'S OWN: %d frames of the wrong memory, until the safety is on and the ground has stood 1.5 s - the same count without the look, held below) - no look; then the module's link begins, one round, the rest, found again under memory 7" % r['A.wrong'])
    r, v, b, _ = play(exe, 'r-fadeair')
    ck(clean(v, r, r['motorBoxes'] >= 0) if False else (not [l for l in v] and r['greenFlying'] == 1 and r['ElrsOnInFade'] == 0 and r['modulePowerInFade'] == 0 and r['ModelInFade'] == 7 and r['lookWritesInFade'] == r['lookWritesEnd'] and r['ElrsOnSafetyOn'] == 0 and r['ElrsOnAllOff'] == 0 and r['greenEnd'] == 1 and r['A.wrong'] == 0 and r['ModelNumber'] == 7),
       "FOUND BY THE LOOK, FLOWN, A FADE OF 20 s IN THE AIR, the safety on by mistake, the motor switch off (the reviewer's scene): LDRC's own throughout - the module never on again, no look packet from the find on, memory 7 stays, connected again at the end")
    # random order and timing (the reviewer's): nothing but what LDRC does today
    kinds = {}; n = 0
    for base in (0, 100000, 200000):
        for sd in range(1, 121):
            r, v, b, _ = play(exe, 'r-fuzz', base + sd); n += 1
            for l in v:
                if not re.search(TODAYS, l): kinds[' '.join(l.split()[1:])[:80]] = base + sd
            for k in ('lookNotEmpty', 'lookWrongPipe', 'lookWhileFly', 'lookWhileGreen', 'lookWhileBuddy', 'moduleWrong', 'defaultPipeUnderElrs', 'S.emptiesUnderElrs', 'T.heard', 'boxes'):
                if r[k]: kinds[k] = base + sd
    ck(not kinds, "RANDOM ORDER AND TIMING (the reviewer's: %d plays - both models on and off, the switches, the memory by hand, the card's and the save's times, 250 and 333 Hz, no safety switch): no look packet that is not empty, on another pipe, while it may fly, beside a connected ELRS model; the module never another memory's sticks; LDRC's flags and the lights agree at every end" % n
       + (' - BUT: ' + '; '.join('%s (play %d)' % kv for kv in sorted(kinds.items())) if kinds else ''))
    # 16. THE RE-REVIEW OF 20 DEC 2026. M1: a round is a round however it ends
    bad = []; worst = 0; most = 0
    for ms in (60, 100, 250):
        r, v, b, _ = play(exe, 'q-toggle', ms); worst = max(worst, r['aliveLongestMs']); most = max(most, r['A.emptiesIn60s'])
        if not (clean(v, r) and r['failedAtEnd'] == 1 and r['aliveLongestMs'] <= 3000 + 600 + 2 * ms + 60 and r['A.emptiesIn60s'] <= 72 and r['A.frames'] == 0): bad.append('%d ms (alive %.0f ms on end, %d empties)' % (ms, r['aliveLongestMs'], r['A.emptiesIn60s']))
    ck(not bad, "M1 - A RECEIVER WITH NO ID, THE LOOK STOPPED AND LET GO AGAIN every 60, 100, 250 ms for a minute (the reviewer's scene: a page away and back): every stop behind an answer is a round and owes the rest - never alive longer than %.0f ms on end, %d empty packets at the most in the minute, given up after three rounds" % (worst, most) + (' - BUT: ' + '; '.join(bad) if bad else ''))
    bad = []
    for ms in (300, 2000):
        r, v, b, _ = play(exe, 'q-pause', ms)
        if not (clean(v, r) and r['A.emptiesInRest'] == 0 and r['A.nextEmptyMs'] >= 3990 and found(r)): bad.append('%d ms (next packet %.0f ms after its last answer)' % (ms, r['A.nextEmptyMs']))
    ck(not bad, "M1 - A REAL MODEL, the look stopped between the answers of its ID for 0.3 s and for 2 s: THE REST RUNS FROM ITS LAST ANSWER, whatever stopped the look - no packet for 4 s from then, then found and connected" + (' - BUT: ' + '; '.join(bad) if bad else ''))
    # the reviewer's random plays behind a first hearing, and a poor link
    kinds = {}; n = 0
    for sd in range(1, 101):
        r, v, b, _ = play(exe, 'q-s2', sd); n += 1
        for l in v:
            if not re.search(TODAYS, l) and not re.search(r'the ELRS receiver took channels of memory (5|20) \(its own: 3\)$', l): kinds[' '.join(l.split()[1:])[:80]] = sd   # (another memory set to ELRS chosen by hand on the ground: the link follows it - the driver's own rule, O2)
        for k in ('lookAfterHeard', 'lookNotEmpty', 'lookWrongPipe', 'lookWhileFly', 'lookWhileGreen', 'moduleWrong'):
            if r[k]: kinds[k] = sd
    ck(not kinds, "S2 IN RANDOM ORDER (the reviewer's: %d plays - an ELRS model heard, then fades of up to 80 s, the switches, other ELRS memories by hand, the buddy, pages, waits, the LDRC receiver answering throughout): not one look packet on a link on which an ELRS model has been heard" % n + (' - BUT: ' + '; '.join('%s (play %d)' % kv for kv in sorted(kinds.items())) if kinds else ''))
    got = {}
    for loss in (30, 50, 70):
        got[loss] = 0
        for sd in range(1, 21):
            r, v, b, _ = play(exe, 'q-poor', loss, sd); got[loss] += int(r['foundMs'] == 1 and r['A.wrong'] == 0)
            if v: got[loss] = -999
    ck(got[30] == 20 and got[50] >= 18 and got[70] >= 0, "A REAL MODEL ON A POOR LINK (the reviewer's: 20 plays each, 20 s): 30 %% of the packets lost - found in %d of 20; 50 %% - %d; 70 %% - %d (the rest: rounds with no whole ID, then not asked again until a model is chosen by hand)" % (got[30], got[50], got[70]))
    if say:
        for ok, text in out: check(ok, text)
    return out
def old_tree(d):
    """the firmware before the look, read with git into a folder of its own"""
    o = os.path.join(d, 'was', 'TransmitterCode')
    for f in ('include/1Definitions.h', 'include/ElrsCrsf.h', 'include/transceiver.h', 'src/main.cpp', 'include/ModelMatch.h', 'include/Motor_sign.h', 'include/Utilities.h', 'include/Nextion.h'):
        os.makedirs(os.path.dirname(os.path.join(o, f)), exist_ok=True)
        r = subprocess.run(['git', '-C', ROOT, 'show', WAS + ':TransmitterCode/' + f], capture_output=True)
        if r.returncode: raise SystemExit('git show ' + f)
        open(os.path.join(o, f), 'wb').write(r.stdout)
    return o
E = 'include/ElrsCrsf.h'
MUTANTS = [
    ('the look does not ask "may it fly?"', 'include/ElrsCrsf.h', '    return ElrsAmsMay() && !ElrsState.green && !LedWasGreen', '    return (AutoModelSelect && ElrsOn && ElrsModel && ModelNumber == ElrsLinkModel && CurrentView == FRONTVIEW && CurrentMode == NORMAL && !BuddyPupilOnWireless) && !ElrsState.green && !LedWasGreen'),
    ('the look speaks on the default pipe', 'include/ElrsCrsf.h', '        SetThePipe(TeensyMACAddPipe);\n        ElrsLookPipeTook((uint32_t)(micros() - t0));\n    }\n    uint16_t Empty', '        SetThePipe(DefaultPipe);\n        ElrsLookPipeTook((uint32_t)(micros() - t0));\n    }\n    uint16_t Empty'),
    ('the look sends a packet with a channel in it', 'include/ElrsCrsf.h', '    if (!Radio1.write(&Empty, 2))', '    DataTosend.ChannelBitMask = 1;\n    if (!Radio1.write(&DataTosend, 5))'),
    ('an unknown receiver is asked again and again', 'include/ElrsCrsf.h', '&& !ModelMatched && !ModelMatchFailed && ElrsConnects', '&& !ModelMatched && ElrsConnects'),
    ('the look keeps its match (LDRC called matched and bound before its own radio has heard the model)', 'include/ElrsCrsf.h', '        ModelMatched = false;\n        BoundFlag = false;\n        UsingDefaultPipeAddress = true;\n        Connect_MMmsg = 0;\n        ElrsLookOver();', '        ElrsLookOver();'),
    ("an answer does not restart the inactivity clock", 'include/ElrsCrsf.h', '    ++ElrsLookAnswers;\n    StartInactvityTimeout();', '    ++ElrsLookAnswers;'),
    ('the refusal puts up the box', 'include/ElrsCrsf.h', '    if (!ElrsLookNow)\n        return false;', '    return false;'),
    ('the look runs with the automatic choice off', 'include/ElrsCrsf.h', '    return ElrsAmsMay() && !ElrsState.green', '    return (ElrsOn && ElrsModel && ModelNumber == ElrsLinkModel && !ElrsMayFly() && CurrentView == FRONTVIEW && CurrentMode == NORMAL && !BuddyPupilOnWireless) && !ElrsState.green'),
    ('the look runs while the buddy has the radio', 'include/ElrsCrsf.h', '           !BuddyMasterOnWireless && !ElrsBuddySet && !ElrsBuddyRadio && !BuddyRadioBusy && ', '           '),
    ('a memory set to ELRS is not passed over by the search', 'include/ModelMatch.h', "                    strlcpy(ElrsKeeper, ModelName, sizeof(ElrsKeeper));\n                continue;", "                    strlcpy(ElrsKeeper, ModelName, sizeof(ElrsKeeper));"),
    ('the look runs inside a wait and in a box', 'include/ElrsCrsf.h', '           !ModalWaits && !InsideDelayWithDog && !ModelMemoryBusy && ', '           '),
    ('the look runs behind an ELRS model that was heard on this link and has gone', 'include/ElrsCrsf.h', ' && ElrsConnects == ElrsLookBase &&', ' &&'),
    ("THE REVIEW'S S2 AS IT WAS: 'none heard on this link' asked only where no safety switch is defined (the glide)", 'include/ElrsCrsf.h', ' && ElrsConnects == ElrsLookBase &&', ' && (SafetyIsDefined() || ElrsConnects == ElrsLookBase) &&'),
    ('a half-heard ID is kept when the look stops', 'include/ElrsCrsf.h', '    if (!ElrsLookNow) // (an answer being read', '    if (false) // (an answer being read'),
    ('the look does not stop in the scan, a receiver update, binding or the motor box', 'include/ElrsCrsf.h', ' && !BindingEnabled && !SendNoData && !ReceiverUpdateQuiet && !ReceiverUpdateBusy() &&', ' &&'),
    # the cures of 20 Dec 2026, each taken out again
    ("THE REVIEW'S S1 AS IT WAS: a receiver that answers and gives no ID is asked without end", E, '    if (ElrsLookFirstMs && ElrsCrsf::lookIdLate(', '    if (false && ElrsCrsf::lookIdLate('),
    ("S1: the rest is 2 s (shorter than a receiver's failsafe)", E, 'LOOK_REST_MS = 4000,', 'LOOK_REST_MS = 2000,'),
    ('S1: the rounds are never counted out (a receiver with no ID is asked every 4 s for ever)', E, 'inline bool lookGivesUp(uint32_t rounds) { return rounds >= LOOK_ROUNDS; }', 'inline bool lookGivesUp(uint32_t rounds) { return false; }'),
    ('S1: the count of answers alone ends a round (half an ID of a receiver that has gone stands for ever)', E, '{ return answers >= LOOK_ID_ANSWERS || sinceFirstMs >= LOOK_ID_MS; }', '{ return answers >= LOOK_ID_ANSWERS; }'),
    ('S1: the rest is not kept (the look goes on at once)', E, '        if (!ElrsCrsf::lookRested((uint32_t)(now - ElrsLookRestMs)))\n            return;', '        ;'),
    ('S1: the count of rounds is not begun again when the look gives up (a model chosen by hand: one round only)', E, '        ElrsLookRounds = 0;      // (... and a model chosen by hand', '        ; // (... and a model chosen by hand'),
    ("THE REVIEW'S M2 AS IT WAS: halves left by LDRC's own search stand when the look takes the radio", E, '        ElrsLookSentMs = now;\n        ElrsLookForget();\n        ElrsLookPipe = true;', '        ElrsLookSentMs = now;\n        ElrsLookPipe = true;'),
    ("THE REVIEW'S M3 AS IT WAS: the own pipe is set once, not before every packet", E, '        SetThePipe(TeensyMACAddPipe);\n        ElrsLookPipeTook((uint32_t)(micros() - t0));\n    }\n    uint16_t Empty', '        ElrsLookPipeTook((uint32_t)(micros() - t0));\n    }\n    uint16_t Empty'),
    ("THE REVIEW'S M3 AS IT WAS: the look puts the default pipe on a radio that is the buddy's or a pupil's", E, '    if (!ElrsBuddyRadio && !BuddyPupilOnWireless && !BuddyRadioBusy)\n        SetThePipe(DefaultPipe);', '    SetThePipe(DefaultPipe);'),
    # the cure of the re-review (M1), taken out again (TEST 81's wait at a link's beginning is gone again: TEST 82)
    ("THE RE-REVIEW'S M1 AS IT WAS: the rest forgotten at a pause (a stop behind an answer is no round)", E, '        if (ElrsLookFirstMs)\n            ElrsLookRound(ElrsLookHeardMs);\n        else\n            ElrsLookOver();', '        ElrsLookOver();'),
    # the reviewer's faults that the test of 96d990e did not catch
    ('R8: after a find the halves of the ID are not forgotten (the door ended the link inside the save\'s wait)', E, '        ElrsLookOver();\n        ElrsLookForget(); // (NOT a second', '        ElrsLookOver();\n        ; // (NOT a second'),
    ('BOTH locks on a connected ELRS model gone (heard/connected, and none heard on this link)', E, '    return ElrsAmsMay() && !ElrsState.green && !LedWasGreen && !ModelMatched && !ModelMatchFailed && ElrsConnects == ElrsLookBase &&', '    return ElrsAmsMay() && !ModelMatched && !ModelMatchFailed &&'),
    ('R9: UsingDefaultPipeAddress left false after an answer that matched nothing', E, '    if (!ModelMatched)\n        UsingDefaultPipeAddress = true; // ("no model", as it stood)', '    ;'),
    ('R14: the look does not ask ElrsBuddyRadio (the radio left turned to the pupil)', E, '!ElrsBuddySet && !ElrsBuddyRadio && !BuddyRadioBusy', '!ElrsBuddySet && !BuddyRadioBusy'),
    ('R19: the look does not ask ReceiverUpdateBusy()', E, '!ReceiverUpdateQuiet && !ReceiverUpdateBusy() &&', '!ReceiverUpdateQuiet &&'),
    ('R27: the find keeps BoundFlag', E, '        ModelMatched = false;\n        BoundFlag = false;\n        UsingDefaultPipeAddress = true;\n        Connect_MMmsg = 0;', '        ModelMatched = false;\n        UsingDefaultPipeAddress = true;\n        Connect_MMmsg = 0;'),
]
# Guards that stand twice (the reviewer's R10, R11, R29, R30): each is said by another guard of the same line as the firmware stands, so no scene can tell
# them apart - they are kept as a second lock, and listed apart so that the count of mutants says only what a scene must catch.
TWICE = [
    ('the halves are forgotten even while an answer is being read (a caution: as the firmware stands, nothing behind the save in a find reads the ID again)', E, '    if (!ElrsLookNow) // (an answer being read', '    if (true) // (an answer being read'),
    ("the look does not ask 'is an ELRS model heard or connected?' (since the review's S2, 'none heard on this link' says it too: caught at 96d990e, a second lock now)", E, '    return ElrsAmsMay() && !ElrsState.green && !LedWasGreen && !ModelMatched', '    return ElrsAmsMay() && !ModelMatched'),
    ('R10: !LedWasGreen not asked', E, ' && !ElrsState.green && !LedWasGreen && !ModelMatched', ' && !ElrsState.green && !ModelMatched'),
    ('R11: !ModelMatched not asked', E, ' && !LedWasGreen && !ModelMatched && !ModelMatchFailed', ' && !LedWasGreen && !ModelMatchFailed'),
    ('R29: ElrsAmsMay does not ask the pupil', E, ' && CurrentView == FRONTVIEW && CurrentMode == NORMAL && !BuddyPupilOnWireless;', ' && CurrentView == FRONTVIEW && CurrentMode == NORMAL;'),
    ('R30: ElrsAmsMay does not ask ModelNumber == ElrsLinkModel', E, 'return AutoModelSelect && ElrsOn && ElrsModel && ModelNumber == ElrsLinkModel && !ElrsMayFly()', 'return AutoModelSelect && ElrsOn && ElrsModel && !ElrsMayFly()'),
]
def mutants(d, which=None, must=True):
    caught = 0
    for n, (name, f, a, b) in enumerate(MUTANTS if which is None else which):
        if which is not None: n += 100
        mt = os.path.join(d, 'm%d' % n, 'TransmitterCode'); os.makedirs(os.path.join(mt, 'include')); os.makedirs(os.path.join(mt, 'src'))
        for g in ('include/1Definitions.h', 'include/ElrsCrsf.h', 'include/transceiver.h', 'src/main.cpp', 'include/ModelMatch.h', 'include/Motor_sign.h', 'include/Utilities.h', 'include/Nextion.h'): shutil.copy(os.path.join(TC, g), os.path.join(mt, g))
        s = read(mt, f)
        if s.count(a) != 1: check(False, 'MUTANT %d (%s): its place is not there once (%d)' % (n + 1, name, s.count(a))); continue
        open(os.path.join(mt, f), 'w', encoding='utf-8').write(s.replace(a, b))
        exe, err, p = build(mt, os.path.join(d, 'mut%d' % n), d)
        if not exe: check(False, 'MUTANT %d (%s): does not compile: %s' % (n + 1, name, err[-300:])); continue
        bad = [t for ok, t in scenes(exe, say=False) if not ok] + p['held']
        if bad: caught += 1
        if not must: print('     (a guard that stands twice) %s: %s' % (name, ('caught by %d scene(s), the first: %s' % (len(bad), bad[0][:110])) if bad else 'no scene tells it apart')); continue
        check(bool(bad), 'MUTANT %d, %s: %s' % (n + 1, name, ('CAUGHT by %d scene(s), the first: %s' % (len(bad), bad[0][:110])) if bad else 'NOT CAUGHT'))
    return caught
def main():
    with tempfile.TemporaryDirectory() as d:
        exe, err, p = build(TC, os.path.join(d, 'new'), d)
        if not exe: print(err); print('test_ldrclook: DID NOT COMPILE'); return 1
        if '--book' in sys.argv:
            a = sys.argv[sys.argv.index('--book') + 1:]; r, v, b, t = play(exe, *a)
            for k in sorted(r): print('%-28s %g' % (k, r[k]))
            for l in v: print('VIOLATION', l)
            for l in b: print(l)
            return 0
        check(p['has'], 'the firmware has the look (ElrsLookPoll)')
        check(not p['held'], "what sim.cpp makes up of the driver is as the firmware has it (ElrsEnd, ElrsBegin, ElrsConnected, the wait's condition; the look called from ElrsAmsPoll alone, in the main loop's chores, never from a wait)" + (': ' + '; '.join(p['held']) if p['held'] else ''))
        scenes(exe)
        if os.environ.get('LDRCLOOK_TC'): print('test_ldrclook (a copy: %s): %d checks, %d failures' % (TC, len(lines), fails)); return 1 if fails else 0
        # AS IT WAS
        old, err, po = build(old_tree(d), os.path.join(d, 'old'), d)
        if not old: print(err); check(False, 'the firmware before the look (%s) builds in the same stand-ins' % WAS)
        else:
            check(not po['has'] and not po['held'], 'the firmware before the look (%s) builds in the same stand-ins, and has no look' % WAS)
            for sc, word in (('ldrc-session', "AN LDRC MEMORY'S SESSION (connect, a flight, a fade of 1 s and one of 5 s, landing, the model off, an unknown receiver and its question, the ELRS memory chosen by hand)"),
                             ('elrs-session', "AN ELRS MEMORY'S SESSION WITH ITS MODEL CONNECTED from the link's first pass (an LDRC model switched on beside it, a flight, landing, an LDRC memory chosen by hand and flown, the ELRS memory again)")):
                (rn, vn, bn, tn), (ro, vo, bo, to) = play(exe, sc), play(old, sc)
                nl = lambda r: {k: x for k, x in r.items() if not k.startswith('look')}   # (the look's own counts: it runs once the ELRS memory is chosen by hand at the session's end)
                same = tn == to and bn == bo and nl(rn) == nl(ro) and (sc != 'elrs-session' or rn['lookWrites'] == 0)
                first = next((i for i, (x, y) in enumerate(zip(tn, to)) if x != y), min(len(tn), len(to)))
                check(same and len(tn) > 1000, "AS IT WAS, LINE FOR LINE - %s: %d lines of trace (every packet of LDRC's radio with its pipe, channel and who took it; the lights, the sounds, the log, the card), the book (%d lines) and every figure THE SAME with and without the look%s"
                      % (word, len(tn), len(bn), '' if same else ' - FIRST DIFFERENCE at line %d: %r | %r' % (first, tn[first:first + 1], to[first:first + 1])))
            diff = []
            for base in (0, 500000):
                for sd in range(1, 121):
                    (rn, vn, bn, tn), (ro, vo, bo, to) = play(exe, 'r-same', base + sd), play(old, 'r-same', base + sd)
                    nl = lambda r: {k: x for k, x in r.items() if not k.startswith('look')}
                    if tn != to or bn != bo or nl(rn) != nl(ro) or vn != vo or (base and rn['lookWrites']) or len(tn) < 10: diff.append(base + sd)
            check(not diff, "AS IT WAS, LINE FOR LINE, IN RANDOM ORDER AND TIMING (the reviewer's: 120 plays under LDRC memories - models on and off, fades, the switches, memories by hand; 120 under the ELRS memory with its model linked from the first pass): every trace, book and figure THE SAME with and without the look" + (' - BUT NOT plays ' + ', '.join(map(str, diff[:12])) if diff else ''))
            (r1, v1, _, _), (r2, v2, _, _), (r3, v3, _, _) = play(old, 'hand-settle'), play(old, 'two-today'), play(old, 'r-hand2')
            check(v1 and v2 and v3 and todays(v1) and todays(v2) and todays(v3) and any('CONNECTED under' in l for l in v1) and r2['A.wrong'] > 0 and r3['A.wrong'] > 0 and play(exe, 'r-hand2')[0]['A.wrong'] == r3['A.wrong'],
                  "TODAY'S OWN, shown on the firmware BEFORE the look (what the random plays and two scenes above let pass): an LDRC model connected and a memory set to ELRS chosen by hand - LDRC goes on from that memory until the door acts (100 ms on the ground; as long as it may fly: %d frames, the same count with the look); two of the pilot's LDRC models on at once - the second takes the first's channels (%d frames)" % (r3['A.wrong'], r2['A.wrong']))
            (rn, vn, bn, tn), (ro, vo, bo, to) = play(exe, 'elrs-session-late'), play(old, 'elrs-session-late')
            ev = lambda t: [l for l in t if not l.startswith('radio write')]
            near = abs(rn['moduleTaken'] - ro['moduleTaken']) <= 0.01 * ro['moduleTaken'] and rn['moduleWrong'] == ro['moduleWrong'] == 0 and abs(rn['A.frames'] - ro['A.frames']) <= 0.02 * ro['A.frames'] and rn['A.wrong'] == ro['A.wrong'] == 0
            check(ev(tn) == ev(to) and near and rn['lookWrites'] > 300 and ro['lookWrites'] == 0 and not vn and rn['A.emptiesUnderElrs'] == 0,
                  "AS IT WAS, EVENT FOR EVENT - the ELRS model switched on 10 s after the transmitter (the look ran meanwhile: %d packets, nobody there): the same events in the same order with and without the look (%d: lights, sounds, log, card, the door), the ELRS receiver took %d / %d frames (the look's packets take 1.9 ms each of the loop's time before the model is there: the count differs by that), the LDRC model flown afterwards under its own memory %d / %d frames"
                  % (rn['lookWrites'], len(ev(tn)), rn['moduleTaken'], ro['moduleTaken'], rn['A.frames'], ro['A.frames']))
        if '--no-mutants' not in sys.argv:
            c = mutants(d); check(c == len(MUTANTS), 'MUTANTS: %d of %d caught' % (c, len(MUTANTS)))
            c = mutants(d, TWICE, False); print('     guards that stand twice: %d of %d told apart by a scene' % (c, len(TWICE)))
    print('test_ldrclook: %d checks, %d failures' % (len(lines), fails))
    print('ALL PASS' if not fails else 'FAILED')
    return 1 if fails else 0
if __name__ == '__main__': sys.exit(main())
