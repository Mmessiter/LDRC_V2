#!/usr/bin/env python3
"""KEYS THAT REPEAT WHILE HELD (Malcolm, 16 Dec 2026: "could we have auto repeat on Delete and other keys where appropriate?").
Delete on both keyboards (56, 57); on the letters one also Space, - and . (not the letters: a slow finger would double them).
Held about 0.6 s, then ten a second. A tap is what it was: the key acts at the lift - unless it has repeated already.
IT CANNOT RUN ON BY ITSELF: every step wants the finger ON THE KEY (tch0, tch1), and clears tch0 - only the touch itself
writes it again. A finger gone without its lift being told (a held corner, a page of the screen's own) ends it.
Run after keyboard_symbols.py; again at will."""
import json, os
HERE = os.path.dirname(os.path.abspath(__file__))
dump = lambda p: json.dumps(p, separators=(',', ':'), ensure_ascii=True)
PRINT, AFTER = '\nprint "UKRULES"', 5
ind = lambda s, n: '\n'.join(' ' * n + l for l in s.split('\n'))
for num, names in ((56, ('b200', 'b242', 'b241', 'b231')), (57, ('b200',))):
    F = os.path.join(HERE, '..', 'sd', 'hmi', 'pages', '%d.json' % num)
    raw = open(F, encoding='utf-8').read(); pg = json.loads(raw); assert dump(pg) == raw.rstrip('\n')
    by = {c['n']: c for c in pg['comps']}
    if 'repk' in by: print('page %d: as it was' % num); continue
    nid = max(c.get('i', 0) for c in pg['comps'])
    for n in ('repk', 'repn'):
        nid += 1; pg['comps'].append({'n': n, 'i': nid, 't': 'variable', 'g': 'l', 'sta': 0, 'txt': '', 'val': 0, 'a': {'txt_maxl': 10}})
    tick = ''
    for k, n in enumerate(names, 1):
        c = by[n]; r = c['ev']['r']; assert r.endswith(PRINT) and 'p' not in c['ev'], n
        act = r[:-len(PRINT)]
        c['ev'] = {'p': 'repn.val=0\nrepk.val=%d' % k,
                   'r': 'if(repn.val<=%d)\n{\n%s\n}\nrepk.val=0\nrepn.val=0%s' % (AFTER, ind(act, 2), PRINT)}
        tick += 'if(repk.val==%d)\n{\n  temp2.val=0\n' % k
        tick += '  if(tch0>=%d&&tch0<%d&&tch1>=%d&&tch1<%d)\n  {\n    temp2.val=1\n  }\n' % (c['x'], c['x'] + c['w'], c['y'], c['y'] + c['h'])
        tick += '  if(temp2.val==1)\n  {\n    tch0=0\n    repn.val++\n    if(repn.val>%d)\n    {\n%s\n    }\n  }else\n  {\n    if(tch0>0)\n    {\n      repk.val=0\n    }\n  }\n}\n' % (AFTER, ind(act, 6))
    pg['comps'].append({'n': 'tm2', 'i': nid + 1, 't': 'timer', 'g': 'l', 'a': {'tim': 100, 'en': 1}, 'ev': {'t': tick.rstrip('\n')}})
    pg['ev']['preinitialize'] = 'repk.val=0\nrepn.val=0\n' + pg['ev']['preinitialize']
    ids = [c['i'] for c in pg['comps'] if 'i' in c]; assert len(ids) == len(set(ids))
    open(F, 'w', encoding='utf-8').write(dump(pg) + raw[len(raw.rstrip('\n')):]); print('page %d: %d keys repeat' % (num, len(names)))
