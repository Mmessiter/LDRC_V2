#!/usr/bin/env python3
"""Page 56 (16 Dec 2026): Shift once, Shift twice, every character. python3 shift_check.py <renderer>, through the screen's own code."""
import os, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); R = sys.argv[1]
n = bad = 0
def play(keys, before=()):
    d = tempfile.mkdtemp(); f = os.path.join(d, 's.txt')
    L = ['page RXOptionsView', 'Note.txt=""', *before, '@finger Note']
    for k in keys.split(): L += ['@timer tm1'] * 7 if k == 'wait' else ['@timer tm1'] if k == 'tick' else [k.replace('_', ' ')] if k[0] == '@' else ['@finger ' + k]
    L += ['@say input.txt', '@say b220.txt', '@say b220.bco', '@say b20.txt']; open(f, 'w').write('\n'.join(L) + '\n')
    r = subprocess.run([R, os.path.join(ROOT, 'sd'), f, d + '/'], capture_output=True, text=True)
    assert r.returncode == 0 and 'not understood' not in r.stderr, r.stderr
    return [l.split(' = ', 1)[1].strip('"') for l in r.stdout.split('\n') if ' = ' in l]
def check(what, keys, text, face, lit, a):
    global n, bad; n += 1
    got = play(keys); want = [text, face, lit, a]
    ok = got[0] == text and got[1] == face and (got[2] == '21330') == lit and got[3] == a
    if not ok: bad += 1; print('   FAIL:', what, got, want)
check('small to begin with', 'b20', 'a', 'Shift', False, 'a')
check('one tap: one capital', 'b220 b20 b20', 'Aa', 'Shift', False, 'a')
check('one tap, waiting', 'b220', '', 'Shift', True, 'A')
check('one tap, a pause, a letter: still one capital', 'b220 wait b20 b21', 'As', 'Shift', False, 'a')
check('two quick taps: locked', 'b220 tick tick b220 b20 b21 b242 b40', 'AS Z', 'CAPS', True, 'A')
check('locked, a tap: small', 'b220 b220 b20 b220 b20', 'Aa', 'Shift', False, 'a')
check('two slow taps: small', 'b220 wait b220 b20', 'a', 'Shift', False, 'a')
check('three quick taps: small', 'b220 b220 b220 b20', 'a', 'Shift', False, 'a')
check('a tap, a letter, a tap: one more capital, not a lock', 'b220 b20 b220 b20 b20', 'AAa', 'Shift', False, 'a')
check('a space or a mark does not use the capital up', 'b220 b242 b232 b20 b20', " 'Aa", 'Shift', False, 'a')
check('a digit does not use it up', 'b220 b240 b1 b240 b20 b20', '1Aa', 'Shift', False, 'a')
check('the lock lasts over the numbers', 'b220 b220 b240 b1 b240 b20', '1A', 'CAPS', True, 'A')
check('numbers', 'b240 b0 b20 b40', '0/(', '#+=', False, '/')
check('rare ones, and back', 'b240 b220 b20 b23 b220 b20 b240 b20', '[}/a', 'Shift', False, 'a')
check('opened again: no capital waiting', 'b220 b251 @finger_Note b20', 'a', 'Shift', False, 'a')
check('opened again: the lock stays', 'b220 b220 b251 @finger_Note b20', 'A', 'CAPS', True, 'A')
import string
low = ' '.join('b%d' % i for i in [*range(10), *range(20, 29), *range(40, 47)]); fx = ' b230 b231 b232 b244 b241 b243 '
t = play(low + ' b220 b220 ' + low + ' b240 ' + low + fx + 'b220 ' + ' '.join('b%d' % i for i in range(20, 28)))[0]
n += 1; miss = set(string.printable[:94]) - set(t) - set('"\\')
if miss: bad += 1; print('   FAIL: no key for', sorted(miss))
# ---- keys that repeat while held (hmi/keyboard_repeat.py)
def hold(key, x, y, steps, start='abcdefghij', then=(), box='Note', away=None, blind=False):
    L = ['page RXOptionsView', '%s.txt="%s"' % (box, start), '@finger ' + box, '@press ' + key]
    for i in range(steps):
        if not (blind and i >= 8): L.append('@touch %d %d' % (away if away and i >= 8 else (x, y)))
        L.append('@timer tm2')
    L += list(then) + ['@say input.txt']; d = tempfile.mkdtemp(); f = os.path.join(d, 's.txt'); open(f, 'w').write('\n'.join(L) + '\n')
    r = subprocess.run([R, os.path.join(ROOT, 'sd'), f, d + '/'], capture_output=True, text=True); assert r.returncode == 0 and 'not understood' not in r.stderr, r.stderr
    return r.stdout.split('input.txt = ', 1)[1].split('\n')[0].strip('"')
def same(what, got, want):
    global n, bad; n += 1
    if got != want: bad += 1; print('   FAIL:', what, repr(got), 'wanted', repr(want))
up = lambda k: ['@lift ' + k]
for bx, st in (('Note', 'abcdefghij'), ('t10', '0123456789')):
    same('a tap on Delete: one', hold('b200', 700 if bx == 'Note' else 500, 90 if bx == 'Note' else 130, 3, st, up('b200'), bx), st[:-1])
    same('Delete held: three gone, none more at the lift', hold('b200', 700 if bx == 'Note' else 500, 90 if bx == 'Note' else 130, 8, st, up('b200'), bx), st[:-3])
    same('Delete held long: empty, no harm', hold('b200', 700 if bx == 'Note' else 500, 90 if bx == 'Note' else 130, 40, st, up('b200'), bx), '')
same('after a repeat, a tap is a tap again', hold('b200', 700, 90, 8, then=up('b200') + ['@finger b200']), 'abcdef')
same('the finger slides off: it stops', hold('b200', 700, 90, 30, away=(300, 300), then=up('b200')), 'abcdefg')
same('the finger is gone and no lift was told: it stops', hold('b200', 700, 90, 30, blind=True), 'abcdefg')
same('closed and opened with a key still down: nothing runs', hold('b200', 700, 90, 8, then=['@finger b251', '@finger Note'] + ['@touch 700 90', '@timer tm2'] * 12), 'abcdefghij')
same('Space held', hold('b242', 450, 430, 8, then=up('b242')), 'abcdefghij   ')
same('- held', hold('b241', 300, 430, 8, then=up('b241')), 'abcdefghij---')
same('. held', hold('b231', 680, 340, 8, then=up('b231')), 'abcdefghij...')
same('a full box takes no more', len(hold('b241', 300, 430, 20, start='x' * 158, then=up('b241'))), 160)
print('shift_check: %d checks, %d failures' % (n, bad)); sys.exit(1 if bad else 0)
