# android_cut.py <MainActivity.kt> <out.kt>: the Android app's own walks, cut out word for word - backup (prefetchSession), restore (runRestore), offline edits (sendPendingEdits), their requests (bleOn ...)
# and the two lines that tell the page how they stand. Fails loudly when one of them is not found.
import re, sys
s = open(sys.argv[1], encoding='utf-8').read()
def braces(i):                                   # from i to the brace that closes the first one behind it (strings and comments skipped)
    n = 0; k = i; started = False
    while k < len(s):
        if s.startswith('//', k): k = s.index('\n', k); continue
        if s.startswith('/*', k): k = s.index('*/', k) + 2; continue
        if s.startswith('"""', k): k = s.index('"""', k + 3) + 3; continue
        c = s[k]
        if c == '"':
            k += 1
            while s[k] != '"':
                if s[k] == '\\': k += 2; continue
                if s.startswith('${', k):
                    d = 1; k += 2
                    while d: d += (s[k] == '{') - (s[k] == '}'); k += 1
                    continue
                k += 1
            k += 1; continue
        if c == "'": k += 2 if s[k + 1] != '\\' else 3; k += 1; continue
        if c == '{': n += 1; started = True
        if c == '}':
            n -= 1
            if started and n == 0: return k + 1
        k += 1
def one(a):
    if s.count(a) != 1: sys.exit('FAILED: %d times in MainActivity.kt: %s' % (s.count(a), a))
    return s.index(a)
def fn(head): i = one(head); return s[i:braces(i)]
def line(head):
    m = [l for l in s.split('\n') if l.strip().startswith(head)]
    if len(m) != 1: sys.exit('FAILED: %d lines in MainActivity.kt begin with: %s' % (len(m), head))
    return m[0]
fields = [l for l in s.split('\n') if re.match(r'\s*@Volatile (private )?var (rest|snap|ota)|\s*@Volatile private var (prefetchRunning|pendingExplicit|restoreUseMine|connectedName|bleRefusal)|\s*private var snapAgain|\s*private val snapLock', l)]
body = fields + [line('private fun pageMspQuiet()'), line('private fun otaBusy()'), line('private fun txHeardIn('), line('private fun saysArmed()'), line('private fun bleSyncQuiet(')]
body += [fn(h) for h in ('private fun runRestore() {', 'private fun prefetchSession(', 'private fun sendPendingEdits(', 'private fun bleOn(', 'private fun bleSyncCoded(')]
i = one('val names = restFailed.joinToString'); j = s.index('}}")\n', i) + 4; rest = s[i:j].replace('answer(', 'return (')
i = one('else "{\\"phase\\":\\"$snapPhase\\"') + 5; snap = s[i:s.index('\n', i)]
open(sys.argv[2], 'w', encoding='utf-8').write('''// CUT OUT of MainActivity.kt by android_cut.py - do not edit
package com.messiter.rxv2
import org.json.JSONObject
class Lifted(private val ble: Rxv2Ble) {
    private fun runOnUiThread(f: () -> Unit) { Ui.post(f) }
    private fun sayCheckBank(words: String) { note("CHECK YOUR BANK is shown: " + words) }
    private fun followFetch(method: String, p: String, h: Map<String, String>, b: ByteArray?, hops: Int, cb: (kotlin.Result<Rxv2Ble.Response>) -> Unit) = ble.request(method, p, h, b, -1, cb)
    fun backup() = prefetchSession(fast = true, explicit = true)
    fun restore() { restoreUseMine = null; runRestore() }
    fun edits(e: List<SessionCache.PendingEdit>) = sendPendingEdits(e)
    fun backupSays(): String = ''' + snap + '''
    fun restoreSays(): String {
        ''' + rest + '''
    }
''' + '\n'.join(body) + '\n}\n')
