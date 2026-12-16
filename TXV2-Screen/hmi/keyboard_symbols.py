#!/usr/bin/env python3
"""THE KEYBOARD'S MISSING CHARACTERS (Malcolm, 16 Dec 2026: "There are some special characters missing, notably the apostrophe '
... including the + ... perhaps when we hit caps lock and nums lock these special characters can change so that we include all").
Page 56 keybdA. Six marks never move, whatever layer shows:  ,  .  '  ?  -  +   ('  stands where ; was, - and + where < and > were).
"123": the ten digits and sixteen marks (the bottom letters z to m used to stay letters there, and ? was there twice).
On that layer the Shift key says "#+=" and changes the middle row to the eight rare ones; CAPS is remembered for the letters.
SHIFT, the same day ("One press capitalises only the next letter pressed. A double click sets caps lock."): capson 0 = small,
1 = the next letter only (the key says Shift, lit), 2 = locked (CAPS, lit). A second tap within about 0.6 s locks (dbl, counted
down by tm1: a timer's own start cannot be set, so it runs always); a later one, or one on CAPS, goes back to small letters.
Not on it, on purpose: " and the backslash - the main board cannot keep either in a text (it makes ' and / of them).
Run again at will."""
import json, os, re
HERE = os.path.dirname(os.path.abspath(__file__))
F = os.path.join(HERE, '..', 'sd', 'hmi', 'pages', '56.json')
raw = open(F, encoding='utf-8').read(); pg = json.loads(raw)
dump = lambda p: json.dumps(p, separators=(',', ':'), ensure_ascii=True)
assert pg['name'] == 'keybdA' and dump(pg) == raw.rstrip('\n'), 'not written the way this script writes it'
by = {c['n']: c for c in pg['comps']}
FIXED = {'b230': ',', 'b231': '.', 'b232': "'", 'b244': '?', 'b241': '-', 'b243': '+'}
TOP = ['b%d' % i for i in range(10)]; MID = ['b%d' % i for i in range(20, 29)]; LOW = ['b%d' % i for i in range(40, 47)]
DIGITS, MARKS, RARE, LOWMARKS = '0123456789', '/*=:;!&@#', '[]{}^~|`#', '()%$_<>'
for n, ch in FIXED.items(): by[n]['txt'] = ch
LIT = 21330   # the colour CAPS and 123 have always worn while on
for n in ('capson', 'moreon', 'dbl'):
    if n not in by:
        i = max(c['i'] for c in pg['comps']) + 1
        c = {'n': n, 'i': i, 't': 'variable', 'g': 'l', 'sta': 0, 'txt': '', 'val': 0, 'a': {'txt_maxl': 10}}
        pg['comps'].append(c); by[n] = c
if 'tm1' not in by:
    c = {'n': 'tm1', 'i': max(c['i'] for c in pg['comps']) + 1, 't': 'timer', 'g': 'l', 'a': {'tim': 100, 'en': 1}}
    pg['comps'].append(c); by['tm1'] = c
by['tm1']['ev'] = {'t': 'if(dbl.val>0)\n{\n  dbl.val--\n}'}
def keys(names, chars, pad): return ''.join('%s%s.txt="%s"\n' % (pad, n, c) for n, c in zip(names, chars))
by['refshow']['ev']['r' if 'r' in by['refshow']['ev'] else 'p'] = (
    'if(b240.txt=="abc") //numbers and marks\n{\n' + keys(TOP, DIGITS, '  ') + keys(LOW, LOWMARKS, '  ')
    + '  if(moreon.val==1)\n  {\n' + keys(MID, RARE, '    ') + '  }else\n  {\n' + keys(MID, MARKS, '    ') + '  }\n'
    + '}else\n{\n  if(capson.val==0)//lower\n  {\n' + keys(TOP + MID + LOW, 'qwertyuiopasdfghjklzxcvbnm', '    ')
    + '  }else //upper\n  {\n' + keys(TOP + MID + LOW, 'QWERTYUIOPASDFGHJKLZXCVBNM', '    ') + '  }\n}')
TAIL = 'click refshow,0\nprint "UKRULES"'
CAPSFACE = ('  if(capson.val==0)\n  {\n    b220.txt="Shift"\n    b220.bco=b0.bco\n  }\n  if(capson.val==1)\n  {\n    b220.txt="Shift"\n    b220.bco=%d\n  }\n'
            '  if(capson.val==2)\n  {\n    b220.txt="CAPS"\n    b220.bco=%d\n  }\n' % (LIT, LIT))
by['b240']['ev']['r'] = ('if(b240.txt=="123")\n{\n  b240.txt="abc"\n  b240.bco=%d\n  moreon.val=0\n  b220.txt="#+="\n  b220.bco=b0.bco\n}else\n{\n'
    '  b240.txt="123"\n  b240.bco=b0.bco\n' % LIT + CAPSFACE + '}\n' + TAIL)
by['b220']['ev']['r'] = ('if(b240.txt=="abc")\n{\n  if(moreon.val==0)\n  {\n    moreon.val=1\n    b220.bco=%d\n  }else\n  {\n    moreon.val=0\n    b220.bco=b0.bco\n  }\n}else\n{\n'
    '  if(capson.val==0)\n  {\n    capson.val=1\n    dbl.val=6\n  }else\n  {\n    if(capson.val==1)\n    {\n      if(dbl.val>0)\n      {\n        capson.val=2\n      }else\n      {\n        capson.val=0\n      }\n'
    '    }else\n    {\n      capson.val=0\n    }\n    dbl.val=0\n  }\n' % LIT + CAPSFACE + '}\n' + TAIL)
by['b220']['txt'] = 'Shift'
# a letter typed after one tap on Shift: small letters again
ONCE = '\nif(b240.txt=="123")\n{\n  if(capson.val==1)\n  {\n    capson.val=0\n    dbl.val=0\n    b220.bco=b0.bco\n    click refshow,0\n  }\n}'
for n in TOP + MID + LOW:
    r = by[n]['ev']['r'].replace(ONCE, ''); P = '\nprint "UKRULES"'   # (the keep-awake stays a key's last word: the main board's test_modelnote)
    assert r.endswith(P), n
    by[n]['ev']['r'] = r[:-len(P)] + ONCE + P
# the keyboard opens with no single capital waiting from the last time
OPEN = 'if(capson.val==1)\n{\n  capson.val=0\n  if(b240.txt=="123")\n  {\n    b220.bco=b0.bco\n  }\n}\n'
if OPEN not in pg['ev']['preinitialize']:
    assert pg['ev']['preinitialize'].count('click refshow,0') == 1
    pg['ev']['preinitialize'] = pg['ev']['preinitialize'].replace('click refshow,0', OPEN + 'click refshow,0')
ids = [c['i'] for c in pg['comps']]; assert len(ids) == len(set(ids)), 'two parts with one id'
out = dump(pg) + raw[len(raw.rstrip('\n')):]
open(F, 'w', encoding='utf-8').write(out)
print('page 56:', 'changed' if out != raw else 'as it was')
