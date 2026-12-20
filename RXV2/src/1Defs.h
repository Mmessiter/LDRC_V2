// LockDownRadioControl — RXV2  ::  1Defs.h
//
// This is the single global-storage header for the receiver. It is named with a
// numeric prefix so that #include order forces it FIRST — every other module
// header in the project assumes the types, enums, constants, and global objects
// declared here already exist.
//
// Mirrors the v1 receiver convention (utilities/1Definitions.h).
//
//*********************************************************************

#ifndef _SRC_1DEFS_H
#define _SRC_1DEFS_H

#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <WebServer.h>
#include <SPI.h>
#include <RF24.h>
#include <Preferences.h>
#include <LittleFS.h>
#include <esp_ota_ops.h>
#include <esp32-hal-rmt.h>
#include <Update.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <esp_task_wdt.h>

//*********************************************************************
//  Firmware version
//*********************************************************************

constexpr const char* FW_VERSION = "RXV2-0.9.930-empty-no-wake";

//*********************************************************************
//  Auto-update manifest URLs
//*********************************************************************
// Two sources are consulted by /api/firmware/check:
//   - "local"  : a user-configurable URL stored in NVS (NVS_KEY_FW_MANIFEST,
//                see below). Typically the dev Mac's firmware_server.py on
//                the LAN. Falls back to FW_DEFAULT_LOCAL_MANIFEST_URL when
//                NVS holds no override, so a dev machine running the
//                server is auto-discovered without per-chip configuration.
//   - "public" : the hardcoded messiter.com mirror. Always HTTPS. Available
//                wherever the receiver has internet access, so a chip that
//                never sees the dev Mac can still pull official releases.
constexpr const char* FW_DEFAULT_LOCAL_MANIFEST_URL =
    "http://ldrc-dev.local:8000/manifest.json";
constexpr const char* FW_PUBLIC_MANIFEST_URL =
    "https://messiter.com/rxv2/release/manifest.json";

//*********************************************************************
//  WiFi / network defaults
//*********************************************************************
// WiFi credentials live ONLY in NVS — never compiled into the firmware. On a
// fresh chip (no NVS entry) the boot flow goes directly to AP mode so the user
// can enter their network details via the web UI.

constexpr const char* WIFI_DEFAULT_SSID     = "";
constexpr const char* WIFI_DEFAULT_PASSWORD = "";
constexpr const char* AP_SSID               = "LDRC_RX";    // fallback AP if STA fails
constexpr const char* OTA_HOSTNAME          = "LDRC_RX";    // -> http://LDRC_RX.local/
constexpr const char* OTA_PASSWORD          = nullptr;      // set to a string to require auth

enum NetMode : uint8_t {
    NET_INIT,
    NET_WAITING_RF,           // initial 10 s window
    NET_NO_WIFI,              // TX found in boot window — or user disabled WiFi
    NET_WIFI_CONNECTING,
    NET_WIFI_UP,
    NET_AP
};
inline NetMode  netMode       = NET_INIT;
inline uint32_t netStateStart = 0;
inline bool     otaStarted    = false;

// STA attempt counter. Lives outside netStep() so onWifiConnected() can
// zero it on success — otherwise a flaky mid-session reconnect would
// inherit a stale count from a much earlier boot-time retry and trip
// the AP fallback after one extra failure.
inline uint8_t  staAttempts   = 0;
// Set once the home network has proved ABSENT (repeated STA-join failures — the
// classic flying-field case: creds saved, but home WiFi nowhere in range). We
// then run a STABLE pure-AP (STA interface dropped, so it stops hopping the
// radio's channel and disrupting the phone) and only re-probe home WiFi rarely.
inline bool     staGaveUp     = false;
// True once the STA has joined home WiFi THIS boot. The post-flight radio
// revival only brings WiFi back when this is set: a receiver that booted
// RF-only (TX on first — the field) has never proved home WiFi is here, and
// a 100 s STA hunt next to a live Bluetooth session swamps it — the app
// connects but replies never arrive (Goblin, 2026-09-03: "nothing came"
// until a reboot). Field landing = Bluetooth only, like the field boot.
inline bool     staConnectedThisBoot = false;
// Landing auto-recovery (WiFi/BLE revive 10 s after link loss) is ARMED by a
// LIVE link. "Fly now" disarms it — pressing it with no TX must not bring the
// radios (and the wave!) back 10 s later; they return only after a real
// fly-then-land cycle (or a reboot). Default true so boot paths are unchanged.
inline bool     wifiRecoveryArmed = true;
inline bool     apAutoEnabled = false;    // true when AP-only was AUTO-enabled (home net not found) — front page shows a notice; user clears it in WiFi settings

// Wall clock, courtesy of the phone (the RX has no RTC). Every page load
// POSTs the phone's Date.now() to /api/time; until that happens the clock
// is simply unknown (0) and flights save undated.
inline int64_t epochOffsetMs = 0;         // phone epoch_ms minus millis(); 0 = no sync yet
inline uint32_t epochNowS() {
    return epochOffsetMs ? (uint32_t)((epochOffsetMs + (int64_t)millis()) / 1000) : 0;
}
// The V1 transmitter's battery-backed RTC also tells us the time (param ID 34)
// so flights get dated with no phone present at all. The phone remains the
// better source when available: it outranks the TX for the rest of the boot,
// and it teaches us the timezone (the TX clock shows LOCAL wall time; stamps
// are UTC epoch) — remembered in NVS so field days work in local time too.
inline bool    epochFromPhone = false;    // a phone has synced this boot → ignore TX time
inline int16_t tzOffsetMin    = 0;        // local = UTC + tzOffsetMin (phone-taught, NVS "tzmin")

// Flight-save gap pardon (ack item 38): FlightLog sets the counter before its
// flash work; Radio.h's ack loader consumes it. In 1Defs because Radio.h is
// compiled before FlightLog.h.
constexpr uint32_t FLT_PARDON_MS = 3000;   // safety ceiling — auto-expires even if the cancel is lost
inline uint8_t  fltPardonAnnounceLeft = 0;

// Deferred Fly-now teardown: the WiFi/BLE shutdown stalls the loop ~700 ms
// (measured LOOP-STALL 707ms, 2026-08-04 — Malcolm felt the servo twitch).
// The pardon (item 38) must be on the air BEFORE the stall, and acks only
// flow while the loop runs — so Fly-now schedules the teardown ~300 ms out
// instead of delay()ing into it.
inline uint32_t flyTeardownAtMs = 0;
// Black-Thunder-2, 2026-09-16: after a WiFi install asked for from the app,
// the phone reconnected 1.5 s after the reboot — and the receiver began its
// STA join at 2.4 s. The join and the phone's Bluetooth polls starved each
// other: the first 25 s attempt FAILED (status 6), WiFi was up only at 31 s,
// and the update page "hesitated worryingly for a long time right at the
// end". So: an update asked for over Bluetooth holds the STA join for this
// long after the reboot. AP, web and Bluetooth come up at once as before.
inline uint32_t staHoldUntilMs = 0;

inline uint32_t fltPardonMsToSend = FLT_PARDON_MS;   // 0 = "unignore now" (Malcolm's explicit end)
// Every deferred self-stall (arm teardown, disarm revivals, Bluetooth-off,
// quick-boot clear) must let the pardon REACH the transmitter before it
// stalls. The 25 announce acks go out one per received packet, so "all
// consumed" means the TX was exchanging packets while we announced. It is
// not always: the V1 TX plays a sound at every safety-switch change, and a
// stall timed while it is busy with that is logged unexcused (Malcolm, the
// 09-16 flights: "immediately after turning safety off we sometimes get a
// long gap which is not excluded"). Wait for the acks, with a ceiling so a
// silent TX cannot hold the action up for ever.
constexpr uint32_t PARDON_ANNOUNCE_MAX_MS = 1500;
inline void announcePardon() { fltPardonMsToSend = FLT_PARDON_MS; fltPardonAnnounceLeft = 25; }
inline bool pardonDelivered(uint32_t announcedAtMs, uint32_t maxMs = PARDON_ANNOUNCE_MAX_MS) {
    return fltPardonAnnounceLeft == 0 || (uint32_t)(millis() - announcedAtMs) >= maxMs;
}
// The ARMING teardown gets a shorter ceiling (0.9.756 pre-flight review): with
// 1.5 s a transmitter busy with its safety-switch sound could push the ~700 ms
// stall to ~2.3 s after the arm switch - into the spool-up for a pilot quick
// on the motor switch. 0.5 s bounds it at ~0.8 s, near the +300 ms every
// flight to date has flown with; an unexcused gap in the log is the lesser evil.
constexpr uint32_t PARDON_TEARDOWN_MAX_MS = 500;
// What the TX's clock face actually holds is anyone's guess — Malcolm's reads
// UTC plus six minutes of drift (set in winter, never adjusted). So we LEARN
// its offset from true UTC whenever a phone sync and a TX time packet occur in
// the same boot (every bench session), remember it in NVS, and apply it on
// phone-free field days. Self-calibrating: drift and DST both wash out.
inline int32_t txClockOffS     = 0;       // TX clock face minus true UTC, seconds (NVS "txoffs")
inline bool    txClockOffKnown = false;

// Proven-tune nudge (Malcolm 2026-08-07): a tune that has flown several
// flights with NO further edits has earned a deliberate backup. Any setup
// write (app or TX) starts a new generation AT ONCE (gen++, counter 0 —
// Malcolm 2026-09-04: "clear the flag if any edit is made"); a flight
// counts once per session and only when the model flew >= 3 min (the
// old rule counted every brief switch-on, so the nudge came far too
// early). tuneEditsPending = an NVS write is owed: paid immediately on the
// ground, deferred past the flight for a transmitter edit (10 ms doctrine).
// state.json exposes gen + flights; the app's front page nudges at >= 6
// flights, once per gen.
inline bool     tuneEditsPending = false;   // RAM: NVS write owed
inline uint16_t tuneEditGen      = 0;       // NVS "egen"
inline uint32_t tuneFlightsSince = 0;       // NVS "fse"
constexpr const char* NVS_KEY_EDIT_GEN       = "egen";
constexpr const char* NVS_KEY_FLT_SINCE_EDIT = "fse";
constexpr uint32_t TUNE_FLIGHT_MIN_MS = 180000;   // a flight counts towards the nudge only past 3 min

constexpr uint32_t RF_WINDOW_MS         = 1000;    // boot window: if a TX is heard within this 1 s, go RF-only (WiFi off). Short so WiFi comes up fast when there's no TX (dev); means the TX must be ON BEFORE the receiver to suppress WiFi — which is standard RC practice (TX on first) anyway.
// RF-only "fly mode" auto-recovery: if the TX link then stays lost this long,
// bring WiFi back up by itself so the user can reach the receiver after landing
// without a power-cycle. NB this only runs in real flight (not sim, where WiFi
// is kept on for convenience). A brief airborne dropout this long would also
// re-enable WiFi mid-air — bump it up if that worries you (you can't really fly
// 10 s with zero link, so it usually means you're down).
constexpr uint32_t WIFI_REENABLE_AFTER_LOST_MS = 10000;
// STA-join timeout per attempt. Stepped up from 12 s → 18 s → 25 s
// because users kept seeing "WiFi password lost" symptoms that were
// really slow router-side associations (stale DHCP leases, channel
// congestion at boot) tripping AP fallback while the credentials in
// NVS were still intact. With WIFI_STA_RETRY_MAX = 5, the chip now
// patiently retries STA for ~125 s before giving up — long enough to
// outlast any sane router hiccup. A real wifi-creds-gone case still
// surfaces immediately because we go straight to AP when NVS is empty
// (startWifiStation short-circuits when ssid is blank).
constexpr uint32_t WIFI_CONNECT_MS      = 25000;
constexpr uint32_t AP_STA_RETRY_MS      = 20000;   // in AP-only WITH saved creds, retry home WiFi this often (self-heal)
constexpr uint8_t  STA_GIVEUP_ATTEMPTS  = 4;       // after this many failed STA joins (~100 s), assume home WiFi is ABSENT (field) → stable pure-AP
constexpr uint32_t AP_RECHECK_MS        = 300000;  // once pure-AP (gave up), re-probe home WiFi only this often (one brief attempt) so the field AP stays stable
constexpr uint32_t LINK_STATS_GRACE_MS  = 3000;    // link stats start when the connection is this old — the V1 TX's bind/model-ID handshake pauses its RF for ~1-2 s after first contact (its own green light does the same)
constexpr uint32_t LINK_LIVE_MS         = 2000;    // a TX packet within this window = link live (defer blocking web work)
constexpr uint8_t  WIFI_STA_RETRY_MAX   = 5;

// *** DEV FLAG — set to false before shipping ***
// When true: skip the RF-discovery boot window and go straight to WiFi STA,
// even if the TX is on at boot. Lets us iterate without having to power-cycle
// the TX before every reflash. Now false: WiFi is auto-managed (RF-only when a
// TX is present at boot; auto-re-enabled after the link is lost — see netStep).
// Sim mode keeps WiFi on regardless (the boot decision in main.cpp ORs in
// simEnabled), so the develop-over-WiFi-while-simming workflow still works.
constexpr bool     DEV_KEEP_WIFI         = false;

//*********************************************************************
//  Pin map (XIAO ESP32-C3 / -S3, same pinout in either footprint)
//*********************************************************************
// PCB pads, GPIO numbers, and what they connect to. See PINOUT.md for the
// definitive table that goes with the PCB design.
//
//   D2  (GPIO 4)  -> Radio1 CE        D7  (GPIO 20) -> SPI MISO (shared)
//   D3  (GPIO 5)  -> Radio1 CSN       D8  (GPIO 8)  -> SPI SCK  (shared)
//   D0  (GPIO 2)  -> Radio2 CE        D10 (GPIO 10) -> SPI MOSI (shared)
//   D1  (GPIO 3)  -> Radio2 CSN       D4  (GPIO 6)  -> Radio3 CE  (triple-radio PCB only)
//                                     D9  (GPIO 9)  -> Radio3 CSN (triple-radio PCB only, S3 only)
//   LED -> LED_BUILTIN  (XIAO onboard, freed D4 from heartbeat duty)
//   D5  (GPIO 7)  -> UART RX (FC telemetry in — CRSF / FBUS / IBUS2 sensor)
//   D6  (GPIO 21) -> UART/RMT TX (RC out — SBUS / CRSF / IBUS / PPM)
//
// Note: Radio3 uses D9, which on the older ESP32-C3 is the BOOT strap pin (see
// next note). On the S3 (production target) D9 = GPIO 9 is a plain GPIO with
// no boot-strap meaning. The triple-radio PCB variant is therefore S3-only.
//
// Why MISO is NOT on D9 (GPIO 9):
//   GPIO 9 on the ESP32-C3 doubles as the BOOT strap pin sampled at every
//   reset. If LOW at reset, the chip enters USB-download mode instead of
//   running flash. With the nRF24's MISO output wired there, transient LOW
//   levels during the module's power-on-reset can drag GPIO 9 down at exactly
//   the wrong moment, making cold-boot unreliable. Routing MISO through the
//   GPIO matrix to D7 (GPIO 20) removes the conflict.

// Use the symbolic D-named pad constants (defined in the Seeed variant headers)
// rather than raw GPIO numbers, because the underlying GPIO assignments differ
// between the XIAO ESP32-C3 and ESP32-S3 even though the physical pad labels
// (D0..D10) are identical. Example: D6 = GPIO 21 on C3, GPIO 43 on S3.
// With Dx names the same firmware binary builds correctly for either chip.

// Heartbeat goes to the XIAO module's onboard user LED (active-LOW). On S3 the
// onboard LED is GPIO 21 (LED_BUILTIN from the Seeed variant). This frees the
// D4 pad on the PCB as a fully-free GPIO (ADC1_CH4 on S3) for future use.
constexpr uint8_t LED_PIN      = LED_BUILTIN;
constexpr uint8_t PIN_NRF_CE   = D2;   // Radio1 CE
constexpr uint8_t PIN_NRF_CSN  = D3;   // Radio1 CSN
constexpr uint8_t PIN_NRF_CE2  = D0;   // Radio2 CE   (dual-radio PCB or higher)
constexpr uint8_t PIN_NRF_CSN2 = D1;   // Radio2 CSN  (dual-radio PCB or higher)
constexpr uint8_t PIN_NRF_CE3  = D4;   // Radio3 CE   (triple-radio PCB only; S3 only)
constexpr uint8_t PIN_NRF_CSN3 = D9;   // Radio3 CSN  (triple-radio PCB only; S3 only)
constexpr int8_t  PIN_SPI_SCK  = D8;   // shared
constexpr int8_t  PIN_SPI_MISO = D7;   // shared — kept OFF D9 because D9 is the C3 BOOT strap
constexpr int8_t  PIN_SPI_MOSI = D10;  // shared
constexpr int8_t  PIN_SBUS_TX  = D6;   // RC output (UART/RMT)
constexpr int8_t  PIN_FC_RX    = D5;   // FC telemetry RX (UART)

// Optional external status LED on the D4 pad. D4 doubles as Radio3 CE on the
// triple-radio PCB; on a 2-radio board that pad is free, so when Radio3 is
// absent the firmware drives an LED here:  OFF = bound but no link ·
// ON = bound + receiving · 2 Hz flash = binding (unbound). Same physical pad as
// PIN_NRF_CE3, but only ever driven when radio 3 is absent — so the triple-radio
// variant is unaffected.
constexpr uint8_t PIN_STATUS_LED         = D4;
constexpr bool    STATUS_LED_ACTIVE_HIGH = true;   // LED wired pad -> resistor -> LED -> GND

constexpr uint32_t NRF_SPI_HZ = 4000000;     // 4 MHz — conservative, eliminates marginal timing

//*********************************************************************
//  v1 protocol constants (mirror v1's utilities/1Definitions.h)
//*********************************************************************

constexpr uint8_t V1_DEFAULT_PIPE[5] = { 0x23, 0x94, 0x3e, 0xbe, 0xb7 };
constexpr uint8_t V1_RECOVERY_CH     = 82;     // FHSS_Recovery_Channels[2] — v1 starts Reconnect here
constexpr uint8_t V1_PIPE_NUMBER     = 1;

// v1 FHSS hop table — UK-friendly channels, in hop order.
constexpr uint8_t FHSS_CHANNELS[83] = {
    51, 28, 24, 61, 64, 55, 66, 19, 76, 21, 59, 67, 15, 71, 82, 32, 49, 69, 13,  2,
    34, 47, 20, 16, 72, 35, 57, 45, 29, 75,  3, 41, 62, 11,  9, 77, 37,  8, 31, 36,
    18, 17, 50, 78, 73, 30, 79,  6, 23, 40, 54, 12, 80, 53, 22,  1, 74, 39, 58, 63,
    70, 52, 42, 25, 43, 26, 14, 38, 48, 68, 33, 27, 60, 44, 46, 56,  7, 81,  5, 65,
     4, 10,  0
};
constexpr uint8_t  HOP_TIME_MS         = 8;   // v1 HOPTIME → ~100 Hz FHSS
constexpr uint16_t MAC_ACK_THRESHOLD   = 200; // MAC on the first N acks of each connection (dense, a half per ack), then telemetry. v1 used 20; bumped so both MAC halves land reliably even if a radio swap fires during the opening burst, while still handing over to telemetry within ~0.4 s so the TX never starves (see loadNextAck)
constexpr uint16_t MAC_STICK_DEADBAND  = 200;
constexpr uint8_t  MAC_MOVE_CONFIRM    = 3;    // a channel must exceed the deadband on this many packets before "being flown" latches (rejects single-packet glitches)  // 12-bit counts a channel must move from its settled baseline to count as "being flown" → end ID broadcast (well above gimbal jitter, well below a real stick move)
constexpr uint8_t  MAX_TELEMETRY_ITEM  = 40;  // 36 = RX3 active time; 37 = phone-true local time for the TX RTC; 38 = flight pardon (announced, never rotated); 39 = our release number; 40 = transmitter-ordered update state (0.9.864)

// v1 channel 82 lives at index 14 of FHSS_CHANNELS. We bind there, then increment.
constexpr uint8_t  CHAN82_INDEX        = 14;

// RXV2 version stamp (RX board uniquely identifies itself to v1 TX).
constexpr uint8_t  RXV2_THIS_RADIO     = 1;
constexpr uint8_t  RXV2_V_MAJOR        = 2;
constexpr uint8_t  RXV2_V_MINOR        = 5;
constexpr uint8_t  RXV2_V_MINIMUS      = 6;       // must match TX's required version exactly — TX rejects any other value
constexpr char     RXV2_V_EXTRA        = 'R';     // R = RXV2 prototype
constexpr uint32_t RXV2_RECEIVER_TYPE  = 0x52580200;   // 'RX' 0x02 0x00 — sentinel

//*********************************************************************
//  Output protocol enum + persistence keys
//*********************************************************************
// FBUS and IBUS2 enum values are kept (so their parsers and case branches still
// compile) but are not user-selectable — PROTO_MAX gates the menu and the save
// validator. To re-enable them in the UI, raise PROTO_MAX.

enum Protocol : uint8_t {
    PROTO_SBUS  = 0,
    PROTO_CRSF  = 1,
    PROTO_IBUS  = 2,
    PROTO_PPM   = 3,
    PROTO_FBUS  = 4,
    PROTO_IBUS2 = 5,
};
constexpr uint8_t PROTO_MAX     = PROTO_PPM;
constexpr uint8_t PROTO_DEFAULT = PROTO_CRSF;   // CRSF is the common case (Rotorflight) — a fresh board talks to the FC out of the box

inline Protocol  currentProtocol = (Protocol)PROTO_DEFAULT;
inline bool      ppmInverted     = false;
inline bool      simEnabled      = false;    // "Drive simulator over USB" — present as a USB HID joystick (S3/TinyUSB only)
inline uint32_t  g_loopHz        = 0;        // diag: main-loop iterations/sec (radioPoll runs once per loop)
inline uint32_t  g_loopMaxUs     = 0;        // diag: worst single-loop duration in the last second (µs)

// Stall forensics (0.9.551, after the Goblin's "little jump every minute or
// two at the table"): every loop() call that can block is timed, and the
// slowest one of the current iteration is remembered by NAME. When the
// stall detector fires it names the culprit in the event ("DIAG LOOP-STALL
// 312ms (flightSave 305ms)") instead of leaving us to guess from the
// timing. Cheap: two micros() reads per call.
inline const char* g_stallOpName   = "";     // slowest timed call in the CURRENT iteration
inline uint32_t    g_stallOpUs     = 0;
inline const char* g_loopMaxOpName = "";     // ...and of the worst iteration in the last second (state.json)
inline uint32_t    g_loopMaxOpUs   = 0;
struct StallScope {
    const char* name;
    uint32_t    t0;
    explicit StallScope(const char* n) : name(n), t0(micros()) {}
    ~StallScope() {
        uint32_t dt = micros() - t0;
        if (dt > g_stallOpUs) { g_stallOpUs = dt; g_stallOpName = name; }
    }
};

// Governor throttle watch (0.9.551, Goblin 770 2026-09-03: "stable but far
// too slow" in bank 1 — the V1 still sent 50 % throttle from the ESC-governor
// days, and Rotorflight's governor never takes over below ~99 % of the target
// head speed). The verdict of the last long armed spell, kept in NVS so the
// governor pages can nag until a flight reaches full throttle.
inline uint8_t   govThrParkedPct = 0;        // NVS_KEY_GOV_THR_PARKED: 0 = fine, else the % the throttle sat at
inline uint8_t   govThrMaxPct    = 0;        // NVS_KEY_GOV_THR_MAX: highest throttle % seen in that spell

//*********************************************************************
//  NVS keys (Preferences namespace = "rxv2")
//*********************************************************************

constexpr const char* NVS_NAMESPACE      = "rxv2";
constexpr const char* NVS_KEY_PIPE       = "pipe";
constexpr const char* NVS_KEY_PIPE_BAK   = "pipebak";    // stashed pairing while bind mode is active — restored by /api/bind/cancel
constexpr const char* NVS_KEY_SSID       = "ssid";
constexpr const char* NVS_KEY_PASS       = "pass";
constexpr const char* NVS_KEY_BOARD_ID   = "board_id";   // 6-byte board ID; captured first boot, never changes
constexpr const char* NVS_KEY_FAILSAFE   = "fs";         // 16 x uint16 failsafe channel values (us); absent = not configured
constexpr const char* NVS_KEY_FAILSAFE_MASK = "fsm";    // B29: which channels move (bit i = channel i+1); absent = all 16
constexpr const char* NVS_KEY_GEAR_RATIO = "gear";       // float extra head-speed divisor; normally 1.0 — Rotorflight's 0x0C frame already carries HEAD speed (see gearRatio)
constexpr const char* NVS_KEY_ARM_CH     = "armch";      // uint8 arming channel (1..16, 0=off): flight saved on DISARM after a real flight
constexpr const char* NVS_KEY_GAP_MIN    = "gapmin";
constexpr const char* NVS_KEY_TZ_MIN     = "tzmin";     // minutes local is ahead of UTC (phone-taught)
constexpr const char* NVS_KEY_TX_OFF_S   = "txoffs";    // TX clock face minus true UTC, seconds (learned)
constexpr const char* NVS_KEY_FLT_HEAD   = "flthead";    // ring head: physical slot of the NEWEST saved flight (kills the 20-file rotation storm)     // uint8 ms: a packet must be at least this LATE (beyond expected spacing) to count as a gap
// (retired 0.9.896: "wavechs", the hello wave's channels - the wave is gone; old receivers keep the key, unread. Do not reuse the name.)
constexpr const char* NVS_KEY_BOOT_COUNT = "qbc";        // quick-boot counter for escape hatch
constexpr const char* NVS_KEY_PROTO      = "proto";
constexpr const char* NVS_KEY_PPM_INV    = "ppm_inv";
constexpr const char* NVS_KEY_FW_MANIFEST = "fwurl";   // URL of dev firmware server's manifest.json
constexpr const char* NVS_KEY_MODEL_NAME  = "nm";      // user-set model name (e.g. "Goblin 700"); empty = use default
constexpr const char* NVS_KEY_FS_MD5      = "fsmd5";   // md5 of the last-flashed littlefs image: identical-release fs updates are SKIPPED (flights survive untouched)
constexpr const char* NVS_KEY_FS_DIRTY    = "fsdirty"; // 1 = a littlefs flash began and never committed: boot FORMATS the partition instead of mounting a half image (Goblin 2026-09-03)
constexpr const char* NVS_KEY_SIM         = "sim";     // 1 = drive flight simulator over USB (HID joystick)
// THE UPDATE RECORD (0.9.813, top of the hardening list). Malcolm has twice
// had an install succeed while the page "stopped short of telling me so", and
// has had to work out for himself whether it worked. The receiver now keeps
// its own account: what it was on, what it was asked to become, and how far it
// got. Read back in state.json, so any page - even one opened minutes later -
// can say plainly whether the last update worked.
constexpr const char* NVS_KEY_UPD_FROM    = "updfrom";  // version running when the install began
constexpr const char* NVS_KEY_UPD_TO      = "updto";    // version it was asked to become
constexpr const char* NVS_KEY_UPD_STAGE   = "updstage"; // see UpdStage below
constexpr const char* NVS_KEY_OTA_BLE     = "otable";   // 1 = the update was asked for over Bluetooth: hold the STA join ~20 s after the reboot so the phone can confirm on a quiet radio
// SIMULATOR INTERFACE (0.9.757, dongle mode 3). Malcolm 2026-09-17: "add to
// the dongle a new option called 'Simulator interface'". A radio-less board
// with a RECEIVER wired to its D5 (the same 4-wire lead: 5 V out to the
// receiver, GND, the receiver's CRSF/SBUS/IBUS/PPM signal in) decodes those
// channels into channelMicros[] - exactly where the radio would put them -
// so the whole existing sim path (SimUsb, spool-up realism, /map, /simctl,
// /views) works unchanged. Replaces the separate LDRC2SIM firmware.
inline bool simIfEnabled = false;
// 0.9.812: the role was CHOSEN BY THE BOARD, not by the pilot (dongle mode 0
// with no transceivers). Reported in state.json so the pages can say so.
inline bool roleAuto = false;

// How far the last update got. Written as it happens, read at the next boot.
enum UpdStage : uint8_t {
    UPD_NONE = 0, UPD_FIRMWARE = 1, UPD_PAGES = 2, UPD_REBOOTING = 3,
    UPD_DONE = 4, UPD_FAILED = 5
};
inline String   updFrom, updTo;      // what the record says, loaded at boot
inline uint8_t  updStage = UPD_NONE;
inline bool     updJustDone = false; // TRUE on the first boot after a good one
inline const char* updStageName(uint8_t st) {
    switch (st) {
        case UPD_FIRMWARE:  return "downloading the firmware";
        case UPD_PAGES:     return "downloading the pages";
        case UPD_REBOOTING: return "restarting";
        case UPD_DONE:      return "done";
        case UPD_FAILED:    return "failed";
        default:            return "none";
    }
}
// ---- A RECEIVER UPDATE ORDERED BY THE TRANSMITTER (0.9.864) ----
// The V1B transmitter's screen compares our release number (telemetry item
// 39) with messiter.com and, on the pilot's press, sends TX parameter 35 with
// the exact version it saw. We ACCEPT only disarmed and only knowing a WiFi
// network, and we ACT only once the transmitter has gone quiet: no install
// ever runs under a live link (the standing rule of handleFirmwareInstall),
// and the transmitter's silence is its consent. The order lapses after 60 s
// if it never goes quiet. Item 40 tells the transmitter where we stand and,
// after the restart, how it ended. No secrets travel over the air: the
// receiver joins the one network it already knows.
enum RxUpdState : uint8_t {
    RXU_IDLE = 0, RXU_ACCEPTED = 1, RXU_REFUSED_ARMED = 2, RXU_REFUSED_NO_WIFI = 3, RXU_WORKING = 4
};
enum RxUpdOutcome : uint8_t {           // how the LAST transmitter-ordered update ended (0 = none yet)
    RXO_NONE = 0, RXO_DONE = 1, RXO_NO_WIFI = 2, RXO_NO_MANIFEST = 3, RXO_NOT_FOUND = 4,
    RXO_DOWNLOAD_FAILED = 5, RXO_DID_NOT_TAKE = 6, RXO_NOT_QUIET = 7, RXO_PAGES_FAILED = 8
};
inline uint8_t  rxUpdState     = RXU_IDLE;
inline uint8_t  rxUpdOutcome   = RXO_NONE;
inline uint32_t rxUpdOrderedMs = 0;       // when the order (or the refusal) was taken
inline uint32_t rxUpdWorkMs    = 0;       // when the transmitter was seen quiet and the work began
inline uint8_t  rxUpdWantMaj = 0, rxUpdWantMin = 0;
inline uint16_t rxUpdWantMinimus = 0;
constexpr uint8_t  RXU_QUIET_SECONDS  = 60;     // how long we ask the transmitter to stay quiet (the bench, 30-9-2026: accepted to restarted in 20 s at home)
constexpr uint32_t RXU_ORDER_TTL_MS   = 60000;  // accepted but the transmitter never went quiet: forget it
constexpr uint32_t RXU_QUIET_AFTER_MS = 2000;   // no packet for this long = the transmitter has gone
constexpr uint32_t RXU_WIFI_WAIT_MS   = 30000;  // the network must be joined within this, or nothing changes
constexpr const char* NVS_KEY_RXU_OUTCOME = "rxuout";   // the outcome survives the restart (u8)
// Our release number as one word: "RXV2-0.9.863-…" -> 0x0009035F (major<<24 | minor<<16 | minimus).
inline uint32_t fwReleaseCode() {
    static uint32_t code = 0xFFFFFFFFu;       // parsed once (it goes out in every 40th ack)
    if (code == 0xFFFFFFFFu) {
        unsigned a = 0, b = 0, c = 0;
        code = (sscanf(FW_VERSION, "RXV2-%u.%u.%u", &a, &b, &c) == 3)
             ? (((uint32_t)(a & 0xFF) << 24) | ((uint32_t)(b & 0xFF) << 16) | (uint32_t)(c & 0xFFFF)) : 0;
    }
    return code;
}
// Telemetry item 40: state<<28 | wanted minimus<<16 | quiet seconds<<8 | last outcome.
inline uint32_t rxUpdTelemetryWord() {
    return ((uint32_t)(rxUpdState & 0xF) << 28) | ((uint32_t)(rxUpdWantMinimus & 0xFFF) << 16) |
           ((uint32_t)RXU_QUIET_SECONDS << 8) | (uint32_t)rxUpdOutcome;
}
inline const char* rxUpdOutcomeName(uint8_t o) {
    switch (o) {
        case RXO_DONE:            return "done";
        case RXO_NO_WIFI:         return "could not join WiFi";
        case RXO_NO_MANIFEST:     return "could not read the release list";
        case RXO_NOT_FOUND:       return "release not in the list";
        case RXO_DOWNLOAD_FAILED: return "download failed";
        case RXO_DID_NOT_TAKE:    return "did not take";
        case RXO_NOT_QUIET:       return "transmitter never went quiet";
        case RXO_PAGES_FAILED:    return "pages failed";
        default:                  return "none";
    }
}
constexpr const char* NVS_KEY_SIMIF_HINT  = "simifh";  // 1 = a receiver was heard on D5 last run: listen LONGER before falling back to dongle (0.9.812)
constexpr const char* NVS_KEY_DONGLE      = "dongle";  // 1 = Rotorflight DONGLE: plain MSP on D5/D6 to a spare FC UART, no radio, any receiver flies (2026-09-08)
constexpr const char* NVS_KEY_DONGLE_BAUD = "dbaud";   // u32 UART baud for dongle mode (115200 default = Rotorflight's MSP port default)
// Spool-up realism (Malcolm 2026-08-17, for neXt autorotation practice):
// leaving the throttle-hold bank must NOT snap the sim to full head speed
// with infinite acceleration and no torque. The dongle rate-limits throttle
// RISES like a real governor (drops stay instant — entering the auto is
// unchanged) and stabs the rudder while the head is accelerating.
constexpr const char* NVS_KEY_SIM_SPOOL   = "simspool";  // uint8 1 = spool-up realism on (default 0)
constexpr const char* NVS_KEY_SIM_SPOOL_S = "simspls";   // uint8 seconds for a full 1000→2000 µs spool (1..60, default 8)
constexpr const char* NVS_KEY_SIM_TORQUE  = "simtorq";   // int16 rudder stab in µs while spooling (signed for direction, default -120)
constexpr const char* NVS_KEY_SIM_RUD_CH  = "simrudch";  // uint8 rudder channel 1..16 (default 4)
constexpr const char* NVS_KEY_AUTOFLY     = "autofly";   // uint8 1 = auto fly mode: radios off when armed+flying detected (default ON)
constexpr const char* NVS_KEY_SIM_MOT_INV = "simmotinv"; // uint8 1 = high µs means motor OFF (inverted channel)
constexpr const char* NVS_KEY_SIM_PULSE   = "simsplp";   // uint8 1 = pulse (PWM) mode while spooling
constexpr const char* NVS_KEY_SIM_PULSEMS = "simsplpms"; // uint16 PWM period ms (50..1000, default 250)
constexpr const char* NVS_KEY_SIM_MOT_CH  = "simmotch";  // uint8 MOTOR/governor channel 1..16 (0 = not set → feature inert). NEVER default to the throttle STICK: on a heli that is the collective (2026-08-17 hotfix — enabling spool froze Malcolm's collective)
constexpr const char* NVS_KEY_SIM_MAP     = "simmap";  // 8-byte map: which RX channel (0..15) feeds each sim output
constexpr const char* NVS_KEY_SIM_REV     = "simrev";  // 8-byte per-output reverse flags (0/1)
constexpr const char* NVS_KEY_AP_ONLY     = "aponly";  // 1 = skip home-WiFi STA, run AP-only (flying field: no waiting on an out-of-range home network)
constexpr const char* NVS_KEY_AP_AUTO     = "apauto";  // 1 = the AP-only above was set AUTOMATICALLY (home net not found), so the UI shows a notice + the user can undo it
constexpr const char* NVS_KEY_CFG_REBOOT  = "cfgrb";
constexpr const char* NVS_KEY_OTA_BUSY    = "otabusy";  // 1 while a WiFi update is downloading; still set at boot = the update stalled and the watchdog rebooted us
constexpr const char* NVS_KEY_ESC_CATCH   = "esccatch"; // 1 = one-shot: poll MSP 217 for the first ~14 s of the next boot (Scorpion settings capture)
constexpr const char* NVS_KEY_CRSF_HZ     = "crsfhz";
constexpr const char* NVS_KEY_FC_TELEM    = "fctelem";
constexpr const char* NVS_KEY_VBAT_PIN    = "vbatpin";  // uint8 GPIO of the battery divider (0=off; 6=D4, 9=D9 — the free radio-3 pins on 2-radio boards)
constexpr const char* NVS_KEY_VBAT_RATIO  = "vbatrat";  // float divider ratio ((Rtop+Rbot)/Rbot): 23.0 for 220k/10k (12S), 11.0 for 100k/10k (6S)
constexpr const char* NVS_KEY_VBAT_CELLS  = "vbatcel";
constexpr const char* NVS_KEY_FC_RCMAP    = "fcrcmap";  // 8 bytes: the FC's channel map (MSP_RX_MAP) last answered - the pre-link posture's (0.9.926)
constexpr const char* NVS_KEY_FC_THR_CH   = "fcthrch";  // uint8 the FC's OWN throttle channel (1..16) learned from MSP_RX_MAP — what Rotorflight's governor reads
constexpr const char* NVS_KEY_FC_GOV_MODE = "fcgovmd";  // uint8 Rotorflight governor mode (MSP 142 byte 0: 0 off, 1 passthrough, 2 standard, 3 electric, 4 nitro; 255 unknown)
constexpr const char* NVS_KEY_GOV_THR_PARKED = "govthrpk"; // uint8 verdict of the last long armed spell: 0 = throttle reached full, else the % it sat at
constexpr const char* NVS_KEY_GOV_THR_MAX = "govthrmx"; // uint8 highest throttle % seen in that spell
constexpr const char* NVS_KEY_FC_TELEM_SPEED = "fctspd";  // uint8 Rotorflight telemetry link speed we keep the FC at: 1 = fast (1000/1, default), 0 = standard (250/8)
constexpr const char* NVS_KEY_BANKS_SHOWN = "bankshow"; // uint8 how many tuning banks the pages offer: 0 = every bank this flight controller has (default), 1..6 = show only that many
constexpr const char* NVS_KEY_TX_BANKS    = "txbanks";  // uint8 the transmitter's bank count (0.9.904): 0 unknown, else 2..6 in the low nibble, + 0x10 when its rates follow its banks
constexpr const char* NVS_KEY_FC_TELEM_GOOD  = "fctgood"; // 52-byte blob: the last GOOD MSP 73 image (mode, rate, ratio, sensor list) — the auto-repair's source
constexpr const char* NVS_KEY_THR_CH      = "thrch";    // uint8 throttle channel (1..16, 0=off); held at THROTTLE_SAFE_US until the TX is first heard  // uint8 cell count for per-cell display (0 = not set, show pack volts only)  // uint8 1=expect FC on telemetry line (default); 0=ignore it (plain PWM converters echo junk that parses as telemetry)  // uint8 CRSF frame rate in Hz (50/100/250); some CRSF-to-PWM converters misbehave above ~100 Hz   // one-shot: web-initiated reboot to apply a setting → next boot skips the RF window, WiFi comes straight back

// A flight "ends" (and is saved to flash) after the link has been gone this
// long. The SAME threshold decides when a returning link is a NEW flight:
// radioPoll only resets the link stats + telemetry ring for gaps ≥ this, so a
// brief mid-flight dropout — exactly the event the blackbox exists to record —
// stays part of one continuous flight instead of silently wiping it.
constexpr uint32_t FLIGHT_SAVE_AFTER_MS = 15000;

constexpr uint8_t     QUICK_BOOT_THRESHOLD = 3;
constexpr uint32_t    QUICK_BOOT_RESET_MS  = 5000;

inline Preferences prefs;
inline bool forceWifiMode = false;

// Proven-tune bookkeeping (see the tune* variables above). tunePersist is
// the ONLY writer of the two NVS keys outside boot: a flash write, so it
// runs on the ground only — immediately for an app/page edit (the MSP API
// refuses while armed), at the next quiet moment or the flight save for a
// transmitter edit.
inline void tunePersist() {
    if (!tuneEditsPending) return;
    tuneEditsPending = false;
    prefs.putUShort(NVS_KEY_EDIT_GEN, tuneEditGen);
    prefs.putULong(NVS_KEY_FLT_SINCE_EDIT, tuneFlightsSince);
}
// A setup edit: this tune is new, nothing has flown it. Edits with no
// flight in between stay ONE generation (a tuning session is one tune),
// so the sign-off key in the app keeps working.
inline void tuneNoteEdit(bool persistNow) {
    if (tuneFlightsSince > 0 || tuneEditGen == 0) tuneEditGen++;
    tuneFlightsSince = 0;
    tuneEditsPending = true;
    if (persistNow) tunePersist();
}

// Cached effective name + DNS-safe hostname, computed once in setup()
// after the board MAC is loaded so the hostname suffix is stable. Used
// by Network.h for AP SSID, mDNS hostname, and Arduino-OTA hostname.
inline String g_effectiveName;
inline String g_hostname;

//*********************************************************************
//  Channel-data periods + frame buffers
//*********************************************************************

constexpr uint32_t SBUS_PERIOD_MS = 14;     // ~71 Hz
constexpr uint32_t CRSF_PERIOD_MS = 4;      // ~250 Hz
inline uint8_t crsfRateHz = 250;
inline bool    fcTelemetryEnabled = true;
inline uint8_t vbatPin      = 0;        // battery-divider ADC GPIO (0 = feature off)
inline float   vbatRatio    = 23.0f;    // divider ratio
inline uint8_t vbatCellsCfg = 0;        // user-set cell count (0 = unset)
inline float   vbatVolts    = 0.0f;     // smoothed pack voltage (V) — app + blackbox
inline float   vbatVoltsTx  = 0.0f;     // EXTRA-slow (~7 s) copy — ONLY the V1 TX screen (Malcolm 2026-08-21)
inline uint32_t channelPacketsRx = 0;   // CHANNEL packets decoded this session (throttle stays pinned until a stable stream)
inline bool    vbatAuto     = false;
inline uint8_t throttleChannel = 3;         // NVS_KEY_THR_CH — boot-safe low until the TX is heard
// Spool-up realism state (sim mode only — see NVS_KEY_SIM_SPOOL)
inline bool    simSpoolEnabled  = false;
inline uint8_t simSpoolSeconds  = 8;        // full 1000→2000 µs spool time
inline int16_t simTorqueUs      = -120;     // rudder stab while spooling (signed)
inline uint8_t simRudderChannel = 4;
inline bool autoFlyEnabled = true;   // radios off automatically once armed + flying (Malcolm 2026-08-24)
// With Rotorflight present, auto fly mode is FORCED on — not switchable.
// Born of the 2026-08-24 crash: flying with the config link alive lets a
// blocking MSP wait starve the CRSF stream; Rotorflight reads the silence
// as signal loss and cuts the motor. Updated every loop from FC detection.
inline bool autoFlyForcedNow = false;
inline bool autoFlyActive() { return autoFlyEnabled || autoFlyForcedNow; }
// Dongle mode (Malcolm 2026-09-08: "use our app on a Nexus with other
// receivers - the dongle is simply the XIAO ESP32-S3"): the board sits on a
// spare Rotorflight UART set to MSP, speaks plain MSP (MspSerialCore.h)
// instead of MSP-inside-CRSF, outputs no channels, and takes ARMED from the
// flight controller's own status. Read once at boot, like sim mode.
inline bool     dongleEnabled = false;   // what the board IS this boot
inline uint8_t  dongleMode    = 0;       // NVS: 0 = automatic (no transceivers found = dongle; Malcolm 2026-09-08), 1 = always a dongle, 2 = always a receiver
inline bool     dongleAuto    = false;   // dongleEnabled came from the automatic rule (banner says so)
inline uint32_t dongleBaud    = 115200;
inline bool     usbFcEnabled  = false;   // this boot: the RECEIVER runs the USB host (never in sim mode - the socket is one thing at a time; a dongle hosts regardless)
inline uint8_t simMotorChannel  = 0;        // 0 = unset: spool-up does nothing until chosen
// Pulse mode (Malcolm 2026-08-25, "manual PWM — is my plan nuts?!" — it is
// not): neXt thresholds the motor channel to pure on/off, so a ramped LEVEL
// is invisible to it. Pulsing the channel between full off and full on with
// a rising duty cycle uses the sim's own rotor inertia (its spool-down IS
// realistic) as the averaging filter — head speed then climbs through the
// spool like a real governor. The ramp's progress becomes the duty.
inline bool     simSpoolPulse    = false;    // pulse (PWM) the motor channel while spooling
inline uint16_t simSpoolPulseMs  = 250;      // PWM period in ms (50..1000)
inline bool    simMotorInverted = false;    // true = HIGH µs means motor OFF (Malcolm's ch6)
inline volatile uint16_t simSpoolDbgRaw  = 0;   // live: raw motor-channel µs in
inline volatile uint16_t simSpoolDbgOut  = 0;   // live: µs actually sent to the sim
inline volatile bool     simSpoolDbgRamp = false;
constexpr uint16_t THROTTLE_SAFE_US = 885;  // well below 900: any ESC reads this as motor OFF    // pin was found by the sniffer, not set by the user   // NVS_KEY_FC_TELEM: false = ignore telemetry-line input + no Rotorflight/MSP probes            // user-configurable (NVS_KEY_CRSF_HZ): 250 native, 100/50 for fussy CRSF-to-PWM converters
constexpr uint32_t IBUS_PERIOD_MS = 7;      // ~140 Hz
constexpr uint32_t PPM_PERIOD_MS  = 25;     // 40 Hz — leaves 2-3 ms over the ~22 ms frame
constexpr uint32_t FBUS_PERIOD_MS = 9;      // ~111 Hz

// Keep the model flying through a blocking wait. Every long wait in this
// firmware calls this instead of delay()-ing blind — the comment that earned it
// is in MspFc.h: "this wait starved the channel stream and the FC flickered
// into failsafe".
//
// The guard matters as much as the pumping. On a DONGLE, or in simulator mode,
// there is no model and no radio link: D5/D6 are the flight controller's own
// MSP UART, so sbusTick() there would write CRSF RC frames straight into the
// port we are mid-conversation with. cliWait() has always known that; the MSP
// waits did not, until a safety review found it on 2026-09-14.
inline void keepFlyingTick() {
    extern void radioPoll();      // Radio.h
    extern void sbusTick();       // Output.h
    extern void protocolRx();     // Telemetry.h
    if (dongleEnabled || simEnabled) return;
    radioPoll();
    sbusTick();
    protocolRx();
}

// What a BLOCKING WAIT must keep alive: on a receiver, flying (channels in,
// frames out, telemetry parsed); on a DONGLE, the flight controller's own
// UART and USB — drained, never written to.
//
// A dongle's Serial1 IS the FC's MSP port, so keepFlyingTick() rightly does
// nothing there (0.9.715: sbusTick() would have pushed RC frames into it).
// But protocolRx() is also the READER: without it, a page's MSP request went
// out and nothing ever read the reply, so every read timed out at 2.7 s while
// the background prober — pumped by loop() — was answered normally. Malcolm
// 2026-09-19, a dongle on a Nexus-X port B: "it's not reading PIDs".
// In simulator mode Serial1 belongs to RcInput, so it is left alone.
inline void armSwitchTick();      // below, beside the flight controller's own word (0.9.923): when the arm switch went ON
inline void keepLinkTick() {
    extern void protocolRx();     // Telemetry.h
    if (dongleEnabled) { protocolRx(); return; }
    if (simEnabled) return;
    keepFlyingTick();
    armSwitchTick();              // (0.9.923) a wait is not blind to the arm switch: off and on again inside one is a new arming
}

inline uint16_t channelMicros[16];                       // initialised in setup() to 1500us
inline uint32_t lastChannelDataMs = 0;
// Failsafe (no-signal) channel values, captured from the live channels via the
// web UI or the transmitter's Failsafe page and stored in NVS (NVS_KEY_FAILSAFE).
// Applied ONLY when the signal is lost in flight (sbusTick in Output.h, the sim in
// main.cpp) - never at boot, which is always disarmed-safe (ch1-5=1500, aux low).
// B29 (13 Oct 2026): failsafeMask says WHICH channels move (bit i = channel i+1),
// as a V1 receiver's ticks do; the others hold their last position. The web page's
// Save ticks all 16; the transmitter sends its ticks with parameter 1. A failsafe
// stored before this build has no mask in NVS and reads as all 16, as it behaved.
// B29-FAILSAFE-MASK-BEGIN (dev/failsafe_mask_test.sh compiles this block on the Mac)
inline uint16_t failsafeMicros[16] = {0};
inline bool     failsafeSet        = false;
inline uint16_t failsafeMask       = 0xFFFF;
// The transmitter's parameter 1: word[1] = the high byte, word[2] = the low byte of
// 16 bits in which bit 15 is channel 1 ... bit 0 is channel 16 (V1's MakeTwobytes).
inline uint16_t failsafeMaskFromTx(uint16_t hiWord, uint16_t loWord) {
    const uint16_t tb = (uint16_t)(((hiWord & 0xFF) << 8) | (loWord & 0xFF));
    uint16_t mask = 0;
    for (uint8_t i = 0; i < 16; ++i)
        if (tb & (1u << (15 - i))) mask |= (uint16_t)(1u << i);
    return mask;
}
inline uint8_t failsafeMaskCount() {
    uint8_t n = 0;
    for (uint8_t i = 0; i < 16; ++i) if (failsafeMask & (1u << i)) ++n;
    return n;
}
// Drive the ticked channels to their saved positions. False when there is nothing
// to drive (no failsafe saved, or no channel ticked): the caller then leaves the
// frames flagged as lost, so a flight controller runs its own failsafe.
inline bool failsafeDrive() {
    if (!failsafeSet || !failsafeMask) return false;
    for (uint8_t i = 0; i < 16; ++i)
        if (failsafeMask & (1u << i)) channelMicros[i] = failsafeMicros[i];
    return true;
}
// B29-FAILSAFE-MASK-END
// SIM-NOTX-BEGIN (dev/sim_notx_test.sh compiles this block on the Mac)
// 0.9.924 (Malcolm, 11 Nov 2026: Test1 left on the simulator with the transmitter off, the sim's motor off on the saved
// failsafe - then the automatic update of 0.9.923 restarted the receiver and "suddenly and unexpectedly it turned on the
// sim motor - which was noisy so I disconnected it!!"). After a restart no transmitter has been heard yet, and the
// start-up positions went to the simulator: sticks centred, every switch channel LOW - and low on his motor channel
// means motor ON. A real model must never be given the saved positions at power-up (the arm switch may be among them:
// main.cpp setup, Output.h), but a simulator has no flight controller and nothing to arm, and the saved positions are
// exactly what the pilot chose for "no transmitter". So in simulator mode:
//  - they are given from the start, not only after a transmitter has been heard and lost;
//  - with none saved, the motor channel the spool-up was told of is put at its OFF end until a transmitter is heard.
inline bool simGivenFailsafe(bool everHeard, uint32_t quietMs, uint32_t holdMs) {
    return !everHeard || quietMs > holdMs;
}
// The microseconds for the motor channel while no transmitter has been heard and no failsafe drives it; 0 = leave it.
// (LDRC channels run 500..2500; "inverted" = HIGH means motor off.)
inline uint16_t simMotorOffUs(bool everHeard, bool failsafeDrives, uint8_t motorCh, bool inverted) {
    if (everHeard || failsafeDrives || motorCh < 1 || motorCh > 16) return 0;
    return inverted ? 2500 : 500;
}
// SIM-NOTX-END
// ARM-LIVE-BEGIN (0.9.886, Malcolm 14 Oct 2026, setting up the Havoc: on the Switches page "if I switch on arming, I
// immediately get a banner that covers the entire screen ... it hides the position of the little blip showing me where
// the channel is in relation to the threshold"). Two things hid it: the banner, and that every flight-controller request
// is refused the moment the arming channel goes high (handleMspApi), so the page's live read (MSP_RC, 105) froze at OFF.
// What the flight controller receives is known HERE without asking it: channelMicros[] is what buildCrsfFrame() sends,
// and Rotorflight turns a CRSF value back into microseconds with 0.62477120195241 x value + 881 (rx_crsf.c). So while
// the model is armed, MSP_RC is answered from this, on the flight controller's own scale, and the flight controller is
// left alone - the line on the page goes green inside the arm zone and stays there when the radios go off for flying.
inline uint16_t fcRcMicrosFromTx(uint16_t txUs) {
    long crsf = ((long)txUs - 1500) * 819L / 500L + 992L;          // exactly buildCrsfFrame()
    if (crsf < 172)  crsf = 172;
    if (crsf > 1811) crsf = 1811;
    return (uint16_t)((crsf * 62477L + 88100000L + 50000L) / 100000L);   // 0.62477 x crsf + 881, to the nearest us
}
// The 16 channels as MSP_RC carries them (U16 each, low byte first), in the hex handleMspApi answers with: 64 digits + NUL.
inline void mspRcFromLink(char* hex65) {
    static const char* d = "0123456789ABCDEF";
    for (int i = 0; i < 16; ++i) {
        const uint16_t us = fcRcMicrosFromTx(channelMicros[i]);
        hex65[i * 4]     = d[(us >> 4) & 15];  hex65[i * 4 + 1] = d[us & 15];
        hex65[i * 4 + 2] = d[(us >> 12) & 15]; hex65[i * 4 + 3] = d[(us >> 8) & 15];
    }
    hex65[64] = 0;
}
// ARM-LIVE-END
// Extra head-speed divisor applied to the FC's RPM telemetry before it goes to
// the TX. Rotorflight's CRSF 0x0C frame already carries HEAD speed (motor RPM ×
// its own main_rotor_gear_ratio), so this stays 1.0; the gear-ratio page
// (gear.js) edits the FC's ratio instead and resets this to 1 on save. It only
// still exists for a FC that reports raw motor RPM. NVS-backed (POST /api/gear).
// History: 2026-09-02 the Goblin had 10.2 here AND a backwards 10:1 on the FC —
// the two cancelled on the TX display while the governor sat at min throttle.
inline float    gearRatio          = 1.0f;
inline uint8_t  armingChannel      = 0;    // 1..16 = save the flight on DISARM of this channel; 0 = off (use link-loss save)
// The arming channel exactly as last RECEIVED from the transmitter (0 = not
// yet). Failsafe and the pre-link holds rewrite channelMicros; they never
// touch this — so a real in-flight link loss can't pass for "disarmed".
inline uint16_t lastRxArmUs        = 0;
// Gap accounting is LATENESS-based (Malcolm 2026-07-27): every packet arrives
// ~2 ms after the last (4 ms buddy-boxing) — that spacing is measured, not a
// gap. A packet only counts as a gap when it's at least this many ms LATER
// than the measured spacing, and it's billed only for the late part.
inline uint8_t  gapMinMs           = 5;    // definable via POST /api/gapmin
// Legal decoded-channel range (microseconds), == v1 MINMICROS/MAXMICROS. A
// decoded frame with any channel outside this isn't real channel data (a
// bind/MAC/parameter frame misread, or a corrupt decode); decodeChannelData()
// rejects it and holds the last good values — v1 CheckForCrazyValues parity.
constexpr uint16_t CH_MIN_MICROS = 500;
constexpr uint16_t CH_MAX_MICROS = 2500;
// LINK-AGES-BEGIN (dev/link_hold_test.sh compiles this block on the Mac)
// Output failsafe timeout (ms): how long the link may be silent before the
// output stage treats it as lost. Below this we keep streaming the held channel
// values, exactly as v1 keeps sending SbusChannels: the flight controller sees
// nothing of a shorter gap. (The first 500 ms was short enough that a brief glitch
// detached the CRSF UART and the FC saw a momentary RX-loss - channels flashed to
// zero. Then 1500, v1's FAILSAFE_TIMEOUT.)
// (0.9.922) 3000 - Malcolm, 11 Nov 2026: "let's put both timeouts to 3 seconds. A gap of over 3 seconds is very
// unlikely and remains a problem. Under three seconds and recovery is immediate." BOTH = this one and the
// transmitter's RED_LED_ON_TIME (its red LED, "disconnected", the motor-switch box that stops it sending): the two
// are kept EQUAL (the test checks the transmitter's source when it is on this Mac). At 1500 a gap of 2 s had already
// handed a Rotorflight model to its own failsafe: 0.4 s after our frames stop (rx.c: 100 ms to notice, then
// MAX_INVALID_PULSE_TIME_MS 300) it centres the sticks and the collective and takes the throttle to its failsafe value,
// and failsafe_delay (1.5 s as it comes) after the loss it disarms. The price, his to pay: a link that never returns
// leaves the model on its held sticks for 3 s, not 1.5.
constexpr uint32_t OUTPUT_FAILSAFE_MS = 3000;
// Two later ages of silence, counted FROM the hold so that they move with it. Until 0.9.922 they were the literals
// 2000 and 3000, written beside a hold of 1500; left alone they would now fall INSIDE the hold, and what waits for
// them writes flash - a stalled loop: no frames to the flight controller, deaf to the transmitter - with the model
// still flying on its held sticks.
// LINK_QUIET_MS: the channels' arming word no longer counts (the flight's "disarm edge", the governor's verdict, the
//                quick-boot count), and a phone may be given another bank. Half a second after the hold, as before.
// LINK_DEAD_MS:  the transmitter is taken to be off: deferred settings and the flight are written to flash, and the
//                black-box check may have the flight controller. A second and a half after the hold, as before.
constexpr uint32_t LINK_QUIET_MS = OUTPUT_FAILSAFE_MS + 500;
constexpr uint32_t LINK_DEAD_MS  = OUTPUT_FAILSAFE_MS + 1500;
// LINK-AGES-END
inline uint8_t  sbusFrame[25];
inline uint8_t  crsfFrame[26];
inline uint8_t  ibusFrame[32];
inline uint8_t  fbusFrame[26];
inline uint32_t lastSbusMs    = 0;
inline uint32_t sbusFramesOut = 0;          // legacy name — counts ALL output frames

// PPM via RMT
constexpr uint32_t PPM_SYNC_US     = 300;
constexpr uint32_t PPM_FRAME_US    = 22500;
constexpr uint8_t  PPM_CHANNELS    = 8;
inline rmt_data_t  ppmItems[PPM_CHANNELS + 1];
inline bool        ppmRmtReady = false;
inline rmt_obj_t*  ppmRmt      = nullptr;

//*********************************************************************
//  RX statistics, board MAC, bind state
//*********************************************************************

struct RxStats {
    uint32_t packets       = 0;
    uint32_t lastMillis    = 0;      // RADIO HEARD: the last packet of any kind (hopping, the choice of radio, every "a transmitter is there" gate)
    uint32_t aliveMillis   = 0;      // CONTROL ALIVE: what the output's failsafe goes by (controlAliveAfterPacket, below). 0 = no channels since power-on
    uint8_t  lastPayload   = 0;
    uint8_t  lastBytes[32] = {0};
    uint8_t  maxPayload    = 0;
    uint8_t  maxBytes[32]  = {0};
    uint32_t acksWritten   = 0;
};
inline RxStats rx;

// CONTROL-ALIVE-BEGIN (dev/empty_packet_test.sh compiles this block on the Mac)
// (20 Dec 2026, Malcolm's decision) A PACKET WITHOUT CHANNELS DOES NOT WAKE THE OUTPUTS. Until now the output's
// failsafe was the age of rx.lastMillis, which EVERY packet moves: one acknowledged empty packet (2 bytes, the flags
// only) ended a failsafe, a CRSF line let go was taken back, and the frames flowed again carrying channelMicros AS
// HELD - never emptied behind a loss. A receiver left powered after a link lost while armed would have given its old
// arming and throttle values to the flight controller as valid ones, until real channels came. The transmitter is
// to LOOK for its receivers with exactly such packets (an ELRS model memory loaded, its safety switch on: it reads the
// ID from the acknowledgement and then loads the right memory), so:
//  - rx.lastMillis stays what it was, RADIO HEARD: every packet moves it, and the acknowledgement, the hopping, the
//    choice of radio and every "a transmitter is there" gate go by it exactly as before;
//  - rx.aliveMillis is CONTROL ALIVE, and the output's failsafe is ITS age. A packet whose channels were taken always
//    moves it. A packet without channels (empty, or parameters only) moves it ONLY WHILE THE LINK IS ALIVE - channels
//    taken since power-on and no failsafe (its age not over the hold) - so it keeps a live link alive exactly as
//    before, and can neither end a failsafe nor be the first contact.
// THE TRAP: in ordinary flight MOST packets are empty (the transmitter sends only the channels that changed or are
// due: with still sticks one channel packet every 50 ms and about 24 empty ones between, transceiver.h
// EncodeTheChangedChannels). While the link is alive the two times are THE SAME NUMBER after every packet, so nothing
// of a connected flight changes: not the hold, not the moment of the failsafe (dev/empty_packet_test.sh plays both
// rules side by side). "Alive" here and "no failsafe" in Output.h are one comparison: age <= hold / age > hold.
inline uint32_t controlAliveAfterPacket(uint32_t aliveMs, uint32_t nowMs, bool channelsTaken, uint32_t holdMs) {
    if (channelsTaken) return nowMs;                                         // real channels: first contact, or the failsafe's end, or one more of a live link
    if (aliveMs && (uint32_t)(nowMs - aliveMs) <= holdMs) return nowMs;      // no channels, link alive: it stays alive (THE TRAP)
    return aliveMs;                                                          // no channels, never connected or in failsafe: heard, and nothing wakes
}
// CONTROL-ALIVE-END

// BLE-interference quarantine for the link statistics (Malcolm 2026-07-27,
// lodge test: TX-side perfect at 1 m, RX blackbox pessimistic). The ESP32's
// BT radio — a phone attached over BLE, or the connect/disconnect bursts —
// desenses the nRF24s centimetres away. Those deaf spells are OUR doing, not
// link quality, and never occur in real flight (fly mode kills BLE). While
// quarantined, gaps and swaps are not billed to the flight.
inline volatile bool bleStatsClientUp   = false;  // mirrors BLE client attach (set in BleConfig.h)
inline volatile bool bleStatsRadioOn    = false;  // mirrors BLE advertising/on (set in BleConfig.h)
inline uint32_t      bleStatsQuietUntilMs = 0;    // covers connect/disconnect/start/stop bursts
// Malcolm 2026-07-27 round 2: "nobody flies with Bluetooth switched on —
// that would be nuts." If the BT radio is on AT ALL, gap/swap figures are
// hearsay — don't count them, full stop. Stats accumulate only in genuine
// RF-only (fly-mode) conditions, which is the only regime that matters.
// Self-stall quarantine (Malcolm's field find 2026-07-31): the disarm-edge
// flight save writes flash from loop() — with 20 slots the save + rotation
// stalls the loop ~1 s, the nRF FIFO overflows, and the next packet was
// billed 808 ms late AT THE DISARM. Deliberate on-ground housekeeping must
// not be measured as link quality: the save announces itself here first.
inline uint32_t statsSelfStallUntilMs = 0;
// 0.9.875: a Version 2 transmitter in its Rotorflight menu asks for Bluetooth (TX parameter 36, TxParams.h) so that its
// screen can join us as the phone app does; the ask is renewed every few seconds while the menu is open. While this
// holds, Network.h keeps Bluetooth up (and brings it up) unless we are armed; once it lapses the ordinary rules apply.
constexpr uint32_t TX_BLE_WANTED_MS = 20000;
inline uint32_t txBleWantedUntil = 0;
inline bool     txBleWantedSeen  = false;
inline bool txBleWanted() { return txBleWantedUntil && (int32_t)(millis() - txBleWantedUntil) < 0; }

// millis() of the last channel MOVEMENT (any channel changed >12 us).
// Shared by the battery guardian and the flight save: 'sticks still' means
// the pilot is provably not flying (an autorotation is never hands-still).
inline uint32_t lastChMoveMs = 0;

inline bool bleStatsQuarantine() {
    return bleStatsRadioOn || bleStatsClientUp ||
           (int32_t)(bleStatsQuietUntilMs   - millis()) > 0 ||
           (int32_t)(statsSelfStallUntilMs  - millis()) > 0;
}
// Fly-now stats zero (Malcolm 2026-07-28): set by the fly_arm path, fired
// from loop() ~3 s later — the flight record restarts once the radios are
// truly quiet, so the flight begins at Fly, not at the bench.
inline uint32_t statsZeroAtMs = 0;

// Per-connection (per-flight) link statistics — inter-packet gaps, frame rate,
// and a gap histogram. Reset when a fresh connection starts (a >500 ms gap), so
// after landing these hold the just-completed flight's figures — post-flight
// analysis without the transmitter. Gaps in microseconds (micros() gives the
// resolution the ~500 Hz frame needs; a flight is well under the ~71 min wrap).
struct LinkStats {
    uint32_t connStartMs = 0;    // when this connection began
    uint32_t paramOps = 0;       // Rotorflight edits/reads via the TX this session — explains bigger gaps
    uint32_t packets     = 0;    // packets received this connection
    uint32_t lastPktUs   = 0;    // micros() of the last packet
    uint32_t maxGapUs    = 0;    // longest LATENESS (interval minus expected spacing)
    uint64_t gapSumUs    = 0;    // sum of counted lateness (for the average)
    uint32_t gapCount    = 0;
    // Expected packet spacing (~2 ms solo, ~4 ms buddy-box), derived the
    // V1 TX's way: packets counted over ~1-second windows (Malcolm's
    // design — his TX counts acks per second). Interval-based estimators
    // failed twice: a mean absorbed retry delays (read 483 on a 503 link)
    // and a floor tracker collapsed into FIFO read-bursts (near-0 "gaps"
    // when the loop drains two packets in one gulp).
    uint32_t expectedGapUs = 0;
    uint32_t secWindowStartMs = 0;   // rate window opened (0 = not counting)
    uint16_t secWindowCount   = 0;   // packets in the current window
    // lateness histogram (ms buckets): 0:<8  1:8-16  2:16-32  3:32-64  4:64-150  5:>=150
    uint32_t hist[6]     = {0};
    // Ring of the most recent recorded gaps. The TX's power-off routine stalls
    // its RF loop (shutdown screen / countdown) and then sends a few dying
    // packets, which records one or two HUGE gaps in the flight's final
    // seconds — shutdown artifacts, not link quality. maybeSaveFlight uses
    // this ring to trim them out of the saved record (Malcolm 2026-07-23:
    // "the final gap — switching off the transmitter — might be worrying").
    struct TrailGap { uint32_t us; uint32_t atMs; uint8_t bucket; };
    TrailGap recent[6]   = {};
    uint8_t  recentIdx   = 0;
    // Per-flight transceiver accounting (Malcolm 2026-07-23): radioSwaps and
    // radioActiveMs[] accrue for the LIFETIME of the boot — snapshot them at
    // flight start so the flight record can report this flight's share.
    uint32_t swapsAtStart      = 0;
    uint32_t radioMsAtStart[3] = {0, 0, 0};
    // Continuously refreshed while the link is LIVE, frozen at signal loss:
    // per-flight radio time reads (AtLive - AtStart) so the flight's split
    // stops at the last packet instead of growing while the radios keep
    // listening on the bench (R1+R2 exceeded the flight duration before).
    uint32_t radioMsAtLive[3]  = {0, 0, 0};
    // Same freeze for the SWAP count (Malcolm 2026-07-27): the radios hunt
    // (and swap) endlessly while the TX is off — those bench swaps must not
    // be billed to the flight. Refreshed while live, frozen at signal loss.
    uint32_t swapsAtLive       = 0;
    // The flight's OWN swap counter (same day, round 2): incremented at the
    // swap site only when the link is live, grace has passed, and we're not
    // in BLE quarantine — so bench hunting AND BLE-desense swaps never land
    // in the flight record at all.
    uint32_t flightSwaps       = 0;
    uint32_t maxGapAtMs = 0;   // millis() when maxGapUs was recorded (0 = unknown)
    // False until the connection outlives LINK_STATS_GRACE_MS — the V1 TX's
    // connect handshake pauses its RF, so stats/baselines start after it.
    bool     graceDone         = false;
};
inline LinkStats linkStats;

// Shutdown-artifact trim: a gap this big, recorded this close to the link's
// death, is treated as the TX switching off rather than flight link quality.
constexpr uint32_t SHUTDOWN_TRIM_WINDOW_MS = 8000;
constexpr uint32_t SHUTDOWN_TRIM_MIN_US    = 150000;   // < real jitter never reaches this; failsafe class

// Gap figures with the shutdown artifact removed — non-destructive copies.
// While the link is LIVE this returns the honest raw stats (an ongoing real
// dropout must show). Once the link has been dead a few seconds, the trailing
// failsafe-class gaps (the TX's power-off stall) are excluded, so neither the
// live "Current" view nor the saved record shows a scary bogus longest-gap
// (Malcolm's lodge test, 2026-07-23). Single code path for save + display.
inline void gapsForDisplay(uint32_t& maxUs, uint32_t& avgUs, uint32_t hist[6], uint32_t& maxAtMs) {
    maxUs   = linkStats.maxGapUs;
    maxAtMs = linkStats.maxGapAtMs;
    for (uint8_t i = 0; i < 6; ++i) hist[i] = linkStats.hist[i];
    uint64_t sum = linkStats.gapSumUs;
    uint32_t cnt = linkStats.gapCount;
    bool linkDead = rx.lastMillis != 0 && (uint32_t)(millis() - rx.lastMillis) >= 3000;
    if (linkDead) {
        bool trimmedMax = false; uint32_t survivorMax = 0, survivorAt = 0;
        for (const auto &g : linkStats.recent) {
            if (!g.us) continue;
            // ANY counted gap in the trailing window is a shutdown artifact
            // candidate — the V1 TX's power-off ritual also hesitates in the
            // tens-of-ms class, not just the failsafe class (0.9.275).
            if ((uint32_t)(rx.lastMillis - g.atMs) <= SHUTDOWN_TRIM_WINDOW_MS) {
                if (hist[g.bucket]) hist[g.bucket]--;
                if (cnt) cnt--;
                sum -= (sum >= g.us) ? g.us : sum;
                if (g.us == maxUs) trimmedMax = true;
            } else if (g.us > survivorMax) { survivorMax = g.us; survivorAt = g.atMs; }
        }
        if (trimmedMax) {
            maxUs = survivorMax;   // best surviving estimate of the real max
            maxAtMs = survivorAt;
            if (!maxUs) {          // else: ceiling of the highest populated bucket
                static const uint32_t ceilUs[6] = {8000, 16000, 32000, 64000, 150000, 150000};
                for (int8_t b = 5; b >= 0; --b)
                    if (hist[b]) { maxUs = ceilUs[b]; break; }
                maxAtMs = 0;       // position unknown for a bucket-ceiling estimate
            }
        }
    }
    avgUs = cnt ? (uint32_t)(sum / cnt) : 0;
}

// Once the link has been dead a few seconds, make the shutdown trim
// PERMANENT: a quick TX-on again (same flight continuing) would otherwise
// resurrect the power-off artifact into the live stats — gapsForDisplay
// only trims while the link is dead. One shot per loss episode; called
// every loop from main.cpp.
inline void scrubShutdownGapsTick() {
    static uint32_t scrubbedForLoss = 0;
    if (rx.lastMillis == 0 || (uint32_t)(millis() - rx.lastMillis) < 3000) return;
    if (scrubbedForLoss == rx.lastMillis) return;
    scrubbedForLoss = rx.lastMillis;
    bool trimmedMax = false; uint32_t survivorMax = 0, survivorAt = 0;
    for (auto &g : linkStats.recent) {
        if (!g.us) continue;
        // ANY counted gap in the trailing window is a shutdown artifact
        // candidate — the V1 TX's power-off ritual also hesitates in the
        // tens-of-ms class, not just the failsafe class (0.9.275).
        if ((uint32_t)(rx.lastMillis - g.atMs) <= SHUTDOWN_TRIM_WINDOW_MS) {
            if (linkStats.hist[g.bucket]) linkStats.hist[g.bucket]--;
            if (linkStats.gapCount) linkStats.gapCount--;
            linkStats.gapSumUs -= (linkStats.gapSumUs >= g.us) ? g.us : linkStats.gapSumUs;
            if (g.us == linkStats.maxGapUs) trimmedMax = true;
            g = {};                     // gone for good
        } else if (g.us > survivorMax) { survivorMax = g.us; survivorAt = g.atMs; }
    }
    if (trimmedMax) {
        linkStats.maxGapUs   = survivorMax;
        linkStats.maxGapAtMs = survivorAt;
        if (!linkStats.maxGapUs) {
            static const uint32_t ceilUs[6] = {8000, 16000, 32000, 64000, 150000, 150000};
            for (int8_t b = 5; b >= 0; --b)
                if (linkStats.hist[b]) { linkStats.maxGapUs = ceilUs[b]; break; }
            linkStats.maxGapAtMs = 0;
        }
    }
}

// (0.9.896: the "hello wave" is gone - Malcolm, 16 Oct 2026: "Because we have Bluetooth connection or Wi-Fi connection,
// whenever we have arming switched off and almost immediately, I think it's fair to say we no longer need the wave option
// to remind us of this fact, so we can remove this." It wiggled the chosen channels (ch1 by default) for 1.6 s whenever
// Bluetooth came up - power-on, disarming, a landing - and on demand (/api/wave). Nothing moves a servo by itself now.)

// Flight telemetry time-series — one sample/second of ESC temp, head speed and
// battery, into a ring holding the last ~20 min. Reset on a fresh connection so
// it captures the immediately-preceding flight; plotted on the Black box page so
// you can watch (e.g.) ESC temp track head speed. ~6 bytes/sample × 1200 ≈ 7 kB.
struct TeleSample {
    uint8_t  escC   = 0;     // ESC temperature, °C
    uint16_t headRpm = 0;    // head speed, rpm
    uint16_t cV     = 0;     // battery, centivolts (V × 100)
    uint16_t dA     = 0;     // current, deci-amps (A × 10)
};
constexpr uint16_t TELE_RING = 1200;
inline TeleSample teleRing[TELE_RING];
inline uint16_t   teleCount = 0;         // valid samples (<= TELE_RING)
inline uint16_t   teleHead  = 0;         // next write index (ring)
inline uint32_t   teleLastSampleMs = 0;

inline uint8_t boardMac[8] = {0};      // v1 sends our 8-byte board ID in early acks

struct BindStateT {
    bool     bound          = false;
    uint8_t  pipe[5]        = {0};
    uint32_t boundMillis    = 0;
    uint32_t attempts       = 0;
};
inline BindStateT bindState;

//*********************************************************************
//  Dual-radio state
//*********************************************************************
// Both radios share SCK/MOSI/MISO, each with its own CE/CSN. Radio1 is primary;
// Radio2 is optional (probed at boot). Both configured identically so we can
// swap CE between them on packet loss — same pattern as v1 on the Teensy.

inline RF24 radio1(PIN_NRF_CE,  PIN_NRF_CSN,  NRF_SPI_HZ);
inline RF24 radio2(PIN_NRF_CE2, PIN_NRF_CSN2, NRF_SPI_HZ);
inline RF24 radio3(PIN_NRF_CE3, PIN_NRF_CSN3, NRF_SPI_HZ);
inline RF24* radios[3]    = { &radio1, &radio2, &radio3 };
inline RF24* currentRadio = &radio1;

// Independent per-slot presence — probed at boot. radioPresent[i] is true
// iff the chip at slot i+1 responds on SPI. swapRadios() rotates only
// through present slots, so a missing or failed radio is skipped.
inline bool     radioPresent[3]      = { false, false, false };
inline uint8_t  numRadiosPresent     = 0;        // 0..3
inline uint8_t  activeRadioIdx       = 1;       // for UI display: 1, 2, or 3
inline uint32_t radioSwaps           = 0;
inline uint32_t lastRadioSwapMs      = 0;

// Per-radio active-time accumulators. radioActiveMs[i] counts ms that slot
// i+1 has spent as the currently-listening radio (across all swaps). The
// time accumulating for the active radio right now is held separately in
// radioActiveStartMs and is added in by radioElapsedSec() when read.
inline uint32_t radioActiveMs[3]     = { 0, 0, 0 };
inline uint32_t radioActiveStartMs   = 0;

// Stepped down from 200 ms → 50 ms each after the prototype test
// showed swaps were sluggish during real fades. At the V1 protocol's
// ~125 Hz packet rate, 50 ms = about 6 missed packets — quick enough
// to find a working slot during real antenna shadowing without
// thrashing on the routine 1–2-packet gaps. The 50 ms cooldown is
// enough for the incoming radio to wake out of standby and start
// receiving before we'd consider swapping again.
constexpr uint32_t RADIO_SWAP_PACKET_TIMEOUT_MS = 50;
constexpr uint32_t RADIO_SWAP_COOLDOWN_MS       = 50;
// Once we've cycled through every present radio without a single packet coming
// back, the TX is simply gone — swapping again at the 50 ms cooldown just storms
// (~20 swaps/s: floods the event log + serial, blocks the loop ~13 ms each, and
// the burst tears down CRSF output → channels flash to zero in the FC). After
// trying all radios we back off to this slow dead-link probe; the instant a real
// packet lands, fast failover re-arms.
constexpr uint32_t RADIO_SWAP_DEAD_RETRY_MS     = 1000;

//*********************************************************************
//  Ack-payload rotation state
//*********************************************************************

constexpr uint8_t ACK_PAYLOAD_BYTES = 6;     // v1 PAYLOADSIZE
inline uint8_t  ackByteZero    = 1;
// Run the MAC broadcast phase like v1 does — the v1 TX uses ack[0]==0 / ack[0]==1
// frames to capture the receiver's 8-byte MAC and decide bind success. With this
// initialised at 0 (not MAC_ACK_THRESHOLD), the first MAC_ACK_THRESHOLD acks of
// each connection send the real chip boardMac in two halves so the TX recognises
// the receiver, then loadNextAck() hands over to the telemetry rotation. Reset to
// 0 on every reconnect (a >500 ms ack gap), so the MAC is re-delivered each time.
inline uint32_t macAcksSent    = 0;
inline bool     idBroadcasting = false;      // true while we're putting the board ID on ack slots 0/1 (diagnostic, surfaced in state.json)
inline bool     beingFlown     = false;      // latched once a control channel moves past MAC_STICK_DEADBAND on the current connection
inline uint8_t  telemetryItem  = 0;
inline uint8_t  nextChannelIdx = CHAN82_INDEX;
inline uint32_t lastHopMs      = 0;
inline bool     hopPending     = false;
inline bool     fhssEnabled    = false;      // off until link is proven on a fixed channel

//*********************************************************************
//  Radio self-test result
//*********************************************************************

struct RadioSelfTest {
    bool    ran           = false;
    bool    beginOk       = false;
    bool    chipConnected = false;
    bool    channelOk     = false;
    bool    dataRateOk    = false;
    uint8_t channelRead   = 0xFF;
    uint8_t dataRateRead  = 0xFF;
    const char* verdict   = "not run";
};
inline RadioSelfTest rfTest;

//*********************************************************************
//  FC telemetry (CRSF inbound)
//*********************************************************************

struct FcTelem {
    bool     valid          = false;
    float    fcBattVolts    = 0.0f;
    float    fcBattAmps     = 0.0f;
    uint32_t fcBattMah      = 0;
    uint8_t  fcBattPct      = 0;
    int8_t   fcUplinkRssi   = 0;
    uint8_t  fcUplinkLq     = 0;
    int8_t   fcUplinkSnr    = 0;
    int16_t  attitudePitch  = 0;        // mrad
    int16_t  attitudeRoll   = 0;
    int16_t  attitudeYaw    = 0;
    uint32_t fcMotorRPM     = 0;        // first value of the CRSF RPM frame (0x0C) — Rotorflight sends HEAD speed here (motor RPM × main gear ratio), not motor RPM
    uint32_t rpmMs          = 0;        // millis() of the last RPM frame — 'rotor stopped' needs a FRESH zero (landing wiggle, 0.9.569)
    float    fcEscTempC     = 0.0f;     // first value of the CRSF temperature frame (0x0D), deci-°C/10 — ESC temp
    char     flightMode[16] = {0};
    uint32_t framesParsed   = 0;
    uint32_t bytesIn        = 0;
    uint32_t crcErrors      = 0;
    uint32_t responsesSent  = 0;
    uint32_t lastFrameMs    = 0;
};
inline FcTelem fcTelem;

// Raw byte ring buffer — captures every byte received on D5 regardless of
// protocol. Lets us reverse-engineer FC traffic in modes where our parser is
// wrong or absent. Surfaced on /diagnostics as the "Recent raw" hex line.
constexpr size_t FC_RAW_RING_SIZE = 128;
inline uint8_t  fcRawRing[FC_RAW_RING_SIZE] = {0};
inline uint16_t fcRawHead   = 0;
inline uint16_t fcRawCount  = 0;
inline uint32_t fcRawTotal  = 0;

// Shared 128-byte byte-stream buffer used by all per-protocol parsers (one
// protocol is active at a time, so they don't collide).
inline uint8_t  fcRxBuf[128];
inline uint8_t  fcRxLen = 0;

// IBUS2 sensor protocol
struct IbusSlot {
    uint8_t type;       // FlySky sensor type code
    uint8_t dataLen;    // payload length in bytes (2 or 4)
};
constexpr IbusSlot IBUS_SLOTS[] = {
    { 0x03, 2 },   // slot 1: external voltage in 0.01 V units
    { 0x09, 2 },   // slot 2: RF link quality 0..100
};
constexpr uint8_t IBUS_NUM_SLOTS = sizeof(IBUS_SLOTS) / sizeof(IBUS_SLOTS[0]);
inline uint8_t ibusRxBuf[4];
inline uint8_t ibusRxIdx = 0;

//*********************************************************************
//  Event log (Black-box page)
//*********************************************************************
// ~2.5 KB in-RAM ring of textual events. Useful for "what happened in the last
// few seconds" debugging without serial.

struct EventLog {
    static constexpr size_t SIZE     = 128;
    static constexpr size_t MSG_LEN  = 80;
    char     msgs[SIZE][MSG_LEN] = {};
    uint32_t when[SIZE]          = {};
    size_t   head                = 0;
    size_t   count               = 0;
    uint32_t added               = 0;   // every add() ever, so eventsPersist() can append just the new lines (0.9.551)

    void add(const char* msg) {
        when[head] = millis();
        strncpy(msgs[head], msg, MSG_LEN - 1);
        msgs[head][MSG_LEN - 1] = '\0';
        head = (head + 1) % SIZE;
        if (count < SIZE) count++;
        added++;
    }
};
inline EventLog events;

//*********************************************************************
//  Web server, boot millis, build-days
//*********************************************************************

inline WebServer server(80);
inline uint32_t  bootMillis = 0;
inline uint32_t  buildDays  = 0;     // days since 2020-01-01, populated in setup()
inline bool      httpServerStarted = false;
inline volatile bool flyArmRequested = false;
inline bool      littleFsMounted = false;

//*********************************************************************
//  MSP bridge (TCP server on port 5760 → CRSF UART → FC)
//*********************************************************************
// When CRSF is the selected output protocol and a Rotorflight Configurator
// (or any MSP client) connects to port 5760, we become a transparent byte
// pipe: TCP bytes get written to Serial1 (D6 → FC), and bytes arriving on
// Serial1 from the FC (D5) get forwarded to the TCP client in addition to
// the local telemetry parser. RC frame transmission on D6 is suspended
// while a client is connected (you're configuring, not flying).
//
// Port 5760 is the Rotorflight / Betaflight standard for TCP-MSP.

constexpr uint16_t MSP_BRIDGE_PORT = 5760;

inline WiFiServer mspBridge(MSP_BRIDGE_PORT);
inline WiFiClient mspClient;
inline bool       mspBridgeStarted = false;     // server listening
inline bool       mspBridgeActive  = false;     // a client is connected RIGHT NOW
inline uint32_t   mspBridgeBytesIn  = 0;        // FC -> TCP (telemetry/MSP responses)
inline uint32_t   mspBridgeBytesOut = 0;        // TCP -> FC (MSP requests)
inline uint32_t   mspBridgeConnectMs = 0;       // when current client connected
inline uint32_t   mspBridgeConnections = 0;     // total connections since boot

//*********************************************************************
//  FC detection (MSP-over-CRSF probe)
//*********************************************************************

struct FcInfo {
    bool     detected         = false;
    bool     versionKnown     = false;
    char     variant[5]       = {0};     // e.g. "RTFL" / "BTFL" / "INAV"
    uint8_t  fwMajor          = 0;       // firmware semver (e.g. 2.3.0)
    uint8_t  fwMinor          = 0;
    uint8_t  fwPatch          = 0;
    uint8_t  mspProto         = 0;       // MSP protocol version
    uint8_t  apiMajor         = 0;       // MSP API version (separate from fw version)
    uint8_t  apiMinor         = 0;
    uint8_t  cells            = 0;       // battery cell count from MSP_BATTERY_STATE (0 = unknown)
    bool     armed            = false;   // MSP_STATUS flight-mode flag bit 0 (BOXARM) - the FC's own word, used in dongle mode
    uint32_t armedMs          = 0;       // millis() of the last MSP_STATUS that set `armed` (0 = never)
    // 0.9.551 — what Rotorflight's governor actually listens to. Learned
    // once from MSP_RX_MAP / MSP_GOVERNOR_CONFIG, kept in NVS (a TX-on
    // boot never gets to ask), refreshed whenever a page reads them.
    uint8_t  throttleCh       = 0;       // FC's throttle channel 1..16 (0 = unknown)
    // 0.9.925: the whole channel map (MSP_RX_MAP: the channel, 0-based, feeding A E R C T AUX1 AUX2 AUX3), asked at EVERY
    // boot - RAM only. The arm switch's channel is learned through it (MspFc.h auxToChannel): arming on channel 5 for
    // ExpressLRS is a map change ("map AECR1T23"), which the NVS throttle cache above would never have noticed.
    uint8_t  rcMap[8]         = {0};
    uint8_t  rcMapLen         = 0;       // bytes held (0 = not answered since boot)
    uint8_t  govMode          = 0xFF;    // MSP 142 byte 0 (3 electric / 4 nitro = governed; 0xFF = unknown)
    uint8_t  rxMapTries       = 0;       // silent-probe caps so an unhelpful FC can't hold the latch open
    uint8_t  govTries         = 0;
    // 0.9.556 — the FC's CRSF telemetry setup (MSP 73), read once after
    // detection. Rotorflight 4.6 sends ONLY the sensors in this list, so an
    // emptied list makes a perfectly healthy FC mute (Goblin 770, 2026-09-03:
    // no volts/RPM on the transmitter, list and link rate all zero, cause
    // unknown). Watched so the pages can shout and offer the one-tap fix.
    bool     telemCfgKnown    = false;
    uint8_t  telemCfgTries    = 0;
    uint8_t  telemMode        = 0;       // 0 native / 1 custom
    uint16_t telemRate        = 0;       // link rate (Rotorflight default 250)
    uint16_t telemRatio       = 0;       // link ratio (default 8)
    uint8_t  telemSensors     = 0;       // populated slots of the 40
    // 0.9.563 — the FC's setup zeroed itself AGAIN (2026-09-04, 14:00-14:21,
    // nothing wrote MSP 74 through the receiver), so the receiver keeps the
    // last GOOD 52-byte image (RAM + NVS) and puts it back in RAM whenever a
    // re-read finds it empty — it only ever bites if an EEPROM save follows.
    uint8_t  telemGood[52]    = {0};
    bool     telemGoodValid   = false;
    uint8_t  telemSpeedPref   = 1;       // 1 = fast (1000/1), 0 = standard (250/8) — NVS_KEY_FC_TELEM_SPEED
    // How many tuning banks the pages offer (0.9.742). 0 = every bank this
    // flight controller has; 1..6 = show only that many, for a pilot who
    // uses fewer. It never hides the bank the FC is actually ON — see
    // LDRC.bankCount() in app.js. NVS_KEY_BANKS_SHOWN.
    uint8_t  banksShown       = 0;
    // THE TRANSMITTER'S BANK COUNT (0.9.904). A V2 transmitter tells the receiver how many banks this model has (its
    // Model options 'Six banks' switch: 4 or 6) over the Bluetooth pipe - GET /api/tx/banks?n=N&rates=F - when the pipe
    // comes up and whenever the switch is flipped. The pages follow it: the tuning pages draw that many banks, the Bank
    // selector on the Switches page is locked to that many positions, and both sides warn when the flight controller's
    // bank line has another count (Malcolm, 21 Oct 2026: "it's important that the app and the transmitter are set to
    // the same settings ... if one of them changes the number of banks without saving the switches and knob settings
    // afterwards, the other does not know"). 0 = never told (a V1 transmitter, or an older V2): banksShown stands.
    // Kept in NVS (NVS_KEY_TX_BANKS) so it follows the model from phone to phone and survives a reboot.
    uint8_t  txBanks          = 0;       // 0 unknown, else 2..6 (4 or 6 from an LDRC transmitter)
    bool     txRatesFollow    = false;   // the transmitter's rates follow its banks (its Rates selector is its Bank selector)
    bool     telemRecheck     = false;   // the poll re-reads MSP 73 at its next slot (watch, or after a write/reboot)
    bool     telemRepairDue   = false;   // found empty with a good image cached: the poll writes it back (RAM) at its next slot
    uint32_t telemCheckedMs   = 0;       // millis() of the last MSP 73 reply
    uint32_t telemAskedMs     = 0;       // millis() of the last MSP 73 the poll sent (the 30-s watch cadence)
    uint8_t  telemRepairs     = 0;       // RAM repairs done this boot (capped — a repair that never sticks stops)
    uint32_t probesSent       = 0;
    uint32_t lastProbeMs      = 0;
    uint32_t lastResponseMs   = 0;
};
inline FcInfo fcInfo;
// 0.9.917 (Malcolm, 4 Nov 2026, Black Thunder 1: "if the receiver boots up with the transmitter already on, we can never have
// a Bluetooth connection from the app without rebooting the receiver first"): a flight controller that answers KNOWS whether
// it is armed, and its word beats the receiver's arming-channel guess - the switch's sense, the channel number, a model whose
// arming channel was never set all make that guess wrong, and a wrong "armed" keeps the radios down for good. Fresh = within
// 2.5 s (the dongle's rule, dongleDisarmedConfirmed); stale or none = the arming channel, as before. Used by the auto fly
// mode's teardown (main.cpp), the Bluetooth boot window, the flying heuristic and the disarm revival (Network.h).
inline bool fcArmedWordFresh() { return fcInfo.detected && fcInfo.armedMs && (uint32_t)(millis() - fcInfo.armedMs) < 2500; }

// ARMLOCK-BEGIN (dev/armlock_test.sh compiles this block on the Mac)
// 0.9.923 (Malcolm, 11 Nov 2026, Test1: a transmitter model that arms on channel 16, while that board's Rotorflight has
// its arm switch on channel 6, where the model keeps another switch high: "frequently the iOS app has warned me that
// arming is on when it was not"). The log: "Config refused: model is ARMED" four times in half a minute - while the
// flight controller, asked every two seconds for the phone, said it was NOT armed, and the radios (0.9.917) believed
// it. The app's pages and its red banner did not: they went by the arming channel alone, and that is a guess (which
// channel, which way up, a switch that is on while the flight controller refuses to arm). Now they go by the one who
// knows, without giving up the instant lock:
//  - the flight controller's own "armed" locks everything, as before (it counts for 5 s), and once it has said so
//    with the arm switch on, the lock stays until the switch is seen OFF - through a gap in the radio link too, while
//    the model flies on its held channels - and it is not asked again in flight;
//  - the arm switch going ON locks at once, and for the first 0.3 s nobody is asked: a model that IS being armed is
//    not talked to in that moment (a page's request that arrives then waits it out, the link and the output running);
//  - after that the switch alone no longer says "armed". The flight controller's "not armed" lifts the lock when it
//    was said at least those 0.3 s after the switch went on and is not older than a second and a half; without such
//    a word it is ASKED (one MSP 101, the question a dongle asks four times a second). No answer, or nobody to ask
//    = the switch stands, as before.
// Rotorflight arms within a frame or two of its switch, and latches a refused arming until the switch goes off (core.c,
// ARMING_DISABLED_ARM_SWITCH); an arming it only delays (a DShot beacon, the gyro calibration) is seen at the next
// question, a second and a half later at most.
// The question is BOUNDED (the independent review of this change, the same morning): the first one of an arming may
// hold loop() for 0.4 s and no more - with the 0.3 s before it, 0.7 s at the very worst, the link and the output
// running throughout - and an answer that is slower than that is collected by loop() itself, the page being told
// "busy, try again". Only a question that renews a "not armed" given a moment ago may wait the 1.5 s a flight
// controller busy with a page's reads can take. And an answer never opens the door by itself: when it is in, the
// rule is read again, so a switch flicked off and on while the question was out is a new arming, locked.
constexpr uint32_t FC_ARMED_HOLD_MS     = 5000;   // the flight controller's "armed" counts this long
constexpr uint32_t FC_NOT_ARMED_MS      = 1500;   // its "not armed" lifts a switch that is on for this long; then it is asked again
constexpr uint32_t FC_WORD_FRESH_MS     = 2500;   // what the radios call fresh (fcArmedWordFresh, 0.9.917): the app is shown the same
constexpr uint32_t ARM_SWITCH_SETTLE_MS = 300;    // its "not armed" must have been said this long after the switch went on
constexpr uint32_t FC_ASK_FIRST_MS      = 400;    // the first question of an arming may hold loop() this long
constexpr uint32_t FC_ASK_RENEW_MS      = 1500;   // one that renews a "not armed" given for this switch-on, this long
constexpr uint32_t FC_RENEW_MAX_AGE_MS  = 5000;   // ... if that "not armed" is no older than this
constexpr uint32_t FC_ASK_ANSWER_MS     = 1500;   // a question still unanswered after this: the flight controller is deaf
constexpr uint32_t FC_DEAF_REST_MS      = 5000;   // ... and is left alone this long (the arm switch stands meanwhile)
enum ArmVerdict : uint8_t { ARM_NOT = 0, ARM_FC_SAYS = 1, ARM_SWITCH_SAYS = 2, ARM_ASK_FC = 3 };
struct ArmFacts {
    bool     fcAnswers;              // a flight controller is known here and can be asked
    bool     fcWordKnown;            // it has said "armed" or "not armed" at least once
    bool     fcArmed;                // its last word
    uint32_t fcWordAgeMs;            // how old that word is
    bool     switchOn;               // the arming channel reads ON
    uint32_t switchOnForMs;          // and has for this long
    bool     fcArmedSinceSwitchOn;   // it has said "armed" since the switch went on
};
inline ArmVerdict armVerdict(const ArmFacts& f) {
    if (f.fcWordKnown && f.fcArmed && f.fcWordAgeMs < FC_ARMED_HOLD_MS) return ARM_FC_SAYS;
    if (!f.switchOn) return ARM_NOT;
    if (f.fcArmedSinceSwitchOn) return ARM_FC_SAYS;                         // this arming was confirmed: locked until the switch goes off
    if (!f.fcAnswers) return ARM_SWITCH_SAYS;                               // nobody to ask: the switch is all there is
    if (f.switchOnForMs < ARM_SWITCH_SETTLE_MS) return ARM_SWITCH_SAYS;     // just switched on: locked, and nobody is asked yet
    if (f.fcWordKnown && !f.fcArmed && f.fcWordAgeMs < FC_NOT_ARMED_MS &&
        f.fcWordAgeMs + ARM_SWITCH_SETTLE_MS <= f.switchOnForMs) return ARM_NOT;   // its own fresh "not armed", said after the switch had settled
    return ARM_ASK_FC;
}
// What the app is SHOWN (the red banner, the ARMED dot on the channels page, the pages' own look before a write): the rule
// the radios go by - the flight controller's word while it is fresh, else the switch - so the banner never announces
// "WiFi and Bluetooth are switching off" while they stay on. The switch alone must have been on for the settle time, so
// a transmitter switched on beside an open app does not flash ARMED before the flight controller's first answer.
inline bool armShown(const ArmFacts& f) {
    if (f.fcWordKnown && f.fcArmed && f.fcWordAgeMs < FC_ARMED_HOLD_MS) return true;
    if (f.switchOn && f.fcArmedSinceSwitchOn) return true;
    if (f.fcAnswers && f.fcWordKnown && f.fcWordAgeMs < FC_WORD_FRESH_MS) return false;   // its fresh "not armed"
    return f.switchOn && f.switchOnForMs >= ARM_SWITCH_SETTLE_MS;
}
// The arm switch followed: when it went ON, and whether the flight controller has said "armed" since. Stepped on every
// pass of loop() and inside the waits (keepLinkTick), so the moment is known to a millisecond or two; off and on again
// is a new arming, and the flight controller's word from before it no longer counts.
// quietButLastOn: the link has gone quiet with the transmitter's last word on the arming channel ON, and not yet for
// so long that the transmitter is taken to be off. A CONFIRMED arming is kept through that - the model is flying on
// its held channels, and when the packets return it is the same arming: locked at once, nobody asked. An arming the
// flight controller never confirmed is not kept: with no link there is no switch, as before.
struct ArmSwitchTrack { uint32_t onSinceMs; bool fcConfirmed; };   // onSinceMs 0 = it does not read ON
inline void armSwitchStep(ArmSwitchTrack& t, bool readsOn, bool quietButLastOn, bool fcArmed, uint32_t fcWordMs, uint32_t nowMs) {
    if (!readsOn) {
        if (quietButLastOn && t.onSinceMs && t.fcConfirmed) return;
        t.onSinceMs = 0; t.fcConfirmed = false;
        return;
    }
    if (!t.onSinceMs) { t.onSinceMs = nowMs ? nowMs : 1; t.fcConfirmed = false; }
    if (fcArmed && fcWordMs && (int32_t)(fcWordMs - t.onSinceMs) >= 0) t.fcConfirmed = true;
}
inline ArmFacts armFactsFrom(const ArmSwitchTrack& t, bool fcAnswers, bool fcArmed, uint32_t fcWordMs, uint32_t nowMs) {
    ArmFacts f;
    f.fcAnswers            = fcAnswers;
    f.fcWordKnown          = fcWordMs != 0;
    f.fcArmed              = fcArmed;
    f.fcWordAgeMs          = fcWordMs ? (uint32_t)(nowMs - fcWordMs) : 0xFFFFFFFFu;
    f.switchOn             = t.onSinceMs != 0;
    f.switchOnForMs        = t.onSinceMs ? (uint32_t)(nowMs - t.onSinceMs) : 0;
    f.fcArmedSinceSwitchOn = t.fcConfirmed;
    return f;
}
// The question itself, bounded. io gives nowMs(), wordMs() (when the flight controller last said armed or not armed),
// outstanding() (a question of anybody's is out and unanswered: nothing may be sent behind it, the flight controller
// would throw it away), send() (ours goes out; false = the line is not free) and pump() (a millisecond of the link and
// the output running). Returns 1 = a word came in, 0 = a question is out and not answered yet (loop() will collect the
// answer), -1 = it cannot be put, or the flight controller does not answer.
struct ArmAsk { uint32_t sentMs; uint32_t deafSinceMs; };   // our own question still unanswered since (0 = none); deaf since (0 = it is not)
template <typename IO> inline int armAsk(ArmAsk& a, IO& io, bool renewing) {
    const uint32_t t0 = io.nowMs();
    if (a.deafSinceMs) {
        if ((uint32_t)(t0 - a.deafSinceMs) < FC_DEAF_REST_MS) return -1;
        a.deafSinceMs = 0;
    }
    if (a.sentMs) {
        if (io.wordMs() && (int32_t)(io.wordMs() - a.sentMs) >= 0) a.sentMs = 0;              // answered since (loop() collected it): ask afresh
        else if ((uint32_t)(t0 - a.sentMs) < FC_ASK_ANSWER_MS) return 0;                      // still out: nothing behind it, and nobody waits
        else { a.sentMs = 0; a.deafSinceMs = t0 ? t0 : 1; return -1; }                        // it never answered
    }
    const uint32_t capMs = renewing ? FC_ASK_RENEW_MS : FC_ASK_FIRST_MS;
    const uint32_t before = io.wordMs();
    while (io.outstanding() && io.wordMs() == before && (uint32_t)(io.nowMs() - t0) < capMs) io.pump();   // somebody else's question: its answer will do
    if (io.wordMs() != before) return 1;
    if (io.outstanding()) return 0;
    if (!io.send()) return -1;
    a.sentMs = io.nowMs() ? io.nowMs() : 1;
    while (io.wordMs() == before && (uint32_t)(io.nowMs() - t0) < capMs) io.pump();
    if (io.wordMs() == before) return 0;
    a.sentMs = 0;
    return 1;
}
// The lock itself, for everything a page or the transmitter's screen may ask. OPEN = not armed. FC = the flight controller
// says armed. SWITCH = the arm switch is on and nobody could say otherwise. SETTLING = it went on less than 0.3 s ago:
// locked, and the flight controller is not asked yet. ASKING = the flight controller has been asked and its answer is
// not in yet: locked, try again in a moment. askFc(renewing) puts the question when the rule calls for it (armAsk above).
enum ArmLock : uint8_t { ARMLOCK_OPEN = 0, ARMLOCK_FC = 1, ARMLOCK_SWITCH = 2, ARMLOCK_SETTLING = 3, ARMLOCK_ASKING = 4 };
template <typename FactsNow, typename AskFc> inline ArmLock armLockFrom(FactsNow factsNow, AskFc askFc) {
    ArmFacts f = factsNow();
    ArmVerdict v = armVerdict(f);
    if (v == ARM_SWITCH_SAYS && f.fcAnswers && f.switchOnForMs < ARM_SWITCH_SETTLE_MS) return ARMLOCK_SETTLING;
    if (v == ARM_ASK_FC) {
        const bool renewing = f.fcWordKnown && !f.fcArmed && f.fcWordAgeMs < FC_RENEW_MAX_AGE_MS &&
                              f.fcWordAgeMs + ARM_SWITCH_SETTLE_MS <= f.switchOnForMs;
        const int a = askFc(renewing);
        if (a < 0) return ARMLOCK_SWITCH;
        if (a == 0) return ARMLOCK_ASKING;
        f = factsNow();                    // the answer is in the facts now - and so is whatever the switch did meanwhile
        v = armVerdict(f);
        if (v == ARM_SWITCH_SAYS || v == ARM_ASK_FC) return ARMLOCK_SWITCH;   // off and on again while the question was out: not this arming's answer
    }
    return v == ARM_NOT ? ARMLOCK_OPEN : v == ARM_FC_SAYS ? ARMLOCK_FC : ARMLOCK_SWITCH;
}
// A request that arrives while the switch is settling waits it out - waitMs() keeps the link and the output running -
// and is then answered by the rule. (The switch off and on again during that wait: locked, as it says.)
template <typename FactsNow, typename AskFc, typename WaitMs> inline ArmLock armLockWaiting(FactsNow factsNow, AskFc askFc, WaitMs waitMs) {
    ArmLock l = armLockFrom(factsNow, askFc);
    if (l != ARMLOCK_SETTLING) return l;
    const ArmFacts f = factsNow();
    waitMs(f.switchOn && f.switchOnForMs < ARM_SWITCH_SETTLE_MS ? ARM_SWITCH_SETTLE_MS - f.switchOnForMs : 0);
    l = armLockFrom(factsNow, askFc);
    return l == ARMLOCK_SETTLING ? ARMLOCK_SWITCH : l;
}
// ARMLOCK-END
// The arm switch as this receiver sees it: the arming channel above centre on a live link.
inline ArmSwitchTrack armSwitch = { 0, false };
inline bool armSwitchReadsOn() {
    return armingChannel >= 1 && armingChannel <= 16 && rx.lastMillis && (uint32_t)(millis() - rx.lastMillis) < 1000 &&
           channelMicros[armingChannel - 1] > 1500;
}
// The link quiet, the transmitter's last word on the arming channel ON (lastRxArmUs: the holds and the failsafe never
// rewrite it), and quiet for less than LINK_DEAD_MS - after which the transmitter is taken to be off (and Rotorflight,
// 1.5 s after this receiver stopped its frames, has disarmed).
inline bool armSwitchQuietButLastOn() {
    if (armingChannel < 1 || armingChannel > 16 || !rx.lastMillis || lastRxArmUs <= 1500) return false;
    const uint32_t quietMs = (uint32_t)(millis() - rx.lastMillis);
    return quietMs >= 1000 && quietMs < LINK_DEAD_MS;
}
inline void armSwitchTick() { armSwitchStep(armSwitch, armSwitchReadsOn(), armSwitchQuietButLastOn(), fcInfo.armed, fcInfo.armedMs, millis()); }
// lastWordToo: with no live link, the transmitter's LAST word on the arming channel stands in for the switch (an outage
// is not a disarm - 0.9.912, lastRxArmUs). It counts as long settled, so the flight controller is asked at once.
inline ArmFacts armFactsNow(bool lastWordToo = false) {
    armSwitchTick();
    ArmFacts f = armFactsFrom(armSwitch, fcInfo.detected, fcInfo.armed, fcInfo.armedMs, millis());
    if (!f.switchOn && lastWordToo && armingChannel >= 1 && armingChannel <= 16 && lastRxArmUs > 1500) {
        f.switchOn = true; f.switchOnForMs = 0x7FFFFFFFu;
    }
    return f;
}
inline bool armShownNow() { return armShown(armFactsNow()); }
inline bool   fcInfoNvsDirty = false;   // throttleCh/govMode changed in RAM; written to NVS at the next quiet moment
// 0.9.926: the channel map the FC answered LAST time (NVS_KEY_FC_RCMAP), for the pre-link posture until it answers this
// power-up (Output.h bootDefaultMicros), and the flag that writes a newly answered one at the next quiet moment.
inline uint8_t bootMapNvs[8]   = {0};
inline uint8_t bootMapNvsLen   = 0;
inline bool    fcMapNvsDirty   = false;
inline bool   txBanksNvsDirty = false;  // the transmitter's bank count changed in RAM (0.9.904); written to NVS at the next quiet moment

//*********************************************************************
//  Cross-module forward declarations
//*********************************************************************
// Functions defined in one module header but called from another. Listed here
// so include-order between module headers doesn't matter.

void     loadNextAck();
void     decompress(uint16_t* out, const uint16_t* in, uint8_t outSize);
uint8_t  decompressedSize(uint8_t payloadBytes);
void     startApMode();
void     disableWifi();
void     saveBindToNvs();
void     clearBindNvs();
void     loadBindFromNvs();
String   getEffectiveSsid();
String   getEffectivePass();
bool     wifiCredsAreCustom();
const char* protocolName(Protocol p);
const char* protocolDesc(Protocol p);
const char* netModeName();
String   uptimeString();
void     mspBridgeStart();
void     mspBridgePoll();
void     mspBridgeOnFcByte(uint8_t b);
void     mspParseResponse(const uint8_t* body, uint8_t bodyLen);
void     mspSerialFeed(uint8_t b);                       // dongle mode: plain-MSP byte pump (MspFc.h)
void     mspSerialResetParser();                         // drop a half-received MSP frame (MspFc.h): the device came or went, or a read timed out
void     mspFcPoll();
bool     fcIsRotorflightConfigCapable();
void     ledOn();
void     ledOff();

//*********************************************************************
//  Small helpers used everywhere
//*********************************************************************

// Pack a uint32 into bytes [1..4] of an ack-payload buffer, little-endian
// (matches v1's SendIntToAckPayload which uses a union { uint32_t; uint8_t[4]; }).
inline void packU32(uint8_t* ack, uint32_t v) {
    ack[1] = (uint8_t)(v       & 0xff);
    ack[2] = (uint8_t)((v >> 8)  & 0xff);
    ack[3] = (uint8_t)((v >> 16) & 0xff);
    ack[4] = (uint8_t)((v >> 24) & 0xff);
}
inline void packF32(uint8_t* ack, float f) {
    uint32_t v;
    memcpy(&v, &f, sizeof(v));
    packU32(ack, v);
}

// BlackboxCheck.h (0.9.661): a vibration check is streaming the black box over
// USB and owns the MSP link — the heartbeat probe, the TX-param machine and
// /api/msp stand down until it finishes.
inline volatile bool bbCheckActive = false;
inline volatile bool bbCheckOwnSend = false;   // set by BlackboxCheck.h around its own mspSendRequest: everyone else's is dropped meanwhile

#endif // _SRC_1DEFS_H
