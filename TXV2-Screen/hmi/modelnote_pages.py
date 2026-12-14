#!/usr/bin/env python3
"""A NOTE KEPT WITH EACH MODEL (Malcolm, 12 Dec 2026: a typed comment of up to 160 characters, shown in Model options and on
the Models page). Three page files; the screen's firmware is as published (1.11.199).

Page 9 RXOptionsView (Model options): in the bottom row, between "ELRS ..." and "OK", the button "Note ..." (bNote), which
opens the letters keyboard on the box Note (160 characters; parked out of sight - it holds the words the main board writes
and reads), and a variable nov = 1 by which the main board knows that this page file HAS the box (a page file from before
answers 0).

Page 15 ModelsView (Models): the box MNote, hidden as the page comes up while its text is empty (the main board shows it when
the highlighted model has a note; the screen keeps the words, so the page loaded again - after Rename, a question, Backup -
shows the note again by itself). At first it lay over the lower part of the model's picture; now the page is laid out afresh
(MODELS_LAYOUT, below), the same left and right of the screen's centre: the picture whole on a card of its own, the note in
Arial 24 on its twin beside it, the model's name in a strip across both.

Page 56 keybdA (the letters keyboard): a box that allows MORE THAN 40 characters gets a tall field (fieldL + showL, five lines
of Arial 24, word-wrapped, from the top) over the title strip's left part, in place of the title and the one-line field.
Every script that writes show.txt writes showL in that mode only, always with the cursor (steady: a blinking one threw a
nearly full line's last word down and up); for a box of 40 characters or fewer nothing differs
(fieldL and showL are hidden by the page's preinitialize, and the keys run what they ran).

Safe to run again. Run from the project: python3 hmi/modelnote_pages.py"""
import copy, json, os

HERE = os.path.dirname(os.path.abspath(__file__))
PAGES = os.path.join(HERE, '..', 'sd', 'hmi', 'pages')
NOTE_MAX = 160
LONG_OVER = 40                                  # the keyboard's tall field: for boxes that allow more than this


def load(num, name):
    f = os.path.join(PAGES, '%d.json' % num)
    raw = open(f, encoding='utf-8').read()
    pg = json.loads(raw)
    assert pg['name'] == name and pg['id'] == num, (f, pg['name'])
    assert dump(pg) == raw, 'the file is not written the way this script writes it: ' + f
    return f, raw, pg


def dump(pg):
    return json.dumps(pg, separators=(',', ':'), ensure_ascii=True)


def save(f, raw, pg):
    new = dump(pg)
    if new != raw: open(f, 'w', encoding='utf-8').write(new)
    return new != raw


def free_ids(pg, *ids):
    used = {c['i'] for c in pg['comps']}
    assert not used & set(ids), 'an id is taken already: %s' % sorted(used & set(ids))


def unique_ids(pg):
    ids = [c['i'] for c in pg['comps']]; names = [c['n'] for c in pg['comps']]
    assert len(ids) == len(set(ids)), 'two parts with one id'
    assert len(names) == len(set(names)), 'two parts with one name'


# ---------------------------------------------------------------- page 9: Model options
f, raw, pg = load(9, 'RXOptionsView')
by = {c['n']: c for c in pg['comps']}
OPEN_NOTE = 'click Note,1\nclick Note,0'         # the box's own press (the keyboard's title) and lift (the box's keyboard opens, as under a finger: main.cpp Host::click)
if 'Note' not in by:
    free_ids(pg, 41, 42)
    box = copy.deepcopy(by['t10'])
    box.update(n='Note', i=41, txt='', ev={'p': 'keybdA.t1.txt="Model note"'})
    box['a'].update(key=1, xcen=0, ycen=1, isbr=1, txt_maxl=NOTE_MAX)
    var = copy.deepcopy(by['va0']); var.update(n='nov', i=42, val=1)
    at = pg['comps'].index(by['bElrs']) + 1
    pg['comps'][at:at] = [box, var]
    by = {c['n']: c for c in pg['comps']}
if 'l_note' in by:                              # (this script's first form: a label and the box itself in the row)
    pg['comps'].remove(by['l_note']); del by['l_note']
if 'bNote' not in by:                           # (Malcolm, 13 Dec 2026, after trying the box: "a simple button that views and edits the note")
    free_ids(pg, 40)
    btn = copy.deepcopy(by['bElrs']); btn.update(n='bNote', i=40, x=408, txt='Note ...', ev={'r': OPEN_NOTE})
    pg['comps'].insert(pg['comps'].index(by['Note']), btn)
by['Note'].update(x=-2000, y=-2000, w=126, h=52)   # the holder of the words (the main board writes and reads Note.txt): parked out of sight, as t2, t3 and t4 are
changed9 = save(f, raw, pg)
by = {c['n']: c for c in pg['comps']}
unique_ids(pg)
n, b = by['Note'], by['bNote']
assert n['g'] == 'g' and n['i'] == 41 and n['a']['key'] == 1 and n['a']['txt_maxl'] == NOTE_MAX and n['txt'] == '' and (n['x'], n['y']) == (by['t4']['x'], by['t4']['y'])
assert by['nov']['val'] == 1 and by['nov']['sta'] == 0 and by['nov']['t'] == 'variable' and 'l_note' not in by
for k in ('y', 'w', 'h', 'font', 'sta', 'c', 'a', 't', 'g'): assert b[k] == by['b0'][k] == by['bElrs'][k], 'the Note button is not its neighbours\' twin: ' + k
assert by['bElrs']['x'] + by['bElrs']['w'] < b['x'] and b['x'] + b['w'] < by['b2']['x'], 'the Note button runs into a button'
assert b['x'] - (by['bElrs']['x'] + by['bElrs']['w']) == by['b2']['x'] - (b['x'] + b['w']) == by['bElrs']['x'] - (by['b0']['x'] + by['b0']['w']), 'the row\'s gaps are not even'
assert b['ev'] == {'r': OPEN_NOTE}
print('page 9 RXOptionsView: %d parts; the button bNote (id %d) at x %d-%d, y %d-%d; Note (id %d) parked; nov (id %d) = 1%s'
      % (len(pg['comps']), b['i'], b['x'], b['x'] + b['w'], b['y'], b['y'] + b['h'], n['i'], by['nov']['i'], '; changed now' if changed9 else ''))

# ---------------------------------------------------------------- page 15: Models
# (Malcolm, 14 Dec 2026, with the note lying over the picture's lower part: "the image is cropped a bit. So please redesign that page a
# little so that the image remains complete and space is stolen from other areas"; and of the first redesign, picture left and a wider
# note right: "it'd be best to somehow maintain symmetry, perhaps by dividing text and picture in the centre of the screen.")
# The page in three bands, each the same about the screen's centre line (x 400):
#   the two lists with the middle buttons between them;
#   the model: its name in a strip right across, under it two equal cards - the picture WHOLE in the middle of the left one, the note right;
#   the eight buttons in two rows, the models' four (blue) left, the files' three (amber) and OK right.
# (Malcolm, 13 Dec 2026, of that: "the reduction of the scrolling areas is a bit excessive so let's reduce the height of the text and image a bit
# to allow one or two more rows ... And / or the two rows of buttons at the bottom might become one, with four moved to the sides beside the image
# and text.")  The picture CANNOT be drawn smaller: the screen draws a picture file at its own size, 320 x 200, in the middle of its frame (no
# scaling; a smaller frame would only let it spill over its neighbours), so the band of the two cards stays 200 high. And beside two halves of
# 320 only 60 remain each side: too narrow for a button. So the room comes from ONE row of buttons and slimmer headings: 'C' and 'D'.
# The lists are wheels with the chosen row in the middle, so they look neat only with an ODD number of WHOLE rows (hmi/tidy_models_page.py).
#   'A': lists of THREE rows 34 high in Arial 28; headings and name in Arial 32 bold; middle buttons 44, bottom buttons 42 in two rows of four.
#   'B': lists of FIVE rows 25 high, and for that the lists, the headings and the name all in Arial 24; bottom buttons 42; the bands 3 apart.
#   'C': lists of FIVE rows 34 high in Arial 28; headings and name in Arial 24, 26 high; ONE bottom row of six (Delete Rename Check IDs |
#        Delete Rename OK, 42 high); Receive (blue) and Send (amber) join Help, Backup and Restore between the lists, five of 38.   <- as the file is left
#   'D': as C without the name's strip (the name stands in the list's chosen row; the box is parked off the screen): headings in Arial 32 bold
#        again, the five middle buttons 40, the bottom row 46.
# head, name = y, h, font; lists = y, h, row, font; mid = the middle column's buttons, top y, height, pitch; bar = y, h; rows = (y, h, the buttons from left to right)
MODELS_LAYOUT = 'C'
ROW8 = ((387, 42, ('b0', 'b12', 'b9', 'b2')), (433, 42, ('b11', 'b3', 'b1', 'b10')))       # Delete Rename | Delete Rename;  Receive Check IDs | Send OK
ROW6 = ('b0', 'b12', 'b3', 'b9', 'b2', 'b10')                                               # Delete Rename Check IDs | Delete Rename OK
MID3, MID5 = ('b15', 'b4', 'b5'), ('b15', 'b4', 'b5', 'b11', 'b1')                          # Help, Backup, Restore (, Receive, Send)
L = {'A': dict(head=(2, 32, 0), lists=(34, 108, 34, 6), mid=(MID3, 2, 44, 48), bar=(144, 4), name=(150, 32, 0), cards=182, rows=ROW8),
     'B': dict(head=(2, 24, 2), lists=(26, 131, 25, 2), mid=(MID3, 2, 49, 53), bar=(158, 3), name=(162, 26, 2), cards=188, rows=((391, 42, ROW8[0][2]), (436, 42, ROW8[1][2]))),
     'C': dict(head=(1, 26, 2), lists=(27, 176, 34, 6), mid=(MID5, 1, 38, 41), bar=(204, 3), name=(208, 26, 2), cards=234, rows=((436, 42, ROW6),)),
     'D': dict(head=(2, 32, 0), lists=(34, 176, 34, 6), mid=(MID5, 2, 40, 42), bar=(213, 3), name=None, cards=220, rows=((427, 46, ROW6),))}[MODELS_LAYOUT]
ONE_PANEL = MODELS_LAYOUT in 'CD'               # (Malcolm, 13 Dec 2026, of C on his transmitter: "Since the image size is fixed let's fix the text box to the same size exactly with
                                                # the same border to the edge of the screen, and no background image leaking in near the screen centre.")  One dark panel right across,
                                                # 12-788; on it the picture 44-364 and the pale note box its mirror image, 436-756: 32 dark outside each, 72 between them.
def row_x(n):                                   # four: 189 wide, 6 apart; six: 120 120 136 | 136 120 120, 4 apart, the wider pair at the centre ("Check IDs" is 117 wide). Both end at the cards' edges, 396 and 404
    return ((12, 207, 404, 599), (189,) * 4) if n == 4 else ((12, 136, 260, 404, 544, 668), (120, 120, 136, 136, 120, 120))
f, raw, pg = load(15, 'ModelsView')
by = {c['n']: c for c in pg['comps']}
HIDE_OLD = 'vis MNote,0'                        # (this script's first form hid it at every load)
HIDE = 'if(MNote.txt=="")\n{\n  vis MNote,0\n}'   # hidden only while it is empty: the screen keeps its words, so a page loaded again shows the note again
if 'MNote' not in by:
    free_ids(pg, 25)
    box = copy.deepcopy(by['modelname']); box.update(n='MNote', i=25, txt=''); del box['ev']
    at = pg['comps'].index(by['exp0']) + 1      # straight AFTER the picture (the main board's test looks for it there); over the card, which stands before both
    pg['comps'][at:at] = [box]; by['MNote'] = box
if 'MNoteB' not in by:                          # the note's card: always there, so the page is the same page with a note and without ("No note" in grey)
    free_ids(pg, 26)
    card = copy.deepcopy(by['modelname']); card.update(n='MNoteB', i=26, g='l'); del card['ev']
    pg['comps'].insert(pg['comps'].index(by['exp0']), card); by['MNoteB'] = card
if 'PicB' not in by:                            # the picture's card, the note's twin: the panel's own colour, as the name's strip (a model with no picture shows it plain)
    free_ids(pg, 27)
    card = copy.deepcopy(by['modelname']); card.update(n='PicB', i=27, g='l', txt=''); del card['ev']
    pg['comps'].insert(pg['comps'].index(by['MNoteB']), card); by['PicB'] = card
# (Malcolm, 13 Dec 2026: "Since tap on the image allows the selection of a new image, let's add a touch on the note allows it to be edited.")
# A tap on the note's box opens the long keyboard on MNote (key 1; on the card "No note", which shows while MNote is hidden, the tap is passed on to it).
# The press notes the words as they are (nold) and raises ned; the keyboard's OK and Cancel both come back by loading this page, and so does the main
# board's own "page ModelsView": postinitialize lowers ned and, only if the words are others than they were, says the page's spare button code 13
# (128+13, as every button here says its own) - the main board then reads MNote.txt and keeps it. Cancel, OK with nothing changed, a page command: no code.
NOTE_TAP = 'nold.txt=MNote.txt\nned.val=1\nkeybdA.t1.txt="Model note"'
NOTE_RELAY = 'click MNote,1\nclick MNote,0'
NOTE_SAY = 'if(ned.val==1)\n{\n  ned.val=0\n  if(MNote.txt!=nold.txt)\n  {\n    va0.val=128+13\n    print va0.val\n  }\n}'
by['MNote']['ev'] = {'p': NOTE_TAP}; by['MNote']['a']['key'] = 1
by['MNoteB']['ev'] = {'r': NOTE_RELAY}
if 'ned' not in by:
    free_ids(pg, 28); v = copy.deepcopy(by['send']); v.update(n='ned', i=28, val=0, g='g'); pg['comps'].insert(pg['comps'].index(by['send']) + 1, v); by['ned'] = v
if 'nold' not in by:
    free_ids(pg, 29); v = copy.deepcopy(by['send']); v.update(n='nold', i=29, sta=1, txt='', val=0, g='g'); v['a'] = dict(v['a'], txt_maxl=NOTE_MAX); pg['comps'].insert(pg['comps'].index(by['ned']) + 1, v); by['nold'] = v
post = pg['ev'].get('postinitialize', '')
if NOTE_SAY not in post: pg['ev']['postinitialize'] = (post + '\n' if post else '') + NOTE_SAY
PALE = 65530                                    # a very pale yellow, black words
hy, hh, hf = L['head']; ly, lh, hig, lf = L['lists']; CARDS = L['cards']
for n, x in (('t0', 12), ('t1', 498)): by[n].update(x=x, y=hy, w=290, h=hh, font=hf)
for n, x in (('MMems', 12), ('Mfiles', 498)): by[n].update(x=x, y=ly, w=290, h=lh, font=lf); by[n]['a']['hig'] = hig
for k, n in enumerate(L['mid'][0]): by[n].update(x=310, y=L['mid'][1] + k * L['mid'][3], w=180, h=L['mid'][2])
by['Progress'].update(x=12, y=L['bar'][0], w=776, h=L['bar'][1])
if L['name']: by['modelname'].update(x=12, y=L['name'][0], w=776, h=L['name'][1], font=L['name'][2])
else: by['modelname'].update(x=-2000, y=-2000)      # parked off the screen: never drawn, never touched; the main board may go on writing its words
by['PicB'].update(x=12, y=CARDS, w=776 if ONE_PANEL else 384, h=200, font=2, txt='')
by['PicB']['c'].update(bco=by['modelname']['c']['bco'], borderc=0); by['PicB']['a'].update(style=0, borderw=0, txt_maxl=1)
by['exp0'].update(x=12 + (384 - 320) // 2, y=CARDS, w=320, h=200)
by['MNoteB'].update(x=436 if ONE_PANEL else 404, y=CARDS, w=320 if ONE_PANEL else 384, h=200, font=2, txt='No note')
by['MNoteB']['c'].update(pco=33808, bco=PALE, borderc=0); by['MNoteB']['a'].update(style=0, borderw=0, xcen=1, ycen=1, isbr=0, txt_maxl=8)
by['MNote'].update(x=442 if ONE_PANEL else 412, y=CARDS, w=308 if ONE_PANEL else 368, h=200, font=2)   # the words 6 (8) clear of the box's edge each side            # eight lines of Arial 24, 8 clear of the card's edge each side
by['MNote']['c'].update(pco=0, bco=PALE, borderc=0); by['MNote']['a'].update(style=0, borderw=0, xcen=1, ycen=1, isbr=1, txt_maxl=NOTE_MAX)
for y, bh, names in L['rows']:
    for n, x, w in zip(names, *row_x(len(names))): by[n].update(x=x, y=y, w=w, h=bh)
if ly < 30: by['filename'].update(x=-2000, y=-2000)     # the hidden file-name box (0,0 100x30) would lie 3 high over the models' list: parked right off the screen (hidden at every load as before)
else: by['filename'].update(x=0, y=0)
by['error'].update(x=306, y=CARDS + 75)         # the File error box: in the middle of the band, across the gap between the two cards
pre = pg['ev']['preinitialize']
if HIDE not in pre:
    if '\n' + HIDE_OLD + '\n' in pre: pre = pre.replace('\n' + HIDE_OLD + '\n', '\n' + HIDE + '\n')
    else: assert '\nvis filename,0\n' in pre; pre = pre.replace('\nvis filename,0\n', '\nvis filename,0\n' + HIDE + '\n')
    pg['ev']['preinitialize'] = pre
changed15 = save(f, raw, pg)
by = {c['n']: c for c in pg['comps']}
unique_ids(pg)
m, pic = by['MNote'], by['exp0']
names = [c['n'] for c in pg['comps']]
assert names.index('MNote') == names.index('exp0') + 1 and names.index('PicB') < names.index('MNoteB') < names.index('exp0') and names[-1] == 'error'
assert m['a']['key'] == 1 and pg['ev']['postinitialize'].count(NOTE_SAY) == 1 and by['ned']['val'] == 0 and by['nold']['txt'] == '' and m['a']['isbr'] == 1 and m['sta'] == 1 and m['txt'] == '' and m['g'] == 'g' and pg['ev']['preinitialize'].count(HIDE) == 1 and pg['ev']['preinitialize'].count(HIDE_OLD) == 1
assert (by['MMems']['h'] - 2 * by['MMems']['a']['borderw']) % by['MMems']['a']['hig'] == 0 and (by['MMems']['h'] - 2 * by['MMems']['a']['borderw']) // by['MMems']['a']['hig'] % 2 == 1, 'the lists hold an odd number of whole rows'
def hits(a, b): return a['x'] < b['x'] + b['w'] and b['x'] < a['x'] + a['w'] and a['y'] < b['y'] + b['h'] and b['y'] < a['y'] + a['h']
seen = [c for c in pg['comps'] if 'x' in c and c['n'] not in ('filename', 'error', 'MNote', 'Progress', 'exp0', 'bmsg') and c['x'] > -1000]
for i, a in enumerate(seen):
    assert a['x'] >= 0 and a['y'] >= 0 and a['x'] + a['w'] <= 800 and a['y'] + a['h'] <= 480, a['n'] + ' leaves the screen'
    for o in seen[i + 1:]: assert not hits(a, o) or (ONE_PANEL and by['PicB'] in (a, o) and by['MNoteB'] in (a, o)), '%s and %s overlap' % (a['n'], o['n'])
assert all(not hits(by['Progress'], o) for o in seen) and all(not hits(pic, o) for o in seen if o is not by['PicB']) and not hits(pic, m), 'the picture is covered'
for a in seen + [pic] * ONE_PANEL: assert any(o['x'] + o['w'] == 800 - a['x'] and (o['y'], o['h']) == (a['y'], a['h']) for o in seen + [pic] * ONE_PANEL), a['n'] + ' has no twin across the centre line'
if ONE_PANEL: assert (by['MNoteB']['x'], by['MNoteB']['w'], by['MNoteB']['y'], by['MNoteB']['h']) == (800 - pic['x'] - pic['w'], pic['w'], pic['y'], pic['h']) and (by['PicB']['x'], by['PicB']['w']) == (12, 776), 'the note box is the picture in a mirror, on one panel'
assert m['x'] >= by['MNoteB']['x'] and m['x'] + m['w'] <= by['MNoteB']['x'] + by['MNoteB']['w'] and (m['y'], m['h']) == (by['MNoteB']['y'], by['MNoteB']['h'])
assert by['b10']['x'] + by['b10']['w'] == 788 and by['b10']['y'] == max(c['y'] for c in seen), 'OK is bottom right'
print('page 15 ModelsView, layout %s: %d parts; lists of %d rows; the picture whole at x %d-%d, y %d-%d on its card PicB (id 27); MNote (id %d) at x %d-%d, y %d-%d on its card MNoteB (id %d)%s'
      % (MODELS_LAYOUT, len(pg['comps']), (by['MMems']['h'] - 6) // by['MMems']['a']['hig'], pic['x'], pic['x'] + pic['w'], pic['y'], pic['y'] + pic['h'],
         m['i'], m['x'], m['x'] + m['w'], m['y'], m['y'] + m['h'], by['MNoteB']['i'], '; changed now' if changed15 else ''))

# ---------------------------------------------------------------- page 56: the letters keyboard
f, raw, pg = load(56, 'keybdA')
by = {c['n']: c for c in pg['comps']}
SHOWN_OLD, SHOWN = 'showL.txt=show.txt', 'showL.txt=input.txt+"|"'   # (this script's first form copied the blinking cursor: a line nearly full threw its last word down and up)
COPY = 'if(inputlenth.val>%d)\n{\n  showL.txt=input.txt+"|"\n}' % LONG_OVER
# Tab writes two spaces when one more character is allowed: in the tall field the second is taken off again (160, never 161)
COPY_TAB = ('if(inputlenth.val>%d)\n{\n  btlen input.txt,temp.val\n  if(temp.val>inputlenth.val)\n  {\n    input.txt-=1\n    show.txt=input.txt\n  }\n  showL.txt=input.txt+"|"\n}' % LONG_OVER)
MODE = ('if(inputlenth.val>%d)\n{\n  vis t1,0\n  vis field,0\n  vis show,0\n  showL.txt=input.txt+"|"\n}else\n{\n  vis fieldL,0\n  vis showL,0\n}' % LONG_OVER)
AWAKE = 'print "UKRULES"'
if 'showL' not in by:
    free_ids(pg, 55, 56)
    frame = copy.deepcopy(by['field']); frame.update(n='fieldL', i=55, x=6, y=3, w=498, h=126)
    text = copy.deepcopy(by['show'])
    text.update(n='showL', i=56, x=12, y=6, w=486, h=120, font=2, txt='')      # five lines of Arial 24
    text['a'].update(xcen=0, ycen=0, isbr=1, txt_maxl=NOTE_MAX)
    at = pg['comps'].index(by['t1']) + 1        # over the strip and the title, UNDER the one-line field: a write to one never redraws the other
    pg['comps'][at:at] = [frame, text]
scripts = 0
if SHOWN_OLD in pg['ev']['preinitialize']: pg['ev']['preinitialize'] = pg['ev']['preinitialize'].replace(SHOWN_OLD, SHOWN)
for c in pg['comps']:
    for k, v in c.get('ev', {}).items():
        if SHOWN_OLD in v: c['ev'][k] = v.replace(SHOWN_OLD, SHOWN); scripts += 1
for c in pg['comps']:
    for k, v in c.get('ev', {}).items():
        if 'show.txt=' not in v or 'showL.txt=' in v: continue
        add = COPY_TAB if c['n'] == 'b201' else COPY
        lines = v.split('\n')
        if lines[-1] == AWAKE: lines[-1:] = add.split('\n') + [AWAKE]          # (hmi/keyboard_awake.py: a key's last word stays its last)
        else:
            assert c['n'] == 'tm0', c['n']
            lines += add.split('\n')
        c['ev'][k] = '\n'.join(lines); scripts += 1
if 'showL.txt=' not in pg['ev']['preinitialize']:
    assert pg['ev']['preinitialize'].endswith('\nshow.txt=input.txt')
    pg['ev']['preinitialize'] += '\n' + MODE
changed56 = save(f, raw, pg)
by = {c['n']: c for c in pg['comps']}
unique_ids(pg)
names = [c['n'] for c in pg['comps']]
assert names.index('t1') < names.index('fieldL') < names.index('showL') < names.index('field') < names.index('show')
assert by['input']['a']['txt_maxl'] == 32, 'input.txt_maxl is a NUMBER box\'s limit on this keyboard (preinitialize): it stays 32'
fl, sl = by['fieldL'], by['showL']
for o in ('b249', 'b251', 'b200', 'b0'):        # Hide, Cancel, Delete, the first key row
    b = by[o]; assert not (fl['x'] < b['x'] + b['w'] and fl['x'] + fl['w'] > b['x'] and fl['y'] < b['y'] + b['h'] and fl['y'] + fl['h'] > b['y']), 'the tall field runs into ' + o
writers = [c['n'] for c in pg['comps'] for v in c.get('ev', {}).values() if 'show.txt=' in v]
assert all('showL.txt=input.txt+"|"' in v for c in pg['comps'] for v in c.get('ev', {}).values() if 'show.txt=' in v)
assert all(c['ev']['r'].endswith(AWAKE) for c in pg['comps'] if c['t'] == 'button' and c['n'] not in ('b210', 'b251'))
assert pg['ev']['preinitialize'].count(MODE) == 1
print('page 56 keybdA: %d parts; fieldL (id %d) + showL (id %d) at x %d-%d, y %d-%d, for boxes of more than %d characters; %d scripts write the field (%d changed now)%s'
      % (len(pg['comps']), fl['i'], sl['i'], fl['x'], fl['x'] + fl['w'], fl['y'], fl['y'] + fl['h'], LONG_OVER, len(writers), scripts, '; changed now' if changed56 else ''))
