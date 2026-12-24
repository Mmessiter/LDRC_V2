// page_says.js <rotorflight-backup.html> <progress JSON>: what the page writes under the button at the end of a restore - its own code, cut out of the page
const h = require('fs').readFileSync(process.argv[2], 'utf8'), a = h.indexOf('function restoreDoneText(p) {'), z = h.indexOf('\n}\n', a), m = h.indexOf('writtenNames (app 4.18+/4.10+)'), s = h.indexOf('\n', m) + 1, e = h.indexOf('if (!p.error', s);
if (a < 0 || z < 0 || m < 0 || e < 0) { console.log("FAIL the page's own code is not where it was"); process.exit(1); }
console.log(JSON.stringify(new Function('p', h.slice(a, z + 3) + ' const lab = {}; ' + h.slice(s, e) + ' return lab.textContent;')(JSON.parse(process.argv[3]))));
