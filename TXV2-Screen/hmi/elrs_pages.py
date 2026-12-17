#!/usr/bin/env python3
"""ELRS settings (Malcolm, 14 Nov 2026: "should we not perhaps finish our configuration of ELRS because I think there is
more to be done"): page 90 ElrsView and its picker, page 91 ElrsPickView - the ExpressLRS module's own settings from the
transmitter's screen, where other radios need the module's Lua script: how often the sticks are sent (packet rate), how
much of the air time is the model's replies (telemetry ratio), how the channels after the fourth are carried (switch
mode), and the most power. The main board's side is TXV1B include/ElrsCrsf.h (test builds only for now; codes 261-268):
it writes each row's value as the module says it, a row tapped opens the picker with the choices the module offers, and
the one line under the rows says what stands in the way of a change, if anything does.
Also Model options (page 9): the button 'ELRS ...' in the bottom row's second place, HIDDEN BY THE PAGE ITSELF
(its start-up line vis bElrs,0) and shown only by a main board that has the code, for a model set to ELRS.
The parts are copies of pages 67 and 68's (the island, the pale labels, the tap boxes, the wheel), so the two new pages
look as those do. Help (Malcolm, 16 Nov 2026: "add a help button etc to the ELRS screen"): page 67's own Help button, top
right, opening ELRS.TXT; the main board keeps the page on Help's way back (main.cpp, ELRS test builds).
Safe to run again. Run from the project: python3 hmi/elrs_pages.py"""
import copy, json, os

HERE = os.path.dirname(os.path.abspath(__file__))
PAGES = os.path.join(HERE, '..', 'sd', 'hmi', 'pages')
INDEX = os.path.join(HERE, '..', 'sd', 'hmi', 'index.json')
VIEW, PICK = (90, 'ElrsView'), (91, 'ElrsPickView')
ROWS = ['Updates a second (packet rate)',   # (16 Nov 2026: 'Stick updates a second (packet rate)' was cut off in its box - '(packe...')
         'Telemetry share (telem ratio)', 'Channel detail (switch mode)', 'Most power (max power)']
CODE_OPEN, CODE_OK, CODE_ROW0, CODE_PICK_OK, CODE_PICK_CANCEL = 261, 262, 263, 267, 268
CODE_WIFI, CODE_WIFI_END = 273, 274
WIFI = (92, 'ElrsWifiView')
# (x19, 21 Nov 2026. Malcolm: "First I'll need to set up at least 2 ELRS models - and set unique numbers into each".) SIX ROWS, in the order they are used:
# THIS MODEL'S NUMBER first (box tn5, code 270: the main board keeps it in the model's record and tells the module; set with no model connected), then
# the four settings - which are the module's FOR THAT NUMBER - and last "Only this number" (box tn4, code 269: ExpressLRS's Model Match, set with the
# model connected). The four keep their names and codes, so a main board from before x19 works with this file as it did (its two new rows stay empty).
ROW_NUMBER = ("This model's number (model ID)", 'tn5', 270)
ROW_MATCH = ('Only this number (model match)', 'tn4', 269)
# (x20, 21 Nov 2026. Malcolm: "edit the Rotorflight details when a dongle is connected".) A SEVENTH ROW, last: the model's Rotorflight dongle (box tn6,
# code 271) - the first tap finds the nearest one, the second pairs it. The row height is 34 and the pitch 40 from here, so that seven stand on the island.
ROW_DONGLE = ('Rotorflight dongle (Bluetooth)', 'tn6', 271)


def load(i, folder=PAGES):
    return json.load(open(os.path.join(folder, '%d.json' % i)))


def code(n):
    return {'r': 'va0.val=%d<<8\nprint va0.val' % n}


adj, pick = load(67), load(68)
A = {c['n']: c for c in adj['comps']}
P = {c['n']: c for c in pick['comps']}


def page(pid, name, comps):
    out = {'name': name, 'id': pid, 'w': 800, 'h': 480, 'bg': adj['bg'], 'nav': adj['nav'], 'ev': {'preinitialize': '%s.pic=Screen_Background' % name}, 'comps': comps}
    json.dump(out, open(os.path.join(PAGES, '%d.json' % pid), 'w'), indent=1)
    return len(comps)


def adder(comps):
    def add(c, **kw):
        c = copy.deepcopy(c); c.update(kw); c['i'] = len(comps) + 1; comps.append(c); return c
    return add


# ---- page 90: the six rows on an island, the line under them, OK at the bottom right
PAD, ROW_H, PITCH, LABEL_W, GAP, VALUE_W, HINT_H, BTN_ABOVE, BTN_W, BTN_H = 16, 34, 40, 372, 8, 260, 30, 14, 160, 50   # (x19: PITCH 44, was 46 - six rows; x20: 34 and 40 - seven)
W = LABEL_W + GAP + VALUE_W
ALL_ROWS = [ROW_NUMBER] + [(words, 'tn%d' % k, CODE_ROW0 + k) for k, words in enumerate(ROWS)] + [ROW_MATCH, ROW_DONGLE]   # top to bottom
content_h = (len(ALL_ROWS) - 1) * PITCH + ROW_H + 10 + HINT_H
card_w, card_h = W + 2 * PAD, PAD + content_h + BTN_ABOVE + BTN_H + PAD
card_x, card_y = (800 - card_w) // 2, 58 + (422 - card_h) // 2
X, Y = card_x + PAD, card_y + PAD
comps = []; add = adder(comps)
add(A['t0'], txt='ELRS settings')
add(A['card'], x=card_x, y=card_y, w=card_w, h=card_h)
t9 = add(A['t9'], txt='ELRS module'); t9['a'] = dict(t9['a'], txt_maxl=30)
add(A['t11'], w=200)
add(A['va0'])
for place, (words, box, row_code) in enumerate(ALL_ROWS):
    lab = add(A['ltn0'], n='l' + box, x=X, y=Y + place * PITCH, w=LABEL_W, h=ROW_H, txt=words); lab['a'] = dict(lab['a'], txt_maxl=40)
    lab['ev'] = {'p': 'click %s,1\nclick %s,0' % (box, box)}                       # (the label is the row too: a tap on it is a tap on its value)
    val = add(A['tn0'], n=box, x=X + LABEL_W + GAP, y=Y + place * PITCH, w=VALUE_W, h=ROW_H, txt=''); val['a'] = dict(val['a'], txt_maxl=40)
    val['ev'] = code(row_code)
hint = add(A['hint'], x=X, y=Y + (len(ALL_ROWS) - 1) * PITCH + ROW_H + 10, w=W, h=HINT_H, txt=''); hint['a'] = dict(hint['a'], txt_maxl=70)
ok = add(A['b1'], x=card_x + card_w - PAD - BTN_W, y=card_y + card_h - PAD - BTN_H, w=BTN_W, h=BTN_H, txt='OK'); ok['ev'] = code(CODE_OK)
hb = add(A['b0']); hb['ev'] = {'r': 'print "HelpView:ELRS.TXT"\nLogView.t0.txt="ELRS help"\nLogView.return.txt="ElrsView"'}   # (page 67's Help, where it stands there)
# (16 Dec 2026, Malcolm: "enabling Wi-Fi with it still attached to the transmitter would be most convenient for a lot of people") 'Module WiFi', bottom left
# (code 273; 272 was TEST 45's "Find model ..." and stays dead): the main board asks, with its warning, on page 91 - the box 'warn' in the wheel's place.
WIFI_W = 160
wb = add(A['b1'], n='b2', x=X, y=ok['y'], w=WIFI_W, h=BTN_H, txt='Module WiFi'); wb['a'] = dict(wb['a'], txt_maxl=16); wb['ev'] = code(CODE_WIFI)
ver = add(A['hint'], n='ver', x=X + WIFI_W + GAP, y=ok['y'] + (BTN_H - HINT_H) // 2, w=ok['x'] - 2 * GAP - X - WIFI_W, h=HINT_H, txt=''); ver['a'] = dict(ver['a'], txt_maxl=40)   # (16 Nov 2026: the module's software, 'ExpressLRS 3.6.4 CE_LBT' - the main board writes it)
n_view = page(VIEW[0], VIEW[1], comps)

# ---- page 91: the picker - a wheel of the setting's choices (the main board writes them: list.path), Cancel and OK
comps = []; add = adder(comps)
t0 = add(P['t0'], txt='ELRS setting')
add(P['card'])
t9 = add(P['t9'], txt='ELRS module'); t9['a'] = dict(t9['a'], txt_maxl=30)
add(P['t11'])
add(P['va0'])
wheel = add(P['list'], txt='', val=0); wheel['opt'] = []; wheel['ev'] = {}
c = add(P['b1'], txt='Cancel', x=wheel['x']); c['ev'] = code(CODE_PICK_CANCEL)   # (17 Dec 2026, Malcolm: Cancel on the extreme left, as elsewhere)
o = add(P['b3'], txt='OK'); o['ev'] = code(CODE_PICK_OK)
warn = add(A['tn0'], n='warn', x=wheel['x'], y=wheel['y'], w=wheel['w'], h=wheel['h'], txt='')   # (the question with a warning: hidden until the main board shows it, the wheel hidden)
warn['a'] = dict(warn['a'], txt_maxl=255, isbr=1, style=0); warn['font'] = 6; warn['ev'] = {}
n_pick = page(PICK[0], PICK[1], comps)
p91 = load(91); p91['ev']['preinitialize'] += '\nvis warn,0'; json.dump(p91, open(os.path.join(PAGES, '91.json'), 'w'), indent=1)

# ---- page 92: THE MODULE'S WIFI IS ON (17 Dec 2026, Malcolm: "a very large obvious red banner declaring Wi-Fi is on, how to connect, and to do nothing until
# it's off again, and to allow any process time to finish before ending it. And it needs a big button marked end Wi-Fi now"). The whole page red; no OK and no
# Help: the one way out is the button (code 274). The main board opens it while the WiFi is on, and ElrsView again when it is over.
RED, WHITE, BLACK, YELLOW = 0xF800, 65535, 0, 65504
comps = []; add = adder(comps)
def words(n, x, y, w, h, font, txt, ink, paper, border=0, maxl=None):
    c = add(A['hint'], n=n, x=x, y=y, w=w, h=h, font=font, txt=txt); c['c'] = {'pco': ink, 'borderc': BLACK, 'bco': paper}
    c['a'] = dict(c['a'], style=0, borderw=border, xcen=1, ycen=1, isbr=1 if '\r\n' in txt else 0, txt_maxl=maxl or max(40, len(txt) + 1)); c['ev'] = {}
words('red', 0, 0, 800, 480, 6, '', WHITE, RED)
add(A['va0'])
words('t0', 0, 6, 800, 72, 1, 'ELRS module WiFi is on', WHITE, RED)
words('how', 40, 84, 720, 122, 0, 'Join the network: ExpressLRS TX\r\nPassword: expresslrs\r\nThen open the page: http://10.0.0.1', BLACK, WHITE, 2)
words('home', 40, 210, 720, 28, 2, 'Not there? It may be on your home WiFi: open http://elrs_tx.local', WHITE, RED)
words('wait', 40, 242, 720, 122, 0, 'Do nothing else on this transmitter\r\nuntil the WiFi is off again.\r\nLet any update finish before you end it.', BLACK, YELLOW, 2)
words('hint', 40, 368, 720, 28, 2, '', WHITE, RED, 0, 70)
# (left, clear of where page 91's OK comes up: a double tap can only reach its Cancel)
eb = add(A['b1'], n='b2', x=40, y=400, w=420, h=70, font=0, txt='End WiFi now'); eb['a'] = dict(eb['a'], txt_maxl=16); eb['ev'] = code(CODE_WIFI_END)
n_wifi = page(WIFI[0], WIFI[1], comps)
assert eb['x'] + eb['w'] < o['x'], 'End WiFi now lies under the OK of its question'

# ---- Model options (page 9): 'ELRS settings ...' in the bottom row's second place, hidden by the page itself. On the card
# (compact, the style laid over it) and in hmi/originals (what pagestyle verifies against), the same part.
for folder, compact in ((PAGES, True), (os.path.join(HERE, 'originals'), False)):
    path = os.path.join(folder, '9.json')
    pg = json.load(open(path))
    by = {c['n']: c for c in pg['comps']}
    added = 'bElrs' not in by
    if not added: by['bElrs']['txt'] = 'ELRS ...'   # ('ELRS settings ...' is 189 px in font 6: the button has 176)
    if added:
        nb = copy.deepcopy(by['b0']); nb.update(n='bElrs', i=max(c['i'] for c in pg['comps']) + 1, txt='ELRS ...', ev=code(CODE_OPEN))
        nb['x'] = by['b0']['x'] + (by['b2']['x'] - by['b0']['x']) // 3 if compact else by['b0']['x'] + by['b0']['w'] + 17
        pg['comps'].insert(pg['comps'].index(by['b0']) + 1, nb)
    pre = pg['ev'].get('preinitialize', '')
    if 'vis bElrs,0' not in pre: pg['ev']['preinitialize'] = (pre + '\n' if pre else '') + 'vis bElrs,0'
    # (17 Dec 2026, Malcolm: back from "Note ..." the ELRS button had vanished) THE SCREEN DRAWS THIS PAGE AGAIN BY ITSELF when its keyboard closes, and the lines
    # above hid the switch and the button. The main board's word is kept in elr (0: say nothing; 1: the switch; 2: the button too), and the page obeys it.
    # On the card only, as the note's parts are (hmi/modelnote_pages.py).
    if compact and 'elr' not in by:
        var = copy.deepcopy(by['nov']); var.update(n='elr', i=max(c['i'] for c in pg['comps']) + 1, g='g', val=0); pg['comps'].append(var); elr_added = True
    else: elr_added = False
    post = pg['ev'].get('postinitialize', '')
    if compact and 'elr.val' not in post: pg['ev']['postinitialize'] = post + ('\n' if post else '') + 'if(elr.val>0)\n{\n  vis l_t6,1\n  vis c4,1\n}\nif(elr.val==2)\n{\n  vis bElrs,1\n}'
    if compact: nine_elr = elr_added
    json.dump(pg, open(path, 'w'), separators=(',', ':') if compact else None, indent=None if compact else 1)
    if compact: nine_added = added; slot = next(c for c in pg['comps'] if c['n'] == 'bElrs')

# ---- index.json: the two pages, and page 9's count
ix = json.load(open(INDEX))
have = {p['id']: p for p in ix['pages']}
for (pid, name), n in ((VIEW, n_view), (PICK, n_pick), (WIFI, n_wifi)):
    if pid in have: have[pid].update(name=name, n=n)
    else: ix['pages'].append({'id': pid, 'name': name, 'n': n})
have[9]['n'] += (1 if nine_added else 0) + (1 if nine_elr else 0)   # (the count there is kept by hand, as hmi/beeper_pages.py keeps page 8's: one more for the part added)
ix['pages'].sort(key=lambda p: p['id'])
json.dump(ix, open(INDEX, 'w'), indent=1)
print('page %d %s: %d parts, island %dx%d at %d,%d; page %d %s: %d parts; page 9: count %d in the index, the button at x %d y %d w %d; index %d pages'
      % (VIEW[0], VIEW[1], n_view, card_w, card_h, card_x, card_y, PICK[0], PICK[1], n_pick, have[9]['n'], slot['x'], slot['y'], slot['w'], len(ix['pages'])))
