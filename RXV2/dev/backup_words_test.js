// backup_words_test.js: what the Backup & restore page says when nobody answers - the page's own code, and every reason that stands in the two apps' own source (26 Dec 2026).
// The model ARMED switches the Bluetooth off, on a dongle and on a receiver with Rotorflight. The apps only see that there is no answer and have several sentences for it. The first cure knew
// one of them; Malcolm's Pixel showed another. So: each reason is taken out of the source here, and must be in one of the two lists below. A new one fails this test until somebody decides.
const fs = require('fs'), R = __dirname + '/../..', h = fs.readFileSync(process.argv[2] || R + '/RXV2/data/rotorflight-backup.html', 'utf8'); let bad = 0, n = 0;
const ok = (what, is) => { n++; if (!is) { bad++; console.log('FAIL ' + what); } };
const cut = (from, to) => { const a = h.indexOf(from), z = h.indexOf(to, a); if (a < 0 || z < 0) { console.log('FAIL not found in the page: ' + from); process.exit(1); } return h.slice(a, z); };
const code = cut('function maybeArmed(error) {', '\n}\n') + '\n}\n' + cut('function restoreDoneText(p) {', '\n}\n') + '\n}\n';
const backup = new Function('p', code + 'const lab = {}; ' + cut("lab.textContent = '⚠️ Not backed up", 'return;') + ' return lab.textContent;');
const m = h.indexOf('writtenNames (app 4.18+/4.10+)'), s = h.indexOf('\n', m) + 1, restore = new Function('p', code + 'const lab = {}; ' + h.slice(s, h.indexOf('if (!p.error', s)) + ' return lab.textContent;');
const WHY = '\n\nWas the model armed? Then its Bluetooth is off. Disarm it first.';
const NOBODY = [/^the link was lost/, /^no answer from the receiver or dongle/, /^the flight controller gave no answer/, /^too far from the receiver/, /^could not read the flight controller's bank/, /^N reads? got no answer/];
const OTHER = [/^the model (is|was) armed/, /^the transmitter (is on|came on)/, /^there is no backup/, /^an update /, /^a Rotorflight page was/, /^the flight controller did not stay on bank/, /^on a dongle nothing is backed up by itself/, /^the backup file could not be written/,
               /NOTHING IS SAVED(?!.* — switch the model off and on)/, /^the model's bank switch moved/, /changed/, /^leave the model on|^run the restore again|^the restore/];
// the reasons, as they stand in the source: every text given to an error (or to a word that becomes one) in the backup and the restore
const reasons = (file, from, to) => { const t = fs.readFileSync(R + file, 'utf8'), a = t.indexOf(from), z = t.indexOf(to, a), out = new Set(); if (a < 0 || z < 0) { console.log('FAIL not found in ' + file + ': ' + from); process.exit(1); }
    for (const line of t.slice(a, z).split('\n')) {
        const l = line.replace(/\/\/ .*$/, '').replace(/\$\{if \(failures == 1\) "" else "s"\}|\\\(failures == 1 \? "" : "s"\)/g, 's'); if (!/ \u2014 |(snapError|restError|trouble|noAnswer|armedWords|txWords|changedWords|\berror\b)|^\s*(else|\?|:)\s/.test(l)) continue;
        for (const q of l.matchAll(/"((?:[^"\\]|\\.)*)"/g)) { const w = q[1].replace(/\\\([^)]*\)+|\$\{[^}]*\}|\$\w+/g, 'N').replace(/^N read.*? got/, 'N reads got').replace(/^NN? got/, 'N reads got'); if (/^[a-zN].* .* /.test(w) && !/^\/|^%|^GET|:\/\//.test(w)) out.add(w); }
    } return [...out]; };
const all = { Android: reasons('/RXV2App/android/RXV2App/app/src/main/java/com/messiter/rxv2/MainActivity.kt', 'private fun runRestore() {', '// A flight saved WHILE this sweep ran'), iPhone: reasons('/RXV2App/Sources/SessionCache.swift', 'final class RestoreRunner', '// A flight saved WHILE this sweep ran') };
for (const [app, list] of Object.entries(all)) {
    let contact = 0; for (const r of list) {
        const nobody = NOBODY.some(x => x.test(r)), other = OTHER.some(x => x.test(r)); ok(`${app}: a reason in neither list (or in both), decide: "${r}"`, nobody !== other); contact += nobody;
        for (const [what, say] of [['backup', backup], ['restore', restore]]) { const t = say({ ok: false, error: r, failures: 2, failed: ['PIDs', 'Rates'], warn: '' }); ok(`${app}, ${what}: "${r}" ${nobody ? 'must' : 'must not'} speak of armed`, t.endsWith(WHY) === nobody && t.includes(r)); }
    }
    ok(`${app}: all six ways of saying "nobody answers" were found (${contact})`, NOBODY.every(x => list.some(r => x.test(r)))); ok(`${app}: enough reasons found (${list.length})`, list.length >= 15);
}
for (const say of [backup, restore]) { const t = say({ ok: false, error: 'the link was lost — back up again', failures: 1, failed: ['PIDs'], warn: 'Check your bank' }); ok('the bank warning stays last', t.endsWith(WHY + '\n\n⚠️ Check your bank.')); }
ok('a good restore says nothing of it', restore({ written: 12, blind: 12, same: 90, failures: 0 }) === '✅ Checked 90 settings — the model already had every one. Nothing was changed.');
ok('as his Pixel should have said it on 26 Dec', backup({ ok: false, error: 'no answer from the receiver or dongle — move closer and back up again' }) === '⚠️ Not backed up — no answer from the receiver or dongle — move closer and back up again. The earlier backup on the phone is unchanged.' + WHY);
if (process.env.SHOW) for (const [app, list] of Object.entries(all)) { console.log(app); for (const r of list) console.log(NOBODY.some(x => x.test(r)) ? '  ARMED? ' : '         ', r); }
console.log(bad ? `FAILED: ${bad} of ${n}` : `ALL PASS (${n} checks: ${all.Android.length} reasons of the Android app, ${all.iPhone.length} of the iPhone's)`); process.exit(bad ? 1 : 0);
