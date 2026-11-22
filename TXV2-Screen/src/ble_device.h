// The screen's Bluetooth client to the receiver (screen 1.11.0, 2026-10-06): a NimBLE central that finds a Version 2
// receiver, joins its bridge (RXV2 src/BleConfig.h, framed in lib/LdrcBle) and relays requests for whoever asks - the
// bench through the workshop door for now, the main board's Rotorflight pages next (Malcolm: "those we already support
// should go via Bluetooth rather than the current method which can be removed"; the processing stays on the Teensy,
// the screen is the pipe).
//
// Everything that blocks (the scan, the connection, a write that waits for its acknowledgement) runs in a task of its
// own, so the Nextion wire is never starved: loop() only posts orders and reads results. The stack is brought up on
// demand and taken down after (it costs some 50 kB of RAM while up, and battery). The radio rule is the WiFi's: never
// while the model could be flying.
#pragma once
#include <NimBLEDevice.h>
#include "LdrcBle.h"
#include <algorithm>

enum BleState : uint8_t { BLE_OFF = 0, BLE_STARTING, BLE_SCANNING, BLE_CONNECTING, BLE_READY, BLE_FAILED, BLE_STOPPING };
static const char *bleStateName(int s) { static const char *n[] = { "off", "starting", "scanning", "connecting", "ready", "failed", "stopping" }; return s >= 0 && s <= 6 ? n[s] : "?"; }
struct BleSeen { std::string name, addr; int rssi; };
static volatile BleState bleState = BLE_OFF;
static std::string bleWhy;                                     // (failed) why
static std::vector<BleSeen> bleSeen;                           // the receivers the last scan found
static std::string bleTarget;                                  // the receiver wanted, by name ("" = the strongest found)
static std::string bleJoined; static int bleMtu = 0;           // what we are joined to
static SemaphoreHandle_t bleMutex = nullptr;
static TaskHandle_t bleTaskHandle = nullptr;
static volatile bool bleGone = false;                           // (1.11.15) the disconnect event has arrived
// 1.11.18: the main board's own requests to the receiver over the pipe ("ldrcreq <id> <path>": a GET, the receiver's
// raw Rotorflight line /api/msp?fn=N[&data=HEX] above all), answered on the wire as "ldrcrep <id> <code> <body>\n". The
// main board does the thinking (the bytes of every Rotorflight setting it shows); the screen relays. One at a time, in
// order, after the parameter packets; a body is cut at 1500 bytes (a Rotorflight reply is at most a few hundred).
struct BleHttpReq { int id; std::string path; };
static std::vector<BleHttpReq> bleHttpQueue;
static volatile bool bleWifiKick = false; static volatile bool bleWifiKickSleep = false;   // (1.11.20) ... and may stay awake for an update                      // (1.11.11) the stack has just gone down: the WiFi joins afresh (loop())
// (1.11.199, 22 Nov 2026) WHILE THE BLUETOOTH PIPE IS UP THE WIFI IS OFF - as it is while the model may fly, by the same road (applyRadios).
// Malcolm, 21 and 22 Nov: the pipe lost in the middle of the Rotorflight pages, "Connecting Bluetooth - still trying" for good, and afterwards
// the screen "joined to House" and answering nothing until it was switched off and on. Green's own figures with the pipe up: the chip's own
// memory 18 kB free in pieces of 4 kB, 3.9 kB at its lowest; the WiFi dropped 20 times in four minutes ("no access point found" - it cannot
// hear while Bluetooth has the one radio) and was joined again each time, every join asking for memory that is not there. Since 1.11.11 the
// WiFi was only told to join afresh when the stack went down. Now it is not running at all beside Bluetooth: its memory is free for the
// pipe, the one radio is Bluetooth's alone, and it comes back BLE_WIFI_REST_MS after the stack has gone down (not at once: the pilot who
// leaves the Rotorflight menu and comes back, or moves the safety to and fro, does not make the two radios take turns by the second).
static const uint32_t BLE_WIFI_REST_MS = 3000;
static volatile bool bleWanted = false;                        // from an "on" that was taken until the stack is down again
static volatile uint32_t bleDownAtMs = 0, bleWantedAtMs = 0;   // when the stack last went down behind being wanted or up (0: never yet); when the last "on" came
static volatile uint32_t bleLastOnMs = 0;                      // (the review's S2) when the main board last said "on"
static volatile bool bleByDoor = false;                        // (the review's S3) the stack was brought up through the workshop door (/ble/on, from the Mac, over the WiFi): that keeps its WiFi
// (the review's B1) WHO NEEDS THE WIFI HAS IT: an update, a photo coming from a phone (the picture chooser), the WiFi page itself. For them the
// pipe is let go (blePoll), an "on" is refused meanwhile ("ldrcpipe=3": the main board asks again in fifteen seconds), and there is no rest.
static bool bleWifiNeeded() { return updWifi || picWifi || wifiPage.showing(); }
static bool blePipeUpOrWanted() { return bleWanted || bleState != BLE_OFF; }
static bool bleHoldsRadio() {
    if (bleByDoor) return false;
    if (bleWanted || bleState != BLE_OFF) return true;
    return bleDownAtMs != 0 && !bleWifiNeeded() && millis() - bleDownAtMs < BLE_WIFI_REST_MS;
}
// 1.11.13 (Malcolm: "Sometimes connecting to Bluetooth takes a very long time, and sometimes it's quicker"): the last
// 24 happenings with their time, from either side, in /ble/status and /status ("log"): each join's timeline.
static std::string bleLog[24]; static int bleLogN = 0;
// (1.11.185) Bluetooth's last step, kept through a restart (RTC memory, as busy_what.h's tag): the next boot's log names it
RTC_NOINIT_ATTR static char rtcBleStep[40]; RTC_NOINIT_ATTR static uint32_t rtcBleStepAt; RTC_NOINIT_ATTR static uint32_t rtcBleStepMagic;
static void bleStep(const char *what) { strlcpy(rtcBleStep, what, sizeof(rtcBleStep)); rtcBleStepAt = millis(); rtcBleStepMagic = 0x4C444253; }
static void bleNote(const std::string &what) {
    bleStep(what.c_str());
    if (!bleMutex) bleMutex = xSemaphoreCreateMutex();
    if (xSemaphoreTake(bleMutex, pdMS_TO_TICKS(50)) == pdTRUE) { bleLog[bleLogN % 24] = std::to_string(millis()) + " " + what; ++bleLogN; xSemaphoreGive(bleMutex); }
}
static unsigned bleStackSpare() { return bleTaskHandle ? (unsigned) uxTaskGetStackHighWaterMark(bleTaskHandle) : 0u; }   // (1.11.8) for /status
// one request at a time
struct BleRequest { std::string method, path, body, type; uint32_t id = 0; };
static BleRequest bleReq; static volatile bool bleReqPending = false, bleReqDone = false; static ldrc::BleReply bleLast; static std::string bleReqError;
static volatile uint32_t bleReqWaitMs = 6000;                  // (1.11.41) how long bleServe waits for the reply: the command line page asks for more (a diff takes the FC a few seconds)
static uint32_t bleNextId = 1, bleReqStartedAt = 0;
// The main board's pipe (1.11.1): its Rotorflight parameter packets, as words, to the receiver's /api/txparams, and the
// block being read back to it as telemetry items ("ldrctel 25:AABBCCDD 26:..."), the way the radio link's acks carried
// them. The main board names the receiver by its board id (what it learned at binding), so the right one is joined.
static std::string bleWantMac;                                 // "" = the nearest receiver will do
static std::vector<std::string> bleTxQueue;                    // parameter packets waiting ("12,321,5000,0,...")
static uint32_t blePollUntil = 0, blePollLast = 0;             // a read is open: ask for the block until then
static std::string bleTelLast;                                 // the items as last told to the main board
static std::vector<std::string> bleMail;                       // texts for the main board, sent from loop() (the task must not write the wire)
static int blePipeTold = -1;                                   // the pipe state as last told (0 off, 1 joining, 2 ready, 3 failed)
static volatile int bleOrder = 0;                              // 1 on, 2 off (from loop())
static ldrc::BleBridge bleBridge;
static NimBLEClient *bleClient = nullptr; static NimBLERemoteCharacteristic *bleReqChr = nullptr, *bleRespChr = nullptr;
static volatile bool bleReplyReady = false;

struct BleClientCb : public NimBLEClientCallbacks {
    void onDisconnect(NimBLEClient *, int reason) override { bleGone = true; bleNote("disconnected (" + std::to_string(reason) + ")"); if (bleState == BLE_READY) { bleState = BLE_FAILED; bleWhy = "the receiver dropped the connection (" + std::to_string(reason) + ")"; } }
};
static BleClientCb bleClientCb;

static void bleNotify(NimBLERemoteCharacteristic *, uint8_t *data, size_t len, bool) {
    if (xSemaphoreTake(bleMutex, pdMS_TO_TICKS(50)) != pdTRUE) return;
    if (bleReqPending && bleBridge.feed(data, len, bleReq.id)) { bleLast = bleBridge.reply(); bleReplyReady = true; }
    xSemaphoreGive(bleMutex);
}

static bool bleServeNow(const std::string &method, const std::string &path, const std::string &body, const std::string &type, ldrc::BleReply &out, std::string &err);   // (the task, below)
static void bleLeave();
static std::string bleUpper(std::string s) { for (auto &c : s) c = (char) toupper((unsigned char) c); return s; }
// 1.11.14 (Malcolm: "Sometimes connecting to Bluetooth takes a very long time"): the scan stops the moment the model's
// receiver is heard, rather than at the end of its window. Its Bluetooth address is its board id or that plus one to
// three (the ESP32 derives its addresses from one base); heard with such an address it is connected to at once and the
// identity check by its state page is skipped. Any other receiver heard waits for the window to end, as before.
struct BleFound { bool have = false; NimBLEAddress addr; std::string name; int rssi = 0; };
static BleFound bleFound;
static std::string bleScanWant, bleScanTarget;                 // what the scan looks for, copied before it starts (the callback runs in the host task; the main board may change its mind meanwhile)
static bool bleAddrNear(const std::string &adv, const std::string &want) {        // "e0:72:a1:fa:54:bd" against "E072A1FA54BC"
    if (want.size() != 12) return false;
    std::string a; for (char c : adv) if (c != ':') a += (char) toupper((unsigned char) c);
    if (a.size() != 12 || a.compare(0, 10, want, 0, 10) != 0) return false;
    const int x = (int) strtol(a.substr(10).c_str(), nullptr, 16), w = (int) strtol(want.substr(10).c_str(), nullptr, 16);
    return x >= w && x - w <= 3;
}
class BleScanCb : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice *d) override {
        if (bleFound.have || !d->isAdvertisingService(NimBLEUUID(ldrc::BLE_SVC_UUID))) return;
        const std::string name = d->getName(), addr = d->getAddress().toString();
        if (!bleScanTarget.empty() ? name != bleScanTarget : (!bleScanWant.empty() && !bleAddrNear(addr, bleScanWant))) return;   // not the one wanted: the window goes on
        bleFound.addr = d->getAddress(); bleFound.name = name; bleFound.rssi = d->getRSSI(); bleFound.have = true;
    }
};
static BleScanCb bleScanCb;
static bool bleBridgeUp(const std::string &name, std::string &why);
// 1.11.16: ONE client for the whole session. THE CRASH of 7 Oct (the core dump, read with 1.11.15: task ldrcble, a load
// from address 0x28 in NimBLEClient::setClientCallbacks, called from bleJoin): a client was created for every attempt
// and "deleted" after a failed one - but NimBLE only marks a client that is still connecting or parting for deletion
// later, and it counts until then; at three the next createClient() gives nothing, and 1.11.14 used it without looking.
static bool bleClientReady() {
    if (!bleClient) bleClient = NimBLEDevice::getDisconnectedClient();
    if (!bleClient) bleClient = NimBLEDevice::createClient();
    if (!bleClient) return false;
    bleClient->setClientCallbacks(&bleClientCb, false); bleClient->setConnectTimeout(4000);
    NimBLEClient::Config cfg = bleClient->getConfig(); cfg.connectFailRetries = 1; cfg.deleteOnDisconnect = false; cfg.deleteOnConnectFail = false; bleClient->setConfig(cfg);   // (a dead attempt costs ~8 s, not 15; the client stays ours)
    return true;
}
static bool bleConnectTo(const NimBLEAdvertisedDevice *d, std::string &why) {   // in the task: connect and find the bridge
    const std::string name = d->getName();
    if (!bleClientReady()) { why = "no Bluetooth client to connect with"; vTaskDelay(pdMS_TO_TICKS(400)); return false; }
    if (!bleClient->connect(d, true, false, true)) { why = "could not connect to " + name; vTaskDelay(pdMS_TO_TICKS(400)); return false; }   // (the stack has just cancelled: a moment before the next attempt)
    return bleBridgeUp(name, why);
}
static bool bleConnectAddr(const NimBLEAddress &addr, const std::string &name, std::string &why) {   // (1.11.14) the one the scan stopped for
    if (!bleClientReady()) { why = "no Bluetooth client to connect with"; vTaskDelay(pdMS_TO_TICKS(400)); return false; }
    if (!bleClient->connect(addr, true, false, true)) { why = "could not connect to " + name; vTaskDelay(pdMS_TO_TICKS(400)); return false; }
    return bleBridgeUp(name, why);
}
static void bleHangUp() {                                      // the goodbye, and the wait for it to have gone (1.11.15): the receiver advertises again at once
    if (!bleClient || !bleClient->isConnected()) return;
    bleGone = false;
    bleClient->disconnect();
    for (int i = 0; i < 150 && !bleGone; ++i) vTaskDelay(pdMS_TO_TICKS(10));   // until the DISCONNECT EVENT (isConnected() turns false the moment the goodbye is asked for, long before it has gone out: the receiver saw timeouts, 0x08, every time)
    bleNote(bleGone ? "goodbye said" : "goodbye not answered in 1.5 s");
}
static bool bleBridgeUp(const std::string &name, std::string &why) {           // connected: the service and its two characteristics
    NimBLERemoteService *svc = bleClient->getService(NimBLEUUID(ldrc::BLE_SVC_UUID));
    bleReqChr = svc ? svc->getCharacteristic(NimBLEUUID(ldrc::BLE_REQ_UUID)) : nullptr; bleRespChr = svc ? svc->getCharacteristic(NimBLEUUID(ldrc::BLE_RESP_UUID)) : nullptr;
    if (!bleReqChr || !bleRespChr || !bleRespChr->canNotify() || !bleRespChr->subscribe(true, bleNotify, true)) { why = name + " has no bridge"; bleReqChr = bleRespChr = nullptr; bleHangUp(); return false; }
    bleJoined = name; bleMtu = bleClient->getMTU();
    return true;
}
static bool bleJoin() {                                        // in the task: scan, then the candidates strongest first; the identity checked on each one's state page
    bleState = BLE_SCANNING;
    NimBLEScan *scan = NimBLEDevice::getScan(); scan->setActiveScan(true); scan->setInterval(45); scan->setWindow(30); scan->setMaxResults(20);
    // 1.11.6: the receiver shuts its Bluetooth 30 s after it hears the transmitter at its power-on, so the main board now
    // ASKS it (over the radio link, B44 + receiver 0.9.875) when this menu opens, and it comes up a second or two later.
    // So the scan, and the attempt on what it finds, are repeated for up to about fifteen seconds, unless the pipe is
    // called off meanwhile (the menu left).
    std::string why = "no receiver in reach";
    for (int round = 0; round < 5 && bleOrder != 2; ++round) {
        if (round) { vTaskDelay(pdMS_TO_TICKS(500)); bleState = BLE_SCANNING; }
        scan->clearResults();
        bleFound = BleFound(); bleScanWant = bleWantMac; bleScanTarget = bleTarget; scan->setScanCallbacks(&bleScanCb, false);
        const uint32_t t0 = millis();
        scan->start(2500, false, true);                           // (1.11.14) ends early when the one wanted is heard
        while (scan->isScanning() && !bleFound.have && bleOrder != 2) vTaskDelay(pdMS_TO_TICKS(20));
        if (scan->isScanning()) scan->stop();
        NimBLEScanResults res = scan->getResults();
        bleNote("scan " + std::to_string(round + 1) + ": " + std::to_string(res.getCount()) + " devices in " + std::to_string(millis() - t0) + " ms" + (bleFound.have ? ", " + bleFound.name + " heard" : ""));
        std::vector<BleSeen> seen; std::vector<const NimBLEAdvertisedDevice *> cands;
        for (int i = 0; i < res.getCount(); ++i) {
            const NimBLEAdvertisedDevice *d = res.getDevice(i);
            if (!d->isAdvertisingService(NimBLEUUID(ldrc::BLE_SVC_UUID))) continue;
            BleSeen s; s.name = d->getName(); s.addr = d->getAddress().toString(); s.rssi = d->getRSSI(); seen.push_back(s);
            if (bleTarget.empty() || s.name == bleTarget) cands.push_back(d);
        }
        if (xSemaphoreTake(bleMutex, pdMS_TO_TICKS(100)) == pdTRUE) { bleSeen = seen; xSemaphoreGive(bleMutex); }
        std::sort(cands.begin(), cands.end(), [](const NimBLEAdvertisedDevice *a, const NimBLEAdvertisedDevice *b) { return a->getRSSI() > b->getRSSI(); });
        if (bleFound.have && bleOrder != 2) {                          // (1.11.14) the one the scan stopped for: straight in
            bleState = BLE_CONNECTING;
            bleNote("connecting to " + bleFound.name + " (" + std::to_string(bleFound.rssi) + " dBm, by its address)");
            if (bleConnectAddr(bleFound.addr, bleFound.name, why)) { scan->clearResults(); bleState = BLE_READY; bleNote("ready: " + bleJoined + ", MTU " + std::to_string(bleMtu)); return true; }
            bleNote(why);
        }
        if (cands.empty()) { why = seen.empty() ? "no receiver in reach" : "the receiver named is not in reach"; bleNote("no receiver among them"); continue; }
        bleState = BLE_CONNECTING;
        for (size_t i = 0; i < cands.size() && bleOrder != 2; ++i) {
            bleNote("connecting to " + cands[i]->getName() + " (" + std::to_string(cands[i]->getRSSI()) + " dBm)");
            if (!bleConnectTo(cands[i], why)) { bleNote(why); continue; }
            if (bleWantMac.empty()) { scan->clearResults(); bleState = BLE_READY; bleNote("ready: " + bleJoined + " (any receiver)"); return true; }
            ldrc::BleReply r; std::string err;                   // the receiver's identity: its state page says
            if (bleServeNow("GET", "/api/state.json", "", "", r, err) && r.code == 200) {
                const size_t k = r.body.find("\"board_mac\":\"");
                const std::string mac = k == std::string::npos ? "" : bleUpper(r.body.substr(k + 13, 12));
                if (mac == bleWantMac) { scan->clearResults(); bleState = BLE_READY; bleNote("ready: " + bleJoined + ", MTU " + std::to_string(bleMtu)); return true; }
                why = "not the model's receiver (" + bleJoined + ")";
            } else why = "no answer from " + bleJoined + (err.empty() ? "" : ": " + err);
            bleNote(why);
            bleLeave();
        }
    }
    scan->clearResults();
    bleWhy = bleOrder == 2 ? "called off" : why;
    bleNote("failed: " + bleWhy);
    return false;
}
static void bleLeave() {                                       // the link, not the client: that is kept for the next attempt (1.11.16), and goes with the stack
    bleHangUp();
    bleReqChr = bleRespChr = nullptr; bleJoined.clear(); bleMtu = 0;
}
static void bleServe() {                                       // in the task: one request, written in frames; the reply comes by notification
    if (xSemaphoreTake(bleMutex, pdMS_TO_TICKS(100)) != pdTRUE) return;
    bleBridge.reset(); bleReplyReady = false; bleReqError.clear();
    const std::vector<std::string> frames = ldrc::BleBridge::frames(bleReq.method, bleReq.path, bleReq.body, bleReq.id, std::min(ldrc::BLE_WRITE_CHUNK, bleMtu > 23 ? bleMtu - 3 : 20), bleReq.type);
    xSemaphoreGive(bleMutex);
    for (auto &f : frames) {
        if (!bleReqChr || !bleClient->isConnected() || !bleReqChr->writeValue((const uint8_t *) f.data(), f.size(), true)) { bleReqError = "the write failed"; bleReqPending = false; bleReqDone = true; return; }
    }
    const uint32_t t0 = millis(), wait = bleReqWaitMs;
    while (!bleReplyReady && millis() - t0 < wait && bleClient && bleClient->isConnected()) vTaskDelay(pdMS_TO_TICKS(10));
    if (!bleReplyReady) bleReqError = bleClient && bleClient->isConnected() ? "no reply in " + std::to_string(wait / 1000) + " s" : "the connection went";
    bleReqPending = false; bleReqDone = true;
}
static bool bleServeNow(const std::string &method, const std::string &path, const std::string &body, const std::string &type, ldrc::BleReply &out, std::string &err) {
    if (!bleReqChr || !bleClient || !bleClient->isConnected()) { err = "not joined"; return false; }
    if (xSemaphoreTake(bleMutex, pdMS_TO_TICKS(100)) != pdTRUE) { err = "busy"; return false; }
    bleReq.method = method; bleReq.path = path; bleReq.body = body; bleReq.type = type; bleReq.id = bleNextId++; bleReqPending = true;
    bleBridge.reset(); bleReplyReady = false;
    const std::vector<std::string> frames = ldrc::BleBridge::frames(method, path, body, bleReq.id, std::min(ldrc::BLE_WRITE_CHUNK, bleMtu > 23 ? bleMtu - 3 : 20), type);
    xSemaphoreGive(bleMutex);
    for (auto &f : frames) if (!bleReqChr->writeValue((const uint8_t *) f.data(), f.size(), true)) { bleReqPending = false; err = "the write failed"; return false; }
    const uint32_t t0 = millis();
    while (!bleReplyReady && millis() - t0 < 6000 && bleClient && bleClient->isConnected()) vTaskDelay(pdMS_TO_TICKS(10));
    bleReqPending = false;
    if (!bleReplyReady) { err = bleClient && bleClient->isConnected() ? "no reply in 6 s" : "the connection went"; return false; }
    out = bleLast; return true;
}
static void bleMailPost(const std::string &s) { if (!bleMutex) bleMutex = xSemaphoreCreateMutex(); if (bleMutex && xSemaphoreTake(bleMutex, pdMS_TO_TICKS(100)) == pdTRUE) { bleMail.push_back(s); xSemaphoreGive(bleMutex); } }   // (1.11.29: before any join the mutex did not exist, and a request with no model crashed the screen)
// The block the receiver has, told to the main board as telemetry items - when they changed, and again every 600 ms while the
// read window is open (1.11.179: a line the main board missed - split by a pause, or glued to a reply it was waiting for - is
// sent again within its 2.5 s window; before, one line was the only chance). The line ends with a newline: the main board (B181)
// reads a pipe line to its newline, not to the first 200 us pause, so a hold on this side can no longer cut it in two.
static uint32_t bleTelAt = 0;
static void bleTellItems(const std::string &json) {
    const std::string tel = ldrc::bleItemsWord(json);          // "ldrctel 25:AABBCCDD 26:..."
    if (tel.empty()) return;
    if (tel == bleTelLast && millis() - bleTelAt < 600) return;
    bleTelLast = tel; bleTelAt = millis(); bleMailPost(tel + "\n");
}
static void bleTxServe() {                                     // in the task: the next parameter packet, and the block being read
    std::string words;
    if (xSemaphoreTake(bleMutex, pdMS_TO_TICKS(100)) == pdTRUE) { if (!bleTxQueue.empty()) { words = bleTxQueue.front(); bleTxQueue.erase(bleTxQueue.begin()); } xSemaphoreGive(bleMutex); }
    if (!words.empty()) {
        ldrc::BleReply r; std::string err;
        // 1.11.12: as a FORM ("w=9,321,...", the receiver's handler reads "w" when there is no raw body): the receiver's
        // Bluetooth bridge hands a POST's body to its handlers only as form fields, never as the raw "plain" the WiFi
        // server gives - so every parameter sent as text/plain was refused (400), and until 1.11.9 that quietly put the
        // main board back on the radio link ("By Bluetooth", yet the values came by radio); from 1.11.9 the values were
        // simply never read ("all the values it reads are zero", Malcolm, 7 Oct).
        if (bleServeNow("POST", "/api/txparams", "w=" + words, "application/x-www-form-urlencoded", r, err) && r.code == 200) {
            int id = atoi(words.c_str()); const char *c = strchr(words.c_str(), ','); const int w1 = c ? atoi(c + 1) : 0; const char *c2 = c ? strchr(c + 1, ',') : nullptr; const int w2 = c2 ? atoi(c2 + 1) : 0;
            if (w1 == 321 && (id == 9 || id == 12 || id == 15 || id == 18 || id == 27 || id == 28)) { blePollUntil = millis() + (uint32_t) std::min(std::max(w2, 1000), 15000); bleTelLast.clear(); }   // "send me the block": watch it
            bleTellItems(r.body);
        } else if (err.empty()) {                              // 1.11.9: the receiver answered, but not 200 (one bad packet): noted for /status, the pipe stays
            bleWhy = "the receiver refused a parameter (" + std::to_string(r.code) + "): " + words.substr(0, 40);
            blog("ble", bleWhy); bleNote(bleWhy);
        } else { bleWhy = "the receiver refused a parameter (" + err + ")"; bleMailPost("ldrcpipe=3"); blePollUntil = 0; }   // no answer at all, or the link went: the main board goes back to the radio link
        return;
    }
    if (blePollUntil && (int32_t) (millis() - blePollUntil) < 0 && millis() - blePollLast > 200) {
        blePollLast = millis(); ldrc::BleReply r; std::string err;
        if (bleServeNow("GET", "/api/txparams/ack", "", "", r, err) && r.code == 200) bleTellItems(r.body);
    } else if (blePollUntil && (int32_t) (millis() - blePollUntil) >= 0) blePollUntil = 0;
    BleHttpReq q; bool have = false;                           // (1.11.18) the main board's own request, if one waits
    if (xSemaphoreTake(bleMutex, pdMS_TO_TICKS(100)) == pdTRUE) { if (!bleHttpQueue.empty()) { q = bleHttpQueue.front(); bleHttpQueue.erase(bleHttpQueue.begin()); have = true; } xSemaphoreGive(bleMutex); }
    if (have) {
        ldrc::BleReply r; std::string err;
        std::string rep = "ldrcrep " + std::to_string(q.id) + " ";
        if (bleServeNow("GET", q.path, "", "", r, err)) { std::string body = r.body; if (body.size() > 1500) body.resize(1500); for (auto &c : body) if (c == '\n' || c == '\r') c = ' '; rep += std::to_string(r.code) + " " + body; bleNote("req " + q.path.substr(q.path.find('?') == std::string::npos ? 0 : q.path.find('?') + 1, 24) + " -> " + std::to_string(r.code) + " " + body.substr(0, 60)); }
        else { rep += "0 " + err; bleNote("req " + q.path.substr(0, 30) + " -> " + err); }
        rep += "\n";
        bleMailPost(rep);
    }
}
static void bleTask(void *) {
    for (;;) {
        if (bleOrder && millis() > 15000 && millis() - pageLoadedMs < 2000) { vTaskDelay(pdMS_TO_TICKS(20)); continue; }   // (1.11.192) the stack goes up or down only 2 s after a page change: its radio's work was the front-page crash with the pipe closing
        if (bleOrder == 2) {                                   // off: down with the stack (a failed join keeps its reason until then)
            const bool wasUp = NimBLEDevice::isInitialized();   // (1.11.199: an "off" with nothing up begins no rest of the WiFi's)
            if (!wasUp && bleState == BLE_OFF) { bleOrder = 0; bleWanted = false; bleByDoor = false; vTaskDelay(pdMS_TO_TICKS(20)); continue; }   // (the review's N2: nothing is up - no "stopping" for the loop to see, the WiFi is left alone)
            bleOrder = 0; bleState = BLE_STOPPING; bleNote("stopping"); bleLeave(); bleStep("deinit"); if (!NimBLEDevice::deinit(true)) bleNote("the stack did NOT go down cleanly"); bleStep("deinit done"); bleClient = nullptr; bleState = BLE_OFF; if (bleWanted || wasUp) bleDownAtMs = millis() | 1; if (bleOrder != 1) bleWanted = false; /* (N1: an "on" taken meanwhile keeps its word) */ bleByDoor = false; bleWifiKick = true; bleWifiKickSleep = true; bleNote("off");   // (deinit deletes every client)
        } else if (bleOrder == 1) {
            // (1.11.199) NOT BEFORE THE WIFI IS OFF (the loop takes it down: blePoll, applyRadios - held back for 2 s behind a page change, as
            // this task is). Five seconds at the most: then it goes up beside the WiFi, as it always did.
            if (bleState == BLE_OFF && !bleByDoor && (radiosLive || radiosBusy) && millis() - bleWantedAtMs < 5000) { vTaskDelay(pdMS_TO_TICKS(20)); continue; }   // (the review's S1: "off" means the driver's stop has RETURNED)
            bleOrder = 0;
            if (bleState == BLE_OFF || bleState == BLE_FAILED) {
                bleState = BLE_STARTING; bleNote("starting");
                if (!NimBLEDevice::isInitialized()) { bleStep("init"); if (!NimBLEDevice::init("ldrc-screen")) bleNote("the stack did NOT come up"); NimBLEDevice::setMTU(247); bleStep("init done"); }
                if (!bleJoin()) { bleLeave(); bleState = BLE_FAILED; }
            }
        } else if (bleReqPending && !bleReqDone && bleState == BLE_READY) bleServe();
        else if (bleReqPending && !bleReqDone) { bleReqError = "not joined"; bleReqPending = false; bleReqDone = true; }
        else if (bleState == BLE_READY) bleTxServe();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
static void bleStartTask() { if (!bleMutex) bleMutex = xSemaphoreCreateMutex(); if (!bleTaskHandle) xTaskCreatePinnedToCore(bleTask, "ldrcble", 12288, nullptr, 1, &bleTaskHandle, 0); /* 1.11.7: 8 kB was never measured; the screen restarted once mid-session, cause unknown */ }
// loop(): the radio rule, and the bench
static bool bleAsk(const std::string &method, const std::string &path, const std::string &body, const std::string &type, uint32_t waitMs = 6000) {   // false: busy or not joined
    if (bleReqPending || bleState != BLE_READY) return false;
    bleReqWaitMs = waitMs;
    bleReq.method = method; bleReq.path = path; bleReq.body = body; bleReq.type = type; bleReq.id = bleNextId++;
    bleReqDone = false; bleReqError.clear(); bleReqStartedAt = millis(); bleReqPending = true;
    return true;
}
// 1.11.10 (Malcolm: "It's very easy to try to view the PIDs while it says Bluetooth connecting ... a much more obvious
// banner that says please wait, connecting Bluetooth"): while the screen is joining the receiver, a box over the
// Rotorflight menu's four buttons says so, in the biggest letters we have; it goes when the join ends. The main board
// refuses those pages meanwhile (B47), with the same words.
static bool pipeNoticeUp = false; static int pipeNoticePage = -1;
static uint32_t pipeNoticeSince = 0; static bool pipeNoticeLate = false;   // 1.11.39: after a while the notice says what usually stands in the way
// (1.11.46: over the island menu's arming line and foot - rows of the grid were under 1.11.26's place.) The notice is
// only drawn: a touch on it goes to what is underneath. So it lies over the grid's third and fourth rows (Filters,
// Adjustments, Switches, Copy a bank, Battery, Black box), the six buttons that do nothing during the join but say the
// same as the notice (the main board refuses those pages while it runs: B47, "Connecting Bluetooth. Please wait a
// moment."), between rows 2 and 5 with 2 px to spare - as wide as the grid. Everything that does something during the
// join stays in sight: Command line (the screen's own page), the arming line, Backup / Restore, OK and Help. In the
// dress of the pages' message boxes (text style 5): a dark ring, a frame inside it. If page 8's grid moves, this follows.
static const int PN_X = 44, PN_Y = 187, PN_W = 712, PN_H = 102;
static bool pipeNoticeCovers(const Comp &c) { return pipeNoticeUp && page.id == pipeNoticePage && c.y < PN_Y + PN_H && c.y + c.h > PN_Y && c.x < PN_X + PN_W && c.x + c.w > PN_X; }   // (1.11.199) a component under the notice that is showing now
static void pipeNoticeDraw() {
    gfx->fillRect(PN_X, PN_Y, PN_W, PN_H, OUR_PANEL);
    for (int i = 0; i < 3; ++i) gfx->drawRect(PN_X + i, PN_Y + i, PN_W - 2 * i, PN_H - 2 * i, 0x08A6);
    for (int i = 3; i < 5; ++i) gfx->drawRect(PN_X + i, PN_Y + i, PN_W - 2 * i, PN_H - 2 * i, OUR_INK);
    gfx->startWrite();
    // 1.11.39 (Malcolm, 9 Oct, after an hour lost to the phone app holding the receiver's one Bluetooth link): after six
    // seconds of trying, the notice says so
    const std::string a = "Connecting Bluetooth", c = pipeNoticeLate ? "Still trying. Close the phone app if it is open." : "Please wait a moment.";
    int y = PN_Y + (PN_H - (fontHeight(1) + 4 + fontHeight(2))) / 2;
    drawGlyphs(PN_X + (PN_W - textWidth(1, a)) / 2, y, 1, OUR_INK, a); y += fontHeight(1) + 4;
    drawGlyphs(PN_X + (PN_W - textWidth(2, c)) / 2, y, 2, OUR_INK, c);
    gfx->endWrite();
    memoTouched(PN_X, PN_Y, PN_W, PN_H); dirty(PN_X, PN_Y, PN_W, PN_H); damage(PN_X, PN_Y, PN_W, PN_H);
}
static void pipeNoticeClear() {
    // 1.11.46 (Malcolm's photo, 10 Oct: back from the command line, the menu had lost its top rows and its foot): the hole is
    // repainted as every other hole is (repaintHole: the components it touches, and then everything over the area THEY cover -
    // the island's card touches it, and drawing the card again paints over the whole island, so the rest must follow).
    // 1.11.26's own loop drew only what touched the rectangle.
    repaintHole(PN_X, PN_Y, PN_W, PN_H);
}
// (1.11.199) JOINING, as the pilot sees it: from the "on" that was taken (the WiFi goes off first, and nothing is up yet) until the pipe is
// ready or has failed. The notice below and the menu's greyed buttons (main.cpp needUnmet, "pipe") both ask this.
static bool blePipeJoining() { return bleState == BLE_STARTING || bleState == BLE_SCANNING || bleState == BLE_CONNECTING || (bleWanted && bleState == BLE_OFF); }
static void pipeNoticePoll() {
    const bool joining = blePipeJoining();
    // (1.11.199) the buttons that need the pipe: greyed and deaf while it is joined, live again after - drawn again when that changes. Not the six
    // under the notice: it covers them while it is up, and the hole it leaves is repainted with them (they are deaf all the same).
    { static bool greyWas = false;
      if (joining != greyWas && !loadingPage) { greyWas = joining; if (page.id == 8) for (auto &c : page.comps) if (c.need == "pipe" && c.vis && !pipeNoticeCovers(c)) redraw(c); } }   // (R2: under a layer too - redraw draws on the page beneath it; only what an UP notice covers is left to the notice's own repaint)
    const bool want = joining && page.id == 8 && !topOn && !loadingPage;
    if (pipeNoticeUp && page.id != pipeNoticePage) pipeNoticeUp = false;   // the page went: it was drawn afresh without us
    if (!joining) pipeNoticeSince = 0;
    if (want && !pipeNoticeUp) { if (!pipeNoticeSince) pipeNoticeSince = millis(); pipeNoticeLate = millis() - pipeNoticeSince > 6000; pipeNoticeDraw(); pipeNoticeUp = true; pipeNoticePage = page.id; }
    else if (!want && pipeNoticeUp) { pipeNoticeUp = false; pipeNoticeClear(); }
    else if (want && pipeNoticeUp && !pipeNoticeLate && millis() - pipeNoticeSince > 6000) { pipeNoticeLate = true; pipeNoticeDraw(); }
}
static void blePoll() {
    static bool wasArmed = false;
    pipeNoticePoll();
    // 1.11.11 (Malcolm, 7 Oct: "I could not update, or rather could not join the Wi-Fi usefully until I had switched the
    // transmitter off and on again. This happened yesterday"): both times after a Bluetooth session. The one radio serves
    // both; when the Bluetooth stack goes down the WiFi link may be left looking joined and carrying nothing. So the WiFi
    // joins afresh after every Bluetooth session: a few seconds, on the ground.
    if (bleWifiKick) { bleWifiKick = false; if (radiosLive) { blog("ble", "stack down: the WiFi joins again"); bleNote("the WiFi joins again"); WiFi.disconnect(); wifiAutoStep = 0; } }
    if (bleWifiKickSleep) { bleWifiKickSleep = false; wifiApplySleep(); }
    // (1.11.199) the WiFi off while Bluetooth has the radio, and back when it has not (applyRadios asks bleHoldsRadio): said when that changes,
    // without the banner - it is no news to the pilot. An "on" that was taken and never led to a stack going up or down (the order lost) does
    // not keep the WiFi off for good: forgotten after 20 s.
    if (bleWanted && bleState == BLE_OFF && !bleOrder && millis() - bleWantedAtMs > 20000) { bleWanted = false; bleNote("wanted, and nothing came of it: let go"); bleMailPost("ldrcpipe=3"); }   // (R8: the main board asks again)
    // (the review's B1) a photo from a phone, the WiFi page: the pipe is let go for them, as for an update (which says so itself)
    if (!bleByDoor && bleOrder != 2 && bleState != BLE_STOPPING && (picWifi || wifiPage.showing()) && (bleState != BLE_OFF || bleWanted || bleOrder == 1)) bleOffForTheUpdate();
    // (the review's S2) AN "OFF" THAT NEVER CAME must not cost the WiFi: the pipe failed and not asked for again in 40 s (the main board asks every
    // 16 s while a page that needs it shows), or anything but "off" with the front page showing for 5 s (the main board lets go there) - down.
    static uint32_t failedSince = 0;                       // (the second look's R1: FAILED for 40 s - not torn down in the moment the link is lost)
    if (bleState != BLE_FAILED) failedSince = 0; else if (!failedSince) failedSince = millis() | 1;
    if (!bleByDoor && !bleOrder && ((bleState == BLE_FAILED && millis() - failedSince > 40000 && millis() - bleLastOnMs > 40000) || (bleState != BLE_OFF && bleState != BLE_STOPPING && page.name == "FrontView" && !loadingPage && millis() - pageLoadedMs > 5000 && millis() - bleLastOnMs > 5000))) { bleNote("nobody said 'off': down by itself"); bleOrder = 2; }
    // (the review's S6) an order nobody takes, a stack that neither comes up nor goes down: said once a minute (it is the WiFi that is missed)
    { static uint32_t stuckSince = 0, saidAt = 0; const bool stuck = bleOrder != 0 || bleState == BLE_STARTING || bleState == BLE_STOPPING;
      if (!stuck) stuckSince = 0; else if (!stuckSince) stuckSince = millis() | 1;
      else if (millis() - stuckSince > 60000 && millis() - saidAt > 60000) { saidAt = millis(); blog("ble", "STUCK for a minute: order " + std::to_string((int) bleOrder) + ", " + bleStateName(bleState)); bleNote("STUCK for a minute"); } }
    { static bool held = false; const bool h = bleHoldsRadio(); if (h != held) { held = h; applyRadios(h ? "Bluetooth has the radio: WiFi off" : "Bluetooth is down: WiFi back", true); } }
    if (tx.armed && !wasArmed && (bleState != BLE_OFF || bleOrder == 1 || bleWanted)) bleOrder = 2;   // the model could be flying: Bluetooth down, as the WiFi goes
    wasArmed = tx.armed;
    static int logged = -1;
    if ((int) bleState != logged) { logged = bleState; blog("ble", std::string(bleStateName(bleState)) + (bleState == BLE_FAILED ? ": " + bleWhy : bleState == BLE_READY ? ": " + bleJoined + ", MTU " + std::to_string(bleMtu) : "")); }
    const int st = bleState == BLE_READY ? 2 : bleState == BLE_FAILED ? 3 : bleState == BLE_OFF ? 0 : 1;
    if (st != blePipeTold && !teensyLink.running()) { blePipeTold = st; flushOut(); const std::string t = "ldrcpipe=" + std::to_string(st); Serial.write((const uint8_t *) t.data(), t.size()); }
    if (!bleMail.empty() && bleMutex && xSemaphoreTake(bleMutex, pdMS_TO_TICKS(5)) == pdTRUE) {   // the task's words for the main board, one a pass
        std::string m = bleMail.front(); bleMail.erase(bleMail.begin()); xSemaphoreGive(bleMutex);
        if (!teensyLink.running()) { flushOut(); Serial.write((const uint8_t *) m.data(), m.size()); blog("ble", "to the main board: " + m.substr(0, 60)); }
    }
}
// From the main board: "ldrcpipe on AABBCCDDEEFF" (the receiver's board id, as it learned at binding; "on" alone = the
// nearest), "ldrcpipe off", and "ldrctx 12,321,5000,0,0,0,0,0,0,0,0,0" (a parameter packet, as words)
static void blePipeCommand(const std::string &a) {
    blog("ble", "from the main board: pipe " + a); bleNote("main board: pipe " + a);
    if (a.rfind("on", 0) == 0) {
        if (bleState == BLE_STARTING || bleState == BLE_SCANNING || bleState == BLE_CONNECTING) { bleNote("joining already: left to it"); return; }   // 1.11.15: a second "on" mid-join (the menu opened while Model setup's join runs) changes nothing
        if (bleWifiNeeded()) { bleNote("the WiFi is needed (an update, a photo, its own page): not now"); bleMailPost("ldrcpipe=3"); return; }   // 1.11.20 (the main board tries again in fifteen seconds); 1.11.199: a photo and the WiFi page too
        bleWantMac = bleUpper(a.size() > 3 ? a.substr(3) : ""); bleTarget.clear(); bleTelLast.clear();
        if (tx.armed) return;
        bleLastOnMs = millis(); bleByDoor = false;
        if (bleState == BLE_READY) { if (bleOrder == 2) { bleOrder = 0; bleNote("an 'off' not yet obeyed: called back"); } blePipeTold = -1; return; }   // (1.11.199, the review's N6: "off" and "on" in one breath left the pipe going down under an open menu)   // 1.11.9: already joined (the menu was re-entered from one of its pages): say so again, or the main board waits on "joining"
        bleWanted = true; bleWantedAtMs = millis();        // (1.11.199) the WiFi goes off first: blePoll, and the task waits for that
        bleStartTask();
        if (!bleTaskHandle) { bleWanted = false; bleOrder = 0; bleNote("no task for Bluetooth: not joined"); bleMailPost("ldrcpipe=3"); return; }   // (the review's S4: nobody would ever take the order)
        bleOrder = 1;
    }
    else if (a == "off") { bleOrder = 2; blePollUntil = 0; if (bleMutex && xSemaphoreTake(bleMutex, pdMS_TO_TICKS(5)) == pdTRUE) { bleTxQueue.clear(); bleHttpQueue.clear(); xSemaphoreGive(bleMutex); } }
}
static void bleTxCommand(const std::string &words) {
    blog("ble", "from the main board: " + words);
    if (bleMutex && xSemaphoreTake(bleMutex, pdMS_TO_TICKS(5)) == pdTRUE) { if (bleTxQueue.size() < 16) bleTxQueue.push_back(words); xSemaphoreGive(bleMutex); }
}
static bool bleIsOff() { return bleState == BLE_OFF; }
static void bleOffForTheUpdate() {                             // (1.11.20) an update begins: the pipe goes, the main board is told (ldrcpipe=0 follows by itself)
    if (bleState == BLE_OFF && !bleOrder && !bleWanted) return;   // (the review's S5: an "on" still waiting is called off too)
    bleNote("the WiFi is needed: the pipe is let go");
    bleOrder = 2; blePollUntil = 0;
    if (bleMutex && xSemaphoreTake(bleMutex, pdMS_TO_TICKS(5)) == pdTRUE) { bleTxQueue.clear(); bleHttpQueue.clear(); xSemaphoreGive(bleMutex); }
}
static void bleHttpCommand(const std::string &a) {             // (1.11.18) "ldrcreq <id> <path>"
    const size_t sp = a.find(' ');
    if (sp == std::string::npos) return;
    BleHttpReq q; q.id = atoi(a.c_str()); q.path = a.substr(sp + 1);
    while (!q.path.empty() && (q.path.back() == ' ' || q.path.back() == '\r' || q.path.back() == '\n')) q.path.pop_back();
    if (q.path.empty() || q.path[0] != '/') return;
    if (bleState != BLE_READY) { bleMailPost("ldrcrep " + std::to_string(q.id) + " 0 not joined\n"); return; }
    // 1.11.51: while the command line page is up the pipe is its own. The main board's own asks (the menu's "why will it not
    // arm", every 2 s) are answered here at once: through to the receiver they took the pipe at random moments, and a
    // command of the page's that met one was refused "busy" (Malcolm, 10 Oct: Diff to card made no file)
    if (cliPageUp) { bleMailPost("ldrcrep " + std::to_string(q.id) + " 409 the command line page is open\n"); return; }
    if (bleMutex && xSemaphoreTake(bleMutex, pdMS_TO_TICKS(5)) == pdTRUE) { if (bleHttpQueue.size() < 8) bleHttpQueue.push_back(q); xSemaphoreGive(bleMutex); }
}
static std::string bleStatusJson() {
    std::string out = std::string("{\"state\":\"") + bleStateName(bleState) + "\",\"why\":\"" + bleWhy + "\",\"wanted\":\"" + bleWantMac + "\",\"joined\":\"" + bleJoined + "\",\"mtu\":" + std::to_string(bleMtu) + ",\"told\":" + std::to_string(blePipeTold) + ",\"wifi_rule\":199,\"holds\":" + (bleHoldsRadio() ? "true" : "false") + ",\"seen\":[";
    if (bleMutex && xSemaphoreTake(bleMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        for (size_t i = 0; i < bleSeen.size(); ++i) out += (i ? "," : "") + std::string("{\"name\":\"") + bleSeen[i].name + "\",\"addr\":\"" + bleSeen[i].addr + "\",\"rssi\":" + std::to_string(bleSeen[i].rssi) + "}";
        xSemaphoreGive(bleMutex);
    }
    out += "],\"pending\":" + std::string(bleReqPending ? "true" : "false") + ",\"queued\":" + std::to_string(bleTxQueue.size()) + ",\"heap\":" + std::to_string(ESP.getFreeHeap()) + ",\"log\":[";
    if (bleMutex && xSemaphoreTake(bleMutex, pdMS_TO_TICKS(50)) == pdTRUE) {           // (1.11.13) the last 24 happenings, oldest first
        bool first = true;
        for (int i = bleLogN > 24 ? bleLogN - 24 : 0; i < bleLogN; ++i) { std::string l = bleLog[i % 24]; for (auto &c : l) if (c == '"' || c == '\\') c = '\''; out += (first ? "\"" : ",\"") + l + "\""; first = false; }
        xSemaphoreGive(bleMutex);
    }
    out += "]}";
    return out;
}
static void bleWeb() {
    doorOn("/ble/on", HTTP_POST, []() { if (tx.armed) { web.send(409, "text/plain", "the model could be flying"); return; } bleTarget = web.arg("name").c_str(); bleByDoor = true; /* (1.11.199, S3: a bench session keeps the WiFi it came by) */ bleStartTask(); bleOrder = 1; web.send(200, "text/plain", "joining"); });
    doorOn("/ble/off", HTTP_POST, []() { bleOrder = 2; web.send(200, "text/plain", "leaving"); });
    doorOn("/ble/status", HTTP_GET, []() { web.send(200, "application/json", bleStatusJson().c_str()); });
    doorOn("/ble/req", HTTP_POST, []() {               // /ble/req?method=GET&path=/api/state.json [body in the POST] : starts it; /ble/reply fetches the answer
        const std::string method = web.arg("method").length() ? web.arg("method").c_str() : "GET", path = web.arg("path").c_str(), body = web.arg("plain").c_str();
        if (path.empty()) { web.send(400, "text/plain", "path?"); return; }
        if (!bleAsk(method, path, body, web.arg("type").c_str())) { web.send(409, "text/plain", bleState == BLE_READY ? "busy" : "not joined"); return; }
        web.send(200, "text/plain", std::to_string(bleReq.id).c_str());
    });
    doorOn("/ble/reply", HTTP_GET, []() {
        if (bleReqPending || !bleReqDone) { web.send(202, "text/plain", "waiting"); return; }
        if (!bleReqError.empty()) { web.send(502, "text/plain", bleReqError.c_str()); return; }
        std::string out = "R" + std::to_string(bleLast.code) + "|" + bleLast.type + "|" + std::to_string(bleLast.body.size()) + "|" + bleLast.location + "\n" + bleLast.body;
        web.send(200, "text/plain", out.c_str());
    });
}
