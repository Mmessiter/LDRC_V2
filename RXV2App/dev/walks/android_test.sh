#!/bin/zsh
# The ANDROID app's REAL walks through the banks (backup, restore, offline edits) over the board's REAL bank code, on the Mac: the same scenes as walk_test.sh (iPhone), time four times faster.
#   android_test.sh [the repository's folder] [scene ...]      SHOW=1: every step of a scene; SPEED=1: true time
# Cut out as they stand: the routines of MainActivity.kt (android_cut.py), BankLease.kt and SessionCache.kt whole; the board: as in walk_test.sh. Only the clock is changed (Fast in android_main.kt).
# Kotlin's compiler, Java and org.json are Android Studio's own. NOT covered: Android itself, Bluetooth, the pages' gate (Bridge.request), a real phone.
set -e
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=${1:-$HERE/../../..}; [[ $# -gt 0 ]] && shift; ROOT=$(cd "$ROOT" && pwd); T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
AS="/Applications/Android Studio.app/Contents"; export JAVA_HOME="$AS/jbr/Contents/Home"; KC="$AS/plugins/Kotlin/kotlinc/bin/kotlinc"; JSON="$AS/plugins/grazie/lib/org.json-json.jar"
M="$ROOT/RXV2/src/MspFc.h"; A="$ROOT/RXV2App/android/RXV2App/app/src/main/java/com/messiter/rxv2"; export PAGE="$ROOT/RXV2App/webroot/rotorflight-backup.html" PAGE_SAYS="$HERE/page_says.js" WORLD="$T/world"
need() { [[ -s "$1" ]] || { echo "FAILED: $2 not found"; exit 1; }; }
need "$KC" "Android Studio's Kotlin compiler"; need "$JSON" "Android Studio's org.json"
for k in BANKSTATE DONGLEBANKS BANKHOLD; do awk "/^\/\/ $k-BEGIN/{p=1} p{print} /^\/\/ $k-END/{p=0}" "$M" > "$T/$k.h"; need "$T/$k.h" "$k in MspFc.h"; done
awk '/^inline void bankFollowTick\(\) \{/{p=1} p{print} p&&/^\}/{exit}' "$M" > "$T/FOLLOW.h"; need "$T/FOLLOW.h" "bankFollowTick in MspFc.h"
{ sed -n '/^\/\/ LINK-AGES-BEGIN/,/^\/\/ LINK-AGES-END/p' "$ROOT/RXV2/src/1Defs.h" | grep '^constexpr'; grep '^constexpr uint32_t FC_ARMED_HOLD_MS' "$ROOT/RXV2/src/1Defs.h"; grep '^constexpr uint32_t PROBE_HOLDOFF_MS' "$M"; } > "$T/TIMES.h"; need "$T/TIMES.h" "the link's ages in 1Defs.h"
c++ -std=c++17 -O1 -w -I"$HERE" -DTIMES_BLOCK="\"$T/TIMES.h\"" -DSTATE_BLOCK="\"$T/BANKSTATE.h\"" -DRULES_BLOCK="\"$T/DONGLEBANKS.h\"" -DHOLD_BLOCK="\"$T/BANKHOLD.h\"" -DFOLLOW_BLOCK="\"$T/FOLLOW.h\"" -o "$WORLD" "$HERE/world.cpp" "$HERE/world_pipe.cpp"
python3 -I "$HERE/android_cut.py" "$A/MainActivity.kt" "$T/Lifted0.kt"
fast() { sed -e 's/System\.currentTimeMillis()/Fast.now()/g' -e 's/Thread\.sleep(/Fast.sleep(/g' -e 's/latch\.await(20, java\.util\.concurrent\.TimeUnit\.SECONDS)/Fast.await(latch, 20)/g' "$1"; }
fast "$T/Lifted0.kt" > "$T/Lifted.kt"; rm "$T/Lifted0.kt"; fast "$A/SessionCache.kt" > "$T/SessionCache.kt"; fast "$A/BankLease.kt" > "$T/BankLease.kt"
if grep -n 'TimeUnit\|\.await(' "$T/Lifted.kt" | grep -v 'Fast.await\|mine.await()'; then echo "FAILED: a wait in MainActivity.kt that does not go through Fast"; exit 1; fi
awk -v d="$T" '/^package /{n++} n{print > (d "/stub" n ".kt")}' "$HERE/android_stubs.kt"
"$KC" -nowarn -cp "$JSON" -include-runtime -d "$T/walk.jar" "$T"/Lifted.kt "$T"/SessionCache.kt "$T"/BankLease.kt "$T"/stub*.kt "$HERE/android_main.kt" 2>&1 | grep -E "error:|exception" | head -20 || true; need "$T/walk.jar" "the compiled app"
walk() { "$JAVA_HOME/bin/java" -XX:TieredStopAtLevel=1 -XX:+UseSerialGC -cp "$T/walk.jar:$JSON" com.messiter.rxv2.Android_mainKt "$@"; }
if [[ $# -gt 0 ]]; then L=("$@"); else L=($(walk list)); fi
bad=0; for ((i = 1; i <= $#L; i += 10)); do pids=(); for s in ${L[$i,$((i + 9))]}; do mkdir "$T/$s"; DOCS="$T/$s" walk $s > "$T/$s.txt" 2>&1 & pids+=($!); done; for p in $pids; do wait $p || bad=$((bad + 1)); done; done
for s in $L; do cat "$T/$s.txt"; done
echo; if [[ $bad -eq 0 ]]; then echo "ALL PASS ($#L scenes)"; else echo "FAILED: $bad of $#L scenes"; exit 1; fi
