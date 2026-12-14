#!/usr/bin/env python3
"""The transmitter's own name (Malcolm, 13 Dec 2026: "let's implement a formalised transmitter name ... There will be more than one of
each colour"; free text, "On System page one"). Page 25 OptionsView (General, 1 of 3) gets a seventh row, last, under Owner's name:
the label "Transmitter's name" and the box TxTag (30 characters, the letters keyboard), and a variable tnv = 1 by which the main board
knows that this page file HAS the box (a page file from before answers 0, and the main board then takes no name from it).
The main board's side is TXV1B include/TransmitterName.h + MenuOptions.h (B216): the name lives in the Teensy's own EEPROM.
Seven rows where six stood: each row is 38 high (was 44) at a pitch of 41 (was 48), from y 90; the row's parts keep their x and width.
Safe to run again. Run from the project: python3 hmi/txname_pages.py"""
import copy, json, os

HERE = os.path.dirname(os.path.abspath(__file__))
F = os.path.join(HERE, '..', 'sd', 'hmi', 'pages', '25.json')
OLD_Y = [90, 138, 186, 234, 282, 330]          # the six rows as they stood (pitch 48, height 44)
Y0, PITCH, H = 90, 41, 38
ROW_PARTS = {'t5', 'c0', 'Sto', 'ST', 't1', 'Pto', 't2', 't3', 't10', 'Bwn', 't11', 't4', 'n0', 'u_mode', 't6', 'TxName', 't7n', 'TxTag'}

pg = json.load(open(F))
by = {c['n']: c for c in pg['comps']}
if 'TxTag' not in by:
    for c in pg['comps']:
        if c['n'] not in ROW_PARTS: continue
        if c['n'] == 'c0':                      # the switch stood 3 below its row's top, 38 high: now 2 below, 34 high
            assert c['y'] == 93 and c['h'] == 38, c
            c['y'], c['h'] = Y0 + 2, 34; continue
        assert c['y'] in OLD_Y and c['h'] == 44, c
        c['y'], c['h'] = Y0 + OLD_Y.index(c['y']) * PITCH, H
    y = Y0 + 6 * PITCH
    label = copy.deepcopy(by['t6']); label.update(n='t7n', i=32, y=y, w=250, txt="Transmitter's name"); label['a']['txt_maxl'] = 24
    box = copy.deepcopy(by['TxName']); box.update(n='TxTag', i=33, y=y, txt=' ', ev={'p': 'keybdA.t1.txt="Transmitter\'s name"'}); box['a']['txt_maxl'] = 30
    var = copy.deepcopy(by['va0']); var.update(n='tnv', i=34, val=1)
    at = pg['comps'].index(by['TxName']) + 1
    pg['comps'][at:at] = [label, box, var]
    json.dump(pg, open(F, 'w'), indent=1)
by = {c['n']: c for c in pg['comps']}
ids = [c['i'] for c in pg['comps']]
assert len(ids) == len(set(ids)), 'two parts with one id'
assert by['TxTag']['y'] + by['TxTag']['h'] <= by['Progress']['y'], 'the new row runs into the progress bar'
assert by['tnv']['val'] == 1 and by['tnv']['sta'] == 0
print('page 25 OptionsView: %d parts; rows at y %s, %d high; TxTag at y %d (ends %d; the progress bar is at %d)'
      % (len(pg['comps']), sorted({c['y'] for c in pg['comps'] if c['n'] in ROW_PARTS and c['n'] != 'c0'}), H, by['TxTag']['y'], by['TxTag']['y'] + H, by['Progress']['y']))
