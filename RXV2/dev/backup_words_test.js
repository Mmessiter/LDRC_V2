// backup_words_test.js: what the Backup & restore page says when the link was lost - its own code, cut out of the page (26 Dec 2026).
// On a dongle a lost link mostly means "the model is armed": the page must say so there, and nowhere else.
const h = require('fs').readFileSync(process.argv[2] || __dirname + '/../data/rotorflight-backup.html', 'utf8'); let bad = 0, n = 0;
const cut = (from, to) => { const a = h.indexOf(from), z = h.indexOf(to, a); if (a < 0 || z < 0) { console.log('FAIL not found in the page: ' + from); process.exit(1); } return h.slice(a, z); };
const code = cut('function dongleLost(error) {', '\n}\n') + '\n}\n' + cut('function restoreDoneText(p) {', '\n}\n') + '\n}\n';
const backup = new Function('p', 'LDRC', code + 'const lab = {}; ' + cut("lab.textContent = '⚠️ Not backed up", 'return;') + ' return lab.textContent;');
const m = h.indexOf('writtenNames (app 4.18+/4.10+)'), s = h.indexOf('\n', m) + 1, restore = new Function('p', 'LDRC', code + 'const lab = {}; ' + h.slice(s, h.indexOf('if (!p.error', s)) + ' return lab.textContent;');
const ok = (what, is) => { n++; if (!is) { bad++; console.log('FAIL ' + what); } };
const WHY = 'Was the model armed? A dongle then switches its Bluetooth off. Disarm it first.', dongle = { state: { dongle: true } }, receiver = { state: { dongle: false } }, unknown = { state: null };
const lost = ['the link was lost — back up again', 'the link was lost — back up again. Check your bank: move your bank switch once before you fly',
              'the link was lost and NOTHING IS SAVED — switch the model off and on, connect again and run the restore again', 'the link was lost while the settings were being saved — connect again and run the restore again (it looks at every one)', 'the link was lost — connect again and run the restore again'];
const other = ['the model is armed — disarm it and back up again', 'the flight controller gave no answer — is it powered and connected, and are you close enough?', 'too far from the receiver — the link kept dropping. Move within a metre and back up again', ''];
for (const say of [backup, restore]) for (const e of lost) {
    const p = { ok: false, error: e, failures: 13, failed: [], warn: '' }, was = say(p, unknown);
    ok('a dongle is told why: ' + e, say(p, dongle) === was + '\n\n' + WHY); ok('a receiver is not: ' + e, say(p, receiver) === was && !was.includes('Bluetooth'));
    ok('the bank warning stays last: ' + e, say({ ...p, warn: 'Check your bank' }, dongle) === was + '\n\n' + WHY + '\n\n⚠️ Check your bank.');
}
for (const say of [backup, restore]) for (const e of other) ok('another reason stands alone: ' + e, !say({ ok: false, error: e, failures: 1, failed: ['PIDs'], warn: '' }, dongle).includes('Bluetooth'));
ok('a good restore says nothing of it', restore({ written: 12, blind: 12, same: 90, failures: 0 }, dongle) === '✅ Checked 90 settings — the model already had every one. Nothing was changed.');
ok('the words themselves', backup({ ok: false, error: lost[0] }, dongle) === '⚠️ Not backed up — the link was lost — back up again. The earlier backup on the phone is unchanged.\n\n' + WHY);
console.log(bad ? `FAILED: ${bad} of ${n}` : `ALL PASS (${n} checks)`); process.exit(bad ? 1 : 0);
