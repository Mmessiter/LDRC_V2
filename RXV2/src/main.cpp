// LockDownRadioControl — Receiver V2  ::  main.cpp
//
// This is the single compilation unit for the RXV2 firmware. It includes the
// per-subsystem headers (1Defs.h must always come first so globals are
// declared), then defines setup() / loop().
//
// Module layout (mirrors v1's single-cpp + many-h pattern):
//   1Defs.h        — pin map, version, enums, structs, all globals
//   Storage.h      — NVS bind + WiFi-credential helpers
//   Channels.h     — 16-channel decompression + decode
//   Output.h       — SBUS/CRSF/IBUS/PPM/FBUS frame builders + drivers
//   Telemetry.h    — CRSF/FBUS/IBUS2 inbound parsers
//   Radio.h        — nRF24L01+ self-test, dual-radio, bind, ack rotation
//   Network.h      — STA/AP state machine, OTA, mDNS, heartbeat
//   WebPages.h     — HTTP handlers + page chrome
//
// Web pages serve their shared stylesheet from LittleFS at /style.css; an
// embedded fallback exists in WebPages.h in case the filesystem doesn't mount.
// Edit data/style.css and push with `pio run -e xiao_ota -t uploadfs`.
//
//*********************************************************************

#include "esp_ota_ops.h"
#include "1Defs.h"
#include "Storage.h"
#include "Channels.h"
#include "Output.h"
#include "Telemetry.h"
#include "Radio.h"
#include "FlightLog.h"
#include "Network.h"
#include "MspBridge.h"
#include "MspFc.h"
#include "RcInput.h"        // simulator interface: decode a receiver on the wire (0.9.757)
#include "SimUsb.h"         // before WebPages.h — the firmware web pages call SimUSB::getMap/setMap
#include "BleConfig.h"      // before WebPages.h — WebPages routes through the BLE/WiFi router
#include "WebPages.h"
#include "BlackboxCheck.h"  // after WebPages.h: registers its own routes, uses serveLittleFsFile (0.9.661)

//*********************************************************************
//  D4 external status LED  (2-radio boards only)
//*********************************************************************
// A user LED on the D4 pad shows link state at a glance:
//   OFF       = bound but no link (receiver not hearing the transmitter)
//   ON        = bound + receiving  (connected, ready to fly)
//   2 Hz flash= binding (unbound, listening for a transmitter)
// D4 is Radio3's CE on the triple-radio PCB, so we only take the pad over when
// radio 3 is ABSENT (auto-detected) — triple-radio boards are left untouched.
static bool statusLedEnabled = false;

static inline void statusLedWrite(bool on) {
    digitalWrite(PIN_STATUS_LED, (on == STATUS_LED_ACTIVE_HIGH) ? HIGH : LOW);
}

// Is anything connected to a pad? Pull it up and read, pull it down and
// read: a pad nothing drives follows our own pull both ways; a receiver's
// output pin holds its level regardless (SBUS idles LOW, CRSF idles HIGH).
// Five samples each way over a millisecond so a passing data bit cannot
// fake an open wire. Only the pull resistors are touched - the UART's
// routing to D5 is left alone (0.9.772, the simulator interface wire finder).
#include <driver/gpio.h>
static bool padFloats(uint8_t pin) {
    const gpio_num_t g = (gpio_num_t)pin;
    bool up = true, dn = true;
    gpio_set_pull_mode(g, GPIO_PULLUP_ONLY);
    for (int i = 0; i < 5; i++) { delayMicroseconds(200); if (gpio_get_level(g) != 1) up = false; }
    gpio_set_pull_mode(g, GPIO_PULLDOWN_ONLY);
    for (int i = 0; i < 5; i++) { delayMicroseconds(200); if (gpio_get_level(g) != 0) dn = false; }
    return up && dn;
}

// Level changes on a pad over a short window - the simulator interface's
// wire finder (0.9.767, see the sim-if block in loop()).
static uint32_t countEdges(uint8_t pin, uint32_t windowUs) {
    uint32_t n = 0;
    int last = digitalRead(pin);
    const uint32_t t0 = micros();
    while ((uint32_t)(micros() - t0) < windowUs) {
        const int v = digitalRead(pin);
        if (v != last) { n++; last = v; }
    }
    return n;
}

// Is a RECEIVER talking on D5? Listens only — the UART is opened with no TX
// pin, so D6 stays silent throughout. Returns true the moment one of CRSF,
// SBUS, IBUS or PPM locks (0.9.812, automatic role).
//
// LISTENING IS THE SAFE TEST, so it goes first. A flight controller's MSP
// port says nothing until it is asked, while a receiver chatters at once —
// and transmitting on D6 to find a flight controller would push bytes into
// whatever the crossed lead has on that pin. On an RXV1 that pin is an
// OUTPUT (Malcolm 2026-09-19: "if no flight controller on serial it must be
// sim interface" — true, but listen before you speak).
static bool listenForReceiverOnD5(uint32_t forMs) {
    g_rcIn.begin(PIN_FC_RX, &Serial1);
    const uint32_t t0 = millis();
    while ((uint32_t)(millis() - t0) < forMs) {
        g_rcIn.update();
        if (g_rcIn.linkUp()) return true;      // leave the UART as it is: the caller commits
        delay(1);
    }
    Serial1.end();
    return false;
}

static void statusLedBegin() {                     // call after detectAllRadios()
    // D4 is free only when radio 3 is gone - and the external LED that lives
    // on it is a RECEIVER-PCB feature. A bare XIAO (dongle, simulator
    // interface) has nothing on D4 and must never drive it: DongleSim's
    // receiver wire turned out to be on the D4 pad (2026-09-18), and the
    // receiver's TX was driving against this output.
    statusLedEnabled = !radioPresent[2] && numRadiosPresent > 0;
    if (statusLedEnabled) { pinMode(PIN_STATUS_LED, OUTPUT); statusLedWrite(false); }
}

static void statusLedTick() {                      // call every loop()
    if (!statusLedEnabled) return;
    static uint32_t nextEdge = 0;
    static bool     flashOn  = false;
    const uint32_t now = millis();
    if (!bindState.bound) {                        // binding — 2 Hz square wave
        if ((int32_t)(now - nextEdge) >= 0) {
            flashOn = !flashOn;
            statusLedWrite(flashOn);
            nextEdge = now + 250;                  // 250 ms half-period = 2 Hz
        }
        return;
    }
    nextEdge = 0; flashOn = false;                 // reset flash phase for the next unbind
    const bool linkAlive = rx.lastMillis && (uint32_t)(now - rx.lastMillis) < 500;
    statusLedWrite(linkAlive);                     // ON = connected, OFF = disconnected
}

//*********************************************************************
//  setup() — one-time boot sequence
//*********************************************************************

void setup() {
    pinMode(LED_PIN, OUTPUT);
    ledOff();

    Serial.begin(115200);
    // Make USB-CDC writes non-blocking when no host is attached — otherwise
    // every printf can stall up to 20 s waiting for a reader, which delays
    // the entire boot sequence (radio self-test, WiFi, AP fallback all push back).
    // Only the USB-CDC `Serial` has setTxTimeoutMs(); under TinyUSB builds
    // (ARDUINO_USB_CDC_ON_BOOT=0, the S3 sim-capable envs) `Serial` is UART0,
    // which has no such method — and a hardware UART never blocks on a reader.
#if ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);
#endif
    delay(200);
    Serial.printf("\n\n=== %s ===\n", FW_VERSION);
    bootMillis = millis();

    buildDays = computeBuildDays();
    Serial.printf("[id] build %s -> %u days since 2020-01-01\n", __DATE__, (unsigned)buildDays);

    // Pre-link channel defaults — what we output BEFORE a transmitter has ever
    // connected (e.g. the receiver powered up on the bench with the TX off).
    // NOT all-1500: to an FC that reads as a centred, *armed* link (AUX/arm
    // switches sitting at mid), so a heli FC tries to stabilise and the
    // swashplate dances unhappily. Instead boot into a SAFE / disarmed posture:
    //   ch1-5 (idx 0-4) = 1500  → cyclic/yaw centred, throttle/collective mid
    //   ch6-16 (idx 5-15) = 500 → all AUX low, so any arm/mode switch reads OFF
    // Being disarmed, nothing spins regardless of the throttle channel. Once a
    // TX connects these are overwritten by real values; on signal loss AFTER a
    // link the channels HOLD their last value instead (see Channels.h/Output.h).
    for (uint8_t i = 0; i < 16; ++i) channelMicros[i] = (i < 5) ? 1500 : 500;
    // SAFETY: never boot with the throttle at mid-stick. Until the TX is
    // heard, the throttle channel is pinned low (Output.h keeps it there).
    // The hold itself is applied by the output tick (Output.h,
    // applyPreLinkHolds) - it needs the FC's learned throttle channel and the
    // thr_ch setting, both loaded below once NVS is open, and it runs before
    // the first frame is sent.

    // Log WHY we booted — the blackbox story starts here. Distinguishes a
    // normal power-up from the silent self-reboots that matter: BROWNOUT
    // (supply sagged — suspect the BEC/wiring), PANIC/WDT (firmware crash),
    // SW (deliberate ESP.restart). Diagnosing the 2026-07-02 "receiver fell
    // off WiFi when the TX came on" incident needed exactly this line.
    {
        esp_reset_reason_t rr = esp_reset_reason();
        const char* rs = rr == ESP_RST_POWERON  ? "power-on"
                       : rr == ESP_RST_SW       ? "software restart"
                       : rr == ESP_RST_PANIC    ? "CRASH (panic)"
                       : rr == ESP_RST_INT_WDT  ? "CRASH (int watchdog)"
                       : rr == ESP_RST_TASK_WDT ? "CRASH (task watchdog)"
                       : rr == ESP_RST_WDT      ? "CRASH (other watchdog)"
                       : rr == ESP_RST_BROWNOUT ? "BROWNOUT (supply sagged!)"
                       : rr == ESP_RST_DEEPSLEEP? "deep-sleep wake"
                       : "other";
        char b[64];
        snprintf(b, sizeof(b), "Boot (%s)", rs);
        if (rr == ESP_RST_PANIC && usbCrumbMagic == 0x55B0C0DE && usbCrumbPhase) {
            static const char* PH[] = {"-", "USB data callback", "USB drain", "USB feed to MSP parser", "USB open", "USB send", "USB new device"};
            snprintf(b, sizeof(b), "CRASH was inside: %s (%lu bytes)", PH[usbCrumbPhase < 7 ? usbCrumbPhase : 0], (unsigned long)usbCrumbLen);
        }
        usbCrumbPhase = 0; usbCrumbMagic = 0x55B0C0DE;
        events.add(b);   // "Boot (…)" or, after a USB-path panic, the step it was in
        Serial.printf("[boot] reset reason: %s (%d)\n", rs, (int)rr);
    }

    prefs.begin(NVS_NAMESPACE, false);

    // Boot ALWAYS comes up on the guaranteed-disarmed generic default above
    // (ch1-5=1500, AUX low) — NEVER the captured failsafe values, which may have
    // the arm/safety switch in the OFF (armed) position and would make the FC
    // unhappy / unsafe at power-up. The captured failsafe is for in-flight signal
    // loss only (loaded here so it's available if/when we wire that path).
    loadFailsafeFromNvs();

    // Head-speed gear ratio (motor:head). 1.0 = direct drive.
    gearRatio = prefs.getFloat(NVS_KEY_GEAR_RATIO, 1.0f);
    vbatPin      = prefs.isKey(NVS_KEY_VBAT_PIN)   ? prefs.getUChar(NVS_KEY_VBAT_PIN, 0)      : 0;
    vbatRatio    = prefs.isKey(NVS_KEY_VBAT_RATIO) ? prefs.getFloat(NVS_KEY_VBAT_RATIO, 23.0f) : 23.0f;
    vbatCellsCfg = prefs.isKey(NVS_KEY_VBAT_CELLS) ? prefs.getUChar(NVS_KEY_VBAT_CELLS, 0)    : 0;
    if (vbatCellsCfg > 4 && (vbatCellsCfg & 1)) ++vbatCellsCfg;   // (0.9.896: a 5, 7, 9 or 11 saved before is read as the even count above)
    if (vbatCellsCfg > 12) vbatCellsCfg = 12;
    if (vbatPin != 0 && vbatPin != 9) vbatPin = 0;   // D9 only — the sole free pad (D4 is the status LED)
    vbatInit();
    // The pilot's throttle channel. Read HERE, after prefs.begin (0.9.835):
    // from 0.9.230 it was read before NVS was open, so isKey() always said no
    // and every receiver booted on channel 3 whatever was saved - Black
    // Thunder 2 lost its thr_ch 5 at the very next restart (2026-09-24).
    throttleChannel = prefs.isKey(NVS_KEY_THR_CH) ? prefs.getUChar(NVS_KEY_THR_CH, 3) : 3;
    if (throttleChannel > 16) throttleChannel = 3;
    armingChannel = prefs.isKey(NVS_KEY_ARM_CH) ? prefs.getUChar(NVS_KEY_ARM_CH, 0) : 0;
    // Governor throttle watch (0.9.551): what the FC told us last time, so a
    // TX-on boot (never allowed to probe) can still judge the flight.
    fcInfo.throttleCh = prefs.isKey(NVS_KEY_FC_THR_CH)   ? prefs.getUChar(NVS_KEY_FC_THR_CH, 0)      : 0;
    fcInfo.govMode    = prefs.isKey(NVS_KEY_FC_GOV_MODE) ? prefs.getUChar(NVS_KEY_FC_GOV_MODE, 0xFF) : 0xFF;
    govThrParkedPct   = prefs.isKey(NVS_KEY_GOV_THR_PARKED) ? prefs.getUChar(NVS_KEY_GOV_THR_PARKED, 0) : 0;
    govThrMaxPct      = prefs.isKey(NVS_KEY_GOV_THR_MAX) ? prefs.getUChar(NVS_KEY_GOV_THR_MAX, 0)    : 0;
    if (fcInfo.throttleCh > 16) fcInfo.throttleCh = 0;
    // 0.9.926: the pre-link posture again, now that NVS is open - by the channel map the flight controller answered last
    // time, so with the arm switch on channel 5 (ExpressLRS order) channel 5 starts LOW, not centred (Output.h
    // bootDefaultMicros). No map kept: exactly the posture set above.
    if (prefs.getBytesLength(NVS_KEY_FC_RCMAP) == 8) { prefs.getBytes(NVS_KEY_FC_RCMAP, bootMapNvs, 8); bootMapNvsLen = 8; }
    for (uint8_t i = 0; i < 16; ++i) channelMicros[i] = bootDefaultMicros(i);
    // Telemetry speed + the last good telemetry setup (0.9.563): the
    // preference the pages apply, and the image the guard puts back when the
    // FC's copy turns up empty (MspFc.h is included after Storage.h, so the
    // goodness check is repeated here: rate, ratio, at least one sensor).
    fcInfo.telemSpeedPref = prefs.isKey(NVS_KEY_FC_TELEM_SPEED) ? (prefs.getUChar(NVS_KEY_FC_TELEM_SPEED, 1) ? 1 : 0) : 1;
    fcInfo.banksShown     = prefs.getUChar(NVS_KEY_BANKS_SHOWN, 0);
    if (fcInfo.banksShown > 6) fcInfo.banksShown = 0;    // junk reads as "all of them"
    {   // the transmitter's bank count (0.9.904): the count in the low nibble, bit 4 = its rates follow its banks
        const uint8_t t = prefs.getUChar(NVS_KEY_TX_BANKS, 0), n = t & 0x0F;
        fcInfo.txBanks = (n >= 2 && n <= 6) ? n : 0;
        fcInfo.txRatesFollow = fcInfo.txBanks && (t & 0x10);
    }
    if (prefs.isKey(NVS_KEY_FC_TELEM_GOOD) && prefs.getBytesLength(NVS_KEY_FC_TELEM_GOOD) == 52) {
        prefs.getBytes(NVS_KEY_FC_TELEM_GOOD, fcInfo.telemGood, 52);
        bool sensors = false;
        for (uint8_t i = 12; i < 52; i++) if (fcInfo.telemGood[i]) { sensors = true; break; }
        fcInfo.telemGoodValid = sensors && (fcInfo.telemGood[8] | fcInfo.telemGood[9]) && (fcInfo.telemGood[10] | fcInfo.telemGood[11]);
    }
    autoFlyEnabled = prefs.isKey(NVS_KEY_AUTOFLY) ? (prefs.getUChar(NVS_KEY_AUTOFLY, 1) != 0) : true;
    gapMinMs = prefs.isKey(NVS_KEY_GAP_MIN) ? prefs.getUChar(NVS_KEY_GAP_MIN, 5) : 5;
    tzOffsetMin = prefs.isKey(NVS_KEY_TZ_MIN) ? prefs.getShort(NVS_KEY_TZ_MIN, 0) : 0;
    tuneEditGen      = prefs.isKey(NVS_KEY_EDIT_GEN) ? prefs.getUShort(NVS_KEY_EDIT_GEN, 0) : 0;
    tuneFlightsSince = prefs.isKey(NVS_KEY_FLT_SINCE_EDIT) ? prefs.getULong(NVS_KEY_FLT_SINCE_EDIT, 0) : 0;
    txClockOffKnown = prefs.isKey(NVS_KEY_TX_OFF_S);
    txClockOffS     = txClockOffKnown ? prefs.getInt(NVS_KEY_TX_OFF_S, 0) : 0;
    if (armingChannel > 16) armingChannel = 0;
    apAutoEnabled = prefs.isKey(NVS_KEY_AP_AUTO) && prefs.getBool(NVS_KEY_AP_AUTO, false);
    if (gearRatio < 0.1f || gearRatio > 100.0f) gearRatio = 1.0f;

    //*****************************************************************
    // NVS state report — surfaces silent data loss the moment it
    // happens. WiFi creds, bind state and proto should all survive
    // OTA/uploadfs; if any of them show "(none)" right after an
    // update, the OTA disturbed NVS rather than just the firmware/FS
    // partitions and the user shouldn't have to guess why the chip
    // is in AP mode.
    //*****************************************************************
    {
        String ssid     = prefs.isKey(NVS_KEY_SSID) ? prefs.getString(NVS_KEY_SSID, "") : "";
        bool   haveSsid = ssid.length() > 0;
        bool   havePass = prefs.isKey(NVS_KEY_PASS) && prefs.getString(NVS_KEY_PASS, "").length() > 0;
        size_t pipeLen  = prefs.isKey(NVS_KEY_PIPE) ? prefs.getBytesLength(NVS_KEY_PIPE) : 0;
        bool   haveProto = prefs.isKey(NVS_KEY_PROTO);
        Serial.printf("[nvs] ssid=%s pass=%s bind_pipe=%s proto=%s\n",
                      haveSsid   ? ssid.c_str() : "(none)",
                      havePass   ? "set" : "(none)",
                      pipeLen == 5 ? "stored" : "(none)",
                      haveProto  ? "set" : "(default)");
        // Also push the same summary to the in-RAM event log so it shows
        // up on /blackbox without needing a USB serial cable. Users can
        // confirm at a glance whether WiFi creds and bind state survived
        // a reboot instead of guessing from the chip's mode.
        char buf[80];
        snprintf(buf, sizeof(buf), "NVS: ssid=%s pass=%s bind=%s",
                 haveSsid  ? ssid.c_str() : "NONE",
                 havePass  ? "yes" : "NO",
                 pipeLen == 5 ? "yes" : "NO");
        events.add(buf);
        // 0.9.706: record WHAT is running and from WHERE, every boot. Malcolm
        // has twice been re-offered an update straight after taking one; if
        // that is a firmware write that did not stick, the running version and
        // partition here say so at a glance, on /blackbox, with no cable.
        { const esp_partition_t* run = esp_ota_get_running_partition();
          char vb[110];
          snprintf(vb, sizeof(vb), "Running %s from %s", FW_VERSION, run ? run->label : "?");
          events.add(vb); }
        if (!haveSsid) {
            events.add("Boot: no WiFi SSID in NVS — AP mode");
        }
    }

    //*****************************************************************
    // Mount LittleFS so web pages can serve assets from /data
    //*****************************************************************
    // A web-files flash that never finished (power lost, link died mid-image)
    // leaves a half-new/half-old partition that MOUNTS — and hangs loop() for
    // good on the first page read (Goblin 2026-09-03). The flag was set before
    // the first byte went in and is cleared only once the image committed
    // (fsFlashBegan/fsFlashEnded, WebPages.h): set here means wipe, don't mount.
    if (prefs.getUChar(NVS_KEY_FS_DIRTY, 0)) {
        // BOOT LOOP, and the whole reason a failed update "bricked" DongleSim
        // (2026-09-18, after an OTA at -83 dBm): LittleFS.format() passes the
        // Arduino wrapper's partitionLabel_ to esp_littlefs_format(), which
        // asserts on NULL - and partitionLabel_ is only set INSIDE begin()
        // (default "spiffs"). Calling format() first therefore crashed on
        // every boot, for ever, recoverable only by a USB reflash. Mount
        // first: it binds the label, and a failure here is fine and expected.
        LittleFS.begin(false);
        LittleFS.format();
        prefs.remove(NVS_KEY_FS_MD5);      // no fingerprint → the next update flashes the pages again
        prefs.putUChar(NVS_KEY_FS_DIRTY, 0);
        Serial.println("[fs] half-written LittleFS image wiped (update never finished)");
        events.add("Web files were half-written at the last update — wiped; update again for the pages");
    }
    if (LittleFS.begin(true)) {     // formatOnFail=true — wipes & formats if corrupt
        littleFsMounted = true;
        Serial.printf("[fs] LittleFS mounted, %u/%u bytes used\n",
                      (unsigned)LittleFS.usedBytes(), (unsigned)LittleFS.totalBytes());
        // Flight-ring head (2026-08-01). First boot on ring firmware migrates
        // the legacy rotation layout (flt0=newest, fltN older) into ring
        // positions for head=0 (older flights live at 19,18,...). Boot-time
        // renames are harmless — no link exists yet.
        // Previous boot's persisted event tail becomes /evprev.txt.
        if (LittleFS.exists("/evcur.txt")) {
            LittleFS.remove("/evprev.txt");
            LittleFS.rename("/evcur.txt", "/evprev.txt");
        }
        adjCacheLoad();   // the flight controller's adjustment lines as last seen (0.9.880)
        if (prefs.isKey(NVS_KEY_FLT_HEAD)) {
            fltHead = prefs.getUChar(NVS_KEY_FLT_HEAD, 0) % FLIGHT_KEEP;
        } else {
            for (uint8_t i = 1; i < FLIGHT_KEEP; ++i) {
                char mig[16]; snprintf(mig, sizeof(mig), "/mig%u.bin", i);
                if (LittleFS.exists(flightPath(i))) LittleFS.rename(flightPath(i), mig);
            }
            for (uint8_t i = 1; i < FLIGHT_KEEP; ++i) {
                char mig[16]; snprintf(mig, sizeof(mig), "/mig%u.bin", i);
                if (LittleFS.exists(mig))
                    LittleFS.rename(mig, flightPath((uint8_t)(FLIGHT_KEEP - i)));
            }
            fltHead = 0;
            prefs.putUChar(NVS_KEY_FLT_HEAD, fltHead);
            Serial.println("[fs] flight slots migrated to ring layout");
        }
    } else {
        littleFsMounted = false;
        Serial.println("[fs] LittleFS mount failed — using embedded fallback assets");
        events.add("LittleFS mount failed");
    }

    //*****************************************************************
    // Config-reboot fast path — one-shot flag set by the web UI when it
    // reboots to apply a setting (protocol, sim, WiFi, name…). The user is
    // at the phone in config mode, NOT flying, so come straight back to WiFi:
    // skip the 1 s RF window and never drop to fly-mode on a stray packet.
    // This is the "reboot takes forever to come back" fix.
    // MUST be consumed BEFORE the quick-boot counter below: a deliberate web
    // reboot is proof the firmware ran fine, so it must not count towards the
    // crash-loop threshold (three fast "save & reboot" taps used to trip
    // recovery and silently overwrite the user's protocol with SBUS).
    //*****************************************************************
    bool cfgReboot = prefs.isKey(NVS_KEY_CFG_REBOOT) && prefs.getUChar(NVS_KEY_CFG_REBOOT, 0);
    if (cfgReboot) {
        prefs.putUChar(NVS_KEY_CFG_REBOOT, 0);   // consume the one-shot
        forceWifiMode = true;
        if (prefs.getUChar(NVS_KEY_OTA_BLE, 0)) {   // the update came over Bluetooth: let the phone confirm before the STA join
            prefs.putUChar(NVS_KEY_OTA_BLE, 0);
            staHoldUntilMs = millis() + 20000;
            events.add("Update asked for over Bluetooth: WiFi join held 20 s so the phone can confirm first");
        }
        Serial.println("[boot] config reboot — bringing WiFi up immediately (no RF window)");
    }
    // A WiFi update that never finished (download stalled → task watchdog
    // reboot, or the power went mid-download) leaves this flag set. The OTA
    // slot only switches on a completed Update.end(), so we are still on the
    // previous firmware — say so in the blackbox instead of a bare "CRASH".
    if (prefs.getUChar(NVS_KEY_OTA_BUSY, 0)) {
        prefs.putUChar(NVS_KEY_OTA_BUSY, 0);
        events.add("Last WiFi update did not finish (stalled or interrupted) — firmware unchanged");
        Serial.println("[boot] previous WiFi update did not finish — firmware unchanged");
    }
    // One-shot Scorpion catcher (armed by the ESC settings page before a
    // battery pull): the receiver polls MSP 217 itself during the ESC's
    // post-power-on listen window, so the phone's WiFi rejoin speed no
    // longer decides whether the settings appear.
    // Only a POWER boot consumes the flag: a software restart (OTA, config
    // reboot) doesn't restart the ESC, so polling then would just waste the
    // one shot — the flag stays pending for the real battery pull. The RF
    // window is NOT skipped: a transmitter heard at boot cancels the catcher
    // (escCatchTick), so a stale flag can never freeze the ESC's telemetry
    // at a field power-up.
    if (prefs.isKey(NVS_KEY_ESC_CATCH) && prefs.getUChar(NVS_KEY_ESC_CATCH, 0)) {
        esp_reset_reason_t rr = esp_reset_reason();
        if (rr == ESP_RST_POWERON || rr == ESP_RST_BROWNOUT || rr == ESP_RST_UNKNOWN) {
            prefs.putUChar(NVS_KEY_ESC_CATCH, 0);
            escCatchArmed = true;
            Serial.println("[boot] ESC catcher armed — polling MSP 217 until ~14 s");
            events.add("ESC catcher armed (one-shot)");
        } else {
            Serial.println("[boot] ESC catcher: not a power-on — kept for the next one");
            events.add("ESC catcher: kept for the next power-on");
        }
    }

    //*****************************************************************
    // Quick-boot escape hatch — three quick reboots forces WiFi + SBUS
    //*****************************************************************
    // Recovers cleanly from a protocol selection that's crashing the chip in
    // a reboot loop.
    bool protoSafeBoot = false;
    if (!cfgReboot) {
        uint8_t cnt = prefs.isKey(NVS_KEY_BOOT_COUNT) ? prefs.getUChar(NVS_KEY_BOOT_COUNT, 0) : 0;
        cnt++;
        prefs.putUChar(NVS_KEY_BOOT_COUNT, cnt);
        if (cnt >= QUICK_BOOT_THRESHOLD) {
            forceWifiMode = true;
            prefs.putUChar(NVS_KEY_BOOT_COUNT, 0);
            // RAM-ONLY safe protocol for THIS boot — never rewrite the user's
            // saved choice (Malcolm 2026-08-05: bench battery-pulls added up
            // to a silent CRSF→SBUS flip on Black-Thunder-2). If a protocol
            // driver truly crash-loops, every boot re-trips this and stays
            // usable; a false alarm costs one odd boot, not a setting.
            protoSafeBoot = true;
            Serial.printf("[boot] %u quick boots — WiFi forced, CRSF this boot (saved protocol kept)\n", cnt);
            events.add("Recovery: WiFi forced, CRSF this boot (saved protocol kept)");
        } else {
            Serial.printf("[boot] quick-boot counter: %u/%u\n", cnt, QUICK_BOOT_THRESHOLD);
        }
    }

    //*****************************************************************
    // Load saved output protocol (fresh NVS defaults to CRSF)
    //*****************************************************************
    {
        uint8_t p = prefs.isKey(NVS_KEY_PROTO) ? prefs.getUChar(NVS_KEY_PROTO, PROTO_DEFAULT) : PROTO_DEFAULT;
        if (p > PROTO_MAX) p = PROTO_DEFAULT;
        // Recovery boot: RAM-only fall-back to the DEFAULT protocol — CRSF,
        // the fleet's language (Malcolm 2026-08-05: "the ultimate default
        // should be CRSF"). WiFi being forced up is the actual rescue.
        if (protoSafeBoot) p = PROTO_DEFAULT;
        currentProtocol = (Protocol)p;
        ppmInverted = prefs.isKey(NVS_KEY_PPM_INV) ? (prefs.getUChar(NVS_KEY_PPM_INV, 0) != 0) : false;
        uint8_t chz = prefs.isKey(NVS_KEY_CRSF_HZ) ? prefs.getUChar(NVS_KEY_CRSF_HZ, 250) : 250;
        crsfRateHz = (chz == 50 || chz == 100) ? chz : 250;
        fcTelemetryEnabled = !prefs.isKey(NVS_KEY_FC_TELEM) || prefs.getUChar(NVS_KEY_FC_TELEM, 1) != 0;
        if (!fcTelemetryEnabled && currentProtocol == PROTO_CRSF && (fcInfo.throttleCh >= 1 || fcInfo.govMode != 0xFF)) {
            // (0.9.919) A Rotorflight flight controller was seen on this line before (its throttle channel or governor mode are
            // remembered): the switch goes back ON by itself. An old firmware unticked it whenever the Transmitter channels page
            // was saved (Black Thunder 1, 5 Nov 2026: no volts or RPM, the receiver's own failsafe, the collective held low at a
            // power-up without the transmitter). Unticking it on purpose (Protocol page) forgets the flight controller, so this
            // never undoes that.
            fcTelemetryEnabled = true;
            prefs.putUChar(NVS_KEY_FC_TELEM, 1);
            events.add("FC on this line: switched ON by itself - a Rotorflight flight controller was seen here before");
        }
        if (!fcTelemetryEnabled)
            Serial.printf("[out] FC telemetry DISABLED — ignoring telemetry-line input, no Rotorflight probes\n");
        if (currentProtocol == PROTO_CRSF)
            Serial.printf("[out] CRSF frame rate = %u Hz\n", crsfRateHz);
        Serial.printf("[out] protocol = %s — %s  (PPM polarity: %s)\n",
                      protocolName(currentProtocol), protocolDesc(currentProtocol),
                      ppmInverted ? "negative (idle HIGH)" : "positive (idle LOW)");
    }
    // Sim mode (driving a PC simulator over USB) must NOT also drive a real
    // flight controller — so when it's on we skip output-driver setup entirely:
    // nothing is ever configured or sent on the D6 output pin. Read the flag
    // here, before any output init, so the decision is made once.
    simEnabled = prefs.isKey(NVS_KEY_SIM) ? (prefs.getUChar(NVS_KEY_SIM, 0) != 0) : false;
    simSpoolEnabled  = prefs.isKey(NVS_KEY_SIM_SPOOL)   ? (prefs.getUChar(NVS_KEY_SIM_SPOOL, 0) != 0) : false;
    simSpoolSeconds  = prefs.isKey(NVS_KEY_SIM_SPOOL_S) ? prefs.getUChar(NVS_KEY_SIM_SPOOL_S, 8) : 8;
    simTorqueUs      = prefs.isKey(NVS_KEY_SIM_TORQUE)  ? prefs.getShort(NVS_KEY_SIM_TORQUE, -120) : -120;
    simRudderChannel = prefs.isKey(NVS_KEY_SIM_RUD_CH)  ? prefs.getUChar(NVS_KEY_SIM_RUD_CH, 4) : 4;
    simMotorChannel  = prefs.isKey(NVS_KEY_SIM_MOT_CH)  ? prefs.getUChar(NVS_KEY_SIM_MOT_CH, 0) : 0;
    simMotorInverted = prefs.isKey(NVS_KEY_SIM_MOT_INV) ? (prefs.getUChar(NVS_KEY_SIM_MOT_INV, 0) != 0) : false;
    simSpoolPulse    = prefs.isKey(NVS_KEY_SIM_PULSE)   ? (prefs.getUChar(NVS_KEY_SIM_PULSE, 0) != 0) : false;
    simSpoolPulseMs  = prefs.isKey(NVS_KEY_SIM_PULSEMS) ? prefs.getUShort(NVS_KEY_SIM_PULSEMS, 250) : 250;
    if (simSpoolPulseMs < 50)   simSpoolPulseMs = 50;
    if (simSpoolPulseMs > 1000) simSpoolPulseMs = 1000;
    if (simSpoolSeconds < 1) simSpoolSeconds = 1;
    if (simSpoolSeconds > 60) simSpoolSeconds = 60;
    // Count the transceivers FIRST (moved up from after the bind restore):
    // Malcolm 2026-09-08 - "on detecting zero transceivers, it puts itself
    // into dongle mode". A bare XIAO is a dongle by nature; a receiver
    // whose radios have died cannot fly anyway, and the home page says so.
    // THE UPDATE RECORD, judged (0.9.813): an install that reached "restarting"
    // and came back as the version it wanted WORKED - say so, and keep saying
    // so until something else is installed. Anything else stopped where the
    // record says it stopped.
    {
        updFrom  = prefs.getString(NVS_KEY_UPD_FROM, "");
        updTo    = prefs.getString(NVS_KEY_UPD_TO, "");
        updStage = prefs.getUChar(NVS_KEY_UPD_STAGE, UPD_NONE);
        if (updStage == UPD_REBOOTING) {
            // Target known: did we become it? Target unknown (a URL the record
            // could not read a name from): did the version change at all? A
            // record must not call a good install a failure (0.9.826).
            const bool arrived = updTo.length() ? (String(FW_VERSION).indexOf(updTo) >= 0)
                                                : (updFrom.length() && updFrom != FW_VERSION);
            updStage = arrived ? UPD_DONE : UPD_FAILED;
            updJustDone = arrived;
            prefs.putUChar(NVS_KEY_UPD_STAGE, updStage);
            // A transmitter-ordered install (0.9.864) left "did not take" pending: the judge's word replaces it.
            if (prefs.getUChar(NVS_KEY_RXU_OUTCOME, RXO_NONE) == RXO_DID_NOT_TAKE)
                prefs.putUChar(NVS_KEY_RXU_OUTCOME, arrived ? RXO_DONE : RXO_DID_NOT_TAKE);
            char m[EventLog::MSG_LEN];
            snprintf(m, sizeof(m), arrived ? "Update DONE: %.40s is running" : "Update did NOT take: still on %.40s",
                     arrived ? FW_VERSION : FW_VERSION);
            events.add(m);
        }
        rxUpdOutcome = prefs.getUChar(NVS_KEY_RXU_OUTCOME, RXO_NONE);   // told to the transmitter in telemetry item 40
    }
    runRadioSelfTest();
    detectAllRadios();       // probes slots 1/2/3 independently; sets radioPresent[] + numRadiosPresent
    dongleMode    = prefs.isKey(NVS_KEY_DONGLE) ? prefs.getUChar(NVS_KEY_DONGLE, 0) : 0;
    if (dongleMode > 3) dongleMode = 0;
    // Mode 3 = simulator interface: the sim path, fed from the WIRE instead of
    // the radio (0.9.757). Turning simEnabled on here also keeps it out of
    // dongleEnabled below, silences the FC output pin, and lights up every
    // existing sim page - one flag, no new branches downstream.
    // A board WITH radios is a receiver whatever its saved mode says (0.9.778,
    // pre-flight review): the dongle page refuses mode 3 on such a board, but
    // a chip moved from a dongle lead onto a receiver PCB would otherwise come
    // up silent to the flight controller and never arm.
    simIfEnabled  = (dongleMode == 3) && numRadiosPresent == 0;
    if (dongleMode == 3 && numRadiosPresent > 0) events.add("Saved as a simulator interface but transceivers are fitted - running as a receiver");
    if (simIfEnabled) simEnabled = true;
    // AUTOMATIC ROLE (0.9.812, Malcolm: "the switch between Rotorflight
    // dongle and Simulator interface can and ought to be automatic"). With no
    // transceivers this board is one or the other, and it can tell which:
    // listen on D5 first (passive), and only call itself a dongle when
    // nothing is talking there. This runs BEFORE the USB is brought up,
    // because the USB role - joystick or host - is fixed at boot.
    roleAuto = (dongleMode == 0) && numRadiosPresent == 0 && !simEnabled;
    if (roleAuto) {
        // A receiver heard last run earns a longer listen: its transmitter
        // may simply be off at this moment (the hint is cleared either way).
        const bool hinted = prefs.getUChar(NVS_KEY_SIMIF_HINT, 0) != 0;
        if (listenForReceiverOnD5(hinted ? 6000 : 2600)) {
            simIfEnabled = true;
            simEnabled   = true;
            prefs.putUChar(NVS_KEY_SIMIF_HINT, 1);
            char m[110];
            snprintf(m, sizeof(m), "Simulator interface chosen by itself: %s on D5, %u channels",
                     g_rcIn.protocolName(), (unsigned)g_rcIn.channelCount());
            events.add(m);
        } else {
            prefs.putUChar(NVS_KEY_SIMIF_HINT, 0);
            events.add("Nothing talking on D5 - starting as a Rotorflight dongle (it listens again if that is wrong)");
        }
    }
    dongleEnabled = (dongleMode == 1) || (dongleMode == 0 && numRadiosPresent == 0 && !simEnabled);
    dongleAuto    = dongleEnabled && dongleMode == 0;
    dongleBaud    = prefs.isKey(NVS_KEY_DONGLE_BAUD) ? prefs.getUInt(NVS_KEY_DONGLE_BAUD, 115200) : 115200;
    if (dongleBaud < 9600 || dongleBaud > 2000000) dongleBaud = 115200;
    if (simEnabled) {
        Serial.println("[sim] simulator mode — flight-controller output DISABLED (D6 stays silent)");
        events.add("Sim mode: FC output disabled");
        if (simIfEnabled) {
            // The receiver's signal arrives on D5 - the same pin (and the same
            // lead) a dongle listens to a flight controller on. Auto-detects
            // CRSF / SBUS / IBUS / PPM; D6 is left alone.
            g_rcIn.begin(PIN_FC_RX, &Serial1);
            Serial.println("[simif] simulator interface: decoding a receiver on D5 (CRSF/SBUS/IBUS/PPM)");
            events.add("Simulator interface: listening to a receiver on D5, USB joystick to the computer");
        }
    } else if (dongleEnabled) {
        // Rotorflight dongle: D5 = FC TX, D6 = FC RX, plain MSP, no channels.
        Serial1.setRxBufferSize(2048);
        Serial1.begin(dongleBaud, SERIAL_8N1, PIN_FC_RX, PIN_SBUS_TX, false);
        UsbHostMsp::begin();   // 0.9.615: a flight controller on the USB socket is adopted automatically (MSP over USB)
        Serial.printf("[dongle] Rotorflight dongle mode: plain MSP on D5/D6 at %lu baud, no RC output\n", (unsigned long)dongleBaud);
        { char m[120]; snprintf(m, sizeof(m), "Dongle mode%s: plain MSP to the flight controller at %lu baud (no radio, no channel output)",
                                dongleAuto ? " (no transceivers found)" : " (set to always)", (unsigned long)dongleBaud); events.add(m); }
    } else {
        configureOutputDriver(currentProtocol);
        // 0.9.639: a receiver hosts a flight controller on its USB socket exactly as the
        // dongle does. 0.9.687 (Malcolm: "our code can discover for itself if a USB cable
        // is connected"): no setting at all - the socket is always ready, and a flight
        // controller plugged into it is adopted. Never in sim mode: the socket is then
        // the simulator's joystick. Nothing else changes - the CRSF line still carries
        // the channels and telemetry; only MSP moves to the cable while an FC is on it.
        usbFcEnabled = true;
        if (UsbHostMsp::begin()) events.add("USB socket: a flight controller plugged into it is used for Rotorflight setup");
    }

    //*****************************************************************
    // Bind state — restore from NVS if previously bound
    //*****************************************************************
    loadBindFromNvs();
    if (bindState.bound) {
        char buf[80];
        snprintf(buf, sizeof(buf), "Restored bind %02X %02X %02X %02X %02X from NVS",
                 bindState.pipe[0], bindState.pipe[1], bindState.pipe[2], bindState.pipe[3], bindState.pipe[4]);
        events.add(buf);
    }

    //*****************************************************************
    // Board ID — captured once on first boot, persisted forever
    //*****************************************************************
    // Guarantees the MAC bytes we report to the TX during bind never change
    // between reboots, so the transmitter's auto-model-select can be left ON.
    if (prefs.isKey(NVS_KEY_BOARD_ID) && prefs.getBytesLength(NVS_KEY_BOARD_ID) == 6) {
        prefs.getBytes(NVS_KEY_BOARD_ID, boardMac, 6);
        Serial.println("[id] board MAC loaded from NVS (stable across reboots)");
    } else {
        esp_read_mac(boardMac, ESP_MAC_WIFI_STA);
        prefs.putBytes(NVS_KEY_BOARD_ID, boardMac, 6);
        Serial.println("[id] board MAC captured from chip and saved to NVS");
    }
    Serial.printf("[id] board MAC %02X:%02X:%02X:%02X:%02X:%02X\n",
                  boardMac[0], boardMac[1], boardMac[2],
                  boardMac[3], boardMac[4], boardMac[5]);

    //*****************************************************************
    // Model name → AP SSID, mDNS hostname, page titles
    //*****************************************************************
    // Defaults to "RXV2-XXXX" using last-4-hex of the board MAC so
    // every receiver out of the box has a unique, non-colliding name.
    // The user can override via the front page; their friendly name
    // then drives both the WiFi visibility (AP SSID + hostname) and
    // the page titles right across the web UI.
    g_effectiveName = effectiveName();
    g_hostname      = hostnameFromName(g_effectiveName);
    Serial.printf("[id] model name = '%s'  hostname = '%s.local'\n",
                  g_effectiveName.c_str(), g_hostname.c_str());

    //*****************************************************************
    // "Drive simulator over USB" — bring up the USB HID joystick fed from the
    // channels we receive (S3/TinyUSB builds only; a no-op on the C3). simEnabled
    // was read above (where it also gated the FC output). Sim mode PERSISTS across
    // reboots — it's a deliberate choice toggled from the home page, not reset by
    // a power-cycle. Uses the per-unit model name as the USB serial so the sim
    // keeps its calibration.
    //*****************************************************************
    if (simEnabled) {
        SimUSB::begin(g_effectiveName.c_str());
        // Apply any saved channel remap (from the /map page); the default stands otherwise.
        uint8_t sm[8]; bool sr[8] = { false };
        if (prefs.isKey(NVS_KEY_SIM_MAP) && prefs.getBytes(NVS_KEY_SIM_MAP, sm, 8) == 8) {
            uint8_t rb[8] = { 0 };
            bool haveR = prefs.isKey(NVS_KEY_SIM_REV) && prefs.getBytes(NVS_KEY_SIM_REV, rb, 8) == 8;
            for (uint8_t i = 0; i < 8; i++) sr[i] = haveR ? (rb[i] != 0) : false;
            SimUSB::setMap(sm, sr);
        }
        Serial.println("[sim] USB joystick ON — driving the simulator from received channels");
        events.add("Sim-over-USB: joystick active");
    }

    //*****************************************************************
    // Radio bring-up
    //*****************************************************************
    // (radio self-test + detection now run before the dongle decision, above)
    radioBeginListenV1();
    statusLedBegin();        // D4 status LED — only if radio 3 is absent

    //*****************************************************************
    // Register HTTP routes (server.begin() is deferred to onWifiConnected()
    // or startApMode() — calling it before WiFi is up panics LwIP).
    //*****************************************************************
    registerWebRoutes();
    BbCheck::registerRoutes();   // /rotorflight-filtercheck + /api/blackbox/* (0.9.661)

    //*****************************************************************
    // BLE stack up-front (silent — no advertising until WiFi config
    // mode). Igniting the BT controller later, while WiFi is mid-
    // connect, aborts in the IDF coexistence layer (0.9.207 bootloop).
    //*****************************************************************
    bleInitOnce();
    // ...and START ADVERTISING now, before any TX link exists. The BT
    // radio's first keying (one-shot calibration burst) deafens the
    // nRF24s for ~1 s — done lazily at "TX heard" it landed mid-session
    // and was every blackbox's mystery 1 s longest gap (convicted by the
    // gap breadcrumbs, 2026-07-23). Paid here it happens before the
    // first packet. The boot-window/fly rules are unchanged: netStep
    // still closes this window 30 s after a TX is heard (bleStop, or
    // fly-quiet for a connected client), and later bleStart() calls are
    // no-ops while already advertising.
    bleStart();

    //*****************************************************************
    // Net state machine — RF discovery window unless forced to WiFi
    //*****************************************************************
    if (forceWifiMode) {
        Serial.println("[net] force-WiFi requested, skipping RF window");
        startWifiStation();
    } else if (DEV_KEEP_WIFI || simEnabled || dongleEnabled) {
        // Keep WiFi on (skip the RF-detect window) for development (DEV_KEEP_WIFI)
        // OR whenever we're driving a simulator — sim sessions want the web UI
        // reachable the whole time, and the ~5% frame-rate cost of WiFi coexistence
        // doesn't matter on the bench. Real flight (not sim) falls through to the
        // RF window below, so it gets WiFi-off / 501 Hz automatically.
        Serial.printf("[net] %s — skipping RF window, WiFi on\n",
                      simEnabled ? "sim mode" : dongleEnabled ? "dongle mode" : "DEV_KEEP_WIFI");
        events.add(simEnabled ? "Sim mode: WiFi kept on" : dongleEnabled ? "Dongle mode: WiFi and Bluetooth on" : "DEV mode: WiFi forced on");
        startWifiStation();
    } else if (numRadiosPresent == 0) {
        // No radios at all (bare chip / dev board / unpopulated PCB): it can
        // never hear a real TX, so never sit in the RF window waiting — bring
        // WiFi up immediately so the board is always reachable for config/OTA.
        Serial.println("[net] no radios present — WiFi on immediately");
        events.add("No radios — WiFi on");
        startWifiStation();
    } else {
        netMode       = NET_WAITING_RF;
        netStateStart = millis();
        Serial.printf("[net] waiting up to %u ms for TX before bringing up WiFi\n",
                      (unsigned)RF_WINDOW_MS);
        events.add("Boot window: listening for TX...");
    }
}

//*********************************************************************
//  loop() — main service loop
//*********************************************************************

//*********************************************************************
//  Low-battery guardian (Malcolm 2026-07-28, after the supper-and-a-film
//  pack fatality: the buck-boost kept the RX alive while the LiPo sank
//  beyond rescue). Two stages, crash-safety first:
//    <= 3.50 V/cell : the app shows a MASSIVE warning (page-side, from
//                     the vbat figures already in state.json).
//    <= 3.30 V/cell : IF the model is provably forgotten — channels
//                     dead-still for 2 minutes, not being flown, not
//                     armed — save the flight and DEEP SLEEP. A flying
//                     model always moves its channels, so sleep can
//                     never fire mid-air; wake = power-cycle.
//*********************************************************************
constexpr float    BATT_SLEEP_PER_CELL = 3.30f;
constexpr uint32_t BATT_STILL_MS       = 120000;   // channels still this long = forgotten
constexpr uint16_t BATT_MOVE_US        = 12;       // movement threshold per channel

static void batteryGuardTick() {
    if (dongleEnabled) return;   // a dongle carries no flight pack of its own to guard, and must never sleep in a model
    static uint16_t snap[16] = {0};
    static uint32_t belowSinceMs = 0;
    const uint32_t now = millis();

    bool moved = false;
    for (uint8_t i = 0; i < 16; ++i) {
        uint16_t v = channelMicros[i];
        if ((v > snap[i] ? v - snap[i] : snap[i] - v) > BATT_MOVE_US) { moved = true; snap[i] = v; }
    }
    if (moved || !lastChMoveMs) lastChMoveMs = now;   // shared: battery guardian + quiet-moment flight save

    if (vbatVolts < 3.0f) { belowSinceMs = 0; return; }   // no/implausible sensor
    // Cell count — the same rule as the pages (LDRC.packCells): the user's
    // setting while it is physically possible (no cell above 4.35 V); else
    // 12S or 6S when the voltage fits one at 3.0-4.35 V a cell (helicopters
    // fly 6S or 12S with very few exceptions — Malcolm 2026-09-25; this is
    // what lets a flat 12S be caught at all); else the fewest cells that keep
    // each at or below 4.3 V, even above 4S. A rare 10S pack can read as a
    // low 12S — the guardian still only acts on a FORGOTTEN model (still 2
    // min, not flown, not armed), and a saved cell count ends the guessing.
    // (The old guess stopped at 6 cells: a 12S pack read 7.5 V/cell and was
    // never protected.)
    uint8_t cells = vbatCellsCfg;
    if (!cells || vbatVolts / cells > 4.35f) {
        if (vbatVolts >= 36.0f && vbatVolts <= 52.2f)      cells = 12;
        else if (vbatVolts >= 18.0f && vbatVolts <= 26.1f) cells = 6;
        else {
            int n = (int)ceilf(vbatVolts / 4.3f);
            if (n < 1) n = 1;
            if (n > 4 && (n & 1)) n++;
            cells = (uint8_t)n;
        }
    }
    float perCell = vbatVolts / cells;

    // The armed check reuses the flight-save definition of armed.
    bool armed = (armingChannel >= 1 && armingChannel <= 16) &&
                 (channelMicros[armingChannel - 1] > 1500);
    bool still = (uint32_t)(now - lastChMoveMs) >= BATT_STILL_MS;

    if (perCell <= BATT_SLEEP_PER_CELL && still && !beingFlown && !armed) {
        if (!belowSinceMs) belowSinceMs = now;
        if ((uint32_t)(now - belowSinceMs) >= 10000) {     // sustained, not a sag blip
            events.add("Battery guardian: deep sleep to save the pack");
            saveFlightToLittleFS();                        // keep the record (no-op if trivial)
            delay(50);
            esp_deep_sleep_start();                        // wake = power-cycle
        }
    } else belowSinceMs = 0;
}

void loop() {
    // Diagnostic: loop frequency + worst-case iteration time, so we can tell a CPU /
    // servicing stall (low Hz, or a big max) from an RF problem (high Hz, frames just
    // not arriving). Folded into g_loopHz / g_loopMaxUs once a second.
    {
        static uint32_t loopCount = 0, lastRateMs = 0, lastLoopUs = 0, maxUs = 0;
        static const char* maxOpName = "";
        static uint32_t maxOpUs = 0;
        uint32_t nowUs = micros();
        if (lastLoopUs) {
            uint32_t dt = nowUs - lastLoopUs;
            // g_stallOp* describe the iteration that just ENDED (reset below).
            if (dt > maxUs) { maxUs = dt; maxOpName = g_stallOpName; maxOpUs = g_stallOpUs; }
            // DIAG (0.9.145): a single loop iteration >50ms means the loop was
            // blocked (e.g. WiFi reconnect) — long enough to pause CRSF/SBUS
            // output and make the FC see RX-loss (the flash). Logged with the
            // duration so we can line it up against "WiFi dropped" etc.
            // 0.9.551: ...and with the NAME of the slowest timed call, so the
            // culprit is in the log rather than a guessing game (Goblin's
            // "little jump every minute or two at the table").
            if (dt > 50000) {
                char b[EventLog::MSG_LEN];
                if (g_stallOpUs >= 5000) {
                    // A web or BLE stall names the request it was answering (2026-10-27: "ble 1200ms" and
                    // "http 551ms" were the flight list, found only by timing every page by hand).
                    char req[56] = "";
                    if (strcmp(g_stallOpName, "ble") == 0 && g_bleLastPath[0])
                        snprintf(req, sizeof(req), ": %s", g_bleLastPath);
                    else if (strcmp(g_stallOpName, "http") == 0 && g_bleRouter.uri().length())
                        snprintf(req, sizeof(req), ": %s", g_bleRouter.uri().c_str());
                    snprintf(b, sizeof(b), "DIAG LOOP-STALL %lums (%s %lums%s)",
                             (unsigned long)(dt / 1000), g_stallOpName,
                             (unsigned long)(g_stallOpUs / 1000), req);
                }
                else
                    snprintf(b, sizeof(b), "DIAG LOOP-STALL %lums (outside timed calls: WiFi/BLE task or flash)",
                             (unsigned long)(dt / 1000));
                events.add(b);
            }
        }
        g_stallOpUs = 0; g_stallOpName = "";      // fresh slate for this iteration
        lastLoopUs = nowUs;
        loopCount++;
        if ((uint32_t)(millis() - lastRateMs) >= 1000) {
            g_loopHz = loopCount; g_loopMaxUs = maxUs;
            g_loopMaxOpName = maxOpName; g_loopMaxOpUs = maxOpUs;
            loopCount = 0; maxUs = 0; maxOpName = ""; maxOpUs = 0; lastRateMs = millis();
        }
    }

    if (otaStarted) { StallScope s("ota"); ArduinoOTA.handle(); }
    // Server runs whenever the HTTP listener is bound, regardless of
    // STA state. From v0.9.51 the chip runs AP+STA in parallel, so
    // the web UI is reachable via the soft-AP even while STA is still
    // (re)connecting to home WiFi.
    if (httpServerStarted) {
        StallScope s("http");
        server.handleClient();
    }
    { StallScope s("ble"); blePoll(); }   // execute + stream any pending BLE config request (same task as HTTP)
    {
        // Receiver: hands off while ANY transmitter link is live (pre-flight
        // or in flight) - the watchdog only works on a bench with the TX off
        // or at home. Dongle: only while the FC says disarmed.
        const bool linkLiveNow = rx.lastMillis && (uint32_t)(millis() - rx.lastMillis) < 1000;
        const bool wdAllowed = dongleEnabled ? !fcInfo.armed : !linkLiveNow;
        // Dongle: an app left in the background is dropped after 3 min of
        // silence (a foreground app talks every few seconds); receiver: 10 min.
        StallScope s("blewd"); bleWatchdogTick(wdAllowed, dongleEnabled ? 3UL * 60UL * 1000UL : 10UL * 60UL * 1000UL);
        // Dongle forensics (Malcolm 2026-09-10, twice "not advertising until
        // I rebooted it" with nothing on record): keep the event log through
        // a power-cycle - persist on every BLE connect/disconnect or watchdog
        // action, and every 5 min while new events exist. Dongle only, FC
        // disarmed only (a flash write is ~10 ms) - never on a receiver.
        static uint32_t evSeen = 0, connSeen = 0, lastPersistMs = 0;
        const uint32_t wdNow = bleAdvRestarts + blePhantomClears + bleIdleDrops + bleConnEvents;
        if (dongleEnabled && !fcInfo.armed) {
            const bool trigger = (wdNow != connSeen) ||
                                 (events.added != evSeen && (uint32_t)(millis() - lastPersistMs) > 5UL * 60UL * 1000UL);
            if (trigger) { connSeen = wdNow; evSeen = events.added; lastPersistMs = millis(); StallScope p("evPersist"); eventsPersist(); }
        }
    }

    { StallScope s("radio"); radioPoll(); }
    if (simEnabled) {
        // Sim mode: the ONLY output is the USB composite device. Skip ALL flight-
        // controller work — no RC output frames, no telemetry, no MSP — so a real
        // model can't be flown from sim mode, and the loop stays lean.
        //
        // Failsafe posture must be applied HERE: sbusTick() — the only other
        // place the captured positions are driven — never runs in sim mode, so
        // the sim previously froze at the last stick values when the TX went
        // off (which looked exactly like "failsafe never saved"). Same
        // link-age rule as sbusTick. (Until 0.9.924 the same everConnected
        // gate too: a no-TX boot kept the start-up defaults - right for a
        // real model, wrong for a simulator, see below.)
        // 0.9.924: and FROM THE START - a simulator has nothing to arm, so the saved positions are given before any
        // transmitter is heard too (1Defs.h SIM-NOTX: a restart with the transmitter off started the sim's motor).
        {
            static bool simFsPosture = false;
            // (20 Dec 2026: rx.aliveMillis, as sbusTick - a packet without channels does not end the sim's failsafe either)
            uint32_t linkRef = (bindState.bound && rx.aliveMillis) ? rx.aliveMillis
                                                                   : lastChannelDataMs;
            const bool everHeard = lastChannelDataMs != 0;
            const bool lost = simGivenFailsafe(everHeard, (uint32_t)(millis() - linkRef), OUTPUT_FAILSAFE_MS);
            const bool driven = lost && failsafeDrive();   // B29: the ticked channels only
            if (driven) {
                if (!simFsPosture) { simFsPosture = true;
                    events.add(everHeard ? "Signal lost — sim driven to failsafe positions"
                                         : "No transmitter yet — sim held at the saved failsafe positions"); }
            } else if (simFsPosture && !lost) {
                simFsPosture = false;
                events.add("Link restored — sim left failsafe posture");
            }
            // No failsafe saved: at least the motor the spool-up knows of stays off until a transmitter is heard.
            const uint16_t offUs = simMotorOffUs(everHeard, driven, simMotorChannel, simMotorInverted);
            if (offUs) {
                channelMicros[simMotorChannel - 1] = offUs;
                static bool said = false;
                if (!said) { said = true; events.add("No transmitter yet — sim motor channel held at OFF"); }
            }
        }
        // Spool-up realism (Malcolm 2026-08-17, for neXt autorotation
        // practice — "Klaus would be impressed"): leaving the throttle-hold
        // bank must not snap the sim to full head speed with infinite
        // acceleration and no torque. Throttle RISES are rate-limited like
        // a real governor; drops stay instant (entering the auto is
        // unchanged). While the head is accelerating, the rudder gets a
        // torque stab (signed, so it works for either rotor direction),
        // fading out over the last stretch of the spool as the governor
        // "catches up". All of it lives on a private copy — the real
        // channel data is untouched.
        // Simulator interface (0.9.757): the channels come from the RECEIVER
        // on the wire, not from a radio this board has not got. Fills
        // channelMicros[] exactly where radioPoll() would, so everything
        // below - spool-up realism, the axis map, the camera keys - is
        // unchanged. On a failsafe frame we simply stop updating: the last
        // good values hold, which is what a sim wants.
        if (simIfEnabled) {
            g_rcIn.update();
            // Lock and loss go to the event log (0.9.762): the first bench test
            // (Malcolm, SBUS: "no evidence that it was" detected) left nothing
            // to read back. Only on a change, so it cannot flood.
            static RcProtocol simIfSeen = RC_NONE;
            const RcProtocol simIfNow = g_rcIn.linkUp() ? g_rcIn.protocol() : RC_NONE;
            if (simIfNow != simIfSeen) {
                simIfSeen = simIfNow;
                char m[110];
                if (simIfNow != RC_NONE)
                    snprintf(m, sizeof(m), "Simulator interface: %s from the receiver on D5, %u channels",
                             g_rcIn.protocolName(), (unsigned)g_rcIn.channelCount());
                else
                    snprintf(m, sizeof(m), "Simulator interface: receiver signal lost on D5 - searching again (%lu bytes seen so far)",
                             (unsigned long)g_rcIn.bytesSeen());
                events.add(m);
            }
            // Wire finder (0.9.767). First bench test: bytes arrived but no
            // frame ever parsed, with an RXV1 (SBUS) AND an RXV2 (CRSF) as the
            // source - the signature of a wire on the NEIGHBOURING pad, with
            // D5 hearing only crosstalk, or of a poor ground. So while nothing
            // is recognised, count level changes on D4, D5 and D6 for 40 ms
            // each, every 5 s, and let the page name the pad that carries the
            // signal. D4 is the status LED's output on a radio-less board: it
            // is borrowed as an input for the window and handed straight back.
            // Bench role only: a 120 ms stall every 5 s never touches a model.
            // ONLY when the wire is utterly silent (0.9.814). This census takes
            // D5 over as a plain pin for ~300 ms to count edges, which is fatal
            // to a protocol trying to lock: after a momentary loss it stalled
            // the loop 308 ms every 5 s and CRSF took 107 SECONDS to come back
            // (Malcolm 2026-09-20: "not yet getting data through the USB").
            // Its job is answering "nothing is arriving at all - which pad is
            // the wire on?", so bytesSeen() == 0 is exactly when it earns its
            // keep; once bytes arrive, the per-candidate tallies and the raw
            // hex tell the story without touching the pin.
            if (!g_rcIn.linkUp() && g_rcIn.bytesSeen() == 0) {
                static uint32_t lastCensusMs = 0;
                if ((uint32_t)(millis() - lastCensusMs) > 5000) {
                    lastCensusMs = millis();
                    // 100 ms windows (0.9.771): slow signals - a servo pulse
                    // every 20 ms - need room to show; a floating pad is held
                    // down so it cannot invent edges of its own (the first
                    // census read 41-89 phantom edges on an unwired D4).
                    // Pull-UP, not down (0.9.773): with a crossed lead the
                    // dongle's D6 sits on the receiver's own UART input, and a
                    // pull-down there is a permanent break on that receiver.
                    // Idle-high is what a UART line expects; a floating pad
                    // still reads steady, so no phantom edges either way.
                    pinMode(PIN_STATUS_LED, INPUT_PULLUP);
                    simIfEdges[0] = countEdges(PIN_STATUS_LED, 100000);
                    simIfFloat[0] = padFloats(PIN_STATUS_LED);
                    if (statusLedEnabled) pinMode(PIN_STATUS_LED, OUTPUT);   // never on a bare board (see statusLedBegin)
                    else gpio_set_pull_mode((gpio_num_t)PIN_STATUS_LED, GPIO_PULLUP_ONLY);
                    simIfEdges[1] = countEdges(PIN_FC_RX, 100000);     // the UART's own pin reads as a GPIO input too
                    simIfFloat[1] = padFloats(PIN_FC_RX);
                    gpio_set_pull_mode((gpio_num_t)PIN_FC_RX, GPIO_PULLUP_ONLY);   // back to the UART driver's own default
                    pinMode(PIN_SBUS_TX, INPUT_PULLUP);                 // D6 is unused in this role (the console is USB)
                    simIfEdges[2] = countEdges(PIN_SBUS_TX, 100000);
                    simIfFloat[2] = padFloats(PIN_SBUS_TX);
                    gpio_set_pull_mode((gpio_num_t)PIN_SBUS_TX, GPIO_PULLUP_ONLY);
                }
            }
            if (g_rcIn.linkUp() && !g_rcIn.failsafe()) {
                const uint8_t n = g_rcIn.channelCount() < 16 ? g_rcIn.channelCount() : 16;
                for (uint8_t i = 0; i < n; ++i) channelMicros[i] = g_rcIn.channelUs(i);
                // Freshness for the pages (0.9.774): View channels judges a
                // signal by age_ms = now - lastChannelDataMs, which only the
                // radio path stamped - so a wire-fed board showed live values
                // under "No RC signal" (Malcolm 2026-09-18). Nothing on a
                // bare board reads this for flight; sbusTick never runs here.
                lastChannelDataMs = millis();
            }
        }
        static uint16_t simTx[16];
        for (uint8_t i = 0; i < 16; ++i) simTx[i] = channelMicros[i];
        if (simSpoolEnabled && simMotorChannel >= 1 && simMotorChannel <= 16) {
            static float    spoolThr    = -1.0f;    // -1 = take first commanded value
            static uint32_t lastSpoolMs = 0;
            static uint32_t cutStartMs  = 0;        // when the power was chopped (0 = not cut)
            static float    spoolRateUs = 0.0f;     // µs/s chosen when THIS spool began
            uint32_t nowMs = millis();
            float dt = lastSpoolMs ? (uint32_t)(nowMs - lastSpoolMs) / 1000.0f : 0.0f;
            if (dt > 0.25f) dt = 0.25f;             // clamp across stalls/boot
            lastSpoolMs = nowMs;
            // Work in POWER space: on an inverted channel (high µs = motor
            // OFF, Malcolm's ch6) leaving the hold is a FALL — mirroring via
            // (3000 - µs) makes "more power" always an increase here.
            float raw = (float)simTx[simMotorChannel - 1];
            float cmd = simMotorInverted ? (3000.0f - raw) : raw;
            if (spoolThr < 0.0f) spoolThr = cmd;
            bool ramping = false;
            // LDRC channels span 500-2500 µs (not 1000-2000): "seconds" means
            // the FULL 2000 µs swing, and the rudder clamp matches the range.
            if (cmd <= spoolThr) {
                if (cmd < spoolThr && !cutStartMs) cutStartMs = nowMs;   // chop begins
                spoolThr = cmd;                     // power cut = instant (throttle hold)
                spoolRateUs = 0.0f;                 // next rise picks its speed fresh
            } else {
                // The USB gamepad axis SATURATES outside 1500±512 µs
                // (usToAxis) — only 988..2012 is visible to the sim. Ramping
                // through the pegged zones produced Malcolm's "pause before
                // it starts to move" (2026-08-18): ~3 s of invisible ramping
                // from 2500 before the axis stirred. So the ramp JUMPS the
                // invisible zones instantly and spends the whole configured
                // time inside the window the sim can actually see. (The
                // window is symmetric about 1500, so it is the same span in
                // power space whichever way the channel is inverted.)
                const float WIN_LO = 988.0f, WIN_HI = 2012.0f;
                // Two-speed governor (Malcolm 2026-08-18): a BRIEF cut — the
                // mid-air autorotation bail-out — recovers on the fast rate
                // (real governors have a bail-out mode); a LONG cut (landed,
                // sat in the hold) restarts on the slow ground spool. The
                // choice is made ONCE, when the rise begins, from how long
                // the power had been off; simSpoolSeconds is the GROUND
                // time, the bail-out recovery runs 4× quicker.
                if (spoolRateUs <= 0.0f) {
                    uint32_t offMs = cutStartMs ? (nowMs - cutStartMs) : 0;
                    bool bailout = cutStartMs && offMs < 8000;   // <8 s off = mid-air
                    float secs = bailout ? (simSpoolSeconds / 4.0f) : (float)simSpoolSeconds;
                    if (secs < 0.5f) secs = 0.5f;
                    spoolRateUs = (WIN_HI - WIN_LO) / secs;      // whole time = VISIBLE sweep
                    cutStartMs = 0;
                }
                if (spoolThr < WIN_LO) spoolThr = WIN_LO;        // skip the pegged bottom
                float target = (cmd < WIN_HI) ? cmd : WIN_HI;
                float step = spoolRateUs * dt;                   // µs this tick
                if (spoolThr + step >= target) {
                    spoolThr = cmd;                              // snap the pegged top too
                } else { spoolThr += step; ramping = true; }
            }
            float sendThr = spoolThr;
            if (simSpoolPulse && ramping) {
                // Malcolm's manual PWM: while spooling, the channel is
                // either FULL ON (the pilot's command) or FULL OFF, with
                // the ON share of each period equal to the ramp's progress
                // through the visible window. neXt's threshold sees clean
                // on/off; its rotor inertia averages the rest into a climb.
                const float WIN_LO = 988.0f, WIN_HI = 2012.0f;
                float p = (spoolThr - WIN_LO) / (WIN_HI - WIN_LO);
                if (p < 0.0f) p = 0.0f;
                if (p > 1.0f) p = 1.0f;
                uint32_t period = simSpoolPulseMs;
                uint32_t phase  = nowMs % period;
                sendThr = (phase < (uint32_t)(p * period)) ? cmd : 500.0f;
            }
            float outUs = simMotorInverted ? (3000.0f - sendThr) : sendThr;
            simTx[simMotorChannel - 1] = (uint16_t)(outUs + 0.5f);
            if (ramping && simTorqueUs != 0 &&
                simRudderChannel >= 1 && simRudderChannel <= 16 &&
                simRudderChannel != simMotorChannel) {
                // Malcolm's physics (2026-08-17 bedtime note): the kick is
                // LARGEST at the start — the main blades' mass is accelerating
                // while the tail rotor is still too slow to fight back — and
                // dies away tangentially as the head approaches its stable
                // speed and tail authority grows with rpm². Quadratic in the
                // remaining spool: full stab at the bottom, flattening
                // asymptotically to zero at the top.
                float deficit = cmd - spoolThr;                   // µs still to spool
                float prog = deficit / 1024.0f;                   // vs the VISIBLE sweep
                if (prog > 1.0f) prog = 1.0f;
                float k = prog * prog;
                int32_t r = (int32_t)simTx[simRudderChannel - 1]
                          + (int32_t)((float)simTorqueUs * k);
                if (r < 500)  r = 500;
                if (r > 2500) r = 2500;
                simTx[simRudderChannel - 1] = (uint16_t)r;
            }
            // Live window for diagnosis (spool.json "live"): what the ramp
            // sees and what it is sending, updated every loop.
            simSpoolDbgRaw  = (uint16_t)raw;
            simSpoolDbgOut  = simTx[simMotorChannel - 1];
            simSpoolDbgRamp = ramping;
        }
        SimUSB::sendChannels(simTx);
        SimUSB::keyboardTick();   // send any pending camera/view keystroke (non-blocking)
    } else {
        // AUTOMATIC ROLE, second half (0.9.812). We are a dongle because D5 was
        // silent at boot - but a simulator rig whose transmitter was off is
        // silent too. While no flight controller has EVER answered, listen
        // again now and then; D6 stays silent for those 2.6 s. A lock means
        // this is a simulator interface, and that needs a restart because the
        // USB role (joystick, not host) is fixed at boot.
        //
        // 0.9.820: NON-BLOCKING. Until now this called listenForReceiverOnD5(2600),
        // which sat in a while-loop for 2.6 s - every 15 s, for as long as the
        // bench had no flight controller on it. The web server and Bluetooth
        // froze with it, and a first-run rename fired over BLE landed inside
        // one of those stalls and was never serviced: the board answered
        // nothing, the app moved on, and the naming box came straight back
        // (Malcolm's freshly flashed dongle, 2026-09-22; 62 stalls in the log).
        // Same 2.6 s window, same 15 s cadence, but spread over loop() passes.
        // While the listener owns D5 the flight-controller UART users below are
        // skipped, exactly as they never ran inside the old blocking wait.
        static uint32_t lastListenMs = 0;
        static uint32_t listenT0     = 0;
        static bool     listening    = false;
        if (listening) {
            g_rcIn.update();
            if (g_rcIn.linkUp()) {
                char m[110];
                snprintf(m, sizeof(m), "A receiver is talking on D5 (%s) and no flight controller ever answered - restarting as a simulator interface",
                         g_rcIn.protocolName());
                events.add(m);
                prefs.putUChar(NVS_KEY_SIMIF_HINT, 1);
                prefs.putUChar(NVS_KEY_CFG_REBOOT, 1);
                eventsPersist();
                delay(200);
                ESP.restart();
            }
            if ((uint32_t)(millis() - listenT0) >= 2600) {
                listening = false;
                // Nothing there: put the flight controller's UART back.
                Serial1.end();
                Serial1.setRxBufferSize(2048);
                Serial1.begin(dongleBaud, SERIAL_8N1, PIN_FC_RX, PIN_SBUS_TX, false);
            }
        } else if (dongleAuto && roleAuto && !fcInfo.detected && !UsbHostMsp::active() &&
                   millis() > 20000 && !bbCheckActive &&
                   (uint32_t)(millis() - lastListenMs) > 15000) {
            lastListenMs = millis();
            listenT0     = millis();
            listening    = true;
            g_rcIn.begin(PIN_FC_RX, &Serial1);     // TX pin untouched: D6 stays silent
        }
        if (!listening) {
        { StallScope s("protocolRx"); protocolRx(); }      // pull any telemetry/MSP bytes the FC has sent back on D5
        { StallScope s("mspBridge");  mspBridgePoll(); }   // TCP/5760 ↔ FC for wireless Rotorflight config
        { StallScope s("mspFcPoll");  mspFcPoll(); }
        { StallScope s("escCatch");   escCatchTick(); }    // one-shot Scorpion settings capture after a battery pull
        { StallScope s("bankPutBack"); bankPutBackTick(); } // the switch's banks back after a phone session (0.9.567)
        { StallScope s("fcTelemWatch"); fcTelemWatch(); }  // periodic FC-variant / FC-version discovery
        { StallScope s("txParams");   txParamsLoop(); }    // TX Rotorflight edits: async MSP read/write state machine
        { StallScope s("bbCheck");    BbCheck::tick(); }   // vibration check: one black-box chunk per pass over USB (0.9.661)
        { StallScope s("govThrWatch"); govThrottleWatchTick(); }   // "throttle parked" verdict + deferred NVS commits (0.9.551)
        // 0.9.705: a command line left open owns the USB port and stops every
        // other page working. Leave it for the user if it has gone quiet — but
        // never while the transmitter is linked or the model is armed, because
        // leaving restarts the flight controller.
        { StallScope s("cliIdle"); UsbHostMsp::cliIdleTick(!rxTxLinkedRecently() && !fcInfo.armed); }
        }   // !listening
    }
    { StallScope s("vbat");        vbatPoll(); }              // battery divider ADC (5 Hz, no-op when off)
    { StallScope s("teleSample");  telemetrySampleTick(); }   // 1 Hz flight telemetry log (ESC temp / head speed / battery)
    { StallScope s("flightSave");  flightSaveTick(); }        // save the flight to flash on DISARM — safe, on the ground (arming-channel idea)
    if (!svState) { StallScope s("flightIndex"); fltIndexTick(); }   // the flight list's RAM index, one card read per pass while no transmitter is linked (2026-10-27)
    { StallScope s("flightAsync"); flightSaveAsyncTick(); }   // trickle any in-progress save out, ~64 samples per pass (10 ms doctrine)
    { StallScope s("tunePersist"); tunePersistTick(); }       // pay a transmitter edit's deferred NVS write once provably on the ground
    { StallScope s("battGuard");   batteryGuardTick(); }      // low-battery warning + forgotten-model deep sleep (Malcolm 2026-07-28)

    // Dual-radio redundancy: if we've not received a packet on the active
    // radio for a while AND a swap cooldown has elapsed AND we have a second
    // radio populated, try the other radio (v1 TryTheOtherTransceiver).
    if (numRadiosPresent >= 2 && bindState.bound && rx.lastMillis != 0 &&
        (uint32_t)(millis() - rx.lastMillis)     >= RADIO_SWAP_PACKET_TIMEOUT_MS &&
        (uint32_t)(millis() - lastRadioSwapMs)   >= RADIO_SWAP_COOLDOWN_MS) {
        // Try the other radio once per failure — but once we've cycled through
        // all present radios with no packet returning, the TX is gone, so stop
        // storming (back off to a slow dead-link probe). A real packet arriving
        // resets the counter and re-arms instant failover. This kills the
        // ~20-swaps/s storm that was flooding the log and bursting CRSF output.
        static uint32_t pktsAtLastSwap = 0;
        static uint8_t  triesSincePkt  = 0;
        if (rx.packets != pktsAtLastSwap) triesSincePkt = 0;   // link responded → re-arm fast failover
        bool triedAllRadios = (triesSincePkt >= numRadiosPresent);
        bool deadProbeDue   = (uint32_t)(millis() - lastRadioSwapMs) >= RADIO_SWAP_DEAD_RETRY_MS;
        if (!triedAllRadios || deadProbeDue) {
            { StallScope s("swapRadios"); swapRadios(); }
            pktsAtLastSwap = rx.packets;
            triesSincePkt++;
        }
    }

    // Accrue dwell time on the currently-active radio every loop, so the
    // per-transceiver "active time" counters always tick once/second while
    // running (V1 behaviour). Independent of swaps; radioElapsedSec() reads it.
    {
        static uint32_t lastRadioTickMs = millis();
        uint32_t nowTick = millis();
        uint8_t  a = (uint8_t)(activeRadioIdx - 1);
        if (a < 3) radioActiveMs[a] += (nowTick - lastRadioTickMs);
        lastRadioTickMs = nowTick;
        // Refresh the per-flight freeze point while the link is live; it
        // stops at signal loss so the flight's R1/R2 split doesn't keep
        // growing while the radios listen on the bench afterwards.
        if (rx.lastMillis && (nowTick - rx.lastMillis) < 1000) {
            for (uint8_t i = 0; i < 3; ++i) linkStats.radioMsAtLive[i] = radioActiveMs[i];
            linkStats.swapsAtLive = radioSwaps;   // swap count freezes at loss too
        }
    }

    if (!simEnabled && !dongleEnabled) { StallScope s("sbusTick"); sbusTick(); }   // no RC output frames at all in sim or dongle mode
    { StallScope s("usbHost"); UsbHostMsp::poll(); }              // dongle AND receiver (0.9.639): adopt/drop a USB flight controller, drain its bytes; a no-op unless the host is up
    armSwitchTick();                                               // (0.9.923) when the arm switch went on, for the lock on an armed model (1Defs.h ARMLOCK)
    if (dongleEnabled) { StallScope s("dongleStatus"); dongleStatusTick(); }
    else               { StallScope s("bankFollow");   bankFollowTick(); }     // the phone follows the transmitter's bank switch (0.9.844)
    { StallScope s("heartbeat"); heartbeat(); }
    { StallScope s("statusLed"); statusLedTick(); }    // D4 connection-status LED (2-radio boards)
    { StallScope s("netStep");   netStep(); }
    adjCacheTick();
    { StallScope s("rxUpdStep"); rxUpdStep(); }   // a receiver update ordered by the transmitter (0.9.864): idle unless one is pending

    // Periodic free-heap snapshot to the event log so we can spot leaks
    // (every 60 s; logs only when value drops to track downward trend).
    {
        static uint32_t lastHeapLogMs = 0;
        static uint32_t lastHeap      = 0xFFFFFFFF;
        if ((uint32_t)(millis() - lastHeapLogMs) >= 60000) {
            lastHeapLogMs = millis();
            uint32_t now = ESP.getFreeHeap();
            // Log on first sample, or if heap has dropped by >2 KB since the last log.
            if (lastHeap == 0xFFFFFFFF || (lastHeap > now && (lastHeap - now) > 2048)) {
                char buf[64];
                snprintf(buf, sizeof(buf), "Free heap: %u B (was %u)",
                         (unsigned)now, (unsigned)lastHeap);
                events.add(buf);
                lastHeap = now;
            } else if (now > lastHeap) {
                lastHeap = now;   // recovered (e.g. closed connections freed) — update baseline silently
            }
        }
    }

    // After 5 s of stable running, clear the quick-boot counter so an isolated
    // power-cycle doesn't accumulate toward the 3-trip threshold.
    static bool quickBootReset = false;
    static uint32_t qbcClearAtMs = 0;
    if (!quickBootReset && millis() > QUICK_BOOT_RESET_MS) {
        // NVS write = flash stall (both cores freeze; worst-case ~1 s with
        // page housekeeping). Fired at exactly t=5 s it blocked the loop
        // MID-SESSION whenever the TX was on from boot — the mystery 1 s
        // link gap in every bench blackbox (2026-07-23). Link quiet → write
        // at once. Link LIVE → the old code waited for a quiet moment that a
        // battery-pull-with-TX-on never provides, so bench sessions banked
        // "quick boots" until the third one tripped recovery and flipped the
        // protocol (Malcolm 2026-08-05, Black-Thunder-2). Now: disarmed with
        // the link up = healthy by definition — announce a gap pardon, then
        // clear ~300 ms later. NEVER while armed (the stall stops output).
        bool linkLive = rx.lastMillis && (uint32_t)(millis() - rx.lastMillis) < LINK_QUIET_MS;   // (0.9.922: counted from the hold - no flash write inside it)
        const bool armedNow = (armingChannel >= 1 && armingChannel <= 16 &&
                               rx.lastMillis && (uint32_t)(millis() - rx.lastMillis) < 1000 &&
                               channelMicros[armingChannel - 1] > 1500);
        if (!linkLive) {
            prefs.putUChar(NVS_KEY_BOOT_COUNT, 0);
            quickBootReset = true;
            events.add("Quick-boot counter cleared");
        } else if (!armedNow && !qbcClearAtMs) {
            announcePardon();
            qbcClearAtMs = millis() + 300;
        }
    }
    if (qbcClearAtMs && (int32_t)(millis() - qbcClearAtMs) >= 0 && pardonDelivered(qbcClearAtMs - 300)) {
        qbcClearAtMs = 0;   // re-schedules itself if armed slipped in
        const bool armedNow = (armingChannel >= 1 && armingChannel <= 16 &&
                               rx.lastMillis && (uint32_t)(millis() - rx.lastMillis) < 1000 &&
                               channelMicros[armingChannel - 1] > 1500);
        if (!armedNow && !quickBootReset) {
            prefs.putUChar(NVS_KEY_BOOT_COUNT, 0);
            quickBootReset = true;
            events.add("Quick-boot counter cleared (pardoned)");
        }
    }

    // Learn the arming channel from Rotorflight itself (Malcolm 2026-08-23:
    // "Fly now should not appear if Rotorflight is detected because the
    // arming switch takes over its function"). With RF confirmed over MSP
    // and no channel configured, read the FC's mode ranges (MSP 34) and
    // adopt the ARM range's AUX channel — RAM only, never written to NVS,
    // so a user-set channel always wins and non-RF models are untouched.
    // Everything keyed on armingChannel follows for free: auto fly mode,
    // disarm revival, arm-based flight saves, and the front page hiding
    // the now-redundant Fly now button.
    {
        static uint32_t armLearnNextMs = 0;
        static bool     armLearnPending = false;
        static bool     armLearned = false;
        const bool rfConfirmed = fcInfo.detected && fcInfo.versionKnown &&
                                 strncmp(fcInfo.variant, "RTFL", 4) == 0;
        // 0.9.925: and the channel map first (MspFc.h asks for it at every boot) - with arming on channel 5 for
        // ExpressLRS, AUX1 is channel 5, not 6. A flight controller that never answers it (6 tries) is read the old way.
        const bool mapSettled = fcInfo.rcMapLen > 0 || fcInfo.rxMapTries >= 6;
        if (!armLearned && !armingChannel && rfConfirmed && mapSettled &&
            (int32_t)(millis() - armLearnNextMs) >= 0) {
            if (!armLearnPending) {
                // Same hold-off as the heartbeat probe (0.9.562/563): the FC
                // keeps one request and drops the one behind it, so never
                // land this right after a page reply or over a probe.
                const bool holdOff = mspLastForegroundMs != 0 &&
                                     (uint32_t)(millis() - mspLastForegroundMs) < PROBE_HOLDOFF_MS;
                if (txParamMspFree() && !txParamBusy && mspAsyncFunc == 0xFF && !holdOff) {
                    mspAsyncFunc = 34; mspAsyncReady = false;   // MSP_MODE_RANGES
                    mspSendRequest(34);
                    mspProbeSentMs  = millis();                 // a foreground request waits for the reply
                    armLearnPending = true;
                    armLearnNextMs  = millis() + 1500;          // response window
                }
            } else {
                // window expired without a reply — release the slot, retry
                if (mspAsyncFunc == 34) mspAsyncFunc = 0xFF;
                armLearnPending = false;
                armLearnNextMs  = millis() + 10000;
            }
        }
        if (armLearnPending && mspAsyncReady && mspAsyncFunc == 34) {
            // The first ARM slot (MspFc.h armChannelFromModeRanges). Rotorflight has FIVE control channels (roll, pitch,
            // yaw, collective, throttle), so AUX1 = channel 6. The Betaflight habit (+5) put the Goblin's arming channel on
            // the THROTTLE — "armed" meant "motor on", so the radios went off with the motor and the landing wiggle came at
            // motor-off with the model still armed (Malcolm 2026-09-06). 0.9.572.
            // 0.9.925: through Rotorflight's channel map (AUX1 is channel 5 when the pilot maps it there for ExpressLRS).
            const uint8_t ch = armChannelFromModeRanges(mspAsyncBuf, mspAsyncLen, fcInfo.rcMap, fcInfo.rcMapLen);
            if (ch && !armingChannel) {                          // (0.9.905: the command line may have found it first)
                armingChannel = ch;                              // RAM only — not NVS
                armLearned = true;
                char m[80];
                snprintf(m, sizeof(m), "Arming channel found from Rotorflight: ch%u%s",
                         ch, fcInfo.rcMapLen ? " (through its channel map)" : " (its channel map unread)");
                events.add(m);
            }
            mspAsyncFunc = 0xFF;
            armLearnPending = false;
            if (!armLearned) armLearnNextMs = millis() + 30000; // no ARM range yet — retry
        }
    }

    // Auto fly mode (Malcolm 2026-08-24: "there will be people, including
    // me, who forget to hit Fly now"). Triggered by ARMING, sustained 0.5 s
    // (was 3 s until 0.9.570 — Malcolm 2026-09-05: "the ARM switch should
    // be enough"; it was, but the motor switch came inside the 3 s and got
    // the credit. 0.5 s = the same switch-bounce filter the disarm side
    // uses, and the sooner the better: the teardown must land BEFORE the
    // spool-up, which the motor switch starts next) —
    // deliberately BEFORE takeoff, not on flying detection: the WiFi/BLE
    // teardown stalls the loop ~700 ms (measured 707 ms, 2026-08-04), which
    // must land harmlessly during ground spool-up and NEVER mid-air with
    // frozen controls ("doubly sure the disabled functions ARE NOT THE
    // CONTROL FUNCTIONS" — Malcolm, quite rightly, 2026-08-24). Only the
    // config radios are touched; the nRF24 control link, channel decode and
    // FC output are a separate path and keep running throughout. The
    // existing landing recovery revives WiFi/Bluetooth after the flight;
    // the switch lives on the Receiver-settings page (default ON).
    autoFlyForcedNow = fcIsRotorflightConfigCapable();   // RF present = no opt-out
    if (autoFlyActive() && !simEnabled && !flyArmRequested && !flyTeardownAtMs) {
        static uint32_t armedSinceMs = 0;
        const bool radiosUp = (netMode != NET_NO_WIFI) || bleAdvertising() || bleHasClient();
        const bool linkLive = rx.lastMillis &&
                              (uint32_t)(millis() - rx.lastMillis) < 1000;
        const bool armedNow = (dongleEnabled || fcArmedWordFresh())
                              ? (fcInfo.armed && fcInfo.armedMs && (uint32_t)(millis() - fcInfo.armedMs) < 5000)   // the FC's own word (0.9.917: on a receiver too, whenever it is fresh)
                              : (armingChannel >= 1 && armingChannel <= 16 &&
                                 linkLive && channelMicros[armingChannel - 1] > 1500);
        if (radiosUp && armedNow) {
            if (!armedSinceMs) armedSinceMs = millis();
            else if ((uint32_t)(millis() - armedSinceMs) > 500) {
                armedSinceMs = 0;
                events.add("AUTO fly mode: armed — radios off before takeoff");
                // The events reach flash inside the teardown below — the
                // one stall the TX is already pardoning. Writing them HERE
                // (0.9.549/550) put an unpardoned flash write on the wire
                // while armed, during spool-up.
                flyArmRequested = true;
            }
        } else {
            armedSinceMs = 0;
        }
    }

    // Deferred WiFi-off so the response to /fly_arm completes before the radio
    // dies — AND so the gap pardon reaches the TX first. delay(300) used to
    // block here, which stopped radioPoll and with it the very acks carrying
    // the pardon; now the loop keeps running for the 300 ms instead.
    if (flyArmRequested) {
        flyArmRequested = false;
        if (rx.lastMillis && (uint32_t)(millis() - rx.lastMillis) < 1000)
            announcePardon();                      // the ~700 ms teardown stall
        flyTeardownAtMs = millis() + 300;
    }
    // ...and not until the acks carrying it have actually gone out (the TX may
    // be busy playing its safety-switch sound right now). Ceiling 0.5 s here -
    // this stall must land before the motor switch (PARDON_TEARDOWN_MAX_MS).
    if (flyTeardownAtMs && (int32_t)(millis() - flyTeardownAtMs) >= 0 && pardonDelivered(flyTeardownAtMs - 300, PARDON_TEARDOWN_MAX_MS)) {
        flyTeardownAtMs = 0;
        { StallScope s("wifiOff"); disableWifi(); }
        // Post-mortem copy of the events (Malcolm 2026-08-07: a landing
        // reboot destroyed the RAM log twice). Append-only since 0.9.551,
        // so this is a few lines inside the already-pardoned teardown gap.
        { StallScope s("evPersist"); eventsPersist(); }
        statsZeroAtMs = millis() + 3000;   // Malcolm: zero EVERYTHING ~3 s after Fly now
    }

    // Fly-now stats zero (Malcolm 2026-07-28): the REAL flight starts a few
    // seconds after Fly — bench time, the BLE era and its dying bursts are
    // prehistory. Wipe the whole flight record: link stats AND the telemetry
    // graph ring. A fresh connStart means the arm-based save treats what
    // follows as its own session (its own saved slot), and the normal 3 s
    // grace re-baselines swaps/radio-times through the existing machinery.
    if (statsZeroAtMs && (int32_t)(millis() - statsZeroAtMs) >= 0) {
        statsZeroAtMs = 0;
        linkStats = LinkStats{};
        linkStats.connStartMs = millis();
        teleCount = 0;
        teleHead  = 0;
        events.add("Flight record zeroed (fly mode)");
    }
}
