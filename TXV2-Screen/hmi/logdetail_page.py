#!/usr/bin/env python3
"""THE SIMPLE LOG (Malcolm, 14 Dec 2026: "a switch which offers a choice between simple flight information, and full debug
information"). One page file; the screen's firmware is as published (1.11.199).

Page 44 LogView (the log, and every help text): a button bMode at the top left, the twin of Help at the top right. The page
hides it as it comes up; the main board shows it on a log only, with the words of what a press does ("Show all" / "Show less"),
and a press sends button code 14. A main board from before never shows it.

Safe to run again. Run from the project: python3 hmi/logdetail_page.py"""
import copy, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import importlib.util
spec = importlib.util.spec_from_file_location('mnp', os.path.join(os.path.dirname(os.path.abspath(__file__)), 'modelnote_pages.py'))
src = open(spec.origin, encoding='utf-8').read()
ns = {'__file__': spec.origin}
exec(src[:src.index('\ndef dump(pg):')] + src[src.index('\ndef dump(pg):'):src.index('\n\n\n', src.index('\ndef dump(pg):'))], ns)   # load() and dump() only: the pages are written one way
load, dump = ns['load'], ns['dump']

f, raw, pg = load(44, 'LogView')
by = {c['n']: c for c in pg['comps']}
hlp = by['b15']
assert (hlp['x'], hlp['y'], hlp['w'], hlp['h']) == (620, 4, 170, 50)
if 'bMode' not in by:
    b = copy.deepcopy(hlp)
    b.update(n='bMode', i=max(c['i'] for c in pg['comps']) + 1, x=800 - hlp['x'] - hlp['w'], txt='Show all')
    b['ev'] = {'r': 'va0.val=128+14\nprint va0.val'}
    pg['comps'].insert(pg['comps'].index(hlp) + 1, b)
b = {c['n']: c for c in pg['comps']}['bMode']
assert (b['x'], b['y'], b['w'], b['h'], b['g']) == (10, 4, 170, 50, 'l') and b['a']['txt_maxl'] >= len('Show less')
ev = pg.setdefault('ev', {})
pre = ev.get('preinitialize', '')
if 'vis bMode,0' not in pre:
    ev['preinitialize'] = ('vis bMode,0\n' + pre).rstrip('\n')
out = dump(pg)
if out != raw:
    open(f, 'w', encoding='utf-8').write(out)
    print('page 44 written')
else:
    print('page 44 as it was')
