#!/bin/zsh
# Host test of "a packet without channels does not wake the outputs" (20 Dec 2026, src/1Defs.h CONTROL-ALIVE), against
# the REAL code: the lines are cut out of src/ (and the transmitter's packet maker out of the TXV2 snapshot beside this
# tree), compiled with the hardware stubbed, and played by dev/empty_packet_test.cpp - every play by the rule as the
# sources have it AND by the old rule, side by side. Then the sources are read. A release gate.
#   SRC=/some/copy/src zsh dev/empty_packet_test.sh    tests a copy (the planted faults)
#   EMPTY_TEST_QUIET=1                                  only the failures, the measurements and the last lines
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC="${SRC:-$HERE/../src}"
T=$(mktemp -d)
need() { [[ -s "$1" ]] || { echo "FAILED: $2"; exit 1; }; }
awk '/^\/\/ LINK-AGES-BEGIN/{p=1} /^\/\/ LINK-AGES-END/{p=0} p' "$SRC/1Defs.h" > "$T/link.h";            need "$T/link.h" "LINK-AGES block not found in 1Defs.h"
awk '/^\/\/ CONTROL-ALIVE-BEGIN/{p=1} /^\/\/ CONTROL-ALIVE-END/{p=0} p' "$SRC/1Defs.h" > "$T/alive.h"
awk '/inline bool failsafeDrive\(\) \{/{p=1} p{print} /^}/{if(p)exit}' "$SRC/1Defs.h" > "$T/fs.h";      need "$T/fs.h" "failsafeDrive() not found in 1Defs.h"
awk '/^\/\/ SIM-NOTX-BEGIN/{p=1} p{print} /^\/\/ SIM-NOTX-END/{p=0}' "$SRC/1Defs.h" > "$T/sim.h";        need "$T/sim.h" "SIM-NOTX block not found in 1Defs.h"
awk '/^#include "1Defs.h"/{p=1; next} /^#endif \/\/ _SRC_CHANNELS_H/{p=0} p' "$SRC/Channels.h" > "$T/channels.h"; need "$T/channels.h" "the decoder not found in Channels.h"
awk '/^        rx\.packets   \+= 1;/{p=1} /^    }$/{if(p)exit} p' "$SRC/Radio.h" > "$T/route.h";          need "$T/route.h" "radioPoll's packet part not found in Radio.h"
grep -q 'loadNextAck();' "$T/route.h" && grep -q 'if (hopPending) {' "$T/route.h" || { echo "FAILED: radioPoll's packet part was cut short (no acknowledgement or no hop in it)"; exit 1; }
awk '/^    uint32_t linkRef   = /{p=1} /^    switch \(currentProtocol\) \{/{if(p)exit} p' "$SRC/Output.h" > "$T/output.h"; need "$T/output.h" "sbusTick's failsafe part not found in Output.h"
awk '/^    if \(numRadiosPresent >= 2 && bindState\.bound && rx\.lastMillis != 0 &&/{p=1} p{print} /^    }$/{if(p)exit}' "$SRC/main.cpp" > "$T/swap.h"; need "$T/swap.h" "the radio swap not found in main.cpp"
awk '/^            uint32_t linkRef = \(bindState\.bound/{p=1} p{print} /const bool lost = simGivenFailsafe/{if(p)exit}' "$SRC/main.cpp" > "$T/simlost.h"; need "$T/simlost.h" "the simulator's 'lost' not found in main.cpp"
num() { sed -n -E "s/^constexpr uint32_t $1 *= *([0-9]+);.*/\1/p" "$SRC/1Defs.h" | head -1; }
SWT=$(num RADIO_SWAP_PACKET_TIMEOUT_MS); SWC=$(num RADIO_SWAP_COOLDOWN_MS); SWD=$(num RADIO_SWAP_DEAD_RETRY_MS)
[[ -n "$SWT" && -n "$SWC" && -n "$SWD" ]] || { echo "FAILED: the RADIO_SWAP_ times not found in 1Defs.h"; exit 1; }
# The transmitter's packet maker: the public snapshot in this monorepo (TX= names another transceiver.h).
TX="${TX:-$HERE/../../TXV2/TransmitterCode/include/transceiver.h}"
[[ -f "$TX" ]] || { echo "FAILED: the transmitter's transceiver.h not found ($TX)"; exit 1; }
{ awk '/^FASTRUN void Compress\(/{p=1} p{print} /^}/{if(p)exit}' "$TX"; awk '/^FASTRUN uint8_t EncodeTheChangedChannels\(\)/{p=1} p{print} /^}/{if(p)exit}' "$TX"; } > "$T/tx.h"
grep -q 'Channel_Priority\[i\]' "$T/tx.h" && grep -q 'compressed_buf\[i + 2\]' "$T/tx.h" || { echo "FAILED: EncodeTheChangedChannels / Compress not found in $TX"; exit 1; }
ALIVE=(); [[ -s "$T/alive.h" ]] && ALIVE=(-DALIVE_BLOCK="\"$T/alive.h\"")
[[ -n "$EMPTY_TEST_BASE" || -s "$T/alive.h" ]] || { echo "FAILED: CONTROL-ALIVE block not found in 1Defs.h"; exit 1; }
c++ -std=c++17 -O1 -Wall -Werror -Wno-unused-function -Wno-unused-variable -Wno-unused-const-variable \
    -DLINK_BLOCK="\"$T/link.h\"" $ALIVE -DFS_BLOCK="\"$T/fs.h\"" -DSIM_BLOCK="\"$T/sim.h\"" -DCHANNELS_BLOCK="\"$T/channels.h\"" \
    -DROUTE_BLOCK="\"$T/route.h\"" -DOUTPUT_BLOCK="\"$T/output.h\"" -DSWAP_BLOCK="\"$T/swap.h\"" -DSIMLOST_BLOCK="\"$T/simlost.h\"" -DTX_BLOCK="\"$T/tx.h\"" \
    -DRADIO_SWAP_TIMEOUT=$SWT -DRADIO_SWAP_COOLDOWN=$SWC -DRADIO_SWAP_DEAD=$SWD -o "$T/t" "$HERE/empty_packet_test.cpp"
rc=0; "$T/t" > "$T/out" || rc=1
sed '$d' "$T/out" | sed '$d'
[[ $rc -eq 0 ]] || { echo; echo "FAILED"; exit 1; }
bad=0
ok()  { echo "PASS $1"; }
no()  { echo "FAIL $1"; bad=1; }
# The sources, read: who writes the new time, who reads it, and that the rest still goes by the radio heard.
[[ $(grep -c 'rx\.aliveMillis = ' "$SRC"/*.h "$SRC"/*.cpp | awk -F: '{s+=$2} END{print s}') -eq 1 ]] && grep -q 'rx.aliveMillis = controlAliveAfterPacket(rx.aliveMillis, rx.lastMillis, channelsTaken, OUTPUT_FAILSAFE_MS);' "$SRC/Radio.h" \
    && ok "rx.aliveMillis is written in one place: radioPoll, by the rule, with the output's own hold" || no "rx.aliveMillis must be written once, in Radio.h, by controlAliveAfterPacket(..., OUTPUT_FAILSAFE_MS)"
grep -q 'else           channelsTaken = decodeChannelData(rx.lastBytes, size);' "$SRC/Radio.h" && [[ $(grep -c 'channelsTaken = ' "$SRC/Radio.h") -eq 2 ]] \
    && ok "Radio.h: only the decoder's word says that channels were taken" || no "Radio.h: channelsTaken must be set by decodeChannelData alone"
grep -q 'uint32_t linkRef   = (bindState.bound && rx.aliveMillis) ? rx.aliveMillis' "$SRC/Output.h" && ! grep -v '^ *//' "$SRC/Output.h" | grep -q 'rx\.lastMillis' \
    && ok "Output.h: the failsafe goes by rx.aliveMillis, and nothing in it by rx.lastMillis" || no "Output.h: the failsafe must go by rx.aliveMillis only"
grep -q 'uint32_t linkRef = (bindState.bound && rx.aliveMillis) ? rx.aliveMillis' "$SRC/main.cpp" \
    && ok "main.cpp: the simulator's failsafe too" || no "main.cpp: the simulator's failsafe must go by rx.aliveMillis"
readers=$(grep -l 'aliveMillis' "$SRC"/*.h "$SRC"/*.cpp | xargs -n1 basename | LC_ALL=C sort | tr '\n' ' ')
[[ "$readers" == "1Defs.h Output.h Radio.h main.cpp " ]] && ok "nothing else reads rx.aliveMillis (1Defs.h Output.h Radio.h main.cpp)" || no "rx.aliveMillis is used in: $readers- every other reader goes by rx.lastMillis (say why before adding one)"
grep -q '^        rx.lastMillis = millis();' "$SRC/Radio.h" && ok "Radio.h: rx.lastMillis still moves with every packet (the radio heard)" || no "Radio.h: rx.lastMillis = millis() is gone"
grep -q 'rx.lastMillis != 0 &&' "$T/swap.h" && grep -q 'millis() - rx.lastMillis)     >= RADIO_SWAP_PACKET_TIMEOUT_MS' "$T/swap.h" && ok "main.cpp: the choice of radio goes by the radio heard" || no "main.cpp: the radio swap no longer goes by rx.lastMillis"
[[ $bad -eq 0 ]] || { echo; echo "FAILED"; exit 1; }
echo
echo "ALL PASS"
