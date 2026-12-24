#!/bin/zsh
# Host test of 0.9.932 (23 Dec 2026): a dongle, and the phone app's walk through the banks. The REAL code of src/MspFc.h - the
# state of the banks, the dongle's three rules (DONGLEBANKS) and the whole hold and put-back (BANKHOLD) - is cut out, compiled
# over a pretend Rotorflight flight controller with a bank switch, and played (dev/dongle_banks_test.cpp). Then the sources are read.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC="$HERE/../src"
T=$(mktemp -d)
cut_out() { awk "/^\/\/ $1-BEGIN/{p=1} p{print} /^\/\/ $1-END/{p=0}" "$SRC/MspFc.h" > "$T/$1.h"; [[ -s "$T/$1.h" ]] || { echo "FAILED: $1 not found in src/MspFc.h"; exit 1; }; }
cut_out BANKSTATE; cut_out DONGLEBANKS; cut_out BANKHOLD
c++ -std=c++17 -Wall -Wno-unused-function -Wno-format-truncation -fsanitize=address,undefined -DSTATE_BLOCK="\"$T/BANKSTATE.h\"" -DRULES_BLOCK="\"$T/DONGLEBANKS.h\"" -DHOLD_BLOCK="\"$T/BANKHOLD.h\"" -o "$T/t" "$HERE/dongle_banks_test.cpp"
"$T/t"
bad=0
has() { grep -qF -- "$2" "$SRC/$1" && echo "PASS $1: $3" || { echo "FAIL $1: $3"; bad=1; }; }
has MspFc.h 'phonePid.heard(banks.fcPid, millis()); phoneRate.heard(banks.fcRate, millis());' "every MSP 101 tells where the flight controller is"
has WebPages.h 'const bool ownPid = dongleEnabled && phonePid.holds(banks.fcPid), ownRate = dongleEnabled && phoneRate.holds(banks.fcRate);' "the pages are not told a bank the phone itself chose - on a dongle only"
has WebPages.h 'if (dongleEnabled && fn == MSP_STATUS && bleActive && !walk && oldAppWalk.sayNo(millis())) {' "the 'no' to an old app's walk: a dongle, Bluetooth, MSP 101, not marked - nothing else"
has WebPages.h 'if (dongleEnabled && bleActive) oldAppWalk.listAsked((uint32_t)(millis() - bleConnectedAtMs), millis());' "... armed by the list of flights, over Bluetooth, on a dongle"
has WebPages.h 'const bool walk = server.hasArg("walk");' "a walk is what the app has marked, and nothing else"
has WebPages.h 'if (walk) bankHomeOf(server.arg("home").c_str(), homePid, homeRate);' "where home is: only the walk says it, read by the tested function"
has WebPages.h 'if (!bankBeforeClientRequest(fn, reqBuf, reqLen, walk, homePid, homeRate)) {' "the walk's mark reaches the bank code, and its no is heard"
has WebPages.h 'j += (banks.fcPid  == 0xFF || ownPid  ? -1 : (int)banks.fcPid);' "banks.json: the PID bank, unless the phone itself chose it"
has WebPages.h 'j += (banks.fcRate == 0xFF || ownRate ? -1 : (int)banks.fcRate);' "banks.json: the rates bank, unless the phone itself chose it"
grep -q "^constexpr uint32_t FC_ARMED_HOLD_MS     = 5000;" "$SRC/1Defs.h" && echo "PASS 1Defs.h: 'armed' counts five seconds, as in this test" || { echo "FAIL 1Defs.h: FC_ARMED_HOLD_MS is not what this test takes it for"; bad=1; }
[[ $(grep -c '/api/flights.json' "$HERE/../data/flight.html") -ge 1 && $(grep -l '/api/flights.json' "$HERE"/../data/*.html "$HERE"/../data/*.js | wc -l | tr -d ' ') == 1 ]] && echo "PASS data: only the flight page (hidden on a dongle) asks for the list of flights" || { echo "FAIL data: another page asks for the list of flights - it would be taken for the old app's backup"; bad=1; }
[[ $bad -eq 0 ]] || { echo; echo "FAILED"; exit 1; }
echo; echo "ALL PASS"
