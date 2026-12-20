#!/usr/bin/env python3
"""TWO TRANSMITTERS AND THE AIR BETWEEN THEM: the wireless buddy (17 Dec 2026). python3 dev/test_buddypair/test_buddypair.py
  The master and the pupil are each the firmware's own routines, word for word (BuddyWireless.h whole; what it stands on in transceiver.h, Switches.h, main.cpp, MenuOptions.h,
  Utilities.h; the door of ElrsCrsf.h's ElrsLink and the driver's buddy routines), around a made-up radio (pair.cpp).
  1. BUDDY BOXING WHERE EVERYTHING IS OVER LDRC IS EXACTLY AS IT WAS IN B219 (Malcolm, 17 Dec 2026): the same scenes with this tree's transmitters, with B219's (the folder b219
     here: its routines as they stood at commit 656d5a0) and with one of each - every radio setting, packet, acknowledgement, sound, screen text, model read and saved, in order,
     byte for byte. A LINE THAT DIFFERS STOPS THE GATE. Changed on purpose one day? Then that is said here, and b219 is made afresh: --pin FIRMWARE_FOLDER.
  2. WHICH MEMORY THE PUPIL TAKES: the master's ELRS model (its id sent marked) and its LDRC one, with every mix of memories in the pupil.
  BUDDYPAIR_TC: another copy of the firmware is tested (a break-it)."""
import os, re, sys, shutil, subprocess, tempfile, itertools
HERE = os.path.dirname(os.path.abspath(__file__)); TC = os.environ.get('BUDDYPAIR_TC') or os.path.join(HERE, '..', '..', 'TransmitterCode'); PIN = os.path.join(HERE, 'b219')
LIFT = {'include/transceiver.h': ['FLASHMEM void ConfigureRadio()', 'FASTRUN uint8_t EncodeTheChangedChannels()', 'FASTRUN void SendData()', 'FASTRUN void Compress(', 'void Decompress(', 'void FlushFifos()', 'void TryToConnect()', 'FASTRUN void TryOtherPipe()', 'void TryToReconnect()', 'void SetThePipe(uint64_t WhichPipe)', 'FASTRUN void HopToNextChannel()'],
        'src/main.cpp': ['void ClearMostParameters()', 'void BlueLedOn()', 'FASTRUN void GetNewChannelValues()', 'void WarnUserIfBuddyBoxIsOn()', 'void RationaliseBuddy()', 'void FixMotorChannel()', 'void FixArmingChannel()', 'FASTRUN void loop()'],
        'include/Switches.h': ['uint8_t GetSwitchPosition(uint8_t ThisSwitchNumber)', 'void ReadBuddySwitch()', 'FASTRUN void ReadFrontSwitches()'], 'include/MenuOptions.h': ['void EndBuddyView()'], 'include/Utilities.h': ['void DelayWithDog(uint32_t HowLong)', 'void swap(uint8_t *a, uint8_t *b)']}
DRV = ['static bool ElrsSafetyFlies()', 'static bool ElrsMayFly()', 'static bool ElrsLdrcFlies()', 'FASTRUN bool ElrsLink()']
DRV_NEW = ['FLASHMEM bool ElrsBuddyFresh()', 'FLASHMEM static void ElrsBuddyTakeBack()', 'FLASHMEM static void ElrsBuddySay(uint32_t now)', 'FLASHMEM __attribute__((noinline)) static void ElrsBuddyAsk(uint32_t now)']
DEFS = ['include/1Definitions.h', 'include/BuddyWireless.h', 'include/ElrsCrsf.h']   # (their #defines, structures and one-line rules are taken by name)
def read(root, f): return open(os.path.join(root, f), encoding='utf-8').read()
def lift(text, head, must=True):
    lines = text.split('\n')
    for a, l in enumerate(lines):
        if l.startswith(head) and not l.split('//')[0].rstrip().endswith(';'):
            if '{' in l and l.rstrip().split('//')[0].rstrip().endswith('}'): return l + '\n'
            for b in range(a + 1, len(lines)):
                if lines[b] == '}' or lines[b].startswith('} //'): return '\n'.join(lines[a:b + 1]) + '\n'
    if must: raise SystemExit('cannot lift ' + head)
    return ''
def pick(root):
    """what of a firmware the pair stands on, file by file (and what --pin keeps)"""
    out = {}
    for f, heads in LIFT.items(): out[f] = '\n'.join(lift(read(root, f), h) for h in heads)
    d, e, b = read(root, DEFS[0]), read(root, DEFS[2]), read(root, DEFS[1])
    names = ['PACEMAKER', 'PACEMAKER_BUDDY', 'BUDDYMSG', 'MASTERMSG', 'NUDGE_MSG', 'BUDDY_OFF', 'BUDDY_NUDGE', 'BUDDY_ON', 'MINMICROS', 'MAXMICROS', 'HALFMICROSRANGE', 'QUIETCHANNEL', 'STOPLISTENINGDELAY', 'SELECTTARGETDELAY', 'FASTDATARATE', 'DATARATE', 'EXTRABUDDIES', 'MMFOUND', 'NOTFOUND',
             'CHANNELSUSED', 'COMPRESSEDWORDS', 'MAXMODELNUMBER', 'NORMAL', 'CALIBRATELIMITS', 'CENTRESTICKS', 'SCANWAVEBAND', 'SENDNOTHING', 'PONGMODE', 'LISTENMODE', 'SAVE_RF_SETTINGS', 'RESTORE_RF_SETTINGS', 'BUDDYPUPILON', 'BUDDYMASTERON', 'WHAHWHAHMSG', 'FRONTVIEW', 'BUDDYVIEW', 'REDLED', 'GREENLED', 'BLUELED']
    df = [l for l in d.split('\n') if re.match(r'#define (' + '|'.join(names) + r')\s', l)]
    missing = [n for n in names if not any(re.match(r'#define ' + n + r'\s', l) for l in df)]
    if missing: raise SystemExit('1Definitions.h: no #define ' + ', '.join(missing))
    out['defines.h'] = '\n'.join(df) + '\n'
    def block(t, a, z): i = t.index(a); return t[i:t.index(z, i) + len(z)] + '\n'
    out['types.h'] = block(d, 'struct spd ', '};') + block(d, 'struct CD\n', '};') + block(d, 'struct CD_buddy', '};') + block(d, 'namespace FHSS_data', '} // namespace FHSS_data') + '\n'.join(l for l in d.split('\n') if re.match(r'(bool BuddyRadioBusy|struct BuddyRadioHeld)\b', l)) + '\n'
    out['include/BuddyWireless.h'] = b[b.index('#define LOSTCONTACTTHRESHOLD'):b.rindex('#endif')]
    rules = [l for l in e.split('\n') if re.match(r'(constexpr uint\w+ (MODEL_SETTLE_MS|GROUND_STOOD_MS|LDRC_GIVEN_UP_MS|BUDDY_\w+|TURNS_\w+) =|inline \w+ (groundStood|linkMayChange|buddy\w+)\(.*\}\s*(//.*)?$)', l)]
    out['rules.h'] = 'namespace ElrsCrsf {\n' + '\n'.join(rules) + '\n' + lift(e, 'inline bool ldrcHolds(') + '}\n'
    out['vars.h'] = '\n'.join(l for l in e.split('\n') if re.match(r'(static bool ElrsOn = |static bool Elrs(AirSeen|GroundSeen|LdrcHeld|SetupDone|Buddy\w+) = |static uint32_t Elrs(GroundMs|LdrcSeenMs|Buddy\w+) = |static uint16_t ElrsBuddy\w+ = )', l)) + '\ninline void ElrsPupilTitle() {} \n' + ('static volatile uint32_t ElrsTickUs = 0; static struct { uint32_t intervalUs = 0; } ElrsPacer;   // (19 Dec 2026, taking turns: the pair has no module and no timer - an interval of 0, no turns)\n' if 'ElrsTickUs' in e else '')
    one = [l for l in e.split('\n') if re.match(r'(static inline bool ElrsWants\(\)|bool ElrsCarries\(\)|bool ElrsFlies\(\)|FLASHMEM (uint64_t ElrsBuddyMark|bool ElrsBuddyIsMarked|uint64_t ElrsBuddyBare|void ElrsBuddyGot|bool ElrsMayBePupil)\()', l)]
    link = lift(e, DRV[-1]); k = link.index('\n    if (!ElrsOn)\n'); k = link.index('\n    }\n', k) + len('\n    }\n')
    m = re.search(r'\n        if \(BuddyMasterOnWireless\)\n        \{.*?\n        \}\n', link, re.S)
    ask = 'if (BuddyMasterOnWireless || ElrsBuddySet) ElrsBuddyAsk(now);' if 'ElrsBuddyAsk(now);' in link else ''
    i = link.index('\n{\n') + 3; link, k = link[:i] + '    if (ME) tr("ElrsLink");   // (the pair: does a pupil come here?)\n' + link[i:], k
    k = link.index('\n    if (!ElrsOn)\n'); k = link.index('\n    }\n', k) + len('\n    }\n')
    link = link[:k] + '    // (the pair: the copy, with nothing of the module\'s in it)\n    if (NewCompressNeeded && (CurrentMode == NORMAL || CurrentMode == SAVE_RF_SETTINGS || CurrentMode == RESTORE_RF_SETTINGS))\n    {\n' + (m.group(0) if m else '') + '        FixMotorChannel(); FixArmingChannel(); tr("COPY to the module %d %d %d", SendBuffer[0], SendBuffer[1], SendBuffer[2]); NewCompressNeeded = false; ElrsCopyMs = now;\n        ' + ask + '\n    }\n    return true;\n}\n'
    drv = [o for o in one if 'ElrsWants()' in o.split('{')[0]] + [lift(e, h) for h in DRV[:-1]] + [o for o in one if 'ElrsWants()' not in o.split('{')[0]] + [lift(e, h, False) for h in DRV_NEW] + [link]
    end = '    ElrsBuddySet = false; ElrsBuddyHeardMs = 0; if (ElrsBuddyRadio) { ElrsBuddyRadio = false; if (!BuddyPupilOnWireless) ConfigureRadio(); }\n' if ask else ''
    out['driver.h'] = '\n'.join(drv) + 'static void ElrsEnd() { tr("ELRS END: pin 10 low"); ElrsOn = false; H->pin10(ME, false);\n' + end + '}\nstatic void ElrsOnSet(bool v) { ElrsOn = v; } static bool ElrsIsOn() { return ElrsOn; } static void ElrsSetupIsOver() { ElrsSetupDone = true; }\n'
    return out
def pinned(): return {f.replace('__', '/'): open(os.path.join(PIN, f), encoding='utf-8').read() for f in sorted(os.listdir(PIN)) if not f.startswith('.')}
def protos(text):
    out = []
    for l in text.split('\n'):
        m = re.match(r'((?:FASTRUN |FLASHMEM |__attribute__\(\(noinline\)\) |static |inline )*)((?:void|bool|uint8_t|uint64_t|uint32_t)) (\w+)\(([^(){;]*)\)', l)
        if m and 'namespace' not in l: out.append(('static ' if 'static' in m.group(1) else '') + m.group(2) + ' ' + m.group(3) + '(' + m.group(4) + ');')
    return '\n'.join(out) + '\n'
def build(parts, out, d, extra=()):
    body = [parts['include/BuddyWireless.h'], parts['driver.h']] + [parts[f] for f in LIFT]
    t = open(os.path.join(HERE, 'tx.cpp'), encoding='utf-8').read()
    t = t.replace('@DEFINES@', parts['defines.h']).replace('@TYPES@', parts['types.h'] + parts['rules.h']).replace('@PROTOS@', parts['vars.h'] + 'static void ElrsOnSet(bool v); static bool ElrsIsOn(); static void ElrsSetupIsOver(); static void CheckGap(); static uint32_t GetValue(char *n); static void ElrsEnd(); static void ElrsBegin();\n' + protos('\n'.join(body))).replace('@ROUTINES@', '\n'.join(body))
    c = os.path.join(d, os.path.basename(out) + '.cpp'); open(c, 'w', encoding='utf-8').write(t)
    r = subprocess.run(['clang++', '-std=c++17', '-O1', '-w', '-DELRS_TEST', '-I', HERE, '-dynamiclib', '-fvisibility=hidden', '-o', out, c], capture_output=True, text=True)
    if r.returncode: sys.exit('FAILED to compile a transmitter:\n' + r.stderr[:3500])
def main():
    if len(sys.argv) > 2 and sys.argv[1] == '--pin':
        os.makedirs(PIN, exist_ok=True)
        for f, t in pick(sys.argv[2]).items(): open(os.path.join(PIN, f.replace('/', '__')), 'w', encoding='utf-8').write(t)
        print('pinned'); return 0
    fails = 0; keepdir = os.environ.get('BUDDYPAIR_KEEP'); d = keepdir or tempfile.mkdtemp()
    if keepdir: os.makedirs(d, exist_ok=True)
    try:
        for v, p in (('new', pick(TC)), ('old', pinned())):
            for who in 'MP': build(p, os.path.join(d, v + who + '.dylib'), d)
        r = subprocess.run(['clang++', '-std=c++17', '-O1', '-w', '-fsanitize=address,undefined', '-I', HERE, '-o', os.path.join(d, 'pair'), os.path.join(HERE, 'pair.cpp')], capture_output=True, text=True)
        if r.returncode: sys.exit('FAILED to compile the pair:\n' + r.stderr[:3000])
        def play(m, p, *words):
            r = subprocess.run([os.path.join(d, 'pair'), os.path.join(d, m + 'M.dylib'), os.path.join(d, p + 'P.dylib')] + [str(w) for w in words], capture_output=True, text=True)
            if r.returncode: sys.exit('FAILED: the pair stopped (%s/%s %s): rc %d\n%s' % (m, p, words, r.returncode, (r.stderr or r.stdout)[-1500:]))
            return r.stdout
        # ---- 1. LDRC alone: as B219, line for line
        SCENES = [('switch', 'the buddy switch off, on, nudge, each "buddy has all switches", the motor switches, the banks'), ('lost', 'the pupil lost and back, 60 ms to 9 s, and a burst'), ('masterlost', 'the master lost and back'), ('modellost', 'the model lost and back, given up as the pupil flies'),
                  ('models', 'the master\'s model changed: a matching id, no match, no id; the automatic choice off'), ('waits', 'waits of the master\'s and of the pupil\'s'), ('page', 'the Buddy page: pupil off and on, master off and on; the start\'s warning'), ('params', 'the pupil\'s parameter queue not empty: answers of two bytes'), ('storm', 'a storm of all of it')]
        total = 0
        for board, what in ((2, 'an LDRC memory'), (3, 'an ELRS memory at switch-on'), (13, 'an ELRS memory kept (its automatic choice off)')):
            for sc, words in SCENES:
                bad = []; n = 0; own = [0, 0]
                # AN ELRS MEMORY KEPT in the pupil (13): B219's pupil began its OWN ELRS link from inside its own waits (counted here), so there THIS firmware is asked for more: to be, with
                # the ELRS memory, what B219's pupil is with an LDRC one (11) - but for the memory's name and number. (The Buddy page is left out there: a transmitter that stops being a
                # pupil with an ELRS memory is an ELRS model's, and its page's rules are dev/test_elrs's)
                if board == 13 and sc == 'page': continue
                def air(text, kind):
                    ls = text.split('\n')
                    if board != 13: return ls
                    own[kind] += sum(' P ELRS BEGIN' in l for l in ls); return [l for l in ls if not re.search(r' P (ElrsLink$|read model|modelname|SAVE ALL|-- ModelNumber)', l) and not l.startswith('END ')]
                for share, keep in ((1, 0), (0.2, 0), (0, 0), (0, 1)):   # (the pupil's channels on every answer, on a fifth, on none, and a radio library that keeps them for the next)
                    base = air(play('old', 'old', sc, board, share, keep), 0); n += len(base); total += len(base)
                    if not any(' M radio write' in l for l in base) or not any(' P radio ack' in l for l in base): bad.append('the scene says nothing (no packet, no acknowledgement)')
                    ldrc = air(play('old', 'old', sc, 11, share, keep), 1) if board == 13 else base
                    for m, p in (('new', 'new'), ('new', 'old'), ('old', 'new')):
                        want = ldrc if p == 'new' else base
                        got = air(play(m, p, sc, board, share, keep), 1 if p == 'new' else 0)
                        if got != want:
                            k = next((i for i, (a, b) in enumerate(itertools.zip_longest(got, want)) if a != b)); bad.append('master %s, pupil %s, channels on %g of the answers: line %d: B219 "%s" - now "%s"' % (m, p, share, k, want[k][:150] if k < len(want) else '-', got[k][:150] if k < len(got) else '-'))
                if bad: fails += 1; print('FAIL (LDRC alone) the pupil with %s in the board - %s: NOT AS B219 (%d of 12 comparisons):\n     ' % (what, words, len(bad)) + '\n     '.join(bad[:4]))
                else: print('PASS (LDRC alone) the pupil with %s in the board - %s: line for line as B219%s, new with new, new with B219, B219 with new (%d lines, 12 comparisons)%s' % (what, words, '' if board != 13 else '\'s with an LDRC memory', n, '' if board != 13 else '; its own ELRS link begun %d times on B219\'s pupil (8 plays), %d on this one\'s' % (own[0], own[1])))
                if own[1]: fails += 1; print('FAIL a pupil of this firmware began its own ELRS link')
        print('     (%d lines of B219\'s compared three times each)' % total)
        fails += untick(play)
        fails += match(play)
    finally:
        if not keepdir: shutil.rmtree(d, ignore_errors=True)
    print('ALL PASS' if not fails else 'FAILED (%d)' % fails); return 1 if fails else 0
def untick(play):
    """1b. THE ONE DIFFERENCE FROM B219, allowed by Malcolm (17 Dec 2026, MenuOptions.h EndBuddyView): MASTER UNTICKED WITH THE BUDDY SWITCH HELD at Buddy or Nudge. B219: the switch's word
       stood for good, and the throttle stick flew the motor with the motor switch off. Now: motor off in every packet. And nothing else is different: the same until the box is
       unticked; ticked again, the model has the same channels, the pupil hears the same words"""
    f = 0
    for sc, words in (('untick3', 'held at Buddy, ticked again with it still held'), ('untick2', 'held at Nudge, ticked again with it still held'), ('untick3r', 'held at Buddy, released, ticked again'), ('untick2r', 'held at Nudge, released, ticked again')):
        o = {v: play(v, 'new', sc, 2, 1, 0).split('\n') for v in ('old', 'new')}; w = []; live = {}
        cut = {v: {k: next(i for i, l in enumerate(o[v]) if l.endswith('== ' + k)) for k in ('UNTICKED', 'OFF AGAIN', 'TICKED')} for v in o}
        thr = lambda v, a, b: [int(l.split()[4]) for l in o[v][cut[v][a]:cut[v][b]] if ' HAS ' in l]
        page = next(i for i, l in enumerate(o['old']) if ' M -- set pageM' in l or ' M -- pageM = 0' in l)
        if o['old'][:page] != o['new'][:page]: w.append('different before the page was touched')
        for v in o:
            a = thr(v, 'UNTICKED', 'OFF AGAIN'); b = thr(v, 'OFF AGAIN', 'TICKED'); off = int(next(l for l in o[v][cut[v]['UNTICKED']:] if 'lever2 = 3' in l).split()[0]); t0 = int(o[v][cut[v]['UNTICKED']].split()[0])
            first = [int(l.split()[4]) for l in o[v] if ' HAS ' in l and t0 < int(l.split()[0]) < off]; live[v] = (sum(x != 1000 for x in first), len(first), sum(x != 1000 for x in b), len(b), sum(x != 1000 for x in a))
        if live['new'][0] or live['new'][2] or live['new'][1] < 200 or live['new'][3] < 100: w.append('now: the motor is NOT off in %d of %d and %d of %d packets' % live['new'][:4])
        if live['new'][4] < 50: w.append('the motor switch on: no live throttle (%d) - the scene shows nothing' % live['new'][4])
        if not live['old'][0]: w.append('B219 shows no fault here (%s): the scene does not see it' % (live['old'],))
        # ticked again: what the model has, millisecond by millisecond, and everything said (not the radio's own lines: which channel goes in which packet follows from what went before)
        def after(v):
            has, at, out, t1 = None, {}, [], int(o[v][cut[v]['TICKED']].split()[0])
            for l in o[v][cut[v]['TICKED']:]:
                q = l.split()
                if len(q) > 2 and q[1] == 'HAS': at[int(q[0]) - t1] = q[2 + 2]
                elif len(q) > 2 and q[1] in 'MP' and q[2] != 'radio' and q[2] != 'us': out.append(l)
            return at, out
        (ha, sa), (hb, sb) = after('old'), after('new')
        if sa != sb: k = next((i for i, (x, y) in enumerate(itertools.zip_longest(sa, sb)) if x != y)); w.append('ticked again: said differently: B219 %r, now %r' % (sa[k:k + 1], sb[k:k + 1]))
        offs = [x for v in (ha, hb) for x in v.values()]
        if not ha or not hb: w.append('ticked again: the model hears nothing')
        mode = lambda h: [h.get(t_) not in (None, '1000') for t_ in sorted(set(ha) & set(hb))]
        if mode(ha) != mode(hb): w.append('ticked again: the throttle is not as with B219')
        if w: f += 1
        print('%s (LDRC, the one difference) Master unticked, the buddy switch %s: the motor switch off, the stick up: B219 flew it live in %d of %d packets - now %d of %d (and %d of %d once the motor switch has been on and off); ticked again: as B219%s' % ('FAIL' if w else 'PASS', words, live['old'][0], live['old'][1], live['new'][0], live['new'][1], live['new'][2], live['new'][3], ''.join('\n     ' + x for x in w)))
    return f
def match(play):
    """2. the marked id, by runs: (master ELRS?, its id, the pupil's id of the same heli, which memories the pupil holds, the one in its board) -> the memory it ends on"""
    A, D, f = 'a1a2a3a4a5', 'd000a1a2a3a4a5a6'[:4] + '00a1a2a3a4a5', 0
    D = '%x' % (0xD0 << 56 | 0xa1a2a3a4a5)
    L, E = 3, 4; CASES = []
    for hold in (0, 1, 2, 3):
        for board in (1, 2, 3, 4):
            if board == 3 and not hold & 1 or board == 4 and not hold & 2: continue
            for elrs in (0, 1):
                want = (E if hold & 2 else board) if elrs else (L if hold & 1 else board)
                CASES.append((elrs, A, A, hold, board, want, 'same id')); CASES.append((elrs, D, D, hold, board, want, 'same id, both dongle-paired'))
    rows = {}
    for who, pv in (('this firmware', 'new'), ('B219', 'old')):
        for c in CASES:
            elrs, mid, pid, hold, board, want, words = c
            if pv == 'old' and elrs: want = board   # (a pupil on B219 does not know the mark: it looks once, finds nothing, keeps its own memory)
            o = dict(x.split('=') for x in play('new', pv, 'match', board, 1, 0, elrs, mid, pid, hold).split('RESULT ')[1].split()); ok = int(o['pupil']) == want and o['savedUnused'] == '0' and o['laterReads'] == '0' and o['laterSaves'] == '0' and o['pin10'] == '0' and o['alive'] == '1' and int(o['reads']) <= 95 and int(o['answered']) > 1000
            rows.setdefault((who, elrs, words), []).append((ok, c, want, o))
    for (who, elrs, words), v in rows.items():
        bad = [x for x in v if not x[0]]; known = [x for x in bad if not elrs and x[1][4] == 4 and int(x[3]['pupil']) == 4]
        if len(bad) > len(known): f += 1
        print('%s (the match) the pupil on %s, the master\'s model %s, %s: %d mixes of memories: the right one in the board, looked for at most once, nothing "Not in use" loaded or saved, its pin 10 never high%s' % ('FAIL' if len(bad) > len(known) else 'PASS', who, 'ELRS' if elrs else 'LDRC', words, len(v), ''.join('\n     KNOWN, as B219: master %s, pupil holds %d, in its board %d: wanted %d: %s' % (x[1][1], x[1][3], x[1][4], x[2], x[3]) for x in bad[:6])))
    # ---- the edges: no id, no match, a dongle's mark on one side only. THE RULES for an ELRS master: the pupil keeps its own memory, nothing "Not in use" is loaded or saved, it looks
    #      at most once for each id. For an LDRC master: exactly what B219 does, faults and all (said below, not changed)
    def run(m, p, *w): return dict(x.split('=') for x in play(m, p, 'match', *w).split('RESULT ')[1].split())
    EDGE = [('0', '0', 3, 0, 'no id'), ('0', '0', 7, 0, 'no id, the pupil holds one with no id'), ('0', '0', 3, 1, 'no id, right after a model the pupil has not got'), ('0', A, 3, 1, 'no id, right after a model the pupil has not got; the pupil holds the heli with its id'),
            (A, A, 3, 2, 'one it has not got, then one it has in its board, then one with no id'),
            ('777', A, 3, 0, 'an id the pupil has not got'), (D, A, 3, 0, 'paired with a dongle (D0), the pupil\'s memories not'), (A, D, 3, 0, 'not paired, the pupil\'s memories are (D0)')]
    for elrs in (1, 0):
        for mid, pid, hold, before, words in EDGE:
            w = []; seen = []
            for board in (1, 2, 4) if before != 2 else (1, 3, 4):
                n = run('new', 'new', board, 1, 0, elrs, mid, pid, hold, before); o = run('new', 'old', board, 1, 0, elrs, mid, pid, hold, before); oo = run('old', 'old', board, 1, 0, elrs, mid, pid, hold, before)
                seen.append((board, int(n['pupil']), int(n['reads']), int(n['savedUnused'])))
                if n['pin10'] != '0' or n['laterReads'] != '0' or n['laterSaves'] != '0' or int(n['reads']) > 185: w.append('in its board %d: %s' % (board, n))
                if elrs and (n['savedUnused'] != '0' or o['savedUnused'] != '0' or before == 2 and int(n['pupil']) != 4): w.append('in its board %d: %s / a pupil on B219 %s' % (board, n, o))
                if elrs and before != 2 and (int(n['pupil']) != board or n['saves'] != '0'): w.append('in its board %d: not kept: %s' % (board, n))
                if elrs and before != 2 and (int(o['pupil']) != board or o['saves'] != '0' or o['laterReads'] != '0' or int(o['reads']) > 185): w.append('a pupil on B219, in its board %d: %s' % (board, o))
                if not elrs and not (n == o == oo): w.append('NOT AS B219: %s / %s' % (n, oo))
            unused = [x for x in seen if x[3]]
            if w: f += 1
            print('%s (the match, the edges) the master\'s %s model: %s: %s%s' % ('FAIL' if w else 'KNOWN (as B219)' if unused else 'PASS', 'ELRS' if elrs else 'LDRC', words,
                  'A MEMORY "NOT IN USE" LOADED AND SAVED by the pupil (in its board %s)' % ', '.join(str(x[0]) for x in unused) if unused else 'the pupil %s, looks at most once for an id' % ('ends on the one of that heli' if before == 2 else 'keeps its own memory') + (', a pupil on B219 too' if elrs else ' - as B219'), ''.join('\n     ' + x for x in w[:4])))
    return f
if __name__ == '__main__': sys.exit(main())
