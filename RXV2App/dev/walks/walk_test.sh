#!/bin/zsh
# The iPhone app's REAL walks through the banks (backup, restore, offline edits) over the board's REAL bank code, on the Mac: 35 scenes in parallel, time six times faster.
#   walk_test.sh [the repository's folder] [scene ...]      SHOW=1: every step of a scene; SPEED=1: true time
# Cut out as they stand: RXV2/src/MspFc.h (BANKSTATE, DONGLEBANKS, BANKHOLD, bankFollowTick), the link's ages of 1Defs.h; RXV2App/Sources: SessionCache.swift and BankLease.swift whole,
# sendPendingEdits of RXV2App.swift; the last line of a restore out of rotorflight-backup.html. Only the clock is changed: Date(), Thread.sleep and .now() + n go through "Fast" (main.swift).
# NOT covered: Android (its walk is the same step for step, but it is not run here); the moment the switch needs to speak after the transmitter came on (goHome's settle); the pages and their gate (BleSchemeHandler); handleMspApi's own checks (armed, short blocks);
# Bluetooth itself, a real wire, a real phone asleep; two transmitters; a flight controller that restarts.
set -e
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=${1:-$HERE/../../..}; [[ $# -gt 0 ]] && shift; ROOT=$(cd "$ROOT" && pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
M="$ROOT/RXV2/src/MspFc.h"; S="$ROOT/RXV2App/Sources"; export PAGE="$ROOT/RXV2App/webroot/rotorflight-backup.html"
need() { [[ -s "$1" ]] || { echo "FAILED: $2 not found"; exit 1; }; }
for k in BANKSTATE DONGLEBANKS BANKHOLD; do awk "/^\/\/ $k-BEGIN/{p=1} p{print} /^\/\/ $k-END/{p=0}" "$M" > "$T/$k.h"; need "$T/$k.h" "$k in MspFc.h"; done
awk '/^inline void bankFollowTick\(\) \{/{p=1} p{print} p&&/^\}/{exit}' "$M" > "$T/FOLLOW.h"; need "$T/FOLLOW.h" "bankFollowTick in MspFc.h"
{ sed -n '/^\/\/ LINK-AGES-BEGIN/,/^\/\/ LINK-AGES-END/p' "$ROOT/RXV2/src/1Defs.h" | grep '^constexpr'; grep '^constexpr uint32_t FC_ARMED_HOLD_MS' "$ROOT/RXV2/src/1Defs.h"; grep '^constexpr uint32_t PROBE_HOLDOFF_MS' "$M"; } > "$T/TIMES.h"; need "$T/TIMES.h" "the link's ages in 1Defs.h"
c++ -std=c++17 -O1 -w -I"$HERE" -DTIMES_BLOCK="\"$T/TIMES.h\"" -DSTATE_BLOCK="\"$T/BANKSTATE.h\"" -DRULES_BLOCK="\"$T/DONGLEBANKS.h\"" -DHOLD_BLOCK="\"$T/BANKHOLD.h\"" -DFOLLOW_BLOCK="\"$T/FOLLOW.h\"" -c -o "$T/world.o" "$HERE/world.cpp" &
fast() { sed -E -e 's/([^A-Za-z_.])Date\(\)/\1Fast.now/g' -e 's/Thread\.sleep\(forTimeInterval: /Fast.sleep(/g' -e 's/\.now\(\) \+ ([0-9.]+|\([^)]*\))/.now() + Fast.s(\1)/g' "$1"; }
fast "$S/SessionCache.swift" | sed 's/FileManager.default.urls(for: .documentDirectory, in: .userDomainMask)\[0\]/URL(fileURLWithPath: ProcessInfo.processInfo.environment["DOCS"]!)/' > "$T/SessionCache.swift"; fast "$S/BankLease.swift" > "$T/BankLease.swift"
grep -q 'environment\["DOCS"\]' "$T/SessionCache.swift" || { echo "FAILED: the documents folder in SessionCache.swift"; exit 1; }
{ echo 'import Foundation
final class EditBox { var pendingEdits: [SessionCache.PendingEdit] = [], sendTotal = 0, sendDone = 0, sendShowing = false, sendResult: String? = nil }
struct EditSender { let link: BleLink; let box = EditBox(); init(link: BleLink) { self.link = link }   // (RootView, a struct with @State)
    var pendingEdits: [SessionCache.PendingEdit] { get { box.pendingEdits } nonmutating set { box.pendingEdits = newValue } }; var sendTotal: Int { get { box.sendTotal } nonmutating set { box.sendTotal = newValue } }
    var sendDone: Int { get { box.sendDone } nonmutating set { box.sendDone = newValue } }; var sendShowing: Bool { get { box.sendShowing } nonmutating set { box.sendShowing = newValue } }; var sendResult: String? { get { box.sendResult } nonmutating set { box.sendResult = newValue } }'
  fast "$S/RXV2App.swift" | awk '/^    func sendPendingEdits\(\) \{/{p=1} p{print} p&&/^    \}$/{exit}'; echo '}'; } > "$T/Edits.swift"; grep -q sendPendingEdits "$T/Edits.swift" || { echo "FAILED: sendPendingEdits in RXV2App.swift"; exit 1; }
wait; need "$T/world.o" "world.o"; swiftc -O -o "$T/walk" -import-objc-header "$HERE/world.h" "$T/SessionCache.swift" "$T/BankLease.swift" "$T/Edits.swift" "$HERE/main.swift" "$T/world.o" -lc++ -framework JavaScriptCore
if [[ $# -gt 0 ]]; then L=("$@"); else L=($("$T/walk" list)); fi
pids=(); for s in $L; do mkdir "$T/$s"; DOCS="$T/$s" "$T/walk" $s > "$T/$s.txt" 2>&1 & pids+=($!); done
bad=0; for ((i = 1; i <= $#L; ++i)); do wait $pids[$i] || bad=$((bad + 1)); cat "$T/$L[$i].txt"; done
echo; if [[ $bad -eq 0 ]]; then echo "ALL PASS ($#L scenes)"; else echo "FAILED: $bad of $#L scenes"; exit 1; fi
