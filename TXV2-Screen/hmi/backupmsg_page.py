#!/usr/bin/env python3
"""THE BACKUP WITH NO MEMORY (Malcolm, 14 Dec 2026: on the Models page the backups' list chooses the model on the left; a backup
of no memory says, after two seconds, that it must be restored before it can be used). One page file; the screen's firmware is
as published (1.11.199).

Page 15 ModelsView: a strip bmsg in the place of the model's name (black on yellow), hidden as the page comes up; the main board
writes its words, shows it and hides it. A main board from before never shows it. It comes after the name in the page's parts: drawn over it.

Safe to run again; run AFTER hmi/modelnote_pages.py (which lays the page out). Run from the project: python3 hmi/backupmsg_page.py"""
import copy, json, os
HERE = os.path.dirname(os.path.abspath(__file__))
f = os.path.join(HERE, '..', 'sd', 'hmi', 'pages', '15.json')
raw = open(f, encoding='utf-8').read(); pg = json.loads(raw)
dump = lambda p: json.dumps(p, separators=(',', ':'), ensure_ascii=True)
assert pg['name'] == 'ModelsView' and dump(pg) == raw
by = {c['n']: c for c in pg['comps']}
name = by['modelname']
if 'bmsg' not in by:
    b = copy.deepcopy(name)
    b.update(n='bmsg', g='l', i=max(c['i'] for c in pg['comps']) + 1, txt='')
    b['c'] = {'pco': 0, 'borderc': 0, 'bco': 65504}
    b.pop('ev', None)
    pg['comps'].insert(len(pg['comps']) - 1, b)   # (the page's last part stays 'error': hmi/modelnote_pages.py asks for it)
b = {c['n']: c for c in pg['comps']}['bmsg']
names = [c['n'] for c in pg['comps']]
assert names[-1] == 'error' and names.index('bmsg') > names.index('modelname') and (b['x'], b['y'], b['w'], b['h']) == (name['x'], name['y'], name['w'], name['h']) and b['a']['txt_maxl'] >= 52
pre = pg['ev']['preinitialize']
if 'vis bmsg,0' not in pre:
    pg['ev']['preinitialize'] = 'vis bmsg,0\n' + pre
out = dump(pg)
if out != raw: open(f, 'w', encoding='utf-8').write(out); print('page 15 written')
else: print('page 15 as it was')
