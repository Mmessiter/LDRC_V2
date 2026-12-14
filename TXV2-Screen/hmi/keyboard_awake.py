#!/usr/bin/env python3
"""THE KEYBOARD KEEPS THE SCREEN AWAKE (Malcolm, 13 Dec 2026: "I was typing a name, slowly, when the screen timed out,
went blank ... and lost my typed-in name. Screen timeout ought to be reset when the user touches the screen.")

The two keyboard pages (keybdA 56, keybdB 57) are the screen's own: the main board is told nothing of a key tapped on
them, so its screen saver counted on from the touch that opened the keyboard. Every key now says "UKRULES" at its
lift, the word every page's background says when touched: the main board starts its screen saver's count (and its
switch-off count) again. It is one of the words that is never a press (the main board's IsPageOwnWord).
Not OK and Cancel: they close the keyboard, and the page under it is the main board's again.
Run again at will: a key that says it already is left alone."""
import json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
WORD = 'print "UKRULES"'
LEAVE = ('b210', 'b251')   # OK, Cancel
total = 0
for num, name in ((56, 'keybdA'), (57, 'keybdB')):
    F = os.path.join(HERE, '..', 'sd', 'hmi', 'pages', '%d.json' % num)
    raw = open(F, encoding='utf-8').read()
    pg = json.loads(raw)
    assert pg['name'] == name and pg['id'] == num, (F, pg['name'])
    same = json.dumps(pg, separators=(',', ':'), ensure_ascii=True)
    assert same == raw.rstrip('\n'), 'the file is not written the way this script writes it: ' + F
    n = 0
    for c in pg['comps']:
        if c.get('t') != 'button' or c['n'] in LEAVE: continue
        ev = c.setdefault('ev', {})
        r = ev.get('r', '')
        if WORD in r: continue
        ev['r'] = (r + '\n' if r else '') + WORD
        n += 1
    if n:
        open(F, 'w', encoding='utf-8').write(json.dumps(pg, separators=(',', ':'), ensure_ascii=True) + raw[len(raw.rstrip('\n')):])
    keys = sum(1 for c in pg['comps'] if c.get('t') == 'button' and c['n'] not in LEAVE)
    print('%s: %d keys, %d changed now' % (name, keys, n)); total += n
