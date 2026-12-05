#!/usr/bin/env python3
"""Host test of "Model memory found - connected" (4 Dec 2026): AnnounceConnection() and ConnectedSayPoll() as they are in src/main.cpp, and the
REAL DelayWithDog() of include/Utilities.h (a wait inside a wait returns at once), compiled on the Mac with a clock and a screen that notes
every clip and when. The fault: a model FOUND by the search connected inside the 100 ms wait of the save's file opening, the pause between
the two announcements was refused, and "Connected" cut "Model memory found" off within milliseconds.
   python3 dev/test_connectedsay/test_connectedsay.py"""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
mc = open(os.path.join(ROOT, 'TransmitterCode', 'src', 'main.cpp')).read()
ut = open(os.path.join(ROOT, 'TransmitterCode', 'include', 'Utilities.h')).read()
ms = open(os.path.join(ROOT, 'TransmitterCode', 'include', 'Motor_sign.h')).read()
m1 = re.search(r'static uint32_t ConnectedSayAt = 0;.*?\nFLASHMEM __attribute__\(\(noinline\)\) static void AnnounceConnection\(uint8_t mm\)[^\n]*\n\{.*?\n\}\nFLASHMEM void ConnectedSayPoll\(\)[^\n]*\n\{.*?\n\}\n', mc, re.S)
assert m1, 'AnnounceConnection / ConnectedSayPoll not found'
m2 = re.search(r'bool InsideDelayWithDog = false;.*?\nvoid DelayWithDog\(uint32_t HowLong\)\n\{.*?\n\}\n', ut, re.S)
assert m2, 'DelayWithDog not found'
fails = 0; checks = 0
def chk(ok, what):
    global fails, checks
    checks += 1
    if not ok:
        fails += 1; print('   FAIL:', what)
# ---- the source: where the pieces are
g = mc[mc.find('\nvoid GreenLedOn()\n'):]; g = g[:g.find('\n}\n')]
chk(g.find('LedWasGreen = true;\n        const uint8_t mm = Connect_MMmsg;') > 0 and 0 < g.find('Connect_MMmsg = 0;') < g.find('AnnounceConnection(mm);') < g.find('SafetyOffAtConnect();')
    and 'PlaySound(' not in g and 'DelayWithDog(' not in g, 'GreenLedOn takes the model message once and hands both announcements to AnnounceConnection, before the safety-off warning is armed')
chk(mc.count('ConnectedSayPoll();') == 1 and mc.find('BankListenPoll();') < mc.find('ConnectedSayPoll();') < mc.find('if (RightNow - LastTimeRead >= 1000)'),
    'ConnectedSayPoll is one of the main loop\'s chores, every pass (not the once-a-second round)')
chk('SafetyWarnNextSay = millis() + 2500; // (after "Model matched - connected")' in ms and 'static uint32_t SafetyWarnNextSay = 0;' in ms, 'the safety-off warning still waits 2.5 s behind the connection (Motor_sign.h)')
chk(mc.count('PlaySound(CONNECTEDMSG)') == 2, '"Connected" is said in two places only: behind the pause, and by the chores when owed')
prog = r'''
#include <cstdio>
#include <cstdint>
#include <vector>
#define FLASHMEM
#define CRUMB(x)
#define CRUMB_DELAY 0
#define CONNECTEDMSG 30
#define MMFOUND 28
#define MMMATCHED 29
static uint32_t now_ms = 100000; static uint32_t millis() { return now_ms; }
struct Clip { int id; uint32_t at; }; static std::vector<Clip> clips;
static uint32_t bootAt = 0;   // (Utilities.h PlaySound: nothing is said in a start's first 5 s unless forced)
static bool Force_Early_Sound = false; static void PlaySound(uint16_t id) { if ((uint32_t)(now_ms - bootAt) < 5000 && !Force_Early_Sound) return; Force_Early_Sound = false; clips.push_back({(int)id, now_ms}); }
static bool LedWasGreen = false, AnnounceConnected = true, RxBusy = false, SafetyOffWarning = false, ModelMatched = true, BoundFlag = true, ModelMemoryBusy = false;
static bool ReceiverUpdateBusy() { return RxBusy; }
static uint32_t SafetyWarnNextSay = 0;
static void KickTheDog() { ++now_ms; } static void CheckPowerOffButton() {} static void GetNewChannelValues() {} static void FixMotorChannel() {}
static int connectAtSend = -1, sends = 0; static void GreenLedOn();
static void SendData() { if (sends++ == connectAtSend) GreenLedOn(); }   // (SuccessfulPacket: the connection comes with a packet - here the Nth of a wait)
''' + m2.group(0) + m1.group(0) + r'''
static uint8_t Connect_MMmsg = 0;
static void GreenLedOn() { if (LedWasGreen) return; LedWasGreen = true; const uint8_t mm = Connect_MMmsg; Connect_MMmsg = 0; if (AnnounceConnected && !ReceiverUpdateBusy()) AnnounceConnection(mm);
    if (SafetyOffWarning) SafetyWarnNextSay = millis() + 2500; }
static int fails = 0, checks = 0;
static void chk(bool ok, const char *what) { ++checks; if (!ok) { ++fails; printf("   FAIL: %s\n", what); } }
static void reset() { clips.clear(); LedWasGreen = false; AnnounceConnected = true; RxBusy = false; SafetyOffWarning = false; Connect_MMmsg = 0; ConnectedSayAt = 0; connectAtSend = -1; sends = 0; InsideDelayWithDog = false; now_ms += 50000; }
static void loopFor(uint32_t ms) { for (uint32_t i = 0; i < ms; ++i) { ++now_ms; ConnectedSayPoll(); } }
int main()
{
    // 1. the right memory already loaded: at the top level, as ever - "Model matched", 1.7 s, "Connected"
    reset(); Connect_MMmsg = MMMATCHED; GreenLedOn(); loopFor(5000);
    chk(clips.size() == 2 && clips[0].id == MMMATCHED && clips[1].id == CONNECTEDMSG && clips[1].at - clips[0].at >= 1700 && clips[1].at - clips[0].at < 1750, "matched, top level: the message, 1.7 s, Connected - once each");
    // 2. THE FAULT'S SCENE: a model found - the connection comes with a packet INSIDE the save's 100 ms wait, at every packet of it
    for (int at = 0; at < 100; ++at)
    {
        reset(); Connect_MMmsg = MMFOUND; connectAtSend = at; const uint32_t t0 = now_ms;
        DelayWithDog(100);            // (SDFiles.h OpenModelsFile)
        chk(clips.size() == 1 && clips[0].id == MMFOUND && now_ms - t0 == 100 && LedWasGreen, "found, inside the save's wait: only 'Model memory found' is said in the wait, the wait is not lengthened, the model is connected at once");
        loopFor(5000);
        chk(clips.size() == 2 && clips[1].id == CONNECTEDMSG && clips[1].at - clips[0].at >= 1700 && clips[1].at - clips[0].at <= 1701, "found, inside the save's wait: 'Connected' 1.7 s behind 'Model memory found', once");
    }
    // 3. owed, and the model has gone before the word is due: not said (and not said later either)
    reset(); Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); loopFor(800); LedWasGreen = false; loopFor(5000);
    chk(clips.size() == 1, "owed, model gone meanwhile: 'Connected' is not said");
    // 4. owed, gone, and connected again at the top level with no message: 'Connected' once, at once - the old debt is dropped
    reset(); Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); loopFor(800); LedWasGreen = false; loopFor(100); GreenLedOn(); const size_t n4 = clips.size(); loopFor(5000);
    chk(n4 == 2 && clips.size() == 2 && clips[1].id == CONNECTEDMSG, "owed, gone, back: one 'Connected' at the new connection, none from the old debt");
    // 5. no message (an ELRS model; a reconnection): 'Connected' at once, inside a wait or not; nothing owed
    reset(); connectAtSend = 3; DelayWithDog(100); const size_t n5 = clips.size(); loopFor(5000);
    chk(n5 == 1 && clips.size() == 1 && clips[0].id == CONNECTEDMSG, "no model message, inside a wait: 'Connected' at once, once");
    reset(); GreenLedOn(); loopFor(5000);
    chk(clips.size() == 1 && clips[0].id == CONNECTEDMSG, "no model message, top level: 'Connected' at once, once");
    // 6. announcements off, or a receiver update busy: nothing said, nothing owed
    reset(); AnnounceConnected = false; Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); loopFor(5000);
    chk(clips.empty(), "announcements off: nothing");
    reset(); Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); AnnounceConnected = false; loopFor(5000);
    chk(clips.size() == 1, "announcements switched off while owed: 'Connected' is not said");
    reset(); Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); RxBusy = true; loopFor(5000);
    chk(clips.size() == 1, "a receiver update begun while owed: 'Connected' is not said (RxUpdate.h says it)");
    // 7. the safety-off warning: 2.5 s behind 'Connected' in both roads (never on top of it)
    reset(); SafetyOffWarning = true; Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); loopFor(5000);
    chk(clips.size() == 2 && SafetyWarnNextSay == clips[1].at + 2500, "found inside a wait, safety off: the warning is due 2.5 s behind 'Connected'");
    reset(); SafetyOffWarning = true; Connect_MMmsg = MMMATCHED; GreenLedOn();
    chk(clips.size() == 2 && SafetyWarnNextSay == clips[1].at + 2500, "matched at the top level, safety off: the warning is due 2.5 s behind 'Connected' (as ever)");
    // 8. the clock's wrap: a due time of 0 is still a debt
    reset(); now_ms = 0xFFFFFFFFu - 1699 - 3; Connect_MMmsg = MMFOUND; connectAtSend = 2; DelayWithDog(100); chk(clips.size() == 1 && (uint32_t)(clips[0].at + 1700) == 0, "(the scene: the due time is the clock's 0)"); loopFor(5000);
    chk(clips.size() == 2 && clips[1].id == CONNECTEDMSG && (uint32_t)(clips[1].at - clips[0].at) >= 1700 && (uint32_t)(clips[1].at - clips[0].at) <= 1701, "across the clock's wrap: 'Connected' 1.7 s behind the message");
    // 9. (the review, M1) the loop's chores held up - a box - while the word is owed: said when a little late, DROPPED when seconds late
    reset(); Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); now_ms += 1700 + 2900; loopFor(5000);
    chk(clips.size() == 2 && clips[1].id == CONNECTEDMSG, "owed, the chores back 2.9 s late: 'Connected' is still said");
    reset(); Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); now_ms += 1700 + 3200; loopFor(5000);
    chk(clips.size() == 1, "owed, the chores back over 3 s late: 'Connected' is not said out of the blue");
    reset(); Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); now_ms += 61000; loopFor(5000);
    chk(clips.size() == 1, "owed, a box held the loop a minute: nothing is said when it closes");
    // 10. (the review, M4) the warning's time is moved only when the poll SPEAKS
    reset(); SafetyOffWarning = true; Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); const uint32_t w10 = SafetyWarnNextSay; loopFor(800); LedWasGreen = false; loopFor(5000);
    chk(clips.size() == 1 && SafetyWarnNextSay == w10, "owed, model gone: the safety-off warning's time is not touched");
    // 11. (the review, M4) within a start's first 5 s (a restart with the model on): both announcements are forced, the owed one too
    reset(); bootAt = now_ms; Connect_MMmsg = MMFOUND; connectAtSend = 3; DelayWithDog(100); loopFor(4000);
    chk(clips.size() == 2 && clips[0].id == MMFOUND && clips[1].id == CONNECTEDMSG && clips[1].at - bootAt < 5000, "in a start's first 5 s: 'Model memory found' and the owed 'Connected' are both said");
    printf("test_connectedsay: %d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    p = os.path.join(d, 't.cpp'); open(p, 'w').write(prog)
    r = subprocess.run(['c++', '-std=c++17', '-Wall', '-Wno-unused-function', '-Wno-unused-variable', '-o', os.path.join(d, 't'), p], capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[:3000]); print('test_connectedsay: DID NOT COMPILE'); sys.exit(1)
    r = subprocess.run([os.path.join(d, 't')], capture_output=True, text=True)
    sys.stdout.write(r.stdout)
    if r.returncode: fails += 1
print('test_connectedsay source checks: %d checks, %d failures' % (checks, fails))
sys.exit(1 if fails else 0)
