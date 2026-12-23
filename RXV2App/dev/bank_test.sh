#!/bin/zsh
# The iPhone app's BankLease.swift, compiled on the Mac and tried (23 Dec 2026); then its places in the sources are looked at.
set -e
HERE=$(cd "$(dirname "$0")" && pwd); S="$HERE/../Sources"; T=$(mktemp -d)
cp "$S/BankLease.swift" "$T/"; cp "$HERE/bank_test.swift" "$T/main.swift"; swiftc -O -o "$T/t" "$T/BankLease.swift" "$T/main.swift"; "$T/t"
bad=0; has() { [[ $(grep -cF -- "$2" "$S/$1") -ge ${4:-1} ]] && echo "PASS $1: $3" || { echo "FAIL $1: $3"; bad=1; }; }
has BleSchemeHandler.swift 'if SessionPrefetcher.aboutTheBanks(path: path, method: method) {' "every page request passes the gate"
has BleSchemeHandler.swift 'if BankLease.pageWaits({ [weak self] in self?.overBluetooth(task, url: url, path: path, method: method) }) { return }' "... and waits while the banks are away"
has BleSchemeHandler.swift 'guard live.contains(ObjectIdentifier(task)) else { return }   // the page has gone meanwhile' "a page that has gone sends nothing any more (WebKit ends the app for an answer to a stopped task)"
has SessionCache.swift 'guard link.isReady, link.breaks == breaks else { lost = true' "nothing of a backup or a restore goes out on another connection" 2
has SessionCache.swift '&walk=1' "the app's own walk is marked for the board" 4
has SessionCache.swift 'let first = state() ?? state() ?? state()' "a board that does not say what it is: no walk"
has RXV2App.swift 'guard link.isReady, link.breaks == breaks else {' "nor do offline edits"
[[ $bad -eq 0 ]] || { echo "FAILED"; exit 1; }
echo "ALL PASS"
