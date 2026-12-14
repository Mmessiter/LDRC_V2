# Transmitter Version 1B: updates without opening the case

The 5-inch screen has WiFi. Through it the whole transmitter is updated:

- the **screen's firmware** and the **screen's card** (pages, fonts, sounds, model images),
- the **Teensy's firmware**, and
- the **files on the Teensy's SD card** (help texts; backups of the models)

— the last two over the wire that already carries the display protocol.

**Flying comes first.** Nothing is begun, nothing is changed and nothing is restarted while a model is connected,
or while the screen's radios must be off (below). (A minute's wait after the model is switched off was tried on
30 Sep and taken out the same morning: Malcolm found it unnecessary and frustrating.) Nor while a question is on screen, or the
radio is calibrating or scanning.

Two ways in: **the button on the transmitter** (from messiter.com, no computer), and the Mac (for development).

## On the transmitter: Transmitter > Check for update

Nothing is ever offered or done by itself. The pilot presses **Check for update** on the *Transmitter setup* page:

| The panel says | What it means |
|---|---|
| **Up to date** | Both versions are shown. **OK**, or **Earlier versions**. |
| **Update available** | What would change (now / new) and the release's note. **Install now**, **Later**, or **Earlier versions**. |
| **Choose a version** | The latest release and the three before it, the one installed marked. Touch one: what would change is shown, then **Install now** or **Back**. |
| **Fetching the update** | Everything is fetched to the screen's card first, each file checked. **Cancel** is still possible: nothing has been changed. Once the files fetched can say it, the time left: *About 40 minutes left* (1.11.92). The log says where the time went (1.11.93). |
| **Updating ... Do not switch off** | The Teensy (about 80 s, with its trial), then the screen's files, then the screen's firmware and a restart. |
| **Update complete** (green) | Both versions. OK. |
| **Update failed** (red) | Where it stopped, why, and what state things are in. |

Rules it keeps:

- **Flying comes first:** refused, with the reason and what to do (*The safety is off: put the safety on, then check again*;
  *A model is connected*). This is looked at before every step that changes
  anything, not only at the start: an update that has fetched everything stops if the pilot arms, and the screen does not
  restart in flight. A panel that waits for OK steps aside when flying begins; a note that says *why* nothing can be done stays
  four seconds first. No keep-awake is sent to a transmitter that flies.
- **New firmware must read the model's settings as the old one did.** When it says who it is, the Teensy gives a fingerprint of
  everything that decides what the sticks and switches do to the servos, as its firmware holds it in memory (`mfp=`,
  `FlightGuard.h`: end points, curves, mixes, trims, sub-trims, reversed channels, which stick and which output is which,
  rates, expo, failsafe, motor and arming channels, servo pulses, stick calibration, switches). What is in memory is saved
  to the card on the way into the link, as at power-off, so the new firmware reads exactly what the old one held. After the
  restart the two fingerprints are compared. **If they differ the new firmware is not kept:** the previous one is put back at
  once, the screen is left alone, and the red panel says why. If it could not be put back (the pilot armed meanwhile), the
  panel says **DO NOT FLY** and stays until OK is pressed. Firmware older than 2.5.6 B8 gives no fingerprint: the green
  panel then says that nothing could be compared.
- **Fetch first, change later.** A failed download changes nothing. What was fetched is kept and not fetched again.
- **The transmitter does not switch itself off in the middle.** The Teensy cannot see touches on the panel, so while work goes
  on the screen tells it every 20 s that someone is here (its screen saver and its inactivity power-off start counting again).
  While the Teensy serves files it never powers off by itself, and it restarts both clocks when the session ends.
  A panel that only waits for OK keeps the transmitter awake for three minutes, no longer: a transmitter left on still goes off.
- **The verdict is never lost.** It stays until OK is pressed; switched off before that, it is shown at the next power-on.
  An update cut short by the power button says so at the next power-on ("Update not finished").
- **Both firmwares have to earn their place.** The Teensy: 30 s of running as a transmitter, else its previous firmware comes back
  by itself (below). The screen: it must talk to the Teensy and join the WiFi again, else the boot loader brings the previous firmware
  back, and that one says what happened.
- The record is on the screen's card: `/update/log.txt` (`curl "http://<screen>/file?path=/update/log.txt"`).

**Going back is as easy as going forward.** An earlier version is installed the way an update is: the pilot's files are
copied first, both firmwares go on trial, the pages and sounds of that release come back with it. Afterwards
"Check for update" offers the latest again. (A release older than 1.2.0 has no "Earlier versions" of its own, and none older
than 1.1.0 is offered: those held the house's WiFi password and were withdrawn.)

A new screen with an empty card fills itself the same way (40 MB, a few minutes): flash its firmware once by USB, press the button.

**Two screen boards, two builds (23 Oct 2026, screen 1.11.111).** The three 16 MB screens (Elecrow DLE06050B, N16R8) differ
from the CrowPanel 5.0 (N4R8) in two pins (pixel clock IO42, speaker bit clock IO0 - swapped) and a touch reset on IO38;
the firmware tells them apart at start-up by the flash chip's own size (`src/board.h`), so ONE source runs on both. Two
builds of it: STANDARD (env `ota`, the 4 MB boards' 1.9 MB slot) and FULL (env `ota_full`, the 16 MB layout's 6.25 MB slots,
`-DLDRC_FULL`). A release carries both (`screen` and `screen_full`); a screen fetches the one for the size of its OWN update
slot - never its chip, so a 16 MB board still on the 4 MB layout takes STANDARD. A board on the 16 MB layout refuses an image
built for 4 MB (its header): such an image would run but never see the half of the chip the next update goes to. Releases from
before this have no `screen_full`: a 16 MB-layout screen keeps its firmware and the panel says so. A fresh board gets its
layout by USB once: `python3 dev/usb_setup.py backup flash` (screen project) reads the chip, backs its factory flash up and
flashes `usb_seed` or `usb_seed_full`; `/status` then says `board`, `flash_mb`, `slot`, `build`.

## The receiver's update: Model setup > Receiver update (B11+, screen 1.4.0, receivers 0.9.864+)

Malcolm, 30 Sep 2026: *"If a receiver is connected when I hit check for update, I think it would be wonderful if we could
check for a receiver update! And we could install it without having to open the app."* And, that afternoon: *"the transmitter
section should only update the transmitter, and the button should be greyed out if there is a receiver connected. Under the
model section add an update-the-receiver button, greyed out if a receiver is not connected."* So (screen 1.4.0): **Check for
update** on *Transmitter setup* does the transmitter and screen, greyed out and deaf while a model is connected; **Receiver
update** on *Model setup* (bottom left) does the connected receiver, greyed out and deaf without one. (A page component with
`"need": "model"` or `"nomodel"` in its JSON is governed by the main board's `ldrcst`; a main board that says nothing leaves
it usable.) The receiver's button:

| The panel says | What happens |
|---|---|
| **Checking the receiver** | The screen joins the WiFi and reads the receivers' release list (`messiter.com/rxv2/release/manifest.json`). The receiver's own release number comes through the Teensy (`ldrcrx=`, from telemetry item 39). |
| **Receiver up to date** / **Receiver update available** | *Receiver 0.9.863 → 0.9.870*, the release note, **Install now** or **Later**. |
| **The receiver did not say its version** | A receiver older than 0.9.864 (or a Teensy older than B11). Update it once with the phone app; from then on the transmitter can. |
| **Receiver update** (working) | *Asking the receiver* → *The receiver is updating itself. Transmitter silent for 1:23 more* → *Waiting for the receiver to come back*. Big and bold: **Keep the model on, safety on**. |
| **Receiver updated** (green) | The receiver is back and says the number wanted. |
| **Receiver not updated** (red) | Why, in the receiver's own words when it has them (*could not join its WiFi network: at the field, give it your phone's hotspot on the app's WiFi page*), and *Nothing was changed*. |

How it goes, and why it is safe (`TransmitterCode/include/RxUpdate.h`, RXV2 `src/TxParams.h` and `rxUpdStep()` in `WebPages.h`):

1. The screen sends `LDRCRXUP 0 9 870` on the wire. The Teensy refuses it outright unless a model is connected, the motor is
   off and the safety is on (the same rule as for everything else, `RadiosMustBeOff()`).
2. The Teensy sends **parameter 35** (321, major, minor, minimus, 321) over the radio. The receiver answers in **telemetry
   item 40**: accepted, refused because the model is armed (its arming channel, or its flight controller's own word), or
   refused because it knows no WiFi network. No answer in 10 s = an older receiver.
3. Accepted: **the Teensy goes silent** for the time the receiver asks (90 s). The receiver never installs anything under a
   live link (the standing rule of its install endpoint); the transmitter's silence is its consent, and if the transmitter
   never goes quiet the order lapses after 60 s. No "Disconnected" voice, no log line: the comings and goings are ours.
4. The receiver switches Bluetooth off, joins **the one WiFi network it already knows** (no password ever travels over the
   air), reads the public release list itself, installs exactly the version ordered with the very code the app uses, and
   restarts. It has 30 s to join; then nothing changes and it says why.
5. The Teensy transmits again and waits up to 4 minutes for the receiver. Its release number is the proof: the one wanted =
   done; the old one, with item 40 idle, = failed, and item 40 carries the receiver's reason (kept in its NVS across the
   restart, so a firmware that did not take says so too). A receiver still busy downloading answers with the radio chip's own
   acks, which can carry a stale item from before the silence: those never say idle, so they are waited out.

Once a second the Teensy tells the screen `ldrcrx=<phase>,<why>,<outcome>,<release hex>,<wanted hex>,<seconds left>`, and
the screen's `/status` shows it under `rx`. The receiver's `state.json` shows `tx_update` (state and last outcome), and its
event log tells the story (*Update to 0.9.870 ordered by the transmitter: accepted, waiting for it to go quiet* ... *Transmitter
quiet: receiver update begins, joining House* ... *Receiver update: installing RXV2-0.9.870-...*).

Not built: a countdown the receiver could shorten (it cannot know how long the download takes), and progress during the
download (the transmitter is silent, on purpose).

**The first bench afternoon (30 Sep 2026), and what it taught.** Every fault below was found on the transmitter within
an hour, and every one was in the new code:

- B11 never sent `ldrcrx=`: it waited for 64 free bytes in the port's 40-byte outgoing buffer. (B12)
- Both readers of the receivers' release list expected `"name":"`; the website writes `"name": "`. (Screen 1.3.1,
  RXV2 0.9.868; the screen's test now reads the live list itself.)
- The order text was thrown away when it landed just after one of the Teensy's own display commands (`GetReturnCode`
  drains the port blind). The screen now repeats it every 0.7 s until the Teensy's line shows it. (Screen 1.3.2)
- **The silence froze the Teensy.** SendData() returned before moving the packet clock; ManageTransmitter() stands aside
  whenever a packet is "due" and a model is matched, and so stood aside for ever: no chores, no switches, no clock,
  *no power button*, and the tick that ends the silence never ran. Malcolm had to bypass the button. (B13: the clock
  moves when silent on purpose, and ManageTransmitter never stands aside for more than 3 s. V1 carried the same
  latent hang through SendNoData.)
- The receiver's telemetry rotation went from item 37 straight back to 0 unless a phone had set its clock, so items
  39 and 40 were never sent. (RXV2 0.9.871)
- A WiFi install begun while the app streamed firmware over Bluetooth cut that transfer short. (RXV2 0.9.870: one
  update at a time, on every path.)
- One transient HTTP 404 from messiter.com for a file uploaded 35 s earlier: reported honestly as "download failed".

**Proven at 14:15, and again at 15:57 from the new button with the bar (0.9.872 → 0.9.873, 1 min 30 with the 90 s
silence; 60 s from 0.9.873 on):** Test1 0.9.871 → 0.9.872 through the transmitter, on B13 with screen 1.3.3. Accepted in under a
second, the transmitter quiet 2 s later, firmware fetched and written in 14 s (the pages identical and skipped), restart;
the transmitter back on air after its 90 s, reconnected, the new number heard, the green panel *Receiver updated*.
Since then: the silence is 60 s (receiver 0.9.873, which also tries a failed download once more after 5 s) and the
screen counts it down as a bar (1.3.4).

The chain had in fact run end to end on the first try (the receiver's previous-boot log: *TX param ID 35 first seen* →
*accepted, waiting for it to go quiet* → *Transmitter quiet: receiver update begins* → *installing RXV2-0.9.870* →
*HTTP 404*); it was the transmitter's freeze that hid it. For the bench, B13's `ldrcrx=` line carries a seventh field of
flags (1 silent for the update, 2 SendNoData, 4 model matched, 8 bound, 16 connected, 32 not in the normal mode, 64 a
question waits), shown by the screen's `/status` under `rx`.

## Where the time goes while flying (B15, 1 Oct 2026)

Malcolm: *"measure and keep track of those delays which might actually affect flying, and move them one at a time,
starting with the most important ones. Those which update the front screen without user intervention strike me as
important because they occur while flying."* The plan this serves: **the Teensy flies, the screen talks to the pilot.**
Every wait the Teensy makes for the screen is a moment when the sticks, the radio or the power button can be ignored.

The Teensy sends a packet every 2 ms. B15 measures, while a model is connected (as in flight):

- **every gap between packets** - a histogram; 4 ms or more is a *late packet* (a whole slot lost), and the last 24
  are kept with the job that took longest by itself in that gap, the job that called it, and the page showing;
- **every job** (`CRUMB(...)` guards, 1Definitions.h): runs, longest run by itself, longest with what it calls, total
  time by itself. Guarded: the channel bars, the front/data page, battery, the page clock, trims, the motor timer,
  switches, the bank, the vario, the mixing, the status lines, sending to the screen, reading it and draining it, plus
  the older guards (questions, delays, log, saves, reconnects, parameters, the clock chip...).

Nothing is written while flying. `/PERF.TXT` is written on the Teensy's card when the file link opens (it never opens with
a model connected) and, from B19, at power-off too - by the button or the inactivity timer - with a dated copy of each
session in `/PERF/` (yymmdd-hhmm.TXT). B15-B18 wrote it only when the link opened, so a transmitter switched off straight
after flying lost the lot (Malcolm's first simulator session, 1 Oct 2026); its headline is in the hello (`late=`, `worst=`, `wc=` the culprit, `wp=` its caller). Read it with
`dev/teensy_ota.py perf` (kept in `TXV1B/dev/perf/`). The guards' own cost is a few cycles; the breadcrumb that the same
guards keep goes to the coin cell at most every 50 ms.

**Motor on = the front page (B16).** Malcolm: *"when motor moves from off to on, the screen should move to the front
screen if it was not there, so that we KNOW we are on front screen when flying."* `MotorEnabledHasChanged()` does it, in
the normal mode only (never mid-calibration, scan, buddy session or Rotorflight save/restore) and with no question
waiting; unconfirmed edits on the page that was showing are left behind, never half-applied; a Rotorflight read stops.
It wakes a blank screen too. The screen saver may blank it again in flight after its timeout (120 s by default): decided
so by Malcolm - *"A touch wakes it if needed. Saves battery."*

**Back to the same page after the screen saver (B17 + screen 1.4.3).** Malcolm: *"if the screen times out and goes
blank, a touch should really return to the screen that was in use at the timeout moment."* Before, 17 pages came back
and every other page went to the front page. Now `SaveOrRestoreScreen()` (Utilities.h) has a table of all 49 pages that
can be shown in the normal mode. The screen remembers the page exactly as it blanked (values, texts, colours,
positions, what was hidden, scroll, timers, unconfirmed touch edits) and puts it back when the very next page is the same
one. Nothing is re-read or re-started: a page's own Start function is NOT called, because some reset things
(StartTrimDefView zeroes the trims; the Rotorflight pages read the flight controller again). Only the curve graph is
redrawn, being drawn with lines; the data, GPS and gaps pages refresh at once. The screen saver no longer blanks in the
middle of a calibration, a scan, trim setting, Pong or a Rotorflight save or restore (CheckScreenTime), which a restore
could not resume.

**How to use it:** model on, safety on, a few minutes on the front page with the sticks moving and the switches (bank,
motor) flipped as in flight; model off; `teensy_ota.py perf`. Then move the worst job to the screen, measure again.

## ExpressLRS through a module; names, notes, a tidier Models page and log (Teensy B216, 14 Dec 2026)

- **ExpressLRS** (`ElrsCrsf.h`, new; `dev/test_elrs`, `dev/test_modelmatch`). A model memory can be set to "ELRS receiver" in Model options; it is then
  flown through an ELRS module fitted inside the transmitter (ExpressLRS 4.1 recommended, 3.6.4 also supported), with a page of its own, "ELRS settings",
  and a help text. **Set "Only this number" (ExpressLRS: Model Match) to On in every ELRS receiver:** only then does the model's number stop another
  memory flying it. A transmitter with no module flies its LDRC models as before. For builders: a module wired without the power switch board is for
  ELRS flying only - take it out to fly LDRC models, or set its "WiFi auto-on" to Off.
- **The low-battery warning** (`FlightGuard.h`). On the ground it waits for a second low reading (about a second), and no longer sounds for a model
  with no flight pack connected. In the air an LDRC model is warned as before; a model flown by ELRS at its second low reading.
- **The transmitter's own name** (`TransmitterName.h`; System, page one): up to 30 characters, kept in the Teensy itself, written at the head of each
  start's log lines. For owners of more than one transmitter.
- **A note with each model** (`ModelNote.h`; `dev/test_modelnote`): up to 160 characters, typed from Model options ("Note ...") or by touching the note
  on the Models page. It travels in the model's backup file.
- **The Models page** is laid out afresh: the model's picture whole, its note beside it, the name across both. **The two lists follow each other**
  (`main.cpp` CheckModelName; `dev/test_backupfollows`): choose a model and the backups' list goes to its file; choose a file and the models' list goes
  to its memory. A backup of no memory offers the first memory "Not in use" ("Restore ... now?"). A list chosen by hand holds for 15 seconds, so a file
  can still be restored over another memory. With a model connected the backups' list changes nothing.
- **OK goes back to the page that called** (`ViewReturn.h`; `dev/test_viewreturn`): the picture chooser, Models, Model options and its pages, the
  Rotorflight menu, Calibrate, First-time basics, the log and help. (Within seconds of a Rotorflight save or read, the menu's OK goes to the front page.)
- **The log page shows the flight's own lines** (`LogDetail.h`; `dev/test_logdetail`): "Show all" at its top left adds the lines kept for finding
  faults, "Show less" hides them again. The file on the card holds every line either way.
- **A question's buttons say OK and Cancel again** after a "Save / Discard" question (`Utilities.h`): the screen had kept the earlier words.
- The keyboards keep the screen awake while you type.

## A card that stops; binding connects at once; OK waits for Finish (Teensy B214, 8 Dec 2026)

- **An SD card that stops answering no longer freezes the transmitter** (`SdHealth.h`, new; `dev/test_sdhealth`). On 8 Dec a transmitter went slow
  after a calibration, lost its model list, and froze with a dead power button. Now: the card's health is kept in one place and a stopped card is
  left alone ("SD card error!" on the front page, a box that says what to do); a model that was not read from the card is never saved over the
  card's own; the watchdog runs before the card's start-up, and a start that died there comes up without the card instead of hanging; the power
  button always switches off. What the card did is written into the log at the next start with a working card. A pulled or dead card is noticed at
  the first read or save, not while the card is idle.
- **A sprung (centre-resting) edge switch keeps its direction through a calibration** (`Switches.h`). A calibration left before Finish, by any road,
  puts the limits and switch directions back as they were.
- **Binding a new receiver connects at once** (`main.cpp` ManageTransmitter, `transceiver.h` CheckGap; `dev/test_wholepage/scene_bind_blink.py`).
  While binding was enabled and no model was connected, the red LED's blink ran the whole "link lost" routine 20 times a second and wiped the match
  just made: "Model memory matched" again and again, never "Connected", until the transmitter was switched off and on. The blink now sets the LED
  only. **This touches every transmitter that is not connected, binding or not:** a model that answered and then fell silent for three seconds
  before it was connected has its match wiped once, so the next receiver to answer is asked its ID again. Connected, nothing is changed.
- **On the Calibration page OK is grey and does nothing from "Calibrate sticks etc." until Finish** (`CalibrationOkShade`, `main.cpp`). OK part way
  threw the calibration away. A calibration begun by mistake: Next, then Finish (or switch off: nothing is saved before Finish).

## "Model memory found" said in full; a card's log folder (Teensy B213, 5 Dec 2026)

- **"Model memory found - Connected" in full.** When the transmitter found a model's memory by itself, "Connected" cut "Model memory found" off:
  the found memory was saved, the save's short wait sent packets, the model answered inside that wait, and the nested wait returned at once.
  Now "Connected" is owed and said by the loop's chores when the first message is over (`AnnounceConnection`, `ConnectedSayPoll`, `src/main.cpp`;
  `dev/test_connectedsay`). Found on the bench on 4 Dec; the cure bench-tested on 5 Dec. "Bind succeeded" and "Model matched" from another page
  are mended by the same rule.
- **A card with no `log` folder now gets one at switch-on** (`MakeLogFolder`, `SDFiles.h`; `dev/test_logfolder`). Opening a file makes no folder:
  on a fresh card the flight log stayed silent with no word to the pilot. Found on a new transmitter on 5 Dec.

## Stick modes 1 to 4 (Teensy B212, page 25, 3 Dec 2026)

A builder in Germany flies mode 4; the transmitter knew modes 1 and 2. *System > General (1 of 3) > Stick mode* now takes **1 to 4**:

| Mode | Left stick | Right stick |
|---|---|---|
| 1 | elevator + rudder | throttle + aileron |
| 2 | throttle + rudder | elevator + aileron |
| 3 | elevator + aileron | throttle + rudder |
| 4 | throttle + aileron | elevator + rudder |

The board is wired one way (as for mode 1) and nothing is moved inside for another mode, except the throttle's spring and ratchet when the throttle
changes sides (1 or 3 to 2 or 4).

- **One rule** (`StickAxis()`, `1Definitions.h`): each of aileron, elevator, throttle, rudder is read from a stick *axis*, and what belongs to the axis
  goes with it: its pin, its sense, its trim lever and the place its trim is kept. Modes 1 and 2 are, to the last number, what they were:
  `dev/test_stickmodes` runs the new routines against the old ones (kept word for word in `as_b211.h`) case for case, and modes 3 and 4 against what
  a stick mode is. 98 mutants of the new lines, all caught.
- **After a change of mode: calibrate the sticks and the trims again** (as ever). A model received from a transmitter in another mode keeps each
  control's trim.
- **The mode cannot be changed while a model is connected** (a sound, and a box when the model cannot be flying): the sticks used to change places
  under the pilot's hands. The mode, the trim levers' map and the pins now change together; *Reset transmitter* sets the pins with its mode 2.
- **The Trims page names each slider after the channel its trim moves.** In mode 2 the two up-down sliders had each other's name.
- **Going back to a release before B212 with mode 3 or 4 set is refused** by the settings guard (those releases read a stored 3 or 4 as mode 1): set
  mode 1 or 2 first. Not guarded: a firmware flashed by USB, a card moved to an older transmitter - and an older transmitter that RECEIVES a model
  from one in mode 3 or 4 exchanges the wrong trims: update both first.

Also in B212, each flown on the bench transmitters since 24 Nov: a spark of static is not a press of the power button (the button must read down for
50 ms); Model options' OK shows the bank again; and the Models page says when a model was **last edited** (two taps on a backup file or on the chosen
model) - the time is kept inside the model's own data, so it is the same on every card the file is copied to.

## Model options: "Six banks (off: four)" (Teensy B142, page 9, 21 Oct 2026)

Malcolm, B141 confirmed working ("it now works perfectly"): "where we have the switch, which allows six banks to be switched
on and off, we should make it clear that when off, it's four banks. It doesn't say that yet." The switch's label on Model
options (page 9, l_t5) now reads "Six banks (off: four)"; the box starts further left to hold it. The Teensy only carries
the version.

## Bank selector: each bank in the middle of its zone, as the flight controller sees it (Teensy B141, 20 Oct 2026)

Malcolm, B140 on the six-bank model: "I have set channel 7 to banks, and it has been initially set to four. And this is
working, but if I change to six, it does not get the channel positions into the centre of the zones ... If six zones are
displayed, then I think the software should immediately check the channel settings and put the blips in the right place."

The spacing (B132) set the channel flat at heights even in DEGREES: 0, 36, 72, 108, 144, 180 for six banks. But the flight
controller sees the receiver's CRSF, which clamps at 988 and 2012 us, and on the wide range (500 to 2500 us) 36 degrees is
900 us - 988 at the flight controller, the same as bank 1 - and 144 degrees is 2100 us, the same as bank 6. No travel could
tell the six apart, so the row took the travel's ends with six even zones and the banks landed in zones 1, 1, 3, 4, 6, 6:
six zones on the screen, the blips not in their middles. (Four banks, 0, 60, 120, 180 degrees = 988, 1160, 1840, 2012 us,
worked by ONE microsecond: bank 2's 1160 against a division at 1159.)

Now the heights are chosen by what the flight controller sees (RF_Adjust.h AdjSpaceBanks, AdjHeightFor): bank 1 and the last
bank at the travel's ends (0 and 180 degrees, the clamp giving them the most room), each bank between at the height whose
output lands nearest the even division between those two, found with the transmitter's own output arithmetic (the model's
range, trims, a reversed channel, a re-routed output). Wide range, six banks: 0, 63, 81, 99, 117, 180 degrees = 988, 1193,
1398, 1602, 1807, 2012 us, each within 5 us of its zone's middle. The note says so: "Channel 7 set bank by bank: 988, 1193,
1398, 1602, 1807, 2012 us, the middle of each zone (0, 63, 81, 99, 117, 180 degrees)."

A bank line whose banks sit off the middle of their zones (more than an eighth of a zone: AdjRoomWanted, AdjBankRoom) is
spaced too, at once, when the page reads it or a bank is first seen - not only one that cannot tell the banks apart. So a
channel set by hand, Black Thunder 2's way, is put in the middles on the first visit, and "Press Save" asked for.

The model is no longer written to the card by the spacing itself. The channel's curves are kept (AdjUndoKeep), the card is
written once the flight controller has read back the zones (AdjModelCommit, in Save), and leaving the page without saving
(OK, "Save now?", Discard) puts the curves back (AdjModelRevert), as does the next opening after a visit that ended some
other way. The transmitter and the flight controller never disagree about the banks. (The output in hand in the loop pass
that spaces a channel was computed before the curves changed: it is not measured for 100 ms, or it un-fitted the row for a
tick.) Help SWKNOBS.TXT. Tests: dev/test_jobs/test_jobs.py (259 checks: the fake transmitter now has the real 500-2500 /
945-2055 ranges and the Teensy's rounding map, step 18 is Malcolm's four-then-six on the wide range, the narrow range, a
hand-set channel, Discard) and dev/test_banks/test_banks.py part d (the real CurveSetStraight, revert, commit, another model).

## Switches and knobs: one page for both of Rotorflight's tables (Teensy B140, pages 67/68, screen 1.11.101, 20 Oct 2026)

Malcolm: "If selecting the channel/switch for banks selection is under switches on the app and under adjustments on the
transmitter, many will find this confusing, including me! Do we need these two categories? Perhaps they can be combined
into one?" - and of "Switches and knobs": "I like your suggestion ... Let's do it." Rotorflight keeps these on two tabs of
its configurator, Modes (arm, rescue, self-level, the beeper, the black box: MSP 34/35) and Adjustments (the bank and
rates selectors, and a knob or switch that changes a setting: MSP 52/53), and the two pages followed the tabs.

Now ONE page on the Rotorflight menu, 'Switches & knobs ...' (page 67 and its picker 68; pages 69 and 70 are no longer
reached). RF_Jobs.h walks both engines as one list - the switch jobs first, in slot order, then the selectors and knobs -
and routes each touch to the engine of the row showing; the engines keep their tables and their MSP state machines.
The row reads "Does [Rescue] / Switch on [Channel 8: AUX3]" or "Changes [Pitch P gain] [in bank 1] / Knob on [Channel 7]";
the title counts the jobs ("Job 3 of 12"). One picker, "What it does": the two selectors, then the switch jobs, then the
settings. Add opens the picker first, then makes the row on the channel after the one showing. A job can change kind
through the picker (the old row goes, the new one keeps its channel; the arm switch never). One Save writes the switch
jobs that changed, then the selectors and knobs that changed, stores and reads back each, and says "Saved" once; OK's
"Save now?" saves both and leaves. Opening reads the switches over the pipe as ever, then the adjustments, which need
the USB cable: without it the page shows the switch jobs, says so, and will not add a selector or a knob. The help is
SWKNOBS.TXT (with the note Malcolm asked for: Rotorflight separates them, we combined them to keep it simple); the
transmitter's own SWITCHES.TXT lost its Rotorflight sections; the ADJUST film became SWKNOBS. dev/test_jobs/test_jobs.py
(141 checks under the sanitizers) replaces test_adjust_page.py and test_switches.py, whose scenarios it carries.

## Adjustments: a reversed bank channel spaced the wrong way (Teensy B139, 20 Oct 2026)

Malcolm, B138 on the six-bank model: "that crash is fixed. And the little blips appear showing me where the channel is.
However, it did not automatically select the correct positions for all six places." The spacing (B132) sets the channel
flat at 0, 36, 72, 108, 144 and 180 degrees in banks 1 to 6, but the reversal is applied after the curve: on a reversed
channel the wire falls from bank 1 to 6, the fit sees a channel that tells one bank apart, and the row takes the travel's
ends with the banks upside down. A reversed channel is now spaced the other way (180 down to 0), so the wire rises as
the fit expects; the note says "(the channel is reversed)". The page test's stub now honours the spacing (a bank given a
height outputs it), and step 10 walks the six banks on a plain and on a reversed channel.

## Adjustments: the reboot with a six-bank bank selector (Teensy B138, 20 Oct 2026)

Malcolm, B137 on a six-bank model ("RAW 420 TEST"): the bank selector added and shown ("Banks 1 to 6 of this transmitter"),
no marker on the bar, then "when I moved the switch, it crashed. The transmitter rebooted. I tried this a second time, and
this time the transmitter rebooted without my having to move the switch first." The page test, given six banks and built
with the address sanitizer (dev/test_adjust/test_adjust_page.py step 10, new), found a stack overflow: a channel the
spacing (B132) could not separate was spaced again at every 300 ms tick - each spacing cleared what had been measured, so
the next tick found the bank "fresh" again, fitted, showed, and AdjShow ends by calling AdjLive, which fitted and showed
... until the stack was gone. Two guards: a row is spaced at most once per channel choice (AdjSpacedOnce; the travel's
ends serve when that is not enough, as before), and AdjLive never runs inside itself (the marker follows at the next
tick). B137's note after Add is gone ("entirely superfluous"). Both tests now build with the sanitizers.

## Adjustments: a new row's list opens at the top, with a note after Add (Teensy B137, 20 Oct 2026)

Malcolm, after Add on B136 or before it (his photo: "Pitch P gain", Knob, Channel 7: Bank): "bank (profile) is not anywhere to
be seen and cannot be selected yet." The picker opened at the row's own setting - row 11, Pitch P gain, the placeholder Add
gives - so the two selectors, eight rows above, were out of sight. Now a row Add made (AdjFreshAt, cleared once a setting is
chosen or the row is removed) opens the list at the top; a chosen setting's list still opens at itself. After Add the note box
says "New adjustment. Tap the setting box to choose what it changes: the bank selector is first in the list." (8 s).
ADJUST.TXT says so; dev/test_adjust/test_adjust_page.py checks the fresh/chosen opening rows and the note.

## Adjustments: the bank and rates selectors in the picker (Teensy B136, page 68, screen 1.11.100, 20 Oct 2026)

Malcolm: "On the Adjustments page, I cannot find Bank or Profile. How can I set a channel for this? ... It appears to read it
correctly, if set elsewhere, but I can't set it from nothing, yet." True: the setting picker (page 68, "What it changes")
listed every Rotorflight adjustment but the two selectors, and the help sent you to the phone app's Switches page to make
one. B133 had already taught AdjustPickOk to fit a row picked as a selector to this transmitter's banks; only the list
left them out. Now 'Bank (Profile) selector' and 'Rates selector' are the first two rows of the list (RF_Adjust.h AdjOrder,
hmi/adjust_pages.py ORDER, page 68's wheel): Add, tap the setting box, choose one, set its channel - the ends are matched
to the banks as before. A list value the screen fails to give (65535) now changes nothing (it used to pick the first row).
ADJUST.TXT and the ADJUST film say so; dev/test_adjust pins the order.

## The curve page's crumbs outside the box (screen 1.11.99, 20 Oct 2026)

Malcolm, with B135 on ("That's very good!!"): "When the screen has redrawn and some edge points have moved, sometimes they leave
behind little white marks on the background colour outside the box." The dots sit ON the box's edges (x 35 and 395; y 39 and
391) and the chosen point's ring is 10 px across, so up to 10 px of them lie on the cards round the box. The Teensy's clear is
the box's inside only, and the screen's incremental clear (1.11.82: undo what was drawn since the last identical fill) erased
inside the box only - Version 1's whole-page repaint before every redraw (ClearBox, gone in B135) used to hide this. Now, when
the same clear comes again, every drawing that reached past the box has its outside pixels put back to what the page shows
there (the topmost solid card at that pixel, else the page's picture: src/main.cpp repairOutside), before the inside is
erased; a page drawn whole forgets its drawings (nothing to repair). Test: hmi/test_crumbs (the scenario 21_crumbs rendered
with the screen's own code: eight crumb pixels white before, their card's colour after, no white left on the cards).

## The curve page: no flash, and Reset and Flat (Teensy B135, page 21, 20 Oct 2026)

Malcolm: "if I move a point and it must redraw, it briefly displays the background image before redrawing. I think it should
simply clear; which might be quicker too." It was ClearBox, from Version 1: before every redraw that followed a touch, a switch,
the expo slider, Help or a bank change, the Teensy set the page's picture again (GraphView.pic - the screen repaints the whole
page, the picture showing in the box), waited 50 ms, cleared the box, waited 5 ms more, and only then drew. DisplayCurve has
always cleared the box with its own fill, in the same burst as the lines, and the screen shows a burst whole: the +, - and Next
point buttons never flashed. Now every redraw goes that way; ClearBox is gone.

"Please can we add a reset button? This button should put expo to zero and put all points onto a straight line (x=y) as though
it had never been edited." and "add another button 'Flat'. This button should take the height of the currently selected point
and adjust all other to the same height creating a flat horizontal line." Two buttons in the bottom row (page 21): **Flat**
beside + (every point the ringed point's height; a governed throttle at full in one press) and **Reset** (this bank's curve as
a new model has it: every point on the line from bottom left to top right whatever the count, nothing remembered for the other
counts, expo 0; the shape and the count stay as chosen). Like a moved point, neither is saved until OK; with Copy to all banks
on, OK copies the result to every bank. Numbered functions 225 and 226 (CurveResetTapped, CurveFlatTapped). Then Malcolm: "the
buttons at the bottom should be all equal in width": seven of 103 px, 5 apart, 35 to 786 - **Next - + Flat Reset Expo 0 OK**;
"Next point" and "Zero expo" (114 px in the buttons' font) became **Next** and **Expo 0**. CURVES.TXT and the CURVES animation
say so (the film presses Flat, then Reset, before OK). Test: dev/test_curve_points (Reset and Flat for every count and shape;
the row equal and in order; the help's words).

## The help and the animations catch up with the day (Teensy B134, films, 19 Oct 2026)

Malcolm: "Please revise the help files and animations where today's additions call for it. Eg motor off value is no longer -67."
Help: CHANNELS.TXT (a curve in every bank: four, or six), CURVES.TXT (Copy to all banks: every bank), RXSETUP.TXT (Bank names:
four or six), TRIMS.TXT (centred in every bank), ADJUST.TXT (the kind box's words: 1 to 6 with six banks). The earlier ones
today already said it (RXSETUP1 microseconds and six banks, BANKNAME, ONESWICH, FLIGHT's double tap, CALIB's power-up check).
Animations remade (the voice speaks only the changed lines; the pages are drawn afresh, so Model options shows 833 and Bank
names its six-box form): NOARM and RXSETUP1 ("Motor off value, in microseconds: eight hundred and thirty-three is nearly
always right"), BANKNAME (a name for each bank; "Turn on Six banks, on Model options, and two more boxes appear"), ONESWICH
("With Six banks on, mid and near pick bank four, five or six"). The page scenarios too (9: 833; 20: the vis of boxes 5 and 6).
Teensy B134 = B133 with the version word only (the help files are the Teensy's files); screen 1.11.98 unchanged.

## The selector has a zone for every bank, at once (Teensy B133, 19 Oct 2026)

Malcolm, on B132: "That's a good fix and working! But you made it switchable which I think isn't needed. If user chose 6 then six
should just be there. If 4 then only four. Immediately. User must set the channel... or because we know exactly what that channel
must do, we could optionally offer to set it for him? Six or four places right in the middle of the zone?!" So: the bank selector
row is right only when it has a zone for every bank of the model (no more, no fewer) and every bank's value sits in its own zone.
Otherwise - a bank the channel cannot tell apart (banks 5 and 6 as bank 4's twins), or values no travel divides - the channel is
set flat in every bank, evenly over its travel (each bank at the middle of its zone: 0, 36, 72, 108, 144, 180 degrees for six;
0, 60, 120, 180 for four), the model saved, the row fitted, and the busy line says "Channel 7 set bank by bank: ... degrees. Press
Save: ...". No question asked; B132's offer and its "Banks 1 to 4 of 6" words are gone. A row that already fits is left alone.
Screen 1.11.98 unchanged.

## The Adjust page spaces the banks (Teensy B132, 19 Oct 2026)

Malcolm, with the Adjust page's "Bank (Profile) selector" row showing "Banks 1 to 4 of this transmitter" on a six-bank Havok: "Not
sure how to extend this screen to 6". The page counts the banks the bank line's channel tells apart, rising from bank 1; banks 5
and 6 are bank 4's twins until set, so it stopped at four and said all was well. Now, when the model has more banks than the
channel tells apart, the kind box says "Banks 1 to 4 of 6" and the hint "Banks 5 to 6 have no height yet: tap 'Banks 1 to 4 of
6'." A tap offers: "Give channel 7 a height of its own in each of the 6 banks? 0, 36, 72, 108, 144, 180 degrees (833 to 2167 us),
flat in every bank." Yes: the channel's curve is set flat in every bank at those heights (AdjSpaceBanks: CurveSetStraight, the
model saved), the row fitted to them (six zones, Rotorflight's even divisions), "Press Save". No: as before. With four banks the
page is unchanged. ADJUST.TXT says so. dev/test_banks: the heights for four and six, the save, the order of the offer and the match.

## Copy to all banks reaches six (Teensy B131, 19 Oct 2026)

Malcolm, minutes after B130 went in: "I had a quick look! EXCELLENT!! Copy to all banks (on curves screen) omitted 5,6". The
curve page's copy went to banks 1 to 4 by number; now to every bank the model uses (BanksCount()). The same sweep found three more
loops that stopped at four and widened them: the trims' "centre all banks", a new model's straight curves and InitCentreDegrees
(all six in memory, used or not); the trims-to-subtrim box says "every bank". dev/test_banks checks that main.cpp has no four-bank
loop left. Screen 1.11.98 unchanged.

## Six banks (Teensy B130, screen 1.11.98, 19 Oct 2026)

Malcolm: "I have an idea for allowing the transmitter to support six banks rather than only four. We could re-define the switch
which currently handles 'motor off', 'bank 4', 'motor on' ... the switch would select bank 4 only if the switch handling banks
1, 2 & 3 is in the Bank 1 position. Thus, it would convert that switch in selecting banks 4, 5, 6." And: "using six or four
banks could become an option so that you can stay on four if you really want to."

- **Six banks, a switch on Model options**, off by default: nothing changes for a model until it is turned on. On, banks 5 and 6
  start as bank 4's twins (trims, servo speeds, expo, curve types, curves), named after the four's pattern (Flight mode 5 and 6,
  Bank 5 and 6, or Profile 5 and 6) on the Bank names page, which now has six boxes; four new voices (clips 105-108, the Mac's
  Daniel as clip 104) say them. Turned off, the two are kept on the card and come back if it is turned on again.
- **The switches.** With six banks, the 'Bank 4 & Motor' switch's middle and near positions pick bank 4, 5 or 6 by the
  'Banks 1 2 3' switch (away 4, mid 5, near 6); away is bank 1, 2 or 3 as ever, and near still turns the motor off. With four
  banks, exactly as before. The buddy byte carries the bank's third bit (bit 7); a pupil on four banks takes 4 for 5 and 6.
- **Where they live.** The record has no room (3072 bytes: 2111 the checked sequence, 854 the max range and the curves' blocks,
  107 left; banks 5 and 6 need 582). So the record keeps a four-byte header after the curves' block (0x5A 0xC7 flags sum) and
  the two banks go in a block of their own: in-line in a .MOD (a backup, an exchange: a copy carries everything; MAXFILELEN is
  4096 now - a six-bank .MOD with curves is 3551 bytes), and for models.dat in /banks56/<slot>.b56, the model's name inside
  (another model's file once in the same slot is never taken) and a checksum, written only when it would differ. A firmware
  before B130 reads none of it and flies the four banks it knows; a four-bank model saves exactly the bytes B129 saved. The
  screen keeps /banks56 beside models.dat and /mod before a Teensy update, and puts it back with them.
- **The settings guard.** The file loops and the fingerprint's sequence stay at four banks (BANKS_IN_FILE: never widened);
  banks 5 and 6 fold in at the end only when the model uses them, so a four-bank setup gives the number it always gave and the
  update is compared and kept.
- Everywhere else the bank count follows the model: the centre note at power-up, the Adjust page's bank line fit (six of
  Rotorflight's zones), Save and Restore, the rates linked to banks (rates 5 and 6), copy trims to all banks. For Rotorflight to
  follow banks 5 and 6 the bank line's channel needs a height of its own in each bank and the bank selector six positions (the
  Adjust page fits the ends; the phone's Switches page offers 2 to 6 positions already).
- Memory: RAM1 free for locals 69,824 (72,096 at B129), ITCM code 284,968 (283,656); the screen 92.7 % of its slot.

| Test | What it proves |
|---|---|
| `dev/test_banks/test_banks.py` (NEW) | the file, over the real code beside B129's (git show): 120 four-bank saves byte for byte B129's in both kinds of file and read back alike by both; 60 six-bank .MODs round trip, B129's reader takes their curves and ignores the rest, a damaged block or header falls back safely; 40 models.dat six-bank models: the banks file written and named, taken only whole and sound, kept when turned off and back when on. The switches: 96 checks over both counts, three positions, with and without a bank switch, blocked. The buddy byte: 384. The fingerprint: 8 setups the same as B129's, 8 differ with six on. Then the sources, pages, help and clips. It found one bug before it shipped: the slot number divided by the unbracketed MODELSIZE |
| the earlier tests | taught the new helpers (four banks in their worlds): all pass |

## Motor off in microseconds (Teensy B129, 19 Oct 2026)

Malcolm, on the Model options page: "Inherited from version one, the value which is usually attributed to motor off of -67
is not in helpful units! My mistake, I think we should change this to microseconds, and I hope you agree." Agreed. The byte
in the model file stays what it was (0 to 180 over 500 to 2500 microseconds, never moved by the model's max range, so the
file keeps its shape and a Teensy update is not refused); the page shows and takes microseconds: -67 was 30, which is 833;
his Havok's -83 is 667. A value typed outside 500 to 2500 lands on that end (an old -67 typed by habit gives 500, the low
end, never full throttle). The label reads "Motor off, us (usually 833)": longer words were cut at the column's end
(hmi/render_host showed it). RXSETUP1.TXT says the units and the default. `dev/test_motoroff/test_motoroff.py`: the
conversions with the Teensy's rounding map, every byte round-tripped, the ends, the page as source (193 checks).

## The centre note, shorter (Teensy B127 and B128, 19 Oct 2026)

Malcolm, with the box on his screen after the update ("Bank 2: Rudder is 1599 / with the stick centred. / A curve, trim or
subtrim moves it. / Put it right before flying."): "This check is tested and working! Please remove 'A curve, trim or subtrim
moves it', the line is not needed." Gone. Then (B128): "Instead of please put it right, perhaps we should say, please put it to the centre." The box now
says the bank, the channel and its value, "with the stick centred. Please put it to the centre before flying." (The 1599
was his deliberate error, to test it.)

## Centres checked at power-up; battery pictures and a double tap on the defined screens (screen 1.11.97, Teensy B126, 19 Oct 2026)

Three requests from Malcolm on the afternoon of 19 Oct, after the Havok's three flights.

- **The centre note (B126).** "When the transmitter boots up, if it sees Rotorflight is used for this model, and if it also
  sees that the centre position of Aileron, elevator, or rudder is not where it should be, 1500, then it should warn the
  user of this as well as which flight mode is not properly centred." At power-up, and when a model is chosen, a
  Rotorflight model's outputs are worked out with every stick at its calibrated centre, bank by bank, through the stages
  of a frame (the curves, the mixes, the trims and subtrims, the routing, the reversing). A stick-fed channel that does
  not come out at 1500 is named with its bank, three at most: "Bank 4: Elevator is 1456 / with the stick centred. / A
  curve, trim or subtrim moves it. / Put it right before flying." (B127 drops the third line.) The throttle or collective stick's channels, the motor
  channel, the arming channel and the knobs are left alone. Nothing is said when all is well. The note waits for the
  front page, nothing connected, no question open and no firmware on trial (a box at power-up would stall a trial's
  confirmation), as the clock's message does. Tested by `dev/test_centre/test_centre.py`: the real CentreNote over fake
  curve, trim and subtrim stages with the real routing and reversing (22 checks), and the flow as source (9).
- **The battery picture (screen 1.11.97).** "In the box that shows receiver and transmitter voltage, please, could we have
  the little picture of a battery, as we did on the original screen." A battery beside each name, filled to its per cent,
  green on a dark face, the ink's colour on a light one or when the half is amber or red. A part 180 px wide or more keeps
  a column for it; a narrower one keeps its words. Drawn on the Mac in three box sizes and the low-battery colours before
  release (hmi/render_host).
- **A double tap (screen 1.11.97).** "A double tap on one of the boxes should allow us to redefine the contents of that
  box." Two short taps on the same box within 0.6 s, on the ground, open that box's chooser, exactly as the two-second
  hold of 1.10.2 does (which stays). A single tap, a slide, a slow pair, two boxes, or in flight: nothing. FLIGHT.TXT says
  both. hmi/test_flight: the pair, the slow pair, two boxes, a long first press, a slide, in flight, the tabs, the
  picture's room (2,662 checks).

## The log viewer no longer sticks at the end (screen 1.11.96, Teensy B125, 19 Oct 2026)

Malcolm, 19 Oct, from the field after three good flights with the Havok: "in the log file, when I scrolled to the end by
hitting the end button, I could not scroll up with my finger any more. It was stuck, so I had to go to the top and scroll
all the way down with my finger manually."

- **Why it stuck.** The viewer shows a file a window at a time: a read of 1,536 bytes from a remembered line, up to 40 lines;
  the finger scrolls within the window, and when the scroll nears an end of it the main board fetches the next or the
  previous one. Bottom walks to the end in strides of nearly a window, so the last window held whatever was left: today's log
  (86 lines) left eight. Eight lines fit the 14-line box, a box whose text fits cannot be scrolled, the screen never reports a
  movement, and the lines before were never asked for. Scrolling down to the end could do the same, more rarely.
- **The fix (B125).** The last window is widened backwards while one read still holds everything to the end of the file and
  the window has room for the lines: as full as any other window, so there is always something to scroll, and the first
  finger upwards fetches the lines before. Bottom and the end reached by scrolling both show that window. Two more: the box
  height the main board assumes before the screen has reported one is the real 336 px (it was 240, so the first Bottom of a
  session asked for a scroll 96 px past the last line), and a window of very long lines is never asked to scroll past its
  own end.
- **The screen (1.11.96)** keeps a slide text's scroll inside its text, whatever it is asked.
- **Tested** by `dev/test_logview/test_logview.py`: the viewer's own file compiled on the Mac over a fake card and a fake
  screen (page 44's box, the finger as the screen drags it), 29 files from one line to 5,200, long lines, logs shaped like a
  real day's, and the real logs of 18 and 19 Oct when the SSD is here. For each: Bottom, then a finger up to the top; Top,
  down to the end and up again; Bottom once more. Every step must move, every line shown must be the file's line, and no
  scroll sent may lie past the text. Before the fix the same test stuck on seven of the files, today's real log among them.
  6,010 checks, 0 failures.

## Old announcements replayed, and calibration made safer (screen 1.11.95, Teensy B124, 19 Oct 2026)

Malcolm, 19 Oct: "Yesterday, I discovered to my surprise that the sticks needed recalibrating on my transmitter. I did it.
Then all was well. This morning, to my great surprise, they needed recalibrating again! Again, Aileron centre was a little
off to the left, so I recalibrated as the calibration finished, the firmware crashed doing strange things and making
interesting sounds. I switched off." Later: the sounds were "many announcements one after the other, with some background
noise"; the other two V2 transmitters did neither; five or six calibrations since went without a sound.

- **The aileron was not the calibration.** The transmitter's settings file, read over WiFi through the workshop door along
  with the twelve copies the screen keeps from the updates of 16-17 Oct, held a sound calibration every time: the aileron's
  centre moved 7 counts in 3,300 (0.2 %) between 17 Oct and this morning, the checksums all good. What moved the output was
  the Havok's **Bank 4 aileron curve**: a 3-point curve whose centre point had been left at 83 degrees (and its top at 173)
  after an experiment on the curve page on the 17th - 83 degrees of the 945..2055 range is 1456. Banks 1-3 have 90. Malcolm
  found the same on the curve page himself: Input 1498, Output 1456. (The curve's points had also walked by a degree between
  the 17th and today: switching Max range to and fro converts every point to microseconds and back, and the integer degree
  rounds each way. Known, harmless.)
- **The "crash" was the screen's sound (the screen's firmware).** Neither board had stopped: the Teensy's next hello said it
  went off by its button with no hang recorded, and the screen's stored core dump is from an older build. What happened was a
  race in the audio ring. loop() wrote at the ring's head and the audio task, on the other core, read at its tail; a stop
  (every new sound stops the one before) set head = tail FROM LOOP(), and when it landed while the task was half way through
  advancing the tail for one DMA buffer, the tail ended up past the head: the task's next count of what was waiting came out
  as the whole ring less a few bytes, and it played **5.9 s of whatever the ring held - the last several announcements over
  again, with old sound between them**. Finish is a moment when two or three sounds follow within milliseconds (the bank, the
  rate), so the window was there at every calibration's end, and at every bank or rate change in flight; one day it was hit.
  Now each end is written by one core only: a stop is a note (a generation and the head of that moment) and the task moves
  its own tail at the top of its next buffer (`src/audio_ring.h`). Host test `hmi/test_audio`: the interleaving of the 19th
  step by step (the old protocol: 262,000 stale bytes; the new: none), then two threads with 400,000 stop-and-start pairs
  three times over - the old protocol replayed the past in 750,000 of 3.6 million buffers, the new in none of 810,000.
- **Calibration (B124).** (1) The top switches' orientation step swapped a pair's pins on EVERY pass of the centring step
  whenever the even pin read open, so a switch left in its MIDDLE (both contacts open) was swapped on each pass and kept
  whichever order the last pass left: a coin toss that could turn a switch's sense round - the safety's, the motor's. A pair
  is now swapped only when exactly one contact is closed, once; a switch in its middle keeps the sense it had. (2) **OK**
  beside **Finish** threw a half-made calibration away without a word: it now says "Calibration NOT saved. Next time press
  Finish first." (3) After Finish the page looks at the outputs with the sticks where the pilot has just centred them, and a
  channel whose stick reads centred but whose output does not is named: *"Saved. Aileron is 1456 at centre: its curve, trim
  or subtrim moves it."* - the hint that would have saved two mornings. Nothing more is said when they agree. (4)
  MapWithExponential no longer divides by nothing for an input whose centre is its calibrated end (one never swept). Test:
  `dev/test_calibrate` 171 behaviour checks (the pin pairs: an end swaps once, the middle never, 41 passes; the note's six
  cases) + 18 of the flow, the page and CALIB.TXT, which now describes the note and OK.
- Looked at and found sound: every writer of the settings block (no path puts an older calibration back; the screen's
  backups are copies, restored only on request); the five calibration arrays' neighbours in RAM (no writer can reach them);
  the stick pipeline's rounding (the reversal of the aileron's reading is exact); the Finish path under ASan/UBSan with
  every calibration shape; the Calibrate page's traffic at the emulator; the 1.11.93/1.11.94 film changes on other pages.

## Livelier animations, real uses, and Fix problems (screen 1.11.94, Teensy B123 unchanged, 18 Oct 2026)

Malcolm watched all 62 animations and asked for: a voice "a bit more human with some emotion" ("If she sounds bored,
that's not a good thing!"); starts that do not show the page behind for a moment ("Some of the animations begin without
first clearing the screen which looks untidy"); starts on Model setup or Transmitter setup rather than the front page every
time; "real uses people might not think of" (two macros on one trigger channel, one's WAIT as long as the other's DURATION,
run one after the other); "how to use for solving real-world flying issues"; no "That's all there is to it" at the end;
"the likely cure for tail-wag and other common set up issues"; and "a sub menu that lists common rc heli flying issues
linked to animations that can help correct that issue". Then: "Take your time with this job because it needs to be
imaginative, well executed, informative and entertaining! We have ALL DAY!!"

- **The clean start (the screen's firmware).** An animation started from its help page decoded its first picture into
  the screen's top layer, which still held the last animation's picture, and marked for the panel only the pixels that
  differed: wherever the two matched, the help page stayed in view. The first picture is now shown whole
  (`film_device.h` filmStart; a flow test reproduces the fault: 384,000 pixels wrong before, none after).
- **Fix problems.** Every help page now has a second button of the screen's own, **Fix problems**, top right (where other
  pages have Help); the list of all the animations has it bottom left, and the problems list has **Animations** there to go
  back. `/hmi/films/problems.txt` lists them ("<NAME>: <title>", as films.txt), each with its own animation: the symptom
  drawn and moving, the likely cause, the cure shown on the transmitter's own Rotorflight pages with the RAW 420's real
  numbers, and how to test it. Ten: Tail wags, Tail kicks or bounces, Wobbles or shakes, Mushy or drifts, Too twitchy or
  too slow, Bounces after a flip, Head speed sags, Servos buzz or run hot, Will not arm, Radio glitches. The help page's
  two buttons share the layer's rows with the page's title between them (`src/layer_rows.h`: a row is the page with up
  to two stretches of the layer; host-tested).
- **Every animation written again.** Friendlier, livelier words; each starts on Model setup, Transmitter setup or the
  Rotorflight menu (the front page's own keeps the front page); each page named as it appears; after the tour an
  **In practice** part with real uses and fixes, shown on the page with example values (captions starting *Tip:*);
  no closing line. Every fact checked against the help files and the pages.
- **The voice:** Emma as before, made livelier (Chatterbox, on this Mac, from a recording of her: Malcolm chose "Emma,
  number three"); every line written down again by Whisper and compared word for word, and spoken again until it matches.
- **Drawings:** the problems and some real uses are shown, not only told: the receiver's own 3D helicopter (the Goblin of
  its View channels page), rendered from above, the side and the front (`TXV1B dev/video/heli3d/make_sprites.py`, headless
  Chrome) and moved by `dev/video/illus.py`: a wagging tail, a wobble, a sagging head speed, a gap in the link, rescue
  turning it upright; title cards carry it too.

**All 72** (62 help pages + 10 problems): 143 minutes in all, 57 to 178 s each (119 s on average); 82.6 MB of pictures and
94.8 MB of sound, 177 MB to fetch (some 38 minutes at the 77 kB/s his transmitters got; the 62 of 1.11.91 were 509 MB).
Tests: every animation through the screen's own decoders (test_film 122 checks each, ima_test bit-exact), the flow test
(the clean start; Fix problems from a help page, the two lists and back), test_update, the release gate: ALL GOOD.

## Animations a quarter of the size (screen 1.11.93, Teensy B123 unchanged, 17 Oct 2026)

Malcolm, after installing the 62 animations on his second transmitter: "1 hour and 50 minutes!" The 509 MB were mostly
two things that need not travel:

- **The fades: 203 MB.** Every page change fades in over 0.8 s, and each of its eight steps was sent as a whole picture of
  75 kB: 2,745 of the films' 10,638 pictures. **Film version 4** sends the page once, whole, and bits 24-30 of its size say
  over how many frames the screen blends into it from what it shows (`film_core.h` fadeOf/fadeShare/mix565/fadeStepOf;
  `film_device.h` filmFadeMove, one pass over the screen a frame, each pixel moved its share of what is left of its way,
  the last step the page itself). The film kit's own curve (smoothstep), so a fade looks as it did. Paused half way, the
  fade waits and goes on; the slider into a fade shows the page whole. The 750 kB the page needs is taken while a film
  plays and given back after it; without it, the page is drawn at once.
- **The whole picture at each spoken line: 55 MB.** Version 3 sent one at every section for Back and Next, which went in
  1.11.90 (the slider decodes from the whole picture before it, and the film kit keeps that within about a screen's worth
  anyway). Version 4 sends only what changed.
- **The sound: 224 MB.** 16-bit samples at 22.05 kHz. Now **IMA ADPCM**, a quarter of the bytes (`<name>.ima`, a WAV of
  format 0x11, 1 kB blocks; `src/ima_adpcm.h`), decoded a block at a time into the same ring as before; a start part way
  in (Play, the slider) begins at the block holding that moment and leaves out its samples before it. Each step as
  ffmpeg's encoder reckons it, (2d + 1) x step / 8: the screen's decoding is ffmpeg's to the bit
  (`hmi/test_film/ima_test.py`, from the start and five moments in). Trellis-searched: about 29 dB signal to noise while
  the voice speaks (8-bit mu-law would give 37 dB at twice the bytes). A film's .wav still plays where there is no .ima.

**Easy tuning**, made again (TXV1B dev/video, LDRC_TARGET=screen): 852 frames, 118 pictures, 7 fades; 941 kB of pictures
(5,031 kB before) and 921 kB of sound (3,669 kB). Its pictures are those of the film before except inside the fades,
and its voice the same. It is the first in the new form, for Malcolm to hear; the other 61 follow when they are made
again (all of them: about 120 MB, some 25 minutes at the 80 kB/s his transmitters got).

**Where the time goes**: the update's log on the card now follows *fetched ... kB/s* with *where the time went (N
files): asking ..., the network ..., writing the card ..., reading it back ..., its free space ...; WiFi -NN dBm on
average, -NN at worst* - whether a slow update is the WiFi or the card. messiter.com itself gave this Mac 40 MB/s and
answers in 5 ms; the screen's TCP window is 5,760 bytes (Arduino's lwIP).

Tests: test_film (film_core: version 4's table, the fade's share frame by frame, a fade made of steps within two greens
of a straight blend; the sound by hand), decode_test and flow_test on a card with the new Easy tuning (half way through a
fade every pixel within 1 of a straight blend; paused it waits; Play ends on the page exactly; the slider into a fade
shows the page), ima_test for every .ima on the card, test_update 364; the renderer draws a fade half way.

## The time left while an update is fetched (screen 1.11.92, Teensy B123 unchanged, 17 Oct 2026)

Malcolm, waiting for the first 460 MB of animations: "Perhaps we could get the code to estimate how much longer and show
the user?" Under *Fetching 12 of 391* the panel now says *About 40 minutes left* (*Less than a minute left* at the end;
*About 1 hour 25 minutes left* over the hour, in fives). It shows from the NEXT update on: this one is fetched by the
screen that is installed now.

**How it is worked out** (`FetchClock`, lib/LdrcUpdate): every file fetched is a sample of time against size, and what
is still to come is priced at so much a file and so much a byte. The cost of a file comes from the small files (each
one's time less its size at the speed of that moment), the speed from the recent files (one counts half once 16 MB more
have come: by data, not time, so it is as steady at 40 kB/s as at 400). When the last 3 MB or so come 1.6 times faster
or slower than the speed known before, the WiFi has changed, and the speed starts again from that file. Nothing is
shown until the files fetched decide it, not the first guess (two guesses far apart must agree), and never in the first
20 s: a small update shows no time at all. The minutes follow the reckoning without its wobbles: down once 4 % below
it, up only once 15 % (and a minute and a half) above.

**Tried before it was written**, on the real list of this release's 459 files (the Teensy's firmware and help files
first, then the screen's firmware, the sounds, the animations, the pages and pictures), every file's time 20 % astray at
random: some 6 % out on average at 40, 128 and 400 kB/s; within 15 % again three or four minutes after the speed halved
or doubled. Two simpler ways were dropped on the way: one line through all the files (the cost of a file fell to
nothing once the speed changed, and the 160 small files at the end came out short), and windows by time (at 40 kB/s
they held one animation each, and the minutes jumped about). Host tests (hmi/test_update): the reckoning against
known costs; on the panel, a fetch at a steady 100 kB/s within 10 % all the way (0.7 % in fact), counting only down,
ending at *Less than a minute left*; the WiFi slowed to 40 %: *About 4 minutes left* became *About 9 minutes left*
with the first slow file, and was within 15 % three minutes later; a small update shows no time; the line goes when
the fetching ends. The update's log on the card ends the fetching with a line such as *fetched 312 files, 460.3 MB, in 52 min 10 s (147
kB/s; at the end 0.4 s a file and 151 kB/s)*, and `/update/status` (door open) gives `left_s`.

## Every help page has its own animation: sixty-two (animations only; screen 1.11.91, Teensy B123 unchanged, 17 Oct 2026)

The last twelve: Black box, Calibrate the level (RFCALIB: the question is RF_FcSetup.h's), the four First-time basics pages
(BASICS, BASICS2 gear ratio, BASICS3 ports, BASICS4 throttle calibration: Full throttle, RF_EscCal.h's question, held,
Minimum), Backup & restore, Telemetry (DATA), Reconnection times (GAPS), GPS, Pong and the log (LOG). Every one of the 62
help topics the pages' Help buttons name now has its own animation; the list holds them all, seven pages of ten, in the
order of the setups. Each animation was checked as it was made (every touch on its point, every picture against the
screen's own decoder), then looked at, every touch, on contact sheets rebuilt from the files themselves.

## Ten more Rotorflight animations (animations only; screen 1.11.91, Teensy B123 unchanged, 17 Oct 2026)

Rotorflight settings (RFSETUP), the four Travel extents pages (TRAVEL, TRAVEL2 swash, TRAVEL3 tail, TRAVEL4 the bench
measure: Hold swash, the gauge, Suggested gain, Release), Filters and its expert mode (FILTERS, FILTERS2), Adjustments
(ADJUST), Copy a bank (COPYBANK: the question is RF_CopyBank.h's, bank 2 to bank 1 as the page shows) and Battery: fifty in
all. films/common.py: rfs() gives every Rotorflight page this films' model, SAVE_SHOWN shows Save as a change does. Five
Teensy tests (test_govchoice, test_calibrate, test_filters, test_adjust, test_fcsetup) now remove their temporary
folders: 1,800 of them (785 MB) had built up from releases.

## Ten Rotorflight animations (animations only; screen 1.11.91, Teensy B123 unchanged, 17 Oct 2026)

The Rotorflight menu (RFLIGHT: a tour of every button; its help no longer borrows Easy tuning's animation, and films.txt's
RFLIGHT=EASY is gone), PIDs (PID: Roll P changed from 50 to 55 on the screen's own keypad - its value, Delete, a digit, OK -
then Save), PID + (PID_A), Rates (RATES1), Rates dynamics (RATES_A), Governor (RFGOVP), Governor global (RFGOVG), Rescue,
Rescue hold height (RESCUE2) and Servos: forty in all, four pages of the list. films/common.py: rf_route() (front page,
Model, Rotorflight, the page's button) and keypad_shots()/KEY (keybdB over a page, its keys' places from its own page).

## Ten more animations: switches, sounds, batteries, buddy, pictures, logs (animations only; screen 1.11.91, Teensy B123 unchanged, 17 Oct 2026)

Switches (SWITCHES), a switch's job (ONESWICH), Sounds and brightness (AUDIO), Batteries (LIPO), Wireless buddy (BUDDY:
Instructor turned on, which shows the switch positions and Buddy channels), Model picture (IMAGE: the screen's own chooser,
its places from lib/LdrcPics' geometry; the renderer's new "@pics pick NAME" touches a picture by name), Log files
(LOGFILES, with the model off: the list is refused while one is connected), Macros, Servo types (SERVOTYP) and checking the
model IDs (IDCHECK). Thirty in all, three pages of the list. films/common.py's tx_route() is the Transmitter setup way in.
The public copy (dev/publish_public.py) now leaves the animations out: transmitters fetch them from messiter.com.

## Ten more animations: the Model setup pages (animations only; screen 1.11.91, Teensy B123 unchanged, 17 Oct 2026)

Model options (RXSETUP1), Failsafe (ticking a channel, Save while connected), Model IDs (storing the ID: the question and
the message are Model_IDs.h's), Bank names (the Heli set), Rates (DRATES), Subtrim, Reverse, Servo speed (SLOWSERV), Inputs
(the question with the model connected) and Mixes: twenty in all, two pages of the list, grouped as the setups are.
films/common.py's model_route() declares and plays the way in (front page, Model, the page's button).

## Seven new animations, and a picture the screen drew wrongly (animations only; screen 1.11.91, Teensy B123 unchanged, 17 Oct 2026)

Malcolm: "I guess you will have to make a lot of animations, and it could take a little while!" The first batch, each on
its help page's "Animation" button and in the list: the front page (FRONT), Transmitter setup (TXSETUP), System and
binding (OPTIONS), Model setup (RXSETUP), choosing a model (MODELS), Channels (CHANNELS) and Trims (TRIMS) - ten in all
with Calibrating, Curves and Easy tuning. Most are tours: dev/video/filmkit.py's new point() moves the finger, in silence,
to each part of the page (its centre from the page's own definition) and rests there while the voice says what it is, the
words taken from that page's help. Shared pictures (the front page with and without a model) are in films/common.py.

**A fault found on the way.** JPEGDEC 1.8.4, the screen's decoder, drew one whole-screen picture of the System animation
82 % wrong (red bands, pink text) without reporting any error, and one of the Curves animation, already published, 45 %
wrong. It depends on the exact bytes: the same picture saved again decodes perfectly. The film kit now decodes every
picture with JPEGDEC on the Mac and compares it with Pillow's decode, saving again any that differ (the two faulty
pictures were), and hmi/test_film/decode_test.py checks every picture alone the same way (it fails on the published
CURVES.ldf, passes on all ten now).

## Animations: each help page plays its own; the list of them all (screen 1.11.91, Teensy B123 unchanged, 17 Oct 2026)

Malcolm: "I suggest we change the word 'films' to 'videos' or 'animations' if there is room for the longer word. At the
top of every help screen ... a video button top left. But this should bring up only the video which pertains to that
particular help menu. So there will be a different one for each help screen. ... when we pause, I think this should
change to videos (or animations) in the plural, and that button should offer all of the available help videos."

- **The word.** "Animation" and "Animations" (126 px in the buttons' font: they fit, so the longer word).
- **A help page's own.** A help page whose animation is on the card shows "Animation" at its top left, and it plays that
  one at once: the help file's name is the animation's (help EASY.TXT plays EASY.ldf), or films.txt gives another with a
  line "<HELP>=<NAME>" (RFLIGHT=EASY: the Rotorflight menu's help, which opens without a model, plays Easy tuning's). A help
  page with none of its own shows no button.
- **The list.** The paused bar's middle button is "Animations": the list of them all, ten to a page (< Previous, Next >,
  "Page 1 of 3", OK bottom right; the pages go round), opened at the page holding the one paused. Up to 96.
- **Back where it started.** An animation started from a help page goes back to that help page at its end; one chosen
  from the list goes back to the list. Exit always leaves for the help page.
- FRONT.TXT, EASY.TXT and RFLIGHT.TXT say "Animation(s)". Flow test 63 checks (a page with none: no button; RFLIGHT's
  plays EASY at once; the list's title, hint and paging on a made-up card of 25; back where it started).

## Films: Play, Films and Exit on the bar (screen 1.11.90, Teensy B123 unchanged, 17 Oct 2026)

Malcolm, of 1.11.89: "That is absolutely perfect. Well done!!! Now that we have this wonderful bar, I think we no longer
need back, or next on the bottom buttons. We do need play and we do need films, and I think we need exit too." The paused
bar's buttons are now Play, Films and Exit, in the system pages' last three slots (x 211, 408, 605): Exit, which leaves, at
the bottom right where OK is on every page. Play carries on; Films goes back to the films menu; Exit leaves the films
altogether, back to the help page they were opened from (its Films button returns). The slider does what Back and Next did,
and its gaps still show where each part starts. FRONT.TXT says so. Flow test: 46 checks (the pausing tap lands where Play
is drawn and starts nothing; the buttons' slots; a tap in the empty slot or between buttons does nothing; Exit leaves).

## Films: a slider to any moment, and a pause sign (screen 1.11.89, Teensy B123 unchanged, 17 Oct 2026)

Malcolm, after the finger fix ("The pointer is now accurate, thank you!"): "It would be also nice if, with the same time,
we had a bar with a slider so we could slide backwards or forwards a particular distance as we might with a video" and "I
am wondering how to inform the user that a press on the video will bring this option to the bottom of the screen."

**The slider.** The paused film's bar is taller. Above Back, Play, Next and Films: the time where the film stands, a
slider along the whole film with a small gap where each part starts (where Back and Next go), and the film's length. A
finger on the slider moves the knob and the time at once; the picture follows as fast as the screen decodes it, a little
each pass so the finger is never kept waiting, and the film stays paused there when the finger lifts. Play goes on from
that moment, the voice too. A tap on the bar between its buttons now does nothing (it used to carry on). While paused,
any picture that falls under the bar goes into what the bar keeps, so the bar stays whole and the picture is right when it goes.

**Telling the viewer.** Every film for the transmitter shows a small pause sign in its bottom right corner, and the films
menu says "While a film plays, tap it to pause." (it said "Tap anywhere to stop", out of date since 1.11.88).

**Quicker jumps.** The films hold a whole-screen picture at every page change, and wherever the changes since the last
one add up to a screen, so a jump (the slider, Back, Next) decodes at most about two screens' worth (191 kB at worst, was
597 kB). Each film grew by about 0.1 to 0.25 MB.

Tests: film_core.h's seekStep, seekFrame, seekX and clockText (test_film, 84 checks); the flow test (46 checks: the slider
forward and back with the finger wandering off the track, the bar kept, a tap between buttons, and the picture after a
slide identical to a straight play to that moment); decode_test on all three films. The Mac renderer now draws films
(hmi/render_host/film.h: @film menu, @film NAME SECONDS [drag TO]) with the screen's own code and fonts, so the bar was
looked at as the screen will draw it. FRONT.TXT and EASY.TXT mention the slider.

## Films redrawn: the finger exactly on the button (the films only; Teensy B123 and screen 1.11.88 unchanged, 17 Oct 2026)

Malcolm, with four photos of the films on his transmitter: "The pointer is still not accurate. It's usually rather too
high." The fault was in the film kit (dev/video/filmkit.py), not the screen. A picture of the film's own size counted as a
ready-made title card, and on the transmitter (800 x 480) every page is that size: the pages went in whole, while the finger
was placed for the page at 90 %, as the kit lays a page out with the words below it. So the finger was a tenth too high and
a tenth towards the middle, up to 48 pixels at the foot of the screen. The MP4 versions were right (their pages are scaled
up), which is why the earlier check on the page drawings passed. Now only what card() makes is a card; the transmitter's
films show each page at 90 %, with the words in their own band below it, so the words never cover a button. And every film
checks itself as it is made: at every press and slider stop the page around the finger must be the page at the finger's
scale, and the red dot within a pixel of its point, in the pictures as drawn and again in the .ldf read back as the screen
reads it. The old fault fails that check at its first touch. Also, while sliding, the knob now follows the finger (the
next value from half way), as the real slider does, instead of jumping ahead as the finger set off.

## Films: pause, Back and Next; the finger exact; no screen timeout (Teensy B123, screen 1.11.88, 17 Oct 2026)

Malcolm, of 1.11.87: "I wonder if it might be possible to include a pause button, the ability to go back a bit and replay
a section ... make the pointer very accurate because if it presses in the wrong place, it's a bit misleading. Also, the
screen timeout should be disabled while we play these videos because it went black in the middle of one!"

**Pause.** A tap pauses a film: the sound stops and a bar along its foot offers Back, Play, Next and Films (the tap that
pauses presses nothing). Back plays the part again - a part is one spoken step - or, within a part's first two seconds,
goes to the part before. Next skips to the next part (from the last, the menu). Play, or a tap anywhere else, carries on
from the same moment, the sound too (the WAV is opened at that point). Films returns to the menu.

**The finger.** Every tap in the films now comes from the page's own description (sd/hmi/pages/N.json): the exact centre
of the button, or of the slider's knob at its value. A red dot marks the very point touched. Much of the "inaccurate"
pointer was the player: when late it skipped pictures, and a skipped picture of the finger left part of an old finger
behind. Now every picture is decoded in turn; a late film catches up instead.

**No timeout.** While a film plays, is paused, or the films menu is up, the screen sends LDRCAWAKE to the Teensy every 15
seconds, and B123 restarts its screen timeout on it.

**Film format 3.** Each picture's size carries a flag for a whole-screen (key) picture, and the starting frames of the
parts follow the table. A jump decodes the key picture at or before its target, then every picture up to it. The films
are made (dev/video/filmkit.py) with a key at the start of every part, and every picture is checked at build time by the
screen's own decoder, JPEGDEC 1.8.4, which refuses a few pictures (content-dependent); those are encoded again until
accepted. The screen and its films go together: 1.11.87 refuses the new films (it shows the menu again). Host tests on the
Mac: hmi/test_film (80 checks: the format, the parts, the jumps), decode_test.py (every picture and every jump of the three
films against Pillow) and flow_test.py (36 checks, film_device.h itself: pause, Back, Next, Play with the sound's place,
Films, the 15-second message, no picture skipped when 10 seconds late, a film to its end). FRONT.TXT and EASY.TXT
describe the controls.

## The films menu, and three films (screen 1.11.87, Teensy B122 unchanged, 17 Oct 2026)

Malcolm: "Presumably we could store several of these files and select between them with a small menu? If that is the
case, then I suggest let's do it now!" Every help page now has "Films" at its top left (while the safety is on, or the
motor off where no safety switch is set up). It opens the films menu: a button for each film, OK back to the help page.
A film plays with its sound; a tap stops it and returns to the menu, as does its end. Three films so far: Calibrating
the sticks, Curves of 3 to 9 points, and Rotorflight: Easy tuning. And, from Malcolm: "do the video animations and the
audio non-simultaneously" - every film now speaks only over a still picture, and the finger moves and the page changes
only in silence. The films are smaller and smoother too: each picture holds only the rectangle that changed, so a film
is about 4 MB plus its sound, and a moving finger is a small picture the screen decodes quickly. The films are made by
dev/video/filmkit.py from short scripts (dev/video/films/*.py); their list and titles are /hmi/films/films.txt on the
screen's card. FRONT.TXT, EASY.TXT and RFLIGHT.TXT say where the films are.

## The Rotorflight menu's help offers Easy tuning's film (screen 1.11.86, Teensy B122 unchanged, 17 Oct 2026)

Malcolm, after 1.11.85: "I updated, but I cannot find this film button". Easy tuning will not open without the model
connected, so its help page - where the Film button was - could not be reached with the helicopter off. Now a list on
the screen's card (/hmi/films/films.txt) says which help pages offer which film, and the Rotorflight menu's help, which
opens without a model, offers Easy tuning's film. RFLIGHT.TXT says so.

## Films on the help pages: Easy tuning, on the transmitter (screen 1.11.85, Teensy B122 unchanged, 17 Oct 2026)

Malcolm, of the instructional film made for him (dev/video): "I think the timing is now perfect! Can we run this animation
on the screen of our transmitter?" Yes. A help page whose subject has a film on the screen's card shows a "Film" button
at its top left; it plays full screen with its sound, and a tap anywhere stops it. The first is Easy tuning's (its help,
EASY.TXT, says so). Films play while the motor is safe - the safety on, or the motor off where no safety switch is
defined - and stop the moment that changes; a model merely connected is allowed, since Easy tuning needs the helicopter
on. The film (/hmi/films/EASY.ldf, 11 MB, and EASY.wav) is made by dev/video with LDRC_TARGET=screen: the screen's own
pages at 800 x 480, 10 frames a second, only 145 distinct pictures in 74 seconds. The screen decodes them with JPEGDEC,
copying only the pixels that changed; a still moment costs nothing. Kept under /hmi because the screen updater already
in every transmitter refuses other folders (a /films of its own would have failed the update). Host tests on the Mac:
the film format and timing (hmi/test_film), and the screen's own decoder and drawing over the whole film (every picture
right, drawing only the changes always equal to a full decode, colours within one step of the screen's colour depth).
The decode speed on the real screen shows on /status ("film") after a film has played.

## A smooth curve drawn through every one of its points (Teensy B122, screen 1.11.84 unchanged, 17 Oct 2026)

Malcolm, of B121: "the curve between the points seems to be drawn more approximately, sometimes going close to the point
but missing it by a small amount." The drawing, not the maths: a Smooth curve was drawn as chords with a vertex every 12
pixels from the left edge, so most points fell between two vertices and the chord cut just inside them - the sharper the
kink (and remembered heights beside edited ones can make kinks), the more it showed. Now each span between two points is
sampled on its own, with a vertex every 12 pixels or fewer and the points themselves as vertices, so the drawn curve
passes through every point exactly. Straight and Exponential drew through their points already. The marker test checks
every point is a vertex for 3, 5, 7 and 9 points over eight curve shapes (the old sampling fails it), and that nothing
else in the drawing changed.

## Every curve point keeps its height (Teensy B121, screen 1.11.84 unchanged, 17 Oct 2026)

Malcolm: "if you set a curve with several points, then you change to another number of points, and then you change back
to the former number of points. It's lost their values, so you have to do them all over again. I wonder if it might be
possible to store them?" Now every point keeps its height. A curve of any count has its points at 13 possible stick
positions - the eighths (the ends, the quarters and the centre among them) and the sixths of seven points - and a store
per bank and channel holds the height each has been given (never set: nothing). The count's own points are a view of it:
an edit goes into the store, and a change of count takes the stored heights, placing on the curve as it is only those
never set. So 9 points to 5 and back brings the nine back exactly; 9 to 7 to 3 to 9 likewise; an edit made at 7 is there
when 7 comes round again; a change of max range converts the remembered heights too; Copy to all banks copies them. The
file keeps the store (0x5A 0xC6 after the max range's bytes, 851 bytes, checksummed; B118's block is still read, its
points becoming the store); the five of old stay a sampling of the active curve for any older firmware, and the
fingerprint folds in the active points only. Help CURVES.TXT. Test dev/test_curve_points: the scenarios above over random
curves and banks, the file round trip, a corrupted block, B118's block, back to five with heights remembered.

## The curve page's numbers lined up with the words (screen 1.11.84, Teensy B120 unchanged, 17 Oct 2026)

Malcolm: "the input and output numbers and the exponential number could be lined up with the words straight smooth
exponential and copy to all banks because this would look tidier". Input, Output and the Expo number now begin where
those words begin (x 520) and read left to right like them; the Points radios start at the same edge. Nothing else moved.

## A smooth curve no longer breaks up as the stick moves (Teensy B120, screen 1.11.83 unchanged, 17 Oct 2026)

Malcolm: "if you move the stick side to side quite a few times, the line gets broken up because it's not repaired." Only
a Smooth curve did it. Its flying maths (CatmullSplineInterpolation, 40 times a second for every smooth channel) filled
the same xPoints/yPoints arrays the curve page uses for the dots' places on the glass - a sharing that never mattered
while every move of the marker redrew the whole curve (before B117), but since then the marker's repair took the
segments through its column from those arrays, now holding stick readings and microseconds: the wrong segments were
redrawn, so the column it had painted black stayed black, and after many sweeps the curve was a row of gaps. Now the
smooth maths has arrays of its own, and the marker mover takes the dots' places afresh before every repair. The marker
test clobbers the arrays between moves as the maths did and still finds every pixel right (it finds 1.9 million wrong
without the fix); a source check keeps the maths out of the page's arrays.

## The curve page's upright reference line at the centre (Teensy B119, screen 1.11.83 unchanged, 17 Oct 2026)

Malcolm, of B118 ("Looks good!!!"): "the vertical red centre line should of course be in the centre, and it is where there
are five points, but ... it always goes to the third point!" DisplayCurve drew it at xPoints[2] - the centre of five - and
the marker's repair looked for it there too. Both now use the box's centre (BOXLEFT + 180), whatever the count. The
marker test checks the line stands at the centre, once, for every count and shape (and fails with the old line).

## A curve of 3, 5, 7 or 9 points (Teensy B118, screen 1.11.83, 17 Oct 2026)

Malcolm: "If I select straight instead of exponential, I get five definable points because that's what I wrote in 2020. I
always knew there should have been seven or even nine ... Might it be possible for us now to allow the user to choose 3
points, 5 points, 7 points, or 9 points?" Yes. A channel's curve now has CurvePointCount points - 3, 5, 7 or 9, the same
in every bank, five as ever - at equal stick positions between the calibrated ends and centre (CurveX: with 9 the old
quarter points stay where they were, so a 5-point curve made 9 keeps its five). Straight joins them, Smooth runs the
spline through them; Exponential uses the ends and the centre whatever the count. The curve page has a "Points: 3 5 7 9"
row of radios where the Expo controls sit (each shows for its shapes). Choosing a count puts the new points ON the curve
as it is, bank by bank, so nothing moves - the ends and the centre copied, never re-rounded - and saves the model. The
numbers along the top: n1-n5 for 3 and 5 points, four more boxes (k2 k3 k5 k6) for 7, nine smaller ones (m1-m9) for 9; a
touch on the graph moves the nearest point shown. Mixes, macros, trims and the adjustments page carry over (they use the
curve's ends and the microsecond maths). The file keeps the five of old - the ends, the quarters and the centre, as a
sampling of the curve, so a firmware before B118 reads a sensible curve - and, after the record's checksum behind the max
range's bytes, the count of every channel and every bank's points with a checksum (595 bytes; written only when a channel
has other than five points, or once it is there; taken only whole and sound). The fingerprint folds in the five of old as
ever and the other counts only when in use, so an update is compared as before. Host tests: dev/test_curve_points (the
flying maths with five points byte for byte the old code's - 546,400 outputs over random curves, rates, both ranges and
every stick reading; 3, 7 and 9 points through their points; the count change; the file; the page's boxes and radios),
dev/test_curve_marker (the drawing with five points byte for byte as before; 19,588 marker moves pixel-exact over 3, 5, 7
and 9 points). Help CURVES.TXT.

## The marker in one piece: a copy to the panel waits for the scan (screen 1.11.82, Teensy B117 unchanged, 17 Oct 2026)

Malcolm, of B117: "That's a HUGE amount better!!!! ... while moving the line breaks into two with one part ahead of the
other. I guess it's possible that a vertical retrace might be the cause." It was. The screen draws everything on a canvas
and copies each changed rectangle to the panel's framebuffer, and that copy ran at any moment - while the panel's scan
(43 ms a frame, 85 us a line) was reading the same rows. One frame then showed the rows above the beam with the marker at
its new place and the rows below at its old one. Now presentDirty holds each rectangle until the beam is clear of it: it
has passed the rows (a copy made top-down then stays ahead of the next frame's scan), or will not reach them before the
copy is done - a frame's wait at most (13 ms on average for the marker), and after 60 ms it goes anyway. Where the beam is
comes from the panel's frame-end interrupt (the quiet-time hook of 1.11.67) and the frame's measured length; the copy's
cost is measured as it goes. Rows with no window worth waiting for (the whole screen, a tall list to the bottom edge) and a
finger's own feedback are copied at once, as before. Host test hmi/test_quiet (ESP32-board2): the beam's row within a line
of a simulated panel; 6,000 copies allowed by the rule never seen part-way, copies made at any moment seen part-way most
of the time (the fault); the marker's wait 33 ms at worst.

## The curve page's stick marker moves smoothly (Teensy B117, screen 1.11.81 unchanged, 17 Oct 2026)

Malcolm (photo of the Havok's aileron curve, Bank 4): "the refresh rate is low so as I move the stick the line moves in
occasional jumps. It's not critical but it would be nice if it were smoother." Every move of the marker was a full
redraw - the box filled black, the border, the reference lines, the curve's 26 to 30 segments, the dots and the rings:
about 1.3 kB of commands and a flash of black - and only when the stick had moved 4 pixels, in steps of 3.6 (the
position went through 2 % steps). Now GraphMarkerMove paints the column the marker covered black, puts back what lay in
it (the reference lines' pixels, the curve's segments through that column - the very line commands DisplayCurve sends,
so the pixels are the same - and any dot or ring those segments pass through) and draws the marker at its new place:
at most 13 short commands, 325 bytes, in one write, for every 2 pixels of movement, with the marker's column worked out
by the microsecond. The curve's segments are worked out in one place (CurveSegments) for the full draw and the mover
alike. Host test dev/test_curve_marker: the new DisplayCurve sends byte for byte what the old one sent (440 curves,
the old function compiled beside it from git), and 9,960 marker moves over every kind of curve leave a software screen
pixel for pixel as a fresh full draw with the marker there would (the edges, the reference lines, through the dots,
single pixels and jumps); a missing reference pixel, missing dots or a skipped segment each fail it.

## models.dat filled to its full size: every model slot reachable (Teensy B116, screen 1.11.81 unchanged, 17 Oct 2026)

Malcolm ("Yes to both please"): the finding of the 17th made good, and it turned out bigger than Reset transmitter. The
card library refuses a seek beyond a file's end and leaves the position where it was - the end, after a FILE_WRITE
open - so a model saved into a slot beyond the end of models.dat was appended there, record after record, never in its
slot, and read back as empty. The example card's models.dat is 186,407 bytes: 60 slots fit, so on every card made from
it a model saved in slot 62 or above was lost on re-reading; and Reset transmitter on a card with no models.dat left
slots 89 to 91 the same way (its four passes grow the file enough for the rest). Now OpenModelsFile fills models.dat
with zeros to the end of its last slot (280,064 bytes) the first time it finds it short - once, a fraction of a second
- and every slot is reachable. A zero slot is an empty model (ModelDefined 0). Not for a .MOD, nor once the link has
changed the pilot's files. Host test dev/test_models_file over a fake card that behaves as SdFat does: the two faults
reproduced (3 slots lost from 89; slot 70 lost on the example card), then every slot right after the fill, the old bytes
kept, a full-size file untouched, the link's guard. Companion fix the same morning: receiver 0.9.898 sends SBUS on the
standard scale (992 = 1500 us; the same microseconds as CRSF) - it had spread 500..2500 over 0..2047 since V1.

## The curve page's switches: Smooth or Exponential after Straight (Teensy B115, screen 1.11.81, 17 Oct 2026)

Malcolm: "after selecting Straight, I cannot afterwards select Smooth or Exponential. If I do it just reverts to Straight."
Two faults, one on each board. The screen flipped a switch at the LIFT of the finger, after its press event had run: page
21's switches clear the other two in their press event ("if(Smooth.val==1) { Lines.val=0 Exp.val=0 }"), which saw the old
value - so Straight stayed on beside the one tapped. The main board then read the three and let the last one asked (Lines)
win whenever two were on; from Smooth, Exponential lost the same way (Smooth is asked after Exp). Screen 1.11.81: a switch,
dual-state button, checkbox or radio changes as the finger lands, then the press event runs - as a Nextion's does (the
pages were written for one; the front page's bank buttons expected the same). B115: the tapped switch is the one now on
that is not the type already chosen, so an older screen's two-on state reads right too; and a read that failed (65535) no
longer counts as on, nor moves the expo. Host test dev/test_curve_type: every transition on either screen, the failed
reads, the expo's arithmetic; the screen's order and page 21's events as source (both old versions fail it).

## The max range's byte right after the record's checksum; the stick calibration checked (Teensy B114, screen 1.11.80 unchanged, 17 Oct 2026)

Malcolm, going to bed: "Tomorrow I will test stick recalibration so during the night you might like to check we have not
inadvertently screwed it up!" Checked: nothing of yesterday touched Calibrate.h, the Calibrate page or its help (git); the
flow in main.cpp is as it was (start = the defaults + ReduceLimits, nothing saved; Next; Finish = the calibration saved and
the model read back; OK part way = the card's values back); a calibration runs on the wide range (SetDefaultValues
resets B113's byte with the other defaults, so ReduceLimits's 0 / 180 reach the bars' ends) and the model's own range comes
back with the model. New host test dev/test_calibrate: Calibrate.h's own functions over a fake ADC (152 checks: the ends
are the furthest readings, the centres and quarter points follow, the switch inputs 500 / 1500 / 2500, the bars 0 / 50 / 100
on either range, B110's Input then reads 1000 / 1500 / 2000 at the calibrated ends and centre) and the flow as source.
What the check found instead: B113 put the max range's byte at a fixed place near the end of a model's record (offset 3064),
and the card library refuses a seek beyond a file's end (SdFat FatFile::seekSet) - so in a .MOD backup, or models.dat's
last record, the byte could never land there (it landed where the seek left the position: right after the checksum, which
happened to read back). B114 puts it right after the record's checksum by design - an append at most, never a seek beyond
the end - and still reads B113's place as a fallback (a model set narrow under B113 stays narrow; a .MOD too short for it is
not looked at). No change in flight. dev/test_channel_us 3159 + 1156 checks (6 more mistakes put in on purpose, all
caught); its fake card now behaves as SdFat does (a seek beyond the end fails) and counts such writes: none allowed.
Noticed, not changed: the same library rule means "Reset transmitter" on a card with NO models.dat writes the records one
after another rather than at their slots (the comment "writes default four times!" and the example MODELS.DAT's size, 90
records of 2071 bytes end to end, both fit this); each pass of the four moves more slots to their places, but the last few
(about 87-90) would still read "File error?" until saved again. Cards are prepared from the example folder, so it has not
bitten; the fix would be to size the file first. For Malcolm to decide.

## Max range: 500 to 2500, or 945 to 2055 (Teensy B113, screen 1.11.80 unchanged, 17 Oct 2026)

Malcolm, of B111/B112: "I think here we have confused 'stick ends' with 'max range'. We need to control MAX RANGE, but
this doesn't necessarily mean stick ends because the curve might not go to the top and bottom of the available range."
So the stick ends are gone and each model has a MAX RANGE, chosen on the Channels page ("Max range:", two radio buttons):
500 to 2500 (as ever, and every model's until changed) or 945 to 2055 (just past the 1000 to 2000 Rotorflight reads on
CRSF). The range is what a curve's 0 to 180 degrees span - the curve page's bottom to top, its numbers, the mixes'
limits, a macro's place - and every channel is kept inside it (the trims' clamp); the bars span it too. The curves are not
stretched: a change keeps every point's microseconds where the new range has them, and a point outside it goes to its
edge, so nothing moves but what the new range cannot hold (a new model's 833/2167 ends become 945/2055). Never with the
motor live; asked first; saved in the model's own extension (two marker bytes and the range at offset 3064 of its record,
after the checksummed sequence: a model never changed reads and writes as before, a .MOD only grows when narrow). The
motor's safe value (MotorChannelZero) stays on 500 to 2500: it never moves with the range. A macro's trigger now fires at
the top of the range (2055 when narrow; it waited for 2499). The control fingerprint folds the range in only when narrow,
so an update is compared as before. Found while testing: the Teensy's map() rounds, so B112's "2055" was really 2056 -
the tests now use the core's own map(). Help CHANNELS.TXT "MAX RANGE", CURVES.TXT. dev/test_channel_us 3152 + 1154 checks
(19 mistakes put in on purpose, all caught), including the real curve maths and the trims' clamp in both ranges.

## Stick ends: 944 to 2055, or 500 to 2500 (Teensy B112, screen 1.11.80 unchanged, 16 Oct 2026)

Malcolm, of B111's switch (off put the ends back to 833 and 2166): "The current max range is 500-2500 and I think this
should be one of the two selectable ranges." So the switch became "Stick ends:" with two choices, radio buttons as on the
Batteries page: 944 to 2055 (code 219) and 500 to 2500 (code 220, the widest: 0 and 180 degrees). A touch asks first
(the widest with a warning: Rotorflight on CRSF reads only 1000 to 2000, so it gets there at about half stick), then
changes the curves of every channel a stick drives in all four banks, each keeping its shape, and saves. The choice shown
is worked out from the curves: neither, when they end elsewhere (new models' 833 and 2166, or a pilot's own). Touching the
one already chosen does nothing. Still nothing automatic. Help CHANNELS.TXT "STICK ENDS"; dev/test_channel_us 240 + 1143
checks (12 mistakes put in on purpose, all caught; the button table is now checked to have exactly LASTFUNCTION1 entries).

## Stick ends at 944 and 2055: a switch on the Channels page (Teensy B111, screen 1.11.80 unchanged, 16 Oct 2026)

After B110 showed the Havok's aileron ending at about 833 and 2166 (new models' ends: Rotorflight on CRSF reads nothing
past 1000 and 2000, so the end of the stick did nothing), Malcolm: "I originally made the range huge in case it were ever
needed" - asked whether to limit it to 1000-2000 - then: "the imperfect sticks don't always achieve quite 100% at full
deflection ... so we need a bit more!" (measured more carefully: 1025 - 1977 with ends of 1000 and 2000, about 5 % short
each way), and: "switching to your restricted range ought to be a user option please rather than permanent or
automatic". So: a switch at the bottom left of the Channels page, "Stick ends at 944 and 2055". On: the ends of every
channel a stick drives (its input one of the four stick axes), in all four banks, go to 944 and 2055 (40 and 140
degrees) - a stick 5 % short then still passes 1000 and 2000. Off: back to 833 and 2166, as new models have. Each half
of a curve is stretched or shrunk about its centre point, so it keeps its shape, its centre and its direction (a centre
at or past the new ends, or a flat half, is left alone). It asks first, either way, then saves the model and says what
it did; the switch shows whether every stick channel ends there now (nothing new is stored in the model). Nothing is
automatic: new models keep 833 and 2166. Help CHANNELS.TXT "STICK ENDS". dev/test_channel_us 219 + 1078 checks (11
mistakes put in on purpose, all caught). Not done (needs Malcolm's choice): the receiver's SBUS scale (an FC on SBUS sees
1500 as about 1519, and 1000-2000 as about 1199-1839; putting it right would make SBUS models move about 1.5 times more).

## The curve page in microseconds: Input, Output and the points (Teensy B110, screen 1.11.80 unchanged, 16 Oct 2026)

Malcolm, after B109 ("It looks very right!"), of the curve page: "we see on the right stick input and servo output and then
numbers which are a percentage - not a very useful number. I think probably it should say more simply input and output,
and probably the numbers should be microseconds." Now "Input" and "Output" (page 21's words), and microseconds: Output is
what the channel sends (as on the Channels page); Input is the stick (or switch, or knob) on the usual scale - its
calibrated low end 1000, centre 1500, high end 2000 - each half by its own calibration, as the curve itself takes it (the
old percentage, and the line across the graph, used the high half's for both); the points along the top are microseconds
too (500 to 2500). Steadied and sent as the Channels page's numbers are (one rule now, UsSteadyChange). Help CURVES.TXT
"THE NUMBERS", with: for Rotorflight on CRSF, ends at 1000 and 2000 use the whole stick. dev/test_channel_us 88 + 1037
checks (9 more mistakes put in on purpose, all caught; B109's 6 again, on the shared rule).

## Each channel's microseconds on the Channels page; its right-hand buttons as they were (Teensy B109, screen 1.11.80, 16 Oct 2026)

Malcolm, of the Channels page: "I forgot to include the numeric indication of how many microseconds that channel is
at. Can you think of a good way to include this by making a small change to the screen?" Beside each bar, by its own
button, the channel's microseconds as the transmitter sends them (us1-us16: odd channels between the left buttons and
the bars, even ones between the bars and the right buttons; the buttons' font, the theme's colours). The bars gave up
the room (364 -> 248 px), their middle line where it was. Sent straight onto the wire, whole commands only and never more
than it holds (as the curves' dots), what has no room yet in a later pass, starting where the last stopped; a change of
3 us or more shows at once, a smaller one once it has stood half a second, so a stick's noise does not flicker the last
digit. And: "the right-hand column of buttons has been centre aligned, but it should be left aligned" - the screen took
a button's alignment 0 (left) as "none given" and centred it; only those eight buttons say 0 (screen 1.11.80). Help
CHANNELS.TXT "THE NUMBERS" (with what Rotorflight sees on CRSF: 1000-2000 as 989-2012, nothing beyond); the model name's
place in its step 1 put right (top left, not the bottom). dev/test_channel_us 70 + 1017 checks (9 mistakes put in on
purpose, all caught - one found a real fault first: a "half a second" that could wrap and show every flicker at once).

## A dot on each rates curve, where the stick is (Teensy B108, screen 1.11.79 unchanged, 16 Oct 2026)

Malcolm, of B107's curves: "Looks very very good !" - and, offered a dot on each curve that moves with the sticks: "Yes
please!!" Each curve now carries a dot (a dark ring, its curve's colour inside) where Rotorflight has that stick at this
moment: from what the transmitter sends on the axis' channel, read as Rotorflight reads it (fc/rc.c: centre, deadband,
deflection). As the page opens the flight controller is asked its channel map (MSP_RX_MAP) and its centre, deflection
and deadbands (MSP_RC_CONFIG); until it answers, or with no model, Rotorflight's defaults (AETRC: roll 1, pitch 2,
yaw 4, collective 5; 1500 / 510 / 5). A dot that moves is rubbed out - its little square refilled, the grid, the axes,
the curve pieces and any other dot through it drawn again - and drawn where it now is: only when a stick has moved
(2 px or more), and never more than the wire to the screen holds, as the curves are. Help RATES1.TXT "THE DOTS";
dev/test_rates 102 checks (10 mistakes put in on purpose, all caught).

## The rates curves on the transmitter (Teensy B107, screen 1.11.79, receivers 0.9.897, 16 Oct 2026)

Malcolm, with a photo of the phone's Rates curves: "I wonder if it might be possible to have these curves on the
transmitter!?" **Rates (Rotorflight) > Curves ...** (the bottom row's free slot) opens page 83 (RatesCurveView): the
rate's four curves from the numbers on the page, typed but not yet saved too - the legend down the left in the page's
pale axis shades ("Roll 250 deg/s" ... "Collective 12.5 deg", each at full stick), the type under it, the plot to the
right: across the stick, up the turn rate; roll, pitch and yaw on one scale, the collective on its own (as on the phone);
a curve lying on another dashed so both show; **OK** back to the numbers.

- **Rotorflight's own formulas** (fc/rc_rates.c, 4.6) for all seven types, not a sketch: RF_Rates.h RfRatesCurve,
  checked against a port of rc_rates.c at 4000 random settings (dev/test_rates). The phone's curves were a sketch (its
  ROTORFLIGHT curve ignored Shape): **receivers/apps 0.9.897** draw them with the same formulas, and its read-only
  **Max Vel** is now the true full-stick speed (the Havok's ACTUAL Centre 500 / Max Rate 120 flew 500 and said 120).
- **Never in the way of the radio:** drawn a few lines per pass, only what the wire to the screen holds (64 bytes),
  straight onto the wire - no waiting, and no touch thrown away (SendCommand would have read them). Drawn again whenever
  the page comes back (its postinitialize prints "ldrcrcv": opened, after Help, after the screen saver).
- Help RATES1.TXT "CURVES"; dev/test_rates 79 checks (7 mistakes put in on purpose, all caught).

## The rates type, chosen on the transmitter (Teensy B106, screen 1.11.78, receivers 0.9.896, 16 Oct 2026)

Malcolm, with a photo of the Havok's Rates page: "On the transmitter, we can see the rates type, but we cannot edit it.
Please can we add that in?" - and "I changed it to actual using the iPhone, but I didn't change the numbers". So the Havok's
Rate 1 was ACTUAL holding Rotorflight's own numbers (Rate 250 / Shape 12 / Expo 40), which ACTUAL reads as Centre 500 /
Max rate 120: a straight 500 deg/s, and the collective's 12.5 deg as 25.

- **Rates (Rotorflight):** the type is a white box. Touch it: a wheel of Rotorflight's seven types (page 82,
  RatesTypeView). **OK** puts the bank's rates to that type's starting values, as Rotorflight's own Configurator does -
  about 240 deg/s roll and pitch, 400 yaw and 12.5 deg collective at full stick (ACTUAL: Centre 180, Max rate 240, yaw
  400, collective 12.5 / 12.5). **Cancel** changes nothing; nothing is sent before **Save**. ROTORFLIGHT only on 2.3.
  The Configurator's QUICKRATES collective (26 deg in the firmware's formula) is 12.5 here, like the rest.
- **Never saved:** a type Rotorflight does not have (7 and up; 6 on a 2.2) - refused by Save, kept or live, and by the
  receiver (0.9.896 keeps the flight controller's own). A local save now keeps the page's type (NONE stays NONE; it was
  made ACTUAL with zero rates).
- **The phone's Rates page** does the same, after a question (it kept the numbers before - the Havok's trap).
- Help RATES1.TXT "RATES TYPE"; dev/test_rates (8 mistakes put in on purpose, all caught); the receiver's
  dev/ratestype_test.js checks the phone page, the two tables alike and Rotorflight's formulas.
- **Receivers 0.9.896** also: the "hello wave" is gone (Malcolm: "we no longer need the wave option"), and Receiver
  settings has **Cells** (Auto, 1S-4S, 6S-12S even) at the top of its Receiver battery card.

## Easy tuning: the numbers above the sliders (screen 1.11.77, Teensy B105 unchanged, 16 Oct 2026)

Malcolm, with his finger on a slider: "Truly excellent!!!! When I move a slider, my finger hides the data I wanted to see
... if most of the screen options were to move down the screen, we could show this new data above so that my finger won't
hide it." The box of numbers now sits at the top of the card, above every slider, and the rows moved down under it (4 px
shorter, at the sliders' own height, so each slider is as big to touch as before). The line that says a slider is at the
end of its travel, and the page's other notes, show in the same place when no finger is down. Help EASY.TXT: "above".

## Easy tuning: the numbers while you slide; the spool-up switch at the bottom (Teensy B105, screen 1.11.76, 16 Oct 2026)

Malcolm, of B104's page: "Very very good !!!!! I love it! ... please move it to the bottom of the options and change the
colour because it looks rather like a divider. If possible please add a temporary display of affected pid etc values in
the space below so that as we slide a slider we can see them change. This should appear when finger lands, update as it
slides, vanish on finger lift." **While a finger is on a slider**, a box under the sliders (in that row's shade) shows the
numbers it moves, as their own pages name them: what the model has now -> what 'Save' would write (one number where Save
leaves it) - Start: the Governor's spool-up, handover and startup; Agility: Max rate and Centre (Rate on Rotorflight's own
rates type) of roll, pitch and yaw; Stick feel: their Expo; Cyclic: P, I, D, F of roll and pitch; Tail: those of yaw. It
appears as the finger lands, follows it, and goes as it lifts - the screen shows and hides the box itself, so a message
lost on the way can never leave it up. Each slider's message now carries its place (the code word's top byte:
ButtonWasPressed's ScreenEventArg), so the numbers keep up without a 55 ms "get" each step; 'Save' still asks every slider
and the switch first, so what shows is what is saved. A slider let go at the end of its travel says so in the line under
the sliders. **Also switch on PID spool-up in every bank (recommended)** is now the last row, in white words like the
sliders' ends (no pale bar). The help explains PID spool-up: the governor raises the head speed itself, at a steady rate,
from the handover point to the bank's head speed, instead of the throttle rising until the head is almost at speed.
Memory unchanged (RAM1 free 76,352). Host tests: test_easy 24,839 checks (the box for every slider and rates type, the
place in the word and the old "get", main.cpp's own sums, and page 81's scripts worked out as the screen does).

## Easy tuning: the phone's sliders on the transmitter (Teensy B104, screen 1.11.75, receivers 0.9.894, 16 Oct 2026)

Malcolm, of what the phone has and the transmitter lacks: "The one of these that strikes me as most useful at the field is
the sliders for adjusting settings ... Let's implement it!" **Rotorflight > Easy tuning ...** (first on the menu) is the
phone app's page, in its words: **Start** (Very gentle .. Very fierce: the governor's spool-up time, startup time and
handover throttle together) with **Also switch on PID spool-up in every bank (recommended)**, **Agility** (Docile ..
Acrobatic: the full-stick rate of roll, pitch and yaw) and **Stick feel** (Soft centre .. Direct: the expo), **Cyclic** and
**Tail** (Softer .. Sharper: P, I, D, F times 0.7 to 1.3). The line under the sliders gives the numbers the last one moved
will write. 'Save' asks first, writes only what was moved, stores it and reads it back (Start restarts the flight controller,
as on the phone: its numbers apply at boot); 'OK' with changes asks 'Save now?'. Each slider's centre is the model's numbers
at its last backup on the card (else the numbers the page opened with), so a slider shows how far you have come; a backup
re-centres them. It tunes the banks the switches are on, and refuses if the flight controller is on another (B102); a
governor mode or throttle type outside Rotorflight's lists is never written back (B103). It needs the model connected.
The sums are the phone's line for line - including its rounding: the powers of two are the phone's own numbers in tables
(no pow or log2: their 5 kB of tables would have taken RAM1). RAM1 free 76,352 (B103 76,736).

Found while porting, put right on the phone too (receivers 0.9.894): moving Cyclic rewrote the tail's gains through the
slider's 5 % grid (up to 2.5 % change in an axis nobody touched), and the PID spool-up tick alone rewrote the start
settings; now a slider that is not moved never changes its numbers (as the phone's help always said), and the tick alone
stores PID spool-up without a restart.

Menu: **Calibrate ...** (set once for a model) moved to **Settings ...**, beside First-time basics, so the grid keeps its
fifteen. Help: EASY.TXT (new), RFLIGHT.TXT, RFSETUP.TXT. Host tests: test_easy (24,000 random cases through the phone's own
code and the transmitter's: the same answers; 82 checks of the page; mutation-checked), test_fcsetup (Calibrate from Settings).

## Execute diff: choose which (screen 1.11.74, Teensy B103 unchanged, 15 Oct 2026)

Malcolm (about to fly and tune the Havok and the 770, a Diff to card after each session): "If it collects many diff files,
can I select which to execute?" It could not: Execute diff always took the model's newest. Now, with more than one, the
model's diffs are listed by date, newest first ("newest" by the first), six to a page with '<' and '>'; touching one asks
"Execute <name>?" as before, and 'Cancel' there goes back to the list (the same page of it); 'OK' leaves with nothing sent.
One diff: asked at once, as before. A diff made with no clock shows its file name. Help: BACKUP.TXT. Host test: test_cli
(211 checks: the list, an older diff executed, the pages, the dates; mutation-checked).

## A box of two items is one box (screen 1.11.73, Teensy B103 unchanged, 15 Oct 2026)

Malcolm (the batteries "good I checked"): "But one box is made to appear as 2 smaller ones. I think one box is better - with
2 items in it." A box of two parts is now drawn as ONE box: one face and one frame, a thin line between its two items, no
gap. A battery that needs a look turns its own half amber or red (so the box still says which battery), and the box's
frame white, as any box's. The same for AMS and trims. Help: FLIGHT.TXT (warning colours).

## The two batteries drawn alike (screen 1.11.72, Teensy B103 unchanged, 15 Oct 2026)

Malcolm: "RX and TX voltages should employ the same format. Both should have per cell volts emphasised." The Batteries box
gave its upper part 58 % of the box: the TX's per-cell number was the smaller, and in a box of the nine it had no room for
its per cent. Now a box of two parts has two equal parts; the two batteries share one plan (the same form, letters and
per cent, the per-cell volts big in the same place and of one size, the total below in a big box), and both parts of a
box put their numbers at one x when each has its name on the left. A part 53 px tall (nine boxes) keeps its per cent
under the name. AMS and trims get the equal parts too. Host test: test_flight (the two batteries alike in every layout).

## The governor's choices kept in range, "RX battery" (screen 1.11.71, Teensy B103, receivers 0.9.893, 15 Oct 2026)

The diff saved by 1.11.70 named the Havoc's fault: "a setting out of range: gov_throttle_type = 3". Rotorflight 2.3's
throttle types are 0 - NORMAL, 1 - SWITCH and 2 - FUNCTION; it keeps any number it is sent, and then calls its settings
corrupted (the Configurator will not load that diff). Its governor treats an unknown type as NORMAL, so the Havoc's
governor tests stand. The Governor (global) page took any typed number (the keypad said "(0 - 2)", the box above said
"0 - 2 only!", but Save sent it). B103: Save, Keep a copy and Restore refuse a governor mode outside 0 - 4 or a throttle
type outside 0 - 2, and say which ("Not saved: Throttle type is 3. It must be 0 - 2. Usually 0 - NORMAL."); the page
stays, with its edits. The governor mode's keypad said "(0 - 3)": now "Governor mode (0 - 4)". The receiver (0.9.893)
never passes such a number on from the transmitter, and the phone's Governor (global) page chooses the throttle type
from the three. Help: RFGOVG.TXT says what each type does. Host test: dev/test_govchoice.

Malcolm: "Instead of 'flight' voltage, please write 'RX'". The Batteries box's upper part is "RX battery" ("RX" in its
one-row form). Help: FLIGHT.TXT, APPEAR.TXT.

## Batteries in one box, AMS and trims, a diff with an error saved (screen 1.11.70, Teensy B102 unchanged, 15 Oct 2026)

Malcolm: the flight battery and the TX battery "should be combined into a single option with the flight battery at the
top", and "We need another option which shows the state of AMS ... and the state of trimall". Two box options on the
defined front screens, each a box of two parts. Batteries: the flight battery above, the transmitter's below, each with
its voltage per cell, its per cent by its name, and its own warning colour; a big box adds the total. AMS and trims: AMS on
or off, as the front page says it ("no model ID" when the model has no receiver ID yet), and the trims "All banks" or
"This bank". A part too short for its name above its number has a short name beside it; the flight battery's number is
never the smaller. Screens defined before keep working: the batteries where the flight battery was, AMS and trims where
the TX battery was. Help: FLIGHT.TXT and APPEAR.TXT.

Malcolm: "An old bug has returned. Cannot save diff to card" (117 lines, "# version" ... "save", "an ###ERROR in it"). Not
the old cause: Rotorflight writes "###ERROR IN diff: CORRUPTED CONFIG: name = value" into a whole diff for a setting it
holds out of range, and the screen refused any diff with an error in it. Now such a diff is saved (Execute diff leaves the
line out: it is a comment) and the note says what the flight controller reported. Host tests: test_flight, test_cli.

## The front screen's switch copied at once, its choice one byte (screen 1.11.69, Teensy B102 unchanged, 15 Oct 2026)

Malcolm of 1.11.68: "Still flickers." His screen said every switch had used the kept drawing (8 switches, none drawn
afresh) and every copy had fitted its quiet frame. What this switch still did that no other page change does: it wrote
the flash. The choice of front screen was kept inside each of the six screen definitions, so every switch wrote all six
again a moment later (some 24 flash entries), and writing the flash takes the memory from the panel: the picture slips
sideways. Now the choice is one byte of its own, a definition is written only when it really changes (on the setup page),
and the byte is written just after the panel's frame end, in the blank before the next picture. And the switch is copied
at once, as every other page change is (Malcolm: "Maybe we should simply use the other method?"): no quiet frame, whose
long blank might itself show. The defined screen is still drawn ahead and kept (1.11.68). /status "quiet" adds stores and
store_max. Host test: test_flight's choiceKey (a switch writes no definition; a real change still does).
Malcolm, the same afternoon: "Fixed !!!!!!! Bravissimo!!!!!"

## The defined front screen kept drawn (screen 1.11.68, Teensy B102 unchanged, 15 Oct 2026)

Malcolm of 1.11.67: "It does flicker for perhaps a fifth of a second, and then jumps to the new screen ... All of the
other screen changes are just fine ... Maybe we should simply use the other method?" His screen's own numbers (/status,
"quiet") showed why: the copy took 35 ms inside the quiet frame every time, but the defined screen was drawn afresh at
every switch, and that took 0.21 s (the model's picture read from the card and scaled, every box filled twice, the big
numbers a pixel at a time). That was the flicker. Other pages are drawn in a fraction of the time. Now the defined screen
is drawn once and kept: when it goes, its picture stays on our layer, and when it comes back it is shown as it was, by the
copy alone, like any other page. Boxes whose values changed meanwhile are drawn again, two at a time. While the original
front screen shows, the defined one is drawn behind it a piece at a time, so the first switch is ready too. It is drawn
whole at the switch only if another page of ours used the layer meanwhile. /status "quiet" adds kept, full, warmed and
step_max (the longest piece, in microseconds).

## The front screen's switch in the panel's quiet time (screen 1.11.67, Teensy B102 unchanged, 15 Oct 2026)

Malcolm of 1.11.66: "It's slightly worse." Why: copying the whole screen takes 43 ms on his screen (measured 29 Sep),
longer than the panel's own scan of a frame (41 ms). Started at the frame's start, the copy was overtaken by the scan
part-way down every time (new picture above, old below, for a frame), and it took memory time from the scan. Now the
switch asks the panel for one quiet frame: the old picture is shown as usual, then the frame runs on blank for 45 ms
(1024 lines instead of 504, the most its registers allow, all after the picture), and the switch is copied in that blank,
while the panel reads nothing. The next frame shows the new screen whole. The defined screen's own first drawing gets a
quiet frame too, and its copy the next one. Nothing waits in a loop: the screen goes on answering the Teensy meanwhile.
Back to the original screen takes about 0.1 s, to the defined one about 0.2 s. /status says how it went ("quiet"). Host
test: hmi/test_quiet, a simulated panel (524 checks: never half old and half new, never copying while a picture is read).

## The front screen's switch without the flicker (screen 1.11.66, Teensy B102 unchanged, 15 Oct 2026)

Malcolm: "When switching from defined screen to original screen, or back again, there is a little flicker of the screen".
The switch is one copy of the whole screen (768 kB) into the buffer the panel is showing, which it reads afresh every
43 ms. Started anywhere in that time, the panel caught the copy half done (new picture above, old below), and the copy's
memory traffic could make it slip sideways. Now a whole-screen change waits for the end of the panel's frame (a hook on
its frame interrupt) and is copied from the top down a row at a time, never faster than a row each 50 microseconds - ahead
of the panel, which takes 85.5 a row, and leaving it time to read. Everything else is copied at once, as before.
(1.11.58's try, bands with pauses but not timed to the frame, only lengthened the change-over.)

## Room in the screen's flash: the fonts come from the card (screen 1.11.65, Teensy B102 unchanged, 15 Oct 2026)

Malcolm: "I wonder if there's any more that can be shifted onto the SD card or into the Teensy?", then "Ok let's do that
now". The screen's flash was 95.6 % full: about 600 kB is WiFi, Bluetooth, the secure downloads and networking, which must
stay with the radios; the background pictures were already on the card, read only when used. But it carried 137 kB of
1-bit copies of its seven fonts - only the fallback for when the card's smooth fonts (/hmi/fontN_aa.bin) cannot be read,
and without the card there are no pages at all. Now only font 6 keeps its copy (the boot line and the screen's own pages
use it); any other font without its smooth table draws in font 6. The screen's flash: 1,757,961 of 1,966,080 bytes, 89.4 %,
208,119 bytes free (it was 85,531). Pages draw pixel for pixel as before. (The next room, about 96 kB more, would be the
unused storage partition - but that needs each screen flashed once by USB cable.)

## The phone app's words, Save now, and a save into the right bank only (V2 B102, screen 1.11.64, 15 Oct 2026)

Malcolm: "I vastly prefer the terminology in the iPhone app. Travel extents. Etc. ... let us use the same terminology that we
used in the phone app for consistency." Seven read-only reviews matched every word of the transmitter's Rotorflight pages to
the phone app's page for the same setting (by MSP command and byte), and the pages, the main board's words and the help now
use the phone's: the menu is "Rotorflight"; "Mixer" is **Travel extents** (pages "Travel extents", ": swash", ": tail",
"Bench measure"; Cyclic gain, Collective gain, Up/down balance, Swash trims, Tail travel stick right/left, Tail motor
min/max/idle, Rudder reversed); Model basics is **First-time basics** (with "Gear ratio", "Ports" - "Port A (UART 4)",
Nothing / Dongle on a wire (MSP) / Telemetry out: S.Port / Blackbox logger / As it is / Receiver - and "Throttle
calibration"); PID + is "PID + (advanced)" in the phone's plain words (wind-up relief, correction cap, response speed, D and
boost smoothing, yaw stop firmness, yaw push ...); Rates + is "Rates: dynamics" (Stick sharpening, Fast-move headroom,
Stick-centre quieting ...), "Expo", the rates types "4 - ACTUAL"; the governor's Headspeed, Tail-torque, Anticipate, Speed
change, Quick restart, "3 - ELECTRIC"; Rescue's Flip upright if inverted, Levelling and Flip strength, Max turn rate,
"Level & climb" / "Level & hold height"; Servos' Centre (subtrim), Travel limit, Throw, Update rate, Slow-motion, the
servo's role in its title; Filters, Battery, Black box, Copy a bank ("Flight tuning", "Rates & dynamics", "Adjust for
head speed"), Switch actions, the adjustments' "Bank (Profile) selector", Backup & restore ("Send to model", "Discard
edits"). Units in the phone's round brackets; ASCII only (the screen draws a page file's UTF-8 byte by byte, so "deg" and
"us", not the degree and micro signs). The settings page's own "Main gear ratio" (a V1 receiver's) is "Gear ratio (V1
receiver)", no longer the same name as Rotorflight's. Where a phone word would not fit, the page keeps its shorter one
(ESC brand, Voltage from, Overwrite oldest) and the keypad's question carries the phone's in full. The Travel extents and
Servos pages say "All banks" (they are the same in every bank). The page builder (rescue_pages.py) has a per-page
wide_cap for the ports' longer socket names; the polish's ev_title takes earlier forms of a keypad question.

**Save now.** Malcolm: "If a user forgets to hit save and instead hits OK, ... the message box ... should offer the option
save now? To save clicks." OK with unsaved edits on any Rotorflight page now asks "The edited ... are not saved. Save
now?" on the message box's own two buttons, Save and Discard (`Utilities.h` GetSaveOrDiscard, `RF_SaveNow.h`): Save saves,
and the page closes by itself once the save has worked (each page's "Saved" calls RfSavedThenLeave); a refusal, a failure
or a No to the save's own question keeps the page open with the edits; Discard leaves as before. (PID + and Rates: dynamics
used to go to the front page on a discard; now to the Rotorflight page, as without edits.)

**A save into the transmitter's bank only.** Malcolm: "Setting a different headspeed for different banks on the transmitter
successfully wrote banks one and three but not two" - his transmitter's set-up, since put right; but the receiver writes
the Version 1 word pages (PIDs, PID +, rates, dynamics, governor) into whichever bank the flight controller is on, so bank
2's values had gone into another bank, said only by "Bank 2 / FC 1". Now each of those saves first asks the flight
controller which bank it is on (MSP 101 byte 23, or 25 for a rates bank: `PipeHttp.h` BankCheck) and writes only into the
transmitter's; else nothing is written and the message names both banks. (It does not put the flight controller on the
transmitter's bank: that would hide a wrong set-up until the switch is flipped in flight.)

**The arming line's last reason.** Rotorflight 4.6 has 26 arming flags, the arm switch last (bit 25, MSP 101 byte 16 says
how many); the table had an "override" there, so "Arm switch on too soon" showed as "A servo or motor override is on". The
reply's last flag is now always the arm switch. Host tests: test_pipe (bank check) 10 new, test_fcsetup 49, test_basics 61,
test_filters 88 (OK's Save now), and the words in the others.

## The help points to the phone app, not the Configurator (V2 B101, screen 1.11.63, 15 Oct 2026)

Malcolm, on the Rotorflight options help: "This help says start with the configurator. Maybe it should suggest the phone
app!" The phone app sets a new helicopter up from scratch (Rotorflight > Wizards > New helicopter); only flashing
Rotorflight onto the flight controller needs a computer. RFLIGHT.TXT now says so and points to Model basics here too.
The same advice elsewhere: BASICS3.TXT and the locked receiver-port message (`RF_Basics.h`) send a move of the receiver's
port to the phone app's Ports page with the USB cable in; ADJUST.TXT makes a missing bank switch on the phone app's
Transmitter channels page ('Bank (Profile)'); RATES1.TXT changes the rates type on the phone app's Rates page, and says the
numbers here match the Configurator for the Actual type on any version (B08 made it so; the help still said 2.2 only).
Help that only names a Configurator tab, so its users find their way, is kept. The black box logs still need the
Configurator to be kept: the phone cannot download them either.

## Ports and the ESC throttle calibration (V2 B100, screen 1.11.63, 15 Oct 2026)

Malcolm: "Can we also add ports and esc calibration?" Two more Model basics pages. **Ports** (page 79, `RF_Basics.h`):
the flight controller's UART ports from MSP 54 (9 bytes a port), each a row named by the socket printed on a RadioMaster
Nexus (the board's name from MSP 4: S.BUS, TELEM, Port A/B/C) or by its UART number; a tap steps its job - None, ESC
telemetry, GPS, Dongle (MSP 115200), Telemetry (S.Port), Blackbox; a job the page does not know is told as "Other (as
set)". The port carrying the receiver's own link (RX_SERIAL) is told and LOCKED: moved from here the transmitter would
lose the flight controller. Save writes 55, adds the features the jobs need to 36/37 (RX_SERIAL 3 + TELEMETRY 10 for the
receiver, GPS 7, ESC_SENSOR 27, TELEMETRY 10 for S.Port; never taken away), stores, restarts and reads 54 back. The ports
need the model itself (the backup keeps none). **ESC throttle calibration** (page 80, `RF_EscCal.h`): the phone's ESC
page's procedure - Rotorflight's motor override (MSP 195, motor 0 at 1000) holds FULL throttle, the pilot plugs the flight
pack in, the ESC learns the top; `Minimum` lets go (0) and it learns the bottom. The flight controller obeys the hold
only while disarmed and forgets it one second after the last renewal, so the page renews it as each reply comes (about
every 350 ms over the pipe) and stops with a word if a renewal gets no answer in 1.2 s; leaving the page, OK or < Previous
let go too. Checklist rows on the page (blades off / pinion out, flight pack unplugged, FC on USB power, safety on);
refused armed and offline. Help BASICS3.TXT and BASICS4.TXT new; BASICS, BASICS2, RFSETUP, RFLIGHT updated. Host tests
`dev/test_basics` (ports) and `dev/test_esccal`.

## Model basics on the transmitter (V2 B99, screen 1.11.62, 15 Oct 2026)

Malcolm: "Perhaps now I'll be able to complete the Havoc setup without using my phone or the configurator?" - "Yes if we
have available flash!" The values the Mixer pages only told, and the phone app's First-time basics set, on two pages
reached from the Rotorflight settings page's new `Model basics ...` button (`include/RF_Basics.h`, screen pages 77 and 78,
`hmi/basics_pages.py`): Swash type, Rotor turns, Tail type (MSP 42/43 bytes 5, 0, 1), ESC signal (the motor protocol:
PWM, OneShot125, DShot150/300/600, Off) and Motor pole count (MSP 131 read, 29 bytes; 222 write, 28 - no motor-count
byte), ESC brand (the ESC telemetry protocol, MSP 123/216, 14 brands; "?" on a flight controller without ESC telemetry),
and the main and tail gear ratios as the configurator's two numbers each (teeth, or turns with a decimal: 1 and 10.2 =
10 : 102). Save writes 43, 222, 216, stores, RESTARTS the flight controller (these apply at its start) and reads it all
back once it answers (the filters page's recipe); a backwards main ratio is warned about first (the Goblin's governor at
minimum throttle). Offline the backup is edited and nothing restarts (`RF_Backup.h`: a 222 patches the 131 image; the
edits are named). Help BASICS.TXT and BASICS2.TXT new; RFSETUP, RFLIGHT, TRAVEL and TRAVEL3 point there. Host test
`dev/test_basics`. Teensy flash is not the limit (code 393 kB of 8 MB; the pages are files on the card).

## The bench measure on the Mixer pages (V2 B98, screen 1.11.61, 15 Oct 2026)

Malcolm: "travel extents is not yet available from our transmitter. Can we add it?" The Mixer pages (B57/B66) already
are the phone app's Travel extents under the configurator's name; the one part they lacked was the phone page's bench
measure. A fourth Mixer page, Travel4View (page 76, `hmi/travel_pages.py`; `Next >` from the tail rotor page): Axis
(roll or pitch), Hold angle, `Hold swash` (Rotorflight's mixer override, MSP 191, to inputs 1, 2 and 4: the axis at its
angle, 1000 raw = 12 deg, the other two swash inputs at zero; the button then says `Release`, the top line says HELD),
Gauge reads, and a Suggested calibration row that works out calibration x angle / reading and puts it in the Cyclic
calibration box for `Save` (the one value for both axes, as page 2). The hold lets go by `Release`, before `OK` or
`< Previous` take effect, and by itself after five minutes (from any page); Rotorflight 4.6 obeys an override only while
disarmed. A release that fails is said, and the page goes on. Refused armed, and offline (a backup cannot move the swash).
Help: TRAVEL4.TXT new; TRAVEL, TRAVEL2, TRAVEL3 and RFLIGHT say where Travel extents live. Host test: `dev/test_travel`.

## The arm switch follows the arming channel (V2 B97, screen 1.11.60, receiver 0.9.886, 14 Oct 2026)

Malcolm (14 Oct, setting up a SAB Havoc): "I discovered using the transmitter that for some reason I could not set the
arming channel. So I reverted to the app." On the Rotorflight Switches page the arm action's channel could be neither
tapped nor saved when it differed from this model's arming channel (Settings): the page refused both, so a flight
controller set up from another model, or from the phone, could not be brought into line here. Now the arm action
follows the arming channel: on reading the switches, and on a tap, it is moved there and shown as an edit ("Arm moved
from channel 8 to 6, this model's arming channel (Settings). Save keeps it."), for Save to write. An arming channel of
1-5 ties nothing, as before (B48). test_switches 31.

The same morning, on the phone: "if I switch on arming, I immediately get a banner that covers the entire screen ... it
hides the position of the little blip showing me where the channel is in relation to the threshold." Two things hid
it: the banner, and that the receiver refuses every flight-controller request the moment the arming channel goes high,
so the page's live read froze at OFF. Receiver 0.9.886 answers that one read (MSP_RC) from its own output while the
model is armed, on the flight controller's scale and without a word to it, so the line is seen going green inside the
arm zone; the ARMED banner is a strip across the top of the Switches page (the whole screen everywhere else); and an
arm switch written from a page moves the arming channel the receiver watches at once (it was learned once at boot and
never again). dev/arm_live_test 12.

## Three of the fifty-five, put right after a night review (V2 B96, screen 1.11.60, 13 Oct 2026)

Malcolm (13 Oct, bedtime): "take a good look at the bug fixes you did this evening to double-check they are good and
that they didn't create any new bugs. Also create and run tests to check them all. Fix any which don't survive your
tests." Every fix of B94 and B95 was read again against the code around it, and three were put right: (1) B10 - the
Rates page's "Bank N will use rate X" is an index into the three rates: a choice read from the page is kept to 0-3,
and anything else means the switch, as a load already treated it (a corrupt byte could have reached far past the rates);
(2) B31 - the two other readers of the routing map (the Adjustments page computing this transmitter's own output, and
the Sticks page's coarse-or-fine display) now read it the same way round as the outputs do (SourceOfOutput: the channel
routed to an output); (3) B27 - a countdown set to no minutes counts up, instead of sitting at zero and saying "stop
flying" three seconds in. New host test dev/test_bugfixes/test_bugfixes.py: the changed functions are lifted out of
main.cpp and the headers by name and run on the Mac over fakes of the screen, the switches, the card and the clock -
the routing (a ring of three, a swap, a corrupt entry; the Reverse and Inputs labels), the start-up motor check against
the flight readers for every switch position and reversal, the per-bank rate, the countdown, Move to subtrim in both
stick modes (the servos do not move), the Mixes page's channels and negative offset, the macros, servo speeds and types,
the Motor off value, Scan RF, the status word, the motor-switch silence, the power button and the binding hold, the
current warning, the logger's own file, the backup rename: 145 checks, and 33 checks of the source text for the fixes
too entangled to lift (the calibration flow, the model loader, the help return). The Rotorflight, screen and receiver
fixes were read again too and stand as they are; every existing host test is green (TXV1B 1900, screen 2046, receiver 16).

## Binding cannot be missed, and the hold never switches off (V2 B95, screen 1.11.60, 13 Oct 2026)

Malcolm: "putting the transmitter into bind mode needs a long press of the button when starting it ... If sound volume
is zero we hear nothing of course and if defined front screen there's no message either ... Holding button too long
switches it right off again!" Three things: (1) the announcement plays at half volume at least - the volume goes to 50
for it when it was lower, and the pilot's own volume comes back five seconds later (VolumeRestoreAt); (2) the status
word to the screen carries bit 64 while binding is enabled, and every defined front screen says BINDING ENABLED in its
red strip (TxState binding, FlightSource::binding, flightAlert); the Original front screen shows "Binding enabled" as
before; (3) a hold kept from switch-on can never switch the transmitter off, however long - the power button must have
been let go once since switch-on before a press counts (ButtonUpSinceBoot; it used to switch off after four seconds,
often before the words had been heard). Help: OPTIONS.TXT and FRONT.TXT. Host test: the screen's test_flight.

## Fifty-five bugs from the review list, fixed (V2 B94, screen 1.11.59, receiver 0.9.885, 13 Oct 2026)

Malcolm ticked 55 of the review's bugs on the list and asked for them fixed. All ticked ones are in this release; none is
tested on the transmitter yet. Teensy: B01-B13, B16-B21, B23, B24, B26, B27, B29-B38, B40-B49, B51, B56, B57. Screen
1.11.59: B22, B52-B55, B59 and the page halves of B23, B50, B51. Receiver 0.9.885: B14, B15, B29. The six flight-safety
ones: the power button released cancels the switch-off countdown (B01); no box that waits for OK while flying - the current
warning is a line in the front page's box for six seconds and the RPM touch is ignored while armed (B02); the motor switch
seen OFF ends the silence after "please turn it off" (B03); Motor off value within -100..100 (B04); opening the Mixes page
changes nothing (B05); a reused slot is no longer a Rotorflight model (B06). Help texts changed to match: FAILSAFE (the
Version 2 receiver honours the ticks from 0.9.885), INPUTS (a ring of three routes as the Out numbers say), REVERSE (the
name beside a box is the channel routed there), SLOWSERV (a bad speed resets alone), DRATES (the per-bank rate works).
Host tests: test_backup 137, test_copybank 26, test_switches 24, test_rates 15 (new), test_adjust 1338 + 63, test_fcsetup
46, test_filters 84, test_pipe 18, test_nextion 18; the screen's test_cli 180; the receiver's failsafe_mask_test 16 (new).
The record of each bug: the bug-list artifact (B01-B135) and the commits that name them.

## Every screen polished, every help text rewritten (V2 B93, screen 1.11.57, 11 Oct 2026)

Malcolm, 10 Oct: "make the screens look more beautiful, well designed and easy to use ... also the help screens ... Don't
change the logic anywhere ... If you find a bug, tell me about it, but don't fix it until I give the okay."

- **All 76 pages** in one house style: solid text everywhere (nothing see-through on the picture), the title strip with the
  model's name and bank top left, Help top right, OK bottom right with Save beside it, sentence case, plain words, units
  written one way, pale label boxes with black text on the Rotorflight pages (one colour per axis or group). Pages that were
  still in Version 1 dress are restyled: the front page (a strip and a dashboard card; the timer reads 00:04:07 again),
  Channels, Reconnection times (green / amber / red columns), Interference scan, Calibration (labelled bars from the middle),
  Curves, both keyboards (Cancel, Delete, a yellow OK, bigger keys), the help viewer, the question box.
- **The screen's own pages**: readable on the light themes (White, Yellow, Sky) and the Red theme; warnings in a box on the
  defined front screen get a white frame; the update panel fills the screen, its notes always fit, and DO NOT FLY leads its
  title; WiFi, picture chooser and command line on the same button places as every page.
- **The Teensy's words**: typos gone ("Calbrate again?"), questions say what happened and what to do ("The model is connected.
  Switch it off, then press Calibrate."), "Rotorflight" spelt one way, words that were cut off now fit.
- **Help**: all 60 help texts rewritten for clarity, each checked against the code by a second reader; IDS.TXT is new (the
  Model IDs page's Help asked for it); lines broken by hand so the viewer never splits a word or starts a line with a space.
- **Nothing a page does has changed.** hmi/logic_guard.py compares every page with the one before the polish (names, ids,
  types, keyboards, scripts) and hmi/touch_audit.py checks, pixel by pixel, that no button lost the place where a finger
  finds it. The Teensy diff is string literals only (and one colour). Host tests, both builds and the release gate pass.
- **Bugs found and NOT fixed** (awaiting Malcolm's choice): 134, six of them flight-safety (a message box in flight freezes
  the switches; power-button knocks add up to a switch-off; a motor-off value below -100; a reused model slot keeps its
  Rotorflight flag; the motor check after a link loss; opening Mixes can change a mix). The list with tick boxes:
  https://claude.ai/artifact/89njDkpMEor8d6fDmus41u

## The front page after an update: its picture back, and "V2" in its title (V2 B92, screen 1.11.56, 10 Oct 2026)

Malcolm: "After updating the firmware and getting rid of the completed screen by pressing OK, it returned to the front
screen but without the image of the model." An update with new card files restarts the screen at its end. The screen
puts its last page back from its card - the front page, whose own start hides the picture (vis exp0,0) - and says
"FrontView" to the main board, which only set its names and bank: nothing showed the picture again. B92 answers
"FrontView" with the whole front page, as GotoFrontView makes it (the picture, the trims, the bank, the names, and the
page itself, should the screen have put back another page than the one the main board is on).

And: "let's add V2 to the title at the top as we did to the opening splash screen". The title is
"LockDownRadioControl V2"; its box (and the date's) is wider, and Help is 160 wide (was 170), clear of the right-hand trim.

## Black box: every answer in full (V2 B91, screen 1.11.56, 10 Oct 2026)

Malcolm, of "Armed + swi..." and "Whenever ar...": "The answer to the 'when' is so abbreviated, it's difficult to
understand. I wonder if we can fix this, perhaps by making the relative sizes of the boxes different". The page now
names the longest words each box can show ("Whenever armed", "Serial logger", "1 in 128 (8000/s)"), and a row whose
answer is words has a label only as wide as its own words ("How often"), so the answer box takes the rest. The memory
line was cut too ("20.8 of 125.3 MB used (1..."): it is "20.8 of 125.3 MB used" now (B91; the line below still says
"Full: erase before flying" at 95 %), and a board with no memory chip says "No memory chip on board" / "SD card or
logger only". The battery pages keep their layout.

## The start-up picture says V2 (V2 B90, screen 1.11.56, 10 Oct 2026)

Malcolm: "is it possible for you to edit this image such that it declares LockDownRadioControl V2". The picture on the
screen's card that shows while the transmitter starts (picture 0, page SplashView) now reads "LockDownRadioControl V2"
over "is loading...". The old title was painted out with the sky above and below it and the new one drawn in the same
face, weight and colour as "is loading..."; the capitals are a little smaller (41 px, were 44) so that " V2" fits
inside the old margins. hmi/splash_v2.py makes it. Only the card changes: the screen fetches that one picture.

## The console follows every command, and the page can always be left (V2 B90, screen 1.11.56, 10 Oct 2026)

Malcolm, after `set`, `get` and `save` all worked: "after executing a command, the screen should scroll automatically
down to see what just happened". The console followed new lines only until a finger had scrolled it up; after that a
command's reply landed out of sight. Now sending a command (typed, or one of Execute diff's) makes the console follow
again, so the reply is on the glass; a finger can still scroll up while a long reply is printing.

Then: "switching off the receiver leaves the transmitter unable to depart from the page. I had to switch off". OK asked
the receiver to close its command line, and with the receiver off the answer never came: "Not left", and again. Now
the receiver's going is said in the console ("The receiver has gone. OK leaves."), OK goes straight out when the
receiver is not joined (nothing to tell it: a receiver leaves an idle command line by itself after 90 s, and one that
is off has nothing open), a leave that is out when the receiver goes ends the page by itself, and a receiver that is
there but does not answer gets a question - Leave anyway / Stay. Execute diff whose save never got an answer says
"NOT saved" rather than "restarting with them". A leave is waited 6 s for, not 18.

## The diff was whole all along (V2 B90, screen 1.11.55, 10 Oct 2026)

1.11.54's note: "347 lines, first '# version', last 'save'; batch start yes, batch end NO". A Rotorflight 4.6 `diff all`
begins "# version" (the receiver drops the echoed command) and ends with a `save` line - there is no "batch end". The
screen's test for a whole diff (1.11.52) wanted one, and refused every diff. Now a diff is a reply with "diff" or
"# version" in its first lines and no error in it; that it is whole is the receiver's word (200 once the prompt is
back). The three receiver fixes of the day (the 64 kB buffer, the 202 and /api/cli/out for a slow reply, the prompt
told from a comment) stand: each was real, none was this.

## Receiver 0.9.884: the prompt is not a comment (10 Oct 2026)

Still 347 lines with 0.9.883. The receiver took a reply as ended whenever what had arrived ended in "# " - the prompt -
but a diff is full of comment lines that begin "# ", and when the USB packets break just after one, the reply looks
ended there; the same bytes break the same way every time. Now the prompt is "# " at a line's start with 120 ms of
silence after it. No transmitter change: screen 1.11.53 as it is.

## A long reply, fetched until whole (V2 B90, screen 1.11.53, receiver 0.9.883, 10 Oct 2026)

Still "not a whole diff (347 lines)" with 0.9.882: not size then, but time. The receiver waited six seconds for the
flight controller's prompt and sent whatever had come as the whole reply, with 200; a diff all of every bank takes
longer. Receiver 0.9.883: a reply still printing after the wait (wait=, 5 s from the screen) goes out as its start
with 202, and /api/cli/out gives it again, whole, once the prompt is back. The screen fetches that every half
second, "N lines ..." in the strip meanwhile, up to 90 s; the phone's command line page does the same.
hmi/test_cli: 106 checks, the fake receiver answering once as the real one does.

## A whole diff all (V2 B90, screen 1.11.52, receiver 0.9.882, 10 Oct 2026)

1.11.51's note: "the flight controller's answer was not a diff (347 lines)". The receiver kept only the LAST 16,000
characters of a command line reply, and Rotorflight's `diff all` (every bank) is longer: its head was gone - for the
phone's command line too. Receiver 0.9.882 keeps 64 kB. The screen now saves a diff only when it is whole ("diff" in
its first lines, no ###ERROR, "batch end" when it has "batch start") and gives the reply 18 s to arrive. A diff file
is never a cut one. hmi/test_cli: 103 checks.

## Diff to card: the pipe is the page's, and a failure says so (V2 B90, screen 1.11.51, 10 Oct 2026)

1.11.50's note showed that /rfdiff did not exist: Diff to card had never reached the save. Its failures went into a
console line that OK then closed, so nothing was seen. Three changes:
- while the command line page is up, the main board's own asks through the pipe (the menu's "why will it not arm",
  every 2 s) are answered by the screen at once instead of going to the receiver: a command of the page's that met
  one was refused "busy";
- a request the pipe is busy for is tried again for up to 5 s instead of being refused;
- Diff to card that cannot finish (not a diff, the card refusing, no answer) leaves the command line and ends in a
  note "Diff to card: NOT saved" with the reason.
hmi/test_cli: 99 checks.

## Execute diff says what it looked for (V2 B90, screen 1.11.50, 10 Oct 2026)

Malcolm, 10 Oct: after Diff to card, Execute diff said there was no file. Not yet understood, so the page now tells:
when it finds no diff of the model it names the model, the pattern it looked for, and what /rfdiff holds; the screen's
log records each save (and whether the file reads back) and each look. The choosing of the newest file moved into the
host-tested part (lib/LdrcCli cliNewest: names bare or with the folder, .TXT in any case), and the folder is listed as
the door's /ls lists it.

## "Type a command" (V2 B90, screen 1.11.49, 10 Oct 2026)

Malcolm, 10 Oct: the console's opening words are "Type a command" and no more - "users will already know that they must
hit save to save them or ignore changes by just leaving. If they've got this far, they will know that already". Nothing
is said while the line opens: "Working ..." in the strip is enough.

## Long lines wrap in the console (V2 B90, screen 1.11.48, 10 Oct 2026)

Malcolm, 10 Oct, of a console line that ended "(b...": "I'm curious to know what the last word would have been here!"
A line too long for the console now wraps at a space, the rest indented, so nothing is lost; the opening words are two
shorter lines. hmi/test_cli: 92 checks.

## OK asks only when something was set (V2 B90, screen 1.11.47, 10 Oct 2026)

Malcolm, 10 Oct: "now I'm invited to save, even though I have changed nothing". OK on the command line page asks
"Leave without saving?" only after a command that sets something (set, feature, servo, mixer and their like); after
reads alone (diff, dump, get, status, version, help ...) it leaves at once. The flight controller still restarts on
leaving, as Rotorflight has it. hmi/test_cli: 87 checks.

## The menu whole again after the command line (V2 B90, screen 1.11.46, 10 Oct 2026)

Malcolm's photo, 10 Oct: back from the command line, the Rotorflight menu showed only its two lowest rows, the arming
line and the tooth. The "Connecting Bluetooth" notice had been cleared while the command line page covered the menu,
and its clearing (1.11.26) redrew only the components touching its rectangle: among them the island's card, which
painted over the rows and the foot that were not redrawn. The notice's hole is now repainted as every other hole is
(what it touches, and everything over the area those cover), and the notice sits over the island's arming line and
foot rather than where the old full-page menu had room.

## The keys: Delete beside the box, the big yellow key acts (V2 B90, screen 1.11.45, 10 Oct 2026)

Malcolm, 10 Oct, of the command line's keys: "the delete button, I think should be on the right-hand side of the text
entry box where it currently says 4. The button which is currently marked delete should be the one for send. And
bright yellow is a good colour." So on both keyboards (the command line's and the WiFi page's): Delete at the right end
of the box, and the big key at the bottom right is the one that acts - Send, or Join - in yellow. The count of
characters is gone from the command line's box.

## The command line page made plain (V2 B90, screen 1.11.44, 10 Oct 2026)

Malcolm, 10 Oct, after the first command line through the receiver worked ("Bravo, it seems to work!"): OK at the
right, "standard for our system and means leave"; the row of buttons gone, "the user can type in whatever he wants";
"Open" and "Close" at the top unexplained; Up and Down unneeded, "we can scroll with a finger just as in the help
files". So the page is the console across the width, the line to type on, and OK. Typed `save` keeps the changes and
`exit` leaves them; either restarts the flight controller, and the console says so. OK with the command line still
open asks once (leaving restarts the flight controller); closed, it leaves at once. "Working ..." at the right of the
title strip while the flight controller is being asked. hmi/test_cli: 80 checks.

## A refusal shown whole (V2 B90, screen 1.11.43, 10 Oct 2026)

Malcolm's photo, 10 Oct: the receiver's reason for refusing the command line ended "... restarts the flight contr".
The page had cut the words at 56 characters a line and kept two lines. Now a reason is wrapped at spaces over up to
three lines under "The command line could not be opened:", none of it lost (hmi/test_cli, 83 checks). The reason in
the photo was the OLD receiver's (0.9.880): receiver 0.9.881 allows a linked transmitter with the safety on.

## Command line on the menu, Execute diff on the Backup page (V2 B90, screen 1.11.42, 10 Oct 2026)

Malcolm, 10 Oct, having found the buttons: "'Command line' option should move to the main Rotorflight area, 'Diff to
card' can stay on the back up screen, where if possible we might add 'Execute Diff' as well. On the main rotorflight
screen let's move Backup and restore to the bottom extreme left opposite the ok button."

- **The Rotorflight menu**: "Command line ..." in the grid (where Backup / Restore was); "Backup / Restore ..." at the
  island's foot, far left, with the Bluetooth word between it and OK.
- **Execute diff** (the Backup page, beside Diff to card): the newest diff file of the model on the screen's card
  (stamped files by their time, numbered ones by their number), every command of it sent to the flight controller's
  command line, then saved - it restarts with those settings. Asked first, with the file's name and the count;
  comments, `save`, `exit` and `reboot` lines are left out; the flight controller's refusals (###ERROR) are counted
  and shown, the rest saved all the same; the receiver going quiet half way stops it with nothing saved and the
  command line left for the pilot. Host-tested (hmi/test_cli, 79 checks).
- Teensy unchanged (B90). Help: RFLIGHT.TXT, BACKUP.TXT.

## Rotorflight's command line on the transmitter, and Diff to card (V2 B90, screen 1.11.41, 10 Oct 2026)

Malcolm, 10 Oct: "Are we able to add CLI?" ... "Yes - let's add save diff to card! And let's do it!"

- **Diff to card** (the Backup page): the flight controller's complete settings as text (the command line's `diff
  all`), kept on the screen's card as `/rfdiff/<Model>_<date>_<time>.txt` (numbered when the clock is not set), a
  file the configurator's command line can replay. The flight controller restarts afterwards (leaving its command
  line does that; nothing is changed). It is the check Malcolm made by hand on 9 Oct, one touch.
- **Command line** (the Backup page): Rotorflight's own command line on the screen - a console of what the flight
  controller prints (drag it, or Up and Down), a line to type on with the WiFi page's keys, `diff all` and `status`
  as buttons, Diff to card, and the two ways out: Save and restart, or Leave without saving. Close is offered only
  while the command line is not open, so it is never left open by accident; `save`, `exit` and `reboot` typed are
  turned into the buttons.
- Both are the screen's own page (`src/cli_device.h`, `lib/LdrcCli`, host-tested in `hmi/test_cli`: 58 checks),
  reached over the screen's Bluetooth pipe to the receiver's `/api/cli`. They need the model on with the USB cable
  from the receiver to the flight controller, the safety on, and Bluetooth joined (the Rotorflight menu does that).
- Receiver 0.9.881: a linked transmitter may use the command line when the safety is on (the arming channel low on
  the live link, the flight controller's own word not "armed"); before, any live link was refused.
- The Teensy is unchanged (B90). Help: BACKUP.TXT.

## Islands on most pages (V2 B90 card files, screen 1.11.40, 9 Oct 2026)

Malcolm, 9 Oct evening, of B90's compact pages: "It's fabulous! I especially like a centered island of solid background
colour with buttons contained within, surrounded by the background image. This idea could be implemented on more screens
maybe by making buttons a little smaller to make the island smaller. This would give it a greater sense of unity."

- **Every Rotorflight page** is now an island: the menu, Settings, PIDs, PID+ (no: too full), Rates, Rates+, Governor and
  Governor (global), Rescue 1-2, Servos, Mixer 1-3, Filters 1-2, Adjustments and its picker, Switches and its picker,
  Copy a bank, Battery and its sensors, Black box, Calibrate, Backup. The generated ones are laid out in the largest of
  four row sizes that fits (`hmi/rescue_pages.py compact_plan`, `island`); pages in a series (Next / < Previous) share
  one island and one row size, so their buttons stand in the same places.
- **22 other pages** too: Model setup, Transmitter setup, Model IDs and its duplicates, General / Clock / Advanced (one
  island for the three), Wireless buddy, Files, Bank names, Macros, Mixes, Rates, Batteries, Sounds and brightness, Set
  trim directions, Rename. `hmi/islands.py` closes up the empty space between rows and columns, narrows fixed labels to
  their words, centres the card, and keeps the bottom row's slots (an empty slot stays empty, so "< Back" tapped twice
  never lands on "Bind"); per-page tweaks are listed in it. A page that cannot leave at least 24 px of picture at the
  sides and 16 above and below keeps its full card: PID+, Model options, Buddy channels, Trims, Telemetry, Subtrim, PWM
  servo types, Servo speed, Failsafe, Reverse, Inputs, GPS, Switches, Switch 1 (Malcolm, 3 Oct: "it doesn't have to be
  the same for every screen").
- **Buttons 160 x 50** on the islands (they were 180 x 56). The model's name moves into the title strip (top left, as on
  the Rotorflight pages) on Model setup, Transmitter setup and Batteries. Governor's "Global governor parameters ..."
  is "Global ..." beside Save, as "Advanced ..." is on Rates and PIDs. The pickers show seven rows; the backup page's
  four actions are a block of two by two beside its guidance.
- Teensy unchanged (B90). Checks: the screen's host tests, `lint_pages.py` (no new findings), every island's
  components inside its card, every page rendered on the Mac over two pictures, the generators and `islands.py` run
  twice to the same bytes.

## The small pages on a card of their own; the model gone, the backup answers; LevelView (V2 B90, 9 Oct 2026)

Malcolm, 9 Oct afternoon, of Battery, Rotorflight settings and Calibrate: "These three screens would look better if
the boxes were more central on the screen. They could perhaps afford to be a little larger. Also, because so much of
the screen remains bare, we should perhaps consider using the background image instead of a plain background colour.
This particular fact is true for all screens with very little on them."

- **Compact pages** (screen card files; `hmi/rescue_pages.py compact_plan`): a page of up to five rows is laid out on
  a card no bigger than its rows need, centred under the title strip on the pilot's background picture; the rows in
  the buttons' 28 px font and taller; each column as wide as its words need; the buttons along the card's foot, OK at
  its right. So laid out: Rotorflight settings (61), Battery (72), Battery sensors (75, new), Calibrate (74), Copy a
  bank (71), Servos (60). Fuller pages keep the card that fills the screen.
- **Battery sensors** on a page of their own (75): the FC pads' voltage scale and current scale / offset. "Sensors >"
  on the battery page shows only while a source is FC pads; "< Battery" comes back; Save and OK work from either page
  (codes 176, 177). The battery page then has five rows.
- **The model gone, the backup answers** (`PipeHttp.h PipeModelGoneTick`, `RfModelGone`): Malcolm: "when I
  disconnected the receiver, I went immediately to the adjustments page, but it failed to give me the offline reading.
  After rebooting the transmitter, it succeeded." The transmitter declares a model lost two seconds after its last
  packet; a page opened inside those seconds asked the receiver, which had gone, and waited nine seconds for nothing.
  Now the last read sent to the receiver is kept, and the moment the model is declared lost (RedLedOn), the backup file
  answers it; a Version 1 word page with its read still open reads the file. A write is left alone (reported not done).
- **LevelView**: the Rotorflight Calibrate page (74) was named CalibrateView and numbered CALIBRATEVIEW - the name and
  the macro of the Version 1 stick calibration page (6). The macro was redefined (both 74) and the screen opened the
  last page of the name, so since B88 the stick calibration opened the Rotorflight page. Page 74 is LevelView, LEVELVIEW.
- Tests: `dev/test_pipe` (the hand-over, 18 checks), `dev/test_fcsetup` (the two battery pages); the screen's
  `hmi/lint_pages.py` clean on the new layouts; every page rendered on the Mac.

## Governor (global) offline said "Failed to read" (V2 B89, 9 Oct 2026)

Malcolm, 9 Oct, after a morning's tests: the Governor (global) page, opened with no model from the backup, put up
"Failed to read global (config) bytes. Try again." (the numbers were there behind it). That page is the one that counts
its 24 bytes before it believes a read. Since B79 the "Loading ..." message goes as soon as a block's set of items is
complete, and the item that completed the set was counted BEFORE its four bytes were stored: the page was asked with 20
of 24 in. The same would have met the page over the pipe or the radio. B89 counts an item after its bytes are stored
(`ParseTelemetryItem`, transceiver.h). Test: `dev/test_pipe` compiles the real counter, byte store and governor global
page together, in B79's order (the box) and B89's (no box), and checks the shape of the real parser.

## The last Rotorflight settings, message boxes, tidy buttons (V2 B88, screen 1.11.40, 9 Oct 2026)

Malcolm, 9 Oct, before the gym: "implement all the remaining possible Rotorflight configuration options, and then look
critically at the ui design of all our new pages ... Information and warning banners should look like message boxes
rather than yellow text stripes ... On the tx update page, please move the Install now and OK buttons to the right ...
The groups of buttons should look tidy, centred, and lined up wherever possible."

**New on the Rotorflight menu** (RF_FcSetup.h, pages 72-74, hmi/fcsetup_pages.py), worded as the receiver's own pages:
- **Battery**: cells (0 automatic), capacity, voltage from / current from (None, FC pads, ESC telemetry), each cell's
  Full / Warning / Empty / Highest allowed (they must rise), and the FC pads' sensors (voltage scale; current scale
  and offset) shown only when the pads are the source. MSP 32 / 33 (the first 15 bytes: the battery profile in use,
  the others untouched), 56 / 57 and 40 / 41 by the meter's id, only when changed.
- **Black box**: when (whenever armed, while switch on, armed + switch, never), where (FC memory, SD card, serial
  logger, nowhere), how often (1 in N, with the rate a second), after disarm, overwrite oldest; the memory (used of
  size, ready / full) and Erase all logs (one 72, then 70 until it is empty). Where and how often apply at boot, so a
  save that changes them restarts the flight controller; the switch choices warn when no Black box switch is set up.
- **Calibrate**: the level, live (MSP 108), Calibrate level (205, stored 2.5 s later), the level trims in degrees (240 /
  239, signed).
- **Why it will not arm**: a line under the buttons, every 2 s with the model connected and Bluetooth joined: "Ready
  to arm" (green), "Will not arm: Throttle is not at idle (and 1 more)" (yellow), "Armed" (red), from MSP 101's
  arming-disable flags in plain words; a tap lists every reason. It never asks on top of another request.
- All of them were in the backup's sweep and restore already; with no model the backup stands in, now with the
  patches these writes need (33 over the image's first bytes, 81 after its "supported" byte, 57 / 41 into their frame
  by id), named in the edits ("battery", "black box", "voltage sensor", "current sensor", "level trims").
The menu is five rows of three (Backup / Restore joined the grid), the arming line under it, the Bluetooth word
beside OK. What stays on the phone or computer: ESC setup, motor test, the command line, the black box check, the
first-time wizard, ports, the receiver tab and the guided tuning.

**The look** (screen 1.11.40): every page's banner is a message box (text style 5: a dark ring, a white frame, the
panel's colour, the words wrapped and centred), below a table where there is room, else over the middle; the yellow
stripes are gone. The bottom row of every Rotorflight page sits in the four fixed slots: OK always bottom right, Save
always just left of it, the page's other buttons to their left, no gaps (rescue_pages.bottom_row; the PID, rates and
governor pages by hmi/tidy_rf_pages.py). The settings page has the other pages' header and label boxes (and its
arming-channel keypad was titled "Rotor to motor RPM ratio"). The update panel puts OK and Install now on the right.
Host tests: dev/test_fcsetup (43), test_backup section 12 (130 in all).

## "Close the phone app if it is running" (V2 B87, screen 1.11.39, 9 Oct 2026)

Malcolm, 9 Oct morning, after a Bluetooth that would not connect because his iPhone's app held the receiver's one link:
"when it says cannot connect to Bluetooth or words to that effect, let's add the message 'Close the app if it is
running!'". The screen's Connecting Bluetooth notice says "still trying: close the phone app if it is running" after
six seconds; the transmitter's refusal on entering a page says the same, and the "NOT read" banner now says "Close the
phone app if it is running" rather than asking whether it is connected.

## A second bank switch line is removed (V2 B86, 9 Oct 2026)

The phone app's Switches page knew nothing of the line the transmitter had written (Rotorflight cannot send the list
over the link, and the app's own record is on the phone), drew its own idea of the bank selector (equal sections over
988..2012) and, saved, put a second bank line into slot 30 beside the transmitter's in slot 0: two lines that fight
(bank 2 on the way down went to bank 1). B86: the Adjustments page keeps the first bank switch and the first rates
switch and removes any other, "1 extra bank switch line (they fight): removed - press Save". The receiver (0.9.880)
now keeps a copy of the lines it sees pass (every MSP 52 read and 53 write) and the app's Switches page draws the real
line from it and saves into its slot, blanking duplicates.

## A touch on the bank switch's bar says nothing (V2 B85, 9 Oct 2026)

B84 confirmed ("it does seem to work perfectly now"). The yellow banner a touch on the bank bar brought up ("A bank
switch counts its banks 1, 2, 3 ...: nothing to type") was "strange, perhaps unnecessary": gone. The hint line under
the bar already says there is nothing to drag. Malcolm's reading is right: the bank switch is set by the channel's
value per bank in Model setup; this page only matches it.

## The bank switch matched by a search, not by the ends (V2 B84, 9 Oct 2026)

B83 on the bench: "the banks are changing properly now" - but the Adjustments page showed the bank switch with its blobs
at the ends of the converted old lines (875..1910) and "Switch, 4 positions", not matched. The transmitter's curve range
is 500..2500 us (MINMICROS/MAXMICROS), so Black Thunder 2's channel 7 is 644, 1100, 1500 and 2178 us, which the
receiver clamps to 988, 1091, 1500 and 2012 at the flight controller: far from even, and B83's rule "ends at bank 1's
and the last bank's values" leaves bank 2 in zone 1, so the match gave up. B84 searches every travel in 5 us steps
(AdjBestEnds) for the one whose even divisions give every bank its own zone with the most room, honouring Rotorflight's
reach (it recomputes only within lo - W/(2(n-1)) .. hi + the same; beyond that the bank stays as it was - AdjZoneOf):
875..1890 for Black Thunder 2, 46 us to spare. A bar that already gives every bank its own zone, whatever its ends, is
left alone and shown "Banks 1 to 4 of this transmitter" (his converted 875..1910 qualifies). Only the bank channel's own
value counts as news for a re-fit (a stick moving is not). Live line: "... - beyond the switch's reach: no change".

## The bank switch jammed: one Rotorflight line per switch (V2 B83, screen 1.11.38, 9 Oct 2026)

**Found.** B82's bank word showed it: "Bank 4 / FC 3", "Bank 1 / FC 4" - the flight controller was not following the
switch, and the receiver's log showed the receiver had done nothing to the banks. The cause is in Rotorflight 4.6
itself (rc_adjustments.c, release/4.6.0, and master): an adjustment line remembers the value it last applied and
applies again only when the value the channel maps to differs. A line whose value is one fixed number ("set bank 3
when the switch is here") never differs, so it fires the first time its zone is entered and never again until the
flight controller reboots or saves. The transmitter's Adjustments page (B74-B76) wrote the bank switch as one such line
per zone - "which Rotorflight treats the same", it said; it does not - and the phone app's Adjustments page writes its
switch rows the same way (the app's Switches page, which makes the bank selector, already knew: Malcolm, 30 Aug).
Hence "the first three bank changes work, then nothing", and the phone app reading right (it selects the bank itself).

**Done.** A switch is ONE line, Rotorflight's own: the travel lo..hi mapped evenly onto the values first..last,
rounded to whole numbers, which fires at every change. On the page the round handles are now the two ENDS of the
travel (the switch's first and last positions); the zones between are Rotorflight's even divisions, drawn where the
flight controller will change (screen 1.11.38: bar kinds 3 and 4); the first and last positions take a value, the
rest are evenly between. Lines of the old form are gathered when the page opens, the ends fitted to the old dividers,
and the banner says "1 switch in the old once-only form: put right, press Save". A save is refused while a switch's
last value is not above its first (Rotorflight counts low to high).

**The bank switch and this transmitter's banks.** Black Thunder 2's channel 7 is not a switch: its curve is flat in
each bank at a value of that bank's own (13, 54, 90, 151 degrees = 1062, 1296, 1500, 1847 us at the flight
controller). The flight controller follows the banks only if the even divisions of the bank line's travel put each
value in its own zone - over 988..2012 they fall at 1159, 1500 and 1842, with bank 3 exactly on a division. The
transmitter knows its own values (computed from the model's curve, trims and reversal; measured from its own output
whenever a bank is in use on the page, which wins) and sets the bank line's ends to bank 1's and the last bank's, so
every bank has its own zone ("Banks 1 to 4 of this transmitter"; the line under the bar: "Bank 2: 1296 us", or
"... - the flight controller would pick bank 3"). A bank line that already puts every bank in its own zone is left
alone. A channel that cannot tell the banks apart is said so, with what to do in Model setup. Rows held "in bank 2"
follow the bank line's divisions whenever it changes. The same fix is in the receiver's page (RXV2 0.9.879) for the
apps. Host tests: dev/test_adjust (1332 checks, against the phone page's model) and test_adjust_page (57).

## The flight controller's own bank, beside the transmitter's (V2 B82, 9 Oct 2026)

With B81 the result was the same and no banner came: the receiver answered, with the same numbers. So the question is
whether the flight controller moves to the new bank when channel 7 moves (Malcolm: "the bank changes are controlled by
channel 7"; the phone app reads right, but it selects the bank itself). B82: 0.9 s and 2.2 s after a block is asked for,
the transmitter asks the receiver which banks the flight controller is on (MSP 101, bytes 23 and 25) and, when it
differs from the transmitter's, the page's bank word says "Bank 3 / FC 2" (rates: "Rate 2 / FC 3"), and the log gets
"Bank mismatch: transmitter 3, flight controller 2 (ch6 988, ch7 1909, ch8 1500 us)" - channels 6 to 8 as the flight
controller sees them, so the log tells whether the channel moved and whether the flight controller followed.

## A read that gets no answer says so (V2 B81, 9 Oct 2026)

Malcolm, with B80: "No change, and no messages. The first four bank changes worked. After that it didn't change again,
no matter what I did with the switches" - and the rates likewise. The pipe was up (no refusal), so the ask went out
and nothing came back, which the page hid: "Loading ..." for the window, then the old numbers. B81: a read window that
ends with none of the block's items come keeps the banner up for six seconds - "PIDs: nothing came back in 2 s
(Bluetooth 2). Bank switch again, or leave and return." - so the fault shows where it happens, with the pipe's state.
The cause is being read from the receiver's event log. (BlockShown: the Loading message goes once per ask, the item
mask is kept whole for the verdict.)

## A page that cannot read says so, and reads when it can (V2 B80, 8 Oct 2026)

Malcolm, after B79: "The first few bank changes were read correctly, but when I changed banks back the other way they
were all the same ... and now, whenever I put the switch on any bank, nothing changes, I think it's not re-reading
them." With no Bluetooth pipe (the phone app on the receiver, which takes one client; or the join not yet made) the
PIDs, rates and governor pages asked for their block, the ask was dropped - rightly, nothing goes by radio - and the page
showed "Loading ..." for the window, then its OLD numbers, with nothing said. B80: a block asked for with no pipe is
refused out loud on the page ("No Bluetooth to the receiver: NOT read (the phone app connected?). It is tried again." -
or "Bluetooth is joining: not read yet" while the screen joins), the old numbers stay hidden, the bank switch is freed
at once, and when the screen reports the pipe ready the page reads its block by itself (RfPipeBack). The join is
retried every fifteen seconds while the menu is open, as before. The bank-4 note: with the motor switch forcing bank 4
the switch's channel does not move, so the flight controller stays on the profile the bank switch selects - "bank 4"
and that bank read alike on the flight controller side, which is right.

## A bank change shows the new bank's PIDs, every time (V2 B79 + RXV2 0.9.878, 8 Oct 2026)

Malcolm: "when I switched banks reading PIDs, it doesn't always update to the PIDs for that bank, so I was briefly under
the illusion that all banks were the same!" THE RACE: on a bank change the PIDs page asks the receiver for the block;
the receiver answered the ask AT ONCE with its cache - the values of the bank the flight controller was on BEFORE the
switch moved - and the screen passed them on; the fresh read came 50 ms later and its mail reached the transmitter
after one or two Bluetooth round trips, often beyond the transmitter's one-second listening window, so the page kept
the old bank's numbers. RXV2 0.9.878: a "send me the block" request EMPTIES that block's cache first, so nothing is
served until the flight controller has answered afresh (a Version 1 transmitter loses 50 ms). B79: the listening
window is 2.5 s (MSP_WAIT_TIME, GOV_PROFILE_WAIT_TIME), the "Loading ..." message goes as soon as the set is complete
(BlockSeen, cleared when a block is asked for; the window stays open for a late correction), and the rescue page
re-reads 400 ms after a bank change, when the flight controller has moved. Untested on hardware as written.

## Copy a bank; the newer pages in the backup, the restore and the offline editing (V2 B78 + card files, 8 Oct 2026)

Malcolm: "Shall we move onto the next one? Copy a bank?!" and "let us not forget that these new functions need to be
reflected in the backups and restores and the offline editing". B78, RF_CopyBank.h: the receiver's page step for step -
where the flight controller is (101), the source read (112, 94, 146, 148; 111), the target's governor read, Rotorflight's
own copy (183: the PID profile, then the rates), the target's governor put right (149: the source's gains with the
target's own head speed, unless "Head speed too"; its whole governor if the gains are not wanted), Malcolm's head-speed
scaling of the copied gains (5 Sep: (source rpm / target rpm)^1.5 going faster, the plain ratio capped at +25 % going
slower, words 0-14 of the PIDs, O untouched), the store, the target read back and compared, the transmitter's own banks
put back; the bank switch held throughout; the verdict names what was copied, whether it read back the same, and the
gain change. Page 71 CopyBankView (hmi/copybank_pages.py): From / To, five switches, the button names the copy; the
menu's row 4. Test dev/test_copybank (20 checks).
THE BACKUP: the adjustments (52) join the sweep, optional (refused without the USB cable, and then not a failure), and the
restore map (one line a write, 53; skipped without the cable, not counted); the switches (34/35/238) were there. The
stand-in offline: 35 patches a switch slot into the 34 image, 53 an adjustment line into 52 (the file's buffers grew to
1250 for 52's 1176 characters), 183 copies the bank's keys within the file (marked as edits), 101 tells the bank counts
from the file's banks= line; the edits' names say "switches", "adjustments". So the Switches, Adjustments and Copy a
bank pages all work on the backup with no model, and Write edits sends the result on the next connection. test_backup
111 checks. Untested on hardware as written.

## Switches on the transmitter (V2 B77 + card files, 8 Oct 2026)

Malcolm: "If we can fit them all into available memory, then let's do this, yes! ... Shall we start with the switches?"
B77, RF_Switches.h: the configurator's Modes tab - what each switch makes the flight controller do - as the adjustments
page is: "Does [Rescue - the safety net] on [Channel 8: AUX3]", the bar with its one ON zone (the blobs its ends, the
marker the switch now, "ON: 1909 us" under it), Add through a picker of the 24 actions the phone page offers (plain
English, Rotorflight's name in brackets), Remove, Save (only the slots that changed, 35 each, then 250, then 34 read
back). Rotorflight's 20 slots of MSP 34: id, AUX index, the ends as signed 5 us steps about 1500 (NOT Betaflight's
25 us; a zone with no width = the slot unused). THE ARM SWITCH IS THE SAFETY SWITCH: with a Rotorflight model the
safety drives the arming channel (667/2233 us, which the flight controller sees as 988/2012), so the arm action
stays on that channel, cannot be removed (Rotorflight requires one), and a save refuses an ON zone reaching 988 (the
model would arm with the safety on) or stopping short of 2012 (the safety off would not arm). Pages 69 SwitchView and
70 SwitchPickView (hmi/switch_pages.py); the menu gets a fourth row (62 apart; the model name and the tooth at 340):
Switches beside Adjustments, Settings below. Help SWITCHES.TXT. Codes 133-144, LASTFUNCTION1 145. Test
dev/test_switches (23 checks). MEMORY: this module took the code over the 32 kB boundary again (free for locals 58 kB);
it and the Version 1 Rotorflight pages, the model IDs page, the picture chooser and the help page now run from flash
(119 more functions): code 277 kB, 91 kB free for locals, 18 kB of code before the next boundary. Untested on
hardware as written.

## The adjustments page, trimmed again (V2 B76 + card files, 8 Oct 2026)

Malcolm, with B75 on the bench: "far, far better. Even I could understand it! I still think we could keep things even
simpler. The box containing in any bank seems to be unnecessary, because actually this switch changes the bank! The box
containing switch, four positions is perhaps superfluous as well. But we do need on channel 7. Below ... now 988 us:
position one equals one can I think be reduced to nothing more than position: 988 us." B76: no bank box for a bank
switch (it IS the bank; the box stays for the gains and rates, where "in bank 1" means something); the "Control" label
goes and the line reads "Switch, 4 positions on Channel 7: AUX2" - the first box stays because it is how a knob becomes
a switch or four zones become three; the line under the bar says "Position 1: 988 us" (a knob: "Knob 988 us: 61"; a
step: "Stepping up: 988 us"). Help ADJUST.TXT follows.

## Announcements whole, and "Update completed" (screen 1.11.37, 8 Oct 2026)

Malcolm: "when I connect to the model, the transmitter announces connected - model memory matched. But these
announcements are slightly broken up probably by the process of doing something else at the same time." They were: a
clip the screen has not got in memory streamed from the card as the main loop found time, and "Model memory matched"
(56 kB, above the 40 kB the idle warming keeps) played at the very moment the loop was loading the front page and
the model's picture from the same card. 1.11.37: a clip not in memory is read WHOLE before a sample of it is played
(some tens of milliseconds, once; kept afterwards), and the ring ahead of the speaker holds 5.9 s instead of 1.5 s, so
no clip depends on the loop while it plays. And: "when the update to the transmitter has completed, it makes no sound
at all" - clip 104, "Update completed" (the Mac's British voice Daniel, made loud and clean like the others), plays at
the panel's good ending, for the transmitter's update and the receiver's, once per verdict, including the verdict
shown again after the screen's own restart.

## The adjustments page, second try: the bar IS the page (V2 B75 + screen 1.11.36, 8 Oct 2026)

Malcolm, with B74 on the bench: "The blobs are at the extreme ends, but they should mark the thresholds between zones.
The left and right arrows on the settings line move between all possible settings. I think they should move only
between the settings we have already defined. Then we should press the add button to create a new one. The section
marks low end value, high end value ... is both mysterious and unnecessary. Similarly, now 2012 us: about four and
now:? ... the landmark kind knob in bank any makes very little sense." So: the arrows beside the TITLE move between
the adjustments defined, Add makes a new one. Two lines worded as the phone page: "Changes [Pitch P gain] [in bank 1]"
and "Control [Switch, 3 positions] on [Channel 7: AUX2]", every box tapped to change - the setting opens a PICKER page
(68 AdjPickView: the screen's wheel of every setting, rates and PIDs first). The BAR is the editor: tap a zone to type
its value (the screen's `click` now opens the keypad as a finger would; the boxes the keypad edits are a pixel wide in
the header's corner), drag a blob to move a divider; the line under it says what the channel's position gives, in the
phone's words. No value boxes, no "Now: ?", no Kind / In bank row. A knob giving a few whole numbers (the bank switch,
1 to 4) is shown as ZONES with the blobs at Rotorflight's rounding thresholds (AdjKnobToZones; saved as one line per
zone, which Rotorflight treats the same). The page's postinitialize prints "ldrcadj" so the main board draws the bar
afresh whenever the page is back (from the keypad, a question, or just opened). Help ADJUST.TXT rewritten.
test_adjust_page 36. Untested on hardware as written.

## The adjustments page as the phone's: the bar, the blobs, the marker (V2 B74 + screen 1.11.35, 8 Oct 2026)

Malcolm, after the first adjustment saved from the transmitter landed in the configurator: "It appears to be working
well ... But it looks very different from what I was expecting. On the iPhone, I like being able to drag the blob and
see where the channel is. I wonder if we could make this version look more similar?" Screen 1.11.35: a component type
of its own, 'rangebar' - a scale of 875 to 2125 microseconds across the width, the regions coloured (blue, green,
orange, as the phone page) and labelled, the dividers as round handles the finger drags in 5-microsecond steps and never
past a neighbour, a green marker where the channel is now; a knob greys the regions outside its travel, a step
adjustment greys the middle. The main board sets it by attributes (bar.n, bar.d0.., bar.kind, bar.mk, the labels as its
text) and reads the handles back after a drag (code 130, get bar.d0 ..). B74: AdjShow drives the bar for every kind,
the marker follows the channel as the FLIGHT CONTROLLER sees it (this transmitter's microseconds through the
receiver's CRSF scaling and clamp, 988 to 2012: the knob at 2178 reads 2012, as the phone said), and the line under
the bar says what that gives: "Now 1512 us: position 2 = 120", "about 91" for a knob, "stepping up" for a nudge. The
value boxes sit under their positions. Page 67 remade (hmi/adjust_pages.py, explicit layout). test_adjust_page 29.
Untested on hardware as written.

## An ID heard twice before it is believed (V2 B73, 8 Oct 2026)

Malcolm, on the second transmitter: "the model ID was lost. I saved it again, reconnected, and again it was lost" -
and on the next try "it was found and it matched". And Bluetooth would not join meanwhile. ONE CAUSE: the receiver
puts its ID on ack slots 0 and 1 only for the first two hundred acks of a connection (RXV2 Radio.h, MAC_ACK_THRESHOLD),
then those slots carry telemetry - slot 0 its version, slot 1 its packet count, both never zero. A transmitter still
unmatched when the telemetry begins took those two words for the halves of the ID: "AMS is on and model's ID was not
found. Save this ID?" - and stored the garbage; the next connection brought the real ID, which did not match the garbage
(so "not found" again, stored again, and the third time it matched). The Bluetooth join is told the receiver's ID
from the same words, so it looked for a receiver that does not exist. B73: a half of the ID is taken only when it has
come TWICE THE SAME (the ID's halves come on every ack, alternating; a packet count never repeats). The log's "Model
memory NOT found" line now carries the ID heard and the ID stored. Version 1 behaved the same; the window is the
receiver's. Untested on hardware as written.

## In-flight adjustments on the transmitter, with the USB cable (V2 B72 + card files, 8 Oct 2026)

Malcolm: "is it possible to add in those functions which require the USB connection? It would be wonderful if we could
... We can have a USB cable connecting to the flight controller! We don't have to live without it." The receiver's
rules decide which: the ADJUSTMENTS (the configurator's tab) need the cable only because Rotorflight 4.6 cannot send
their 588-byte list over the receiver's lead (it overflows the flight controller's buffer and wipes its telemetry
setup) - over the cable the receiver answers 52 as its own page does, and the pipe carries the reply whole. The
command line and the black box check stay off the transmitter: the receiver refuses both while a transmitter is
linked (they take the flight controller away for a minute). B72, RF_Adjust.h: the phone page's model ported line for
line (lines of 14 bytes <-> rows: a knob, a switch with one value per position, a step up/down; a bank condition read
off the PID-bank line; the Rate settings shown x5) and proven against the phone page's own JavaScript on 40 random
sets, byte for byte (dev/test_adjust, 1001 checks). Page 67 AdjustView (hmi/adjust_pages.py; the menu's ninth
button): one adjustment at a time - Setting and Channel as 'pick' rows (a new row kind: label, <, the choice, >),
Kind and In bank by tap, the values the kind needs with their labels set by the main board, Now (the setting's present
value, read from the bank in use when a row is added or its setting changed; never another bank under a live
transmitter), the channel's live position from this transmitter's own output; Save writes only the lines that differ
(each write holds the receiver up for most of a second), stores, reads back and compares; 503/504 answered again.
Without the cable the receiver's refusal is shown in its words and the menu comes back. Help ADJUST.TXT. Flow test
dev/test_adjust/test_adjust_page.py (26 checks: read, save with a retry, the Rate scale, Add with the present value,
bank, kind, channel, Remove, the refusals).

MEMORY: this module pushed the Teensy's code over a 32 kB boundary of its tightly-coupled memory and the room for
local variables fell from 64 kB to 23 kB. The Rotorflight pipe pages (rescue, servos, mixer, filters, backup, this
one: 225 functions) now run from flash (FLASHMEM) - user-interface code, never in the control path - which brought the
code from 327 kB to 292 kB and the room for locals to 94 kB; the adjustment tables sit in RAM2. Untested on hardware
as written.

## The receiver's check makes room first, with the model connected (screen 1.11.34, 8 Oct 2026)

Malcolm, after testing B71's offline PIDs over Bluetooth: Model setup > Receiver updates said "messiter.com did not
answer: No connection to messiter.com (-1, -0x7F00) [heap 100896, largest 17396, rssi -41]". The same shortage as the
transmitter's update after a Bluetooth session (1.11.31/32): mbedTLS cannot get its buffers from memory left in pieces.
The transmitter's own check restarts the screen first ("Making room") - but only with no model connected, and the
receiver's check NEEDS the model connected, so it had no cure. 1.11.34: the receiver's check makes room the same way
(resume=rxcheck: the check begins again by itself after the restart), and a fresh start is allowed with the model
connected and safe, for that check only (flyingNow(): the main board flies, the screen only talks; the motor on or the
safety off still hold any restart). And after ANY restart of the screen mid-session the main board is now nudged to the
front page, whatever page was showing: a page put back from the card alone has none of the words the main board wrote on
it, and it would never write them again. test_update 342 checks (the receiver's fresh start with the model connected;
the transmitter's check still refuses with a model). Untested on hardware as written.

## The PIDs, rates and governor pages join the backup; a write's parts in the right order (V2 B71, 8 Oct 2026)

Malcolm's first test of B70 (the test flight controller as Black Thunder 2): "When reconnecting after editing a backup, it
didn't think I'd edited it at all. But my edits were still there." He had edited the Roll row of the PIDs page with the menu
saying "From the backup file". THE GAP: the PIDs, advanced PIDs, rates, advanced rates, governor profile and governor
global pages still speak the Version 1 parameter words (AddParameterstoQueue: "send me the block" and the multi-part
writes), which B70's stand-in did not see; with no model those pages showed and saved the model file's own copies
(Saved_PID_Values and the rest), as Version 1 did, so the backup was never touched. B71: the words now wait on a small
stack of their own and go out from ManageTransmitter (PipeFlush); with no model but the model's backup on the card they
go to RF_Backup.h BakOfflineWords instead, which answers a read from the file's image of the block - built into the
telemetry items the receiver would send (its buildXFromMsp and fillParamAck, byte for byte) and fed to the same parser -
and stages a write part by part, applying it on the trigger part as the receiver's applyWriteToScratch does, then
writes the file and marks the key (112.<bank>, 94.<bank>, 111.<rates bank>, 148.<bank>, 142), so Write edits sends it
on the next connection. The six pages use RfLive() (the flight controller's or the file's values) in place of
LedWasGreen; the model file's copies serve only when there is neither. A bank the file has not: told, back to the
menu. The offer of waiting edits now comes once the pipe is READY (BakOfferTick once a second on the menu: not while
joining, which burnt the one offer on "please wait"), so also when the model comes on while the menu shows.

AND A SAFETY FIX FOUND ON THE WAY: over the pipe, B41-B70 sent each part of a multi-part write the moment it was
queued. The pages queue the trigger part FIRST (the radio queue was last in, first out, so it went last); over the
pipe it went first, and the receiver began its read-modify-write at once, so the rest of the block could be written
from what it held before - stale, or ZERO after the receiver's power-up (roll and pitch PIDs from the first six words;
rates type, roll and pitch; the first advanced bytes; the first governor bytes). The receiver's verify pass could
catch it only when the late part arrived within a few milliseconds. The stack is popped last in first out, as the radio
queue was: the trigger part goes last. (The pipe pages' own writes - filters, rescue, servos, mixer - were never
affected: each is one request.) Host tests: dev/test_backup 90 checks (the items of every block from a counted image,
every write's patch against the receiver's map, the missing bank, the offer tick), dev/test_pipe 19 (the order).
Untested on hardware as written.

## Backup of everything over Bluetooth, and the backup as the model's stand-in (V2 B70 + card files, 8 Oct 2026)

Malcolm: "convert [the Version 1 backup] to BLE and expand it to cover all the settings ... when the transmitter has that
model selected but has not connected, if a backup has been made, accessing those pages should read the data in the
backup file and even be capable of writing to it ... on a subsequent connection the user should be informed if the
backup contains edits and offered the option to restore." B70 (RF_Backup.h, modelled on the phone app's backup, whose
restore map is proven byte for byte): one file per model on the card (/rfbak/<model>.rfb: key=hex lines, the key a
Rotorflight function, with its bank or its index). Back up sweeps every bank (PIDs, advanced PIDs, governor profile,
rescue; rates) and the bankless set (governor global, mixer and inputs, servos, rules, motor and gear, blackbox,
name, features, alignments, arming, trims, sensors, channel map, receiver setup, stick centre and travel, failsafe,
RSSI, telemetry, filters, battery, ESC telemetry, RPM notches, meters, modes, failsafe values), about sixty reads, and
puts the transmitter's banks back. Restore all writes what differs, one servo, rule, meter, mode slot or failsafe value
per write, each read back; 222 made from 131 without its motor count, 81 from 80 without its first byte; the FC's own
copy stored once something was written; a restart only when the governor global or the motor block changed.

THE STAND-IN: with no model connected and the model's file on the card, every Rotorflight page opens: the pipe's
MspAsk hands a read to the file and a write into it, marking the key as an edit (the pages' own writes: filters,
features, rescue, servos, mixer, inputs, and the plain pairs); the menu says "From the backup file". Opening the
Rotorflight menu with the model connected and edits waiting asks once per connection: "Write them to the flight
controller now?" - Write edits writes only the marked keys and clears the marks; Forget edits clears them unwritten.
The Version 1 backup (PIDs and rates of a bank into the model record, over the radio link) is retired; its space in
the model record is spare (the fingerprint untouched). Page 12 RFBackUpView remade (hmi/backup_pages.py), codes
111-115, help BACKUP.TXT; host test dev/test_backup (50 checks: the store, the stand-in, the sweep, a restore that
writes only what differs, the edits, the restart rule). Untested on hardware as written.

## Pale shades, black words, one shade per section (card files, 8 Oct 2026)

Malcolm: "the red background colour chosen has insufficient contrast with the text. I suggest that the background
should be very pale shades of whatever you choose and black text ... the different colours should suggest the
groupings rather than just random." The Rotorflight pages' label boxes are now pale shades with black words, one shade
per section (pale yellow, blue, green, lavender, peach, pink, in turn, each heading starting the next; a page without
headings takes the first). Rescue, Servos, Mixer, Filters. Card files only.

## A button's code lost inside a "get": Receive once, for good (V2 B69, 8 Oct 2026)

With B68 in, Malcolm: "mostly one press was enough, but on one attempt I had to do three ... this bug was definitely
here on version one as well." The second cause, in the main board's reading of the screen. The screen's touch words
and its replies to "get" are both frames ending in FF FF FF, and the Models page asks "get MMems.val, get Mfiles.val"
without pause. A reply's collector stopped at the FIRST terminator: a touch word that landed just ahead of the reply
ended the collecting, the reply itself was read as debris, and the word was rescued only if it was PRINTABLE (the
rescue of 14 July: "SendModel" survives) - a button's code such as Receive (C1 00 00 00) is not printable, so it was
lost whenever it fell inside one of those windows, which on that page is most of the time. Send always worked; Receive
needed luck. B69 collects a reply frame by frame: a frame that is not the reply is kept whole for the button handler,
codes and words alike (the one-byte return codes are let go), and the collecting goes on until the reply or the
timeout; the rescue before a "get" does the same. Host test dev/test_nextion (18 checks), in the release gate.

## Receive once is enough (V2 B68, 8 Oct 2026)

"I had to press Receive more than once" (Malcolm, on the second transmitter, 7 and 8 Oct). The screen's record of what it
sent, read live during his presses: the Receive word, his Yes to "Overwrite?", and the main board straight back to the
Models page. The exchange gave up its wait on ANY bytes from the screen ("the user can abandon by hitting a button"),
and the Yes button of the question box prints its word on the press and again on the lift: a finger that lifted a
little late put the second word into the wait, which ended at once - so a quick tap worked first time and a slower one
did not. B68: only the exchange page's own button (its one button, Cancel) abandons a wait or a transfer; a lift, the
page's keep-awake word, a late reply or the time from the internet are read and let go. The same guard on the sender's
new wait (B64).

## The calibrations to one decimal (V2 B67, 8 Oct 2026)

Malcolm's photographs of Rescue, the four servos and the Mixer beside the configurator: every value agreed. One
thing seen in them: the configurator shows the cyclic, collective and yaw calibrations to one decimal (86.0) and
the transmitter rounded them to whole percent, so an 86.5 would have gone back as 87 on a save. B67 shows and reads
them to one decimal.

## The Mixer pages as the configurator's Mixer tab (V2 B66 + card files, 8 Oct 2026)

Malcolm, with the configurator's Mixer tab and the two Travel extents pages side by side: every value agreed, the names
and places did not. Now three pages laid out as the tab's four sections, with its names: "Mixer" (Main Rotor Settings:
Swashplate Type and Main Rotor Direction shown as the flight controller has them, Aileron, Elevator and Collective
reversed as switches; Swashplate Trims: Roll, Pitch, Collective trim), "Mixer: main rotor geometry" (Cyclic and
Collective calibration, Geometry correction, Cyclic, Collective and Total pitch limit, Swash phase angle, Positive and
Negative tilt correction) and "Mixer: tail rotor" (Tail rotor type shown, Yaw reversed - new, the configurator's Yaw
Control Direction, which the pages did not offer - Yaw center trim, Yaw calibration, the CW and CCW yaw limits, and
the motor idle throttle of a motorised tail). The swash ring, which the configurator's tab does not show, is left as it
is. The menu's button says Mixer. Help: TRAVEL, TRAVEL2, TRAVEL3. Pages 62, 63 and the new 66; codes 108-110.

## Switches for every yes/no; the screen saver returns to a Rotorflight page; a save says when the other page changed (V2 B65, 8 Oct 2026)

Three things from Malcolm's testing of the filters pages on the second transmitter, 8 Oct. "The yes/no boxes should be
switches": every on/off row on the Rotorflight pages - the filters' Enables, Enable Rescue and Flip to upright, the
servos' Reverse and Geometry, the three travel reversals - is now the screen's own switch, grey off, green on, set by
the main board (the pages' JSON; the main board sends a value instead of a word). "When the screen times out it would be
helpful if it returned to the one I was editing": the Rotorflight pages were missing from the list of pages the screen
saver comes back to, so they went to the front page; they are on it now, and come back with their edits as the screen
kept them. And a save that would carry the OTHER filters page's changes (four Enables touched on the expert page went to
the flight controller with a save on page 1, unseen, and lowpass 2 at 50 Hz with them) says so and asks first.
Help texts: RESCUE, SERVOS, TRAVEL. test_filters: 84 checks.

## The expert filters page in the configurator's order (screen files, 8 Oct 2026)

Malcolm, testing page 1 against the configurator (every line agreed, his 25 Hz went through): "the parameters are
grouped differently" on the expert page. Now in the configurator's expert order: Lowpass 1's Dynamic Cutoff first, then
Lowpass Filter 2, then Notch Filters 1 and 2. A card-files change only (65.json), no new firmware.

## The front screen you left is the one that comes back; the look can be copied (screen 1.11.33, 7 Oct 2026)

Malcolm: "if I turn off the transmitter with the original front screen in view, when I turn it on again I get a defined
screen." The choice (Original / Defined) is stored with each defined screen's definition; at start-up the six were
loaded and then the slot in use was switched to, carrying the choice along as a change of slot does - which at
start-up was slot 1's old choice, not the stored choice of the slot in use. 1.11.33 starts with the slot in use and
its own stored choice, and stores the choice of the moment in every slot, so they agree (test_flight: 14 more checks).

And the first step of "copy all defined screens" to a second transmitter: with the workshop door open, GET /look
gives the six defined screens, the one in use, the themes and the background as lines; POST /look the same lines on
the other screen and it keeps them and restarts. A button for the pilot (no Mac) can follow.

## Send waits for Receive (V2 B64, 7 Oct 2026)

The first model exchange between two Version 2 transmitters (Malcolm, 7 Oct: a model sent to the new one, flown at
once in the simulator): "I had to press Receive several times before it happened." The radio gives up on an
unanswered packet within ten milliseconds, so Send pressed before Receive failed on the spot ("Receiving transmitter
not ready") and only the order Receive-then-Send ever worked. B64: the sender offers its first packet again every
tenth of a second for fifteen seconds, counting down on its screen ("Waiting for the receiver 12..."), so the two
buttons may be pressed in either order; a button press gives it up. A receiver that hears that first packet twice
(its ack went astray) ignores the repeat. Nothing changes on the air: a Version 1 transmitter at either end is as before.

## A good update called failed by the clock's message (V2 B63, 7 Oct 2026)

On the second transmitter the B62 update ended "Update failed ... the new firmware is still on trial: it has not yet run
for 30 seconds without restarting", yet B62 was in and ran. The clock's "does not answer" box comes up at power-on and
waits for OK, and the trial counts only the main loop's running (a firmware that merely answers the screen must not
pass): with the box waiting, the trial could not finish, the screen gave up, and called it failed; OK pressed, the
main loop ran and B62 confirmed itself. B63 holds the clock's message back while firmware is on trial, and says it on
the front page once the trial is over (or at once, as before, when there is no trial).

## A clock that does not answer says what the bus answered (V2 B62, 7 Oct 2026)

Malcolm's second transmitter: "I cannot get the real-time clock to work ... four different ones so far". The Reset
clock button (SetDS1307ToCompilerTime: the build's date and time written, which also starts the chip's oscillator) is
the same code the first transmitter used, so four modules that all stay silent point at the board, not the chips or
the reset. B62 makes the power-on message place the fault: the start-up I2C scan now keeps the addresses that
answered, and "The clock does not answer" says either "Nothing answers on the I2C bus: check 5 V to the module, SDA to
pin 18, SCL to pin 19, and its pull-up resistors" or "On the I2C bus: 0x50 0x57" (the module's memory chips answer,
its clock at 0x68 does not). A DS1307 fed 3.3 V instead of 5 V keeps time on its battery but never answers on I2C.

## An update that could not connect, part two: the update itself was eating the memory (screen 1.11.32, 7 Oct 2026)

1.11.31 was not enough: switched off and on, the transmitter failed the same way, this time with "largest 32756".
Two more things were going on. (1) The update's own bookkeeping held some 60 kB of the chip's internal memory in a
thousand small pieces: three hundred files, each with four strings (its path, its name on the website, where it is
staged, its name on the main board), plus the two file lists kept alive all through the fetching. A secure connection
made in the middle of that found no piece big enough. (2) After a failed attempt the card's memory of its files was
thrown away, so the next attempt read all 40 MB from the card before fetching - most of a minute, in which messiter.com
let the idle connection go - and so the first fetch of every retry needed a new connection, with the bookkeeping at its
fullest. A dead end: only a successful install could have cleared it.

1.11.32: one string per file (the other names are made when wanted) and the lists let go once the files are known -
the bookkeeping is a tenth of what it was. A failure while fetching changes nothing on the card, so the card's memory
is put back and the next try compares in seconds (and mostly keeps its connection). The memory is now looked at once
the WiFi is up (it has 45 kB of its own) rather than before. And if a fetch still fails for want of memory, the screen
says "Making room", restarts once, and goes on from where it was - the files already fetched are not fetched again.
Eleven more checks in hmi/test_update (335 in all).

## An update that could not connect: the screen restarts first (screen 1.11.31, 7 Oct 2026)

Malcolm, after a day on the Rotorflight pages over Bluetooth: four updates in a row stopped at "fetching screen.bin.
No connection to messiter.com (-1, -0x7F00) [heap 63116, largest 17396]". -0x7F00 is mbedTLS saying it could not get
memory: a secure connection wants two 16 kB buffers from the chip's internal memory (the screen's build allots mbedTLS
nothing else), and after a long Bluetooth session that memory is in pieces, the largest 17 kB. The first three fetches
rode on the connection made at "Check for update"; screen.bin needed a new one (messiter.com had let the idle
connection go while the files were checked), and no piece was big enough - the same every time, because nothing but a
restart puts the memory back together. Each attempt tried five times and gave up, as it should; nothing was changed.

1.11.31: before a check or an install begins, the screen looks at its largest free piece; under 48 kB (a fresh start
has 90 to 110 kB) it says "Making room: the screen restarts, and carries on by itself", writes down what it was about
to do (the check, or the install, of the latest release or of the chosen one), restarts, and goes on by itself when it
is back - "Checking for an update" or "Installing the update", with nothing to press. It asks for that restart once:
short of memory even after it, the update simply goes on. Four new host tests (hmi/test_update). For the transmitter
that is still on 1.11.29: switch it off and on, then Transmitter updates, before any Rotorflight page is opened.

## Gyro filters as the configurator's Gyro tab, and its Enables (V2 B61 + screen 1.11.30, 7 Oct 2026)

Malcolm compared the configurator 2.3's Gyro tab with the transmitter's filters page: "I see some differences, which
I'm puzzled about." Three were real. (1) The lowpass type names were in the wrong order, copied from the receiver's own
filters page: Rotorflight's enum is 0 none, 1 1st order, 2 2nd order, 3 PT1, 4 PT2, 5 PT3, 6 order1, 7 Butterworth,
8 Bessel, 9 damped, so his "1st order" read as "PT2", and a type picked on the receiver page would have been written
as the wrong one. (2) Notch Q is tenths: the configurator shows 25 as 2.5. (3) The RPM filter's "preset" is the
configurator's "Strength": Custom, Low, Medium, High. And the configurator's Gyro tab has an Enable on every section,
which the page had not: for a lowpass that is its type (0 = off), for a notch its two frequencies (0 = off), for the
Dynamic Filter and the RPM Filter a Rotorflight FEATURE bit (MSP 36/37, bits 29 and 30), which the flight controller
applies only when it boots - the reason the configurator restarts it after every save of that tab.

B61 + 1.11.30 lay the pages out as the configurator does (Malcolm, 7 Oct: "use the same names in the same places"):
page 1 "Gyro filters" is its plain Gyro tab - Lowpass Filter (Enable, Filter type, Cutoff frequency), Dynamic Filter
(Enable, Notch count, Notch Q, Notch minimum, Notch maximum), RPM Filter (Enable, Strength, Minimum frequency) - and
Next > is its expert mode: Lowpass Filter 2, Dynamic Cutoff (lowpass 1), Notch Filter 1 and 2, each with Enable, Center
and Cutoff. A section at Enable No hides its rows and keeps its values for a Yes, as the configurator's toggle does;
a type other than 1st or 2nd order stays offered only while it is the one set. Save writes 93, then 37 only if an
Enable of the Dynamic or RPM filter changed, stores (250), and in that case restarts the flight controller (68, as the
configurator) and asks it for its features every few seconds until it answers, then reads back 92. "All banks" at the
top left: the filters are global. The main board's host tests now run in the release gate (dev/test_filters,
dev/test_pipe; a failure stops the release). The receiver's own filters page had the same wrong type list: fixed in
RXV2 0.9.877. Help: FILTERS.TXT, FILTERS2.TXT. Untested on hardware as written.

## No model, no page; and the screen no longer crashes on a request before any join (V2 B60 + screen 1.11.29, 7 Oct 2026)

Malcolm: "if I try to read travel extents when not connected it seems to crash the screen." Two faults, one each
side. The screen answered a request over the pipe that had never been joined by posting "not joined" into a mail queue
whose lock did not exist yet (it is made when the first join starts): a crash. 1.11.29 makes the lock on first use.
And the pages that keep no copy on the card - rescue, servos, travel extents, filters - opened with no model and asked
anyway; B60 refuses them with "No model is connected. These values live in the flight controller." PIDs and rates still
open without a model, on the card's copies, as before.

## A question's page takes the fields away (V2 B59, 7 Oct 2026)

Malcolm, testing Travel extents: "I edited collective pitch limit. It wrote zero." The travel Save asked "are you
sure" first, and the question is a page of its own: the travel page came back from it reloaded, every field blank, and
only then were the fields read - zeros, and zeros went to the flight controller. Rescue, with no question before its
save, never met this. B59: on every one of the new pages the fields are gathered BEFORE any question or message box
(the save's question, OK's "discard?", the servo step's, a failure's box) and shown again after it, so what was typed
survives a "No", and a save writes what was on the screen.

## Gyro filters (V2 B58 + screen 1.11.28, 7 Oct 2026)

The eighth button, "Filters ...", and one page with the configurator's Gyro Filters names (RF_Filters.h; page FilterView,
hmi/filter_pages.py; help FILTERS.TXT), as the receiver's filters page reads them (MSP 92 / 93, 27 bytes, read-modify-
write): Lowpass 1 and 2 type (tap: PT1, PT2, PT3, 1st order, Butterworth, Bessel, Damped) and cutoff [Hz], RPM filter
preset (tap: Custom, Low vib., Normal, High vib.) and min [Hz], Notch 1 and 2 center and cutoff [Hz], the dynamic notches'
count, Q, min and max [Hz]. Save writes 93, stores, reads back. Not per bank. Untested on hardware as written.

## Travel extents (V2 B57 + screen 1.11.27, 7 Oct 2026)

The seventh button, "Travel extents ...", and two pages with the configurator's Mixer tab's names (RF_Travel.h; pages
TravelView and Travel2View, hmi/travel_pages.py; help TRAVEL.TXT, TRAVEL2.TXT), as the receiver's travel page reads them
(spec RXV2/TRAVEL-EXTENTS-MSP-SPEC.md): the mixer config (MSP 42 / 43, 21 bytes) and the mixer inputs roll, pitch, yaw
and collective (174 read one, 171 write one). Page 1: Collective, Cyclic and Total pitch limit [deg] (1000 raw = 12
deg), Collective, Cyclic and Yaw gain [%] (the cyclic gain written to roll and pitch alike), Aileron, Elevator and
Collective reversed (Yes / No, the sign of the gain), Swash trim roll, pitch and collective [%]. Page 2: Tail yaw min and
max [deg] (1000 raw = 24 deg; percent for a motorised tail), Tail center trim, Tail motor idle [%], Phase angle [deg],
Swash ring [%], Geo correction, Tilt corr. pos and neg [%]. Save asks first (these change how far things move), writes
43 and four 171s, stores, reads it all back and compares; the swash and tail types are left alone. Not per bank.
Untested on hardware as written.

## The menu redesigned: a grid, and a Settings page (V2 B56 + screen 1.11.26, 7 Oct 2026)

Malcolm: "I like your suggestion. Let's do it that way." The four settings that sat on the Rotorflight menu - link
rates and banks, version, arming channel, main RPM ratio - have a page of their own, "Settings ...", opened from the
menu and closed with OK (which reads the fields back and saves the model, as the menu's OK did). The menu is a grid of
buttons, three to a row, the pages with values to edit first: PIDs, Rates, Governor / Rescue, Servos, Settings; room
for three more (Travel extents, Filters, ESC setup); the model name and the blue tooth below; Backup / Restore at the
bottom left, OK at the bottom right. The "Connecting Bluetooth" notice is a strip under the grid. Help texts
RFLIGHT.TXT (rewritten) and RFSETUP.TXT.

And: "If a user moves the bank switch ... and there is stuff to be saved, I already have a particular message box which
warns him that these changes are lost and it's too late now!" The rescue pages now give that one on a bank change with
unsaved edits ("Rescue values for Bank 4 were edited but not saved. (Too late now!) So you may want to check them."),
as the rates and governor pages do. OK with unsaved edits still asks first, so a save is not lost by a slip.

## Servos; errors as message boxes; the bank switch on a rescue page; the menu reordered (V2 B55 + screen 1.11.24, 7 Oct 2026)

Malcolm's three points after the rescue test: "the error banners should look more like message boxes. This one doesn't
manage to hold all of its text"; "when I move the bank switch and rescue options are displayed, the screen does not
recognise the change in the bank"; "the backup and restore option should be at the bottom, because it is not one of
those with editable values". B54: a failure on the rescue pages is a message box with the whole of the receiver's words
(the yellow strip keeps the progress); the bank switch re-reads the rescue values of the new bank (edits let go, as on
the rates page), after a read or save that is under way. Screen 1.11.23/24: the menu's buttons are PIDs, Rates,
Governor, Rescue, Servos, Backup / Restore, 42 high at a pitch of 48, the model name and the blue tooth below them.

**Servos (B55 + 1.11.24):** one servo at a time (< Servo, Servo >), the title saying which of how many: Center, Min,
Max, Scale Neg, Scale Pos [us], Rate [Hz], Speed [ms], Reverse and Geometry Corr. (tap), as the receiver's servos page
reads them (MSP 120, a count and sixteen bytes a servo; set with 212, stored with 250, read back to check). Save writes
the servo shown. Help SERVOS.TXT. The seventh page onwards will need the menu redesigned: the four settings on the left
would move to a page of their own, leaving a grid of nine buttons.

## A banner that looks like one; Next and Previous (V2 B53 + screen 1.11.22, 7 Oct 2026)

Malcolm: "It seems to work very well now, bravo!" Two refinements. The line that says "Writing ..." / "Reading ..." /
"Saved ..." was the colour of the page: it is now a yellow strip with black words. And the two rescue pages are joined
by "Next >" and "< Previous" in the middle of the bottom row (it was "Height hold ...", with only OK on the second
page); OK on either page leaves the rescue pages, asking first if something was edited and not saved.

## Rescue as the configurator shows it (V2 B52 + screen 1.11.21, 7 Oct 2026)

Malcolm, with the latest Rotorflight configurator open: "the configurator offers flip or no flip. Climb goes elsewhere
... I think we should use the same names in the same places." So the first page now has the configurator's Rescue
Settings in its order, names and units: Enable Rescue (Off / On), Flip to upright (Flip / No-Flip), Pull-up Collective
[%], Pull-up Time [s], Climb Collective [%], Climb Time [s], Hover Collective [%], Flip Fail Time [s], Exit Time [s],
Leveling Gain, Flip-to-Upright Gain, Max Levelling Rate, Max Leveling Accel. Collectives are percent (45, or 65.5), as
there, not the flight controller's thousandths. The height-hold page carries the rescue mode (Off / Climb / Hold
height), the hover height, its P, I, D, and Max Collective [%].

## Rescue reads back what it wrote (V2 B51, 7 Oct 2026)

Malcolm: "After writing, it should really read back what has been written to confirm, but it does not. It displays the
values that we had before they were edited." The screen's timeline of the pipe (1.11.20) showed the save: select the
bank, write, store, select the bank ... and no read. B50 took the second bank selection's empty answer for the read-back,
found no bytes in it, and showed the old values with "the flight controller adjusted some values". B51 asks for the
values after the selection, as the first read does, and compares those.

## "Clicking receiver update makes the screen reboot" (screen 1.11.20, 7 Oct 2026)

The crash record (read through /status): task wifi, abort() in the driver's pm_set_sleep_type. The update panel keeps
the WiFi awake for its downloads (power save off), and the one radio cannot be kept awake while Bluetooth is up: the
driver aborts. 1.11.20: an update lets the Bluetooth pipe go first and keeps the WiFi awake only once Bluetooth is down;
a pipe asked for while an update has the radio is refused (the main board tries again in fifteen seconds). Also: each
request the main board sends over the pipe, and its answer, now goes into the screen's Bluetooth timeline, for the
rescue read-back question ("immediately after writing them, the transmitter screen reverts to the default values").

## Rescue on the transmitter, and the line that makes the rest possible (V2 B50 + screen 1.11.19, 7 Oct 2026)

Malcolm: "Assuming we still have sufficient memory, let us add in now the other Rotorflight settings to complete our
set! After that, we better do some rigorous testing." The set agreed: Rescue, Servos, Travel extents, Filters, ESC
setup; switches, ports, wiring, wizards, calibration and the black box stay on the phone. Rescue first.

**The line.** The receiver already answers raw Rotorflight requests on /api/msp?fn=N[&data=HEX], as its own pages do.
Screen 1.11.18 relays the main board's own requests over the pipe ("ldrcreq <id> <path>" on the wire, "ldrcrep <id>
<code> <body>" back, one at a time after the parameter packets); B50's PipeHttp.h asks and never waits (a page's state
machine looks for the reply each time round). No receiver change: every receiver from 0.9.874 serves it.

**Rescue** (RF_Rescue.h; pages RescueView and Rescue2View on the card, made by the screen project's hmi/rescue_pages.py;
help RESCUE.TXT and RESCUE2.TXT): Rotorflight 2.3's 28-byte rescue profile for the bank shown, read with 210 then 146,
saved with 210, 147, 250 and read back to compare. Page 1: the mode (Off / Climb / Hold height, tap to change), roll
upright first (tap), flip and levelling strength, the four times in tenths of a second, the pull-up, climb, hover and
max collectives, max turn rate and acceleration. Page 2 (Height ...): hover height in metres, height hold P, I, D. Save
on either page writes both. The Rotorflight menu gets a fifth button, "Rescue ...", with the model name and the blue
tooth below. Untested on hardware as written: the bench next.

## The blue tooth (screen 1.11.17, 7 Oct 2026)

Malcolm: "I wonder if we might remove By Bluetooth and replace it with the little icon we created a few days ago of a
tooth which happens to be blue!" His own Genmoji molar, the Bluetooth badge of the receiver's pages (RXV2 data/app.js,
15 August), cut from its PNG and scaled to 31 x 40 (src/tooth_icon.h: RGB565 and an alpha, 3.7 kB), is drawn at the
right of the Rotorflight menu's line in place of the words, blended on the panel's colour. The other states keep their
words: "Connecting Bluetooth: wait", "No Bluetooth", "Bluetooth: not joined". (The Mac renderer learnt the door and the
pipe as stubs on the way; it had not built since 1.11.4.)

## The crash, read and fixed (screen 1.11.16, 7 Oct 2026)

Malcolm: "the screen crash happens when going to the model screen and probably while attempting to connect." The core
dump, read through 1.11.15 and decoded against the 1.11.14 firmware: task ldrcble, a load from address 0x28 in
NimBLEClient::setClientCallbacks, called from bleJoin. The screen made a new Bluetooth client for every connection
attempt and "deleted" it after a failed one; but NimBLE only marks a client that is still connecting or parting for
deletion later, and it counts until then: at three, the next createClient() gives nothing, and 1.11.14 used it without
looking. Now one client serves the whole session, looked at before use, and the main task's stack goes from 8 to 16 kB
(it had 2.5 kB to spare at the worst moment seen).

## A goodbye that arrives; the crash kept for reading (screen 1.11.15, 7 Oct 2026)

Malcolm, with B49: "If it tries to join while it's on the Bluetooth screen, it takes a long time. But if I allow it to
join before we get to that screen, it's much quicker." And: "While changing screens, the tx screen went blank for a
moment, and I think it rebooted."

**The slow joins.** The receiver's events showed every parting as a timeout ("disconnected (reason 0x08)"), never a
goodbye, although 1.11.9 meant to say one: the screen waited for its link to stop being "connected", which happens the
moment a goodbye is ASKED for, long before it has gone out on the air, and then took its Bluetooth down. A receiver that
has not yet noticed the old link refuses the new one until its timeout runs out, several seconds; a join begun in that
time hung for fifteen seconds and failed. Now the screen waits for the disconnect event itself (up to 1.5 s) before its
Bluetooth goes down, and the timeline says "goodbye said". Also: a second "on" from the main board while a join is under
way is left alone; a dead connection attempt is given up after about eight seconds, not fifteen, and the scan runs again.

**The reboot.** `/status` said rst 4: a crash, and the chip keeps a core dump of a crash in its flash. `/status` now
carries its summary (the task, the cause, the program counter, the backtrace) under "crash", and `/coredump` (door)
gives the whole dump for espcoredump on the Mac. The release tool keeps each screen firmware's ELF in dev/out/elf for
the reading. The crash itself is not yet found: its dump is in the screen's flash, readable once this is installed.

## The join begins on Model setup, and ends the moment the receiver is heard (V2 B49 + screen 1.11.14, 7 Oct 2026)

Malcolm: "when safety is on, we could quietly try to connect Bluetooth in the background so that the connection banner
and pause are eliminated or at least reduced. Turning safety off should instantly turn Bluetooth and WiFi off." Two
parts, and one limit.

**B49:** the screen is asked to join the model's receiver as soon as the pilot is in Model setup (or any Rotorflight
page), one step before the Rotorflight menu, so the menu usually opens already joined; a failed join is tried again
after fifteen seconds while those pages show. Not sooner than Model setup: the receiver takes one Bluetooth client at
a time, and the phone app must find it free the rest of the time. The pipe is let go on the way back to the front page,
as before, and when the safety goes off the receiver is told at once (not twenty seconds later when the ask lapses); the
screen already drops Bluetooth and WiFi the moment the safety goes off.

**Screen 1.11.14:** the scan stops the moment the model's receiver is heard, rather than at the end of its 2.5 s window.
The receiver's Bluetooth address is its board id or that plus one to three (the ESP32 derives its addresses from one
base), so heard with such an address it is connected to at once and the identity check by its state page is skipped.
Any other receiver waits for the window, as before. A join with the receiver's Bluetooth already up should now take a
second or so.

Still open: "a big drop in frame rate when moving the motor switch with safety off", and at a bank change. The
transmitter's timing report of this morning's session shows no gap in its sending above 55 ms and no gap in the
acknowledgements above 50 ms except at the safety changes (the receiver's flight saves), so the link itself does not
stall there; what the box shows, and for how long, is the next question.

## Rotorflight editing is Bluetooth only; the bank and gap lines wait too; a join's timeline (V2 B48 + screen 1.11.13, 7 Oct 2026)

Malcolm, with 1.11.12: "It works much better now." Then three things.

**"I think we can remove the By radio fallback. Rotorflight editing should be entirely over Bluetooth."** B48: with a
model connected, the PID, rates, governor and advanced pages, and their writes, need the pipe; they refuse with the
reason ("Connecting Bluetooth. Please wait a moment." or "No Bluetooth link to the receiver. Rotorflight needs a Version
2 receiver (0.9.874 or later), in reach."). Without a model they work on the transmitter's own copies as before. A
Rotorflight parameter is never sent by radio any more; the menu says "No Bluetooth" / "Connecting Bluetooth: wait" /
"By Bluetooth" / "Bluetooth: not joined". Version 1 receivers have lost Rotorflight editing from the transmitter, as
decided on 6 October.

**"There is still a drop in frame rate when I move the motor switch, whether safety is on or not."** The motor switch
also moves the bank (to 4 and back: positions 2 and 3), and every bank change wrote a log line to the card. B48 keeps
the bank lines, the radio-swap lines and the gap lines with the motor lines, written at the next safety change, the
disconnection or power-off (24 lines of room). A gap's own log line used to be the next gap.

**"Sometimes connecting to Bluetooth takes a very long time, and sometimes it's quicker."** Screen 1.11.13 keeps the last
24 happenings of the pipe with their time ("scan 1: 3 devices", "connecting to Test1 (-57 dBm)", "ready: Test1, MTU
247", "disconnected (19)" ...) in `/status` under ble.log: the next slow join can be read.

## The pipe's parameters were never accepted: now sent as a form (screen 1.11.12, 7 Oct 2026)

Malcolm, with B47 and 1.11.10: the banner, then "By Bluetooth", "but all the values it reads are zero from PID and
rates". The screen's status had the answer: "the receiver refused a parameter (400): 9,321,1000,0,0,0,0,0,0,0,0,0". The
receiver's Bluetooth bridge hands a POST's body to its handlers only as FORM FIELDS; the raw body ("plain") that the
WiFi server gives never exists over Bluetooth. So every parameter the pipe sent as text/plain was refused. Until 1.11.9
the first refusal quietly put the main board back on the radio link, so the values came, by radio, under a banner that
said Bluetooth; from 1.11.9 the pipe stayed, and the values never came. **1.11.12** sends each parameter as a form,
"w=9,321,...", which the receiver's handler reads when there is no raw body - every receiver from 0.9.874 takes it. The
first real reads over Bluetooth are therefore still to be seen.

## The WiFi joins afresh after a Bluetooth session (screen 1.11.11, 7 Oct 2026)

Malcolm, updating: "I noticed not for the first time that I could not update, or rather could not join the Wi-Fi
usefully until I had switched the transmitter off and switched it on again. This happened yesterday." Both times after a
Rotorflight session over Bluetooth. One radio serves both, and when the Bluetooth stack is taken down the WiFi link can
be left looking joined and carrying nothing - then "Transmitter updates" waits on a WiFi that will never answer. So:
after every Bluetooth session the screen's WiFi disconnects and joins again by itself (a few seconds, on the ground).
Not proven to be the cause: `/status` now also shows `largest` (the largest piece of free memory; a secure connection
wants about 45 kB in one piece) and `rssi`, and a failed connection to messiter.com puts those numbers in its message.
If it happens again: do not switch off, say so, and the numbers will be read.

## "Connecting Bluetooth": wait, said loudly; motor lines logged later (V2 B47 + screen 1.11.10, 7 Oct 2026)

Malcolm: "It's very easy to try to view the PIDs while it says Bluetooth connecting. Probably we should wait for it to
finish connecting before attempting to read them ... a much more obvious banner that says please wait, connecting
Bluetooth!" So: **screen 1.11.10** puts a box over the Rotorflight menu's four buttons while it is joining, in the
biggest letters it has ("Connecting / Bluetooth / please wait a moment"); it goes when the join ends. **B47** refuses
the PID, rates and governor pages while the screen is joining, with the same words, and the menu's own line says
"Connecting Bluetooth: wait". B47 also asks the screen to join only when the connected receiver can carry the pipe
(release 0.9.874 or later, heard in the telemetry): a Version 1 receiver gets "By radio link" at once, no scan.

And: "when I turn the motor on or off, there is a momentary, huge drop in the frame rate ... this should occur when
safety is turned on and off rather than motor". A log line is an open-write-close of the file on the card, tens of
milliseconds in which no packet goes out, and the motor goes on and off with the model in the air. **B47** keeps "Motor
On" / "Motor Off" in memory with their time and writes them when the safety next changes (on the ground), when the
model disconnects, or at power-off.

## Rotorflight over Bluetooth WORKS; three blemishes tidied (screen 1.11.9, 7 Oct 2026)

Malcolm, early, on the footstool with receiver 0.9.876 and B46: "It seems to be working!" The receiver's events agreed:
the transmitter's ask arrived, Bluetooth stayed up ("staying up while disarmed"), the screen joined, and rates, PIDs,
governor profile and governor config were all read over the pipe. The transmitter's menu said Rotorflight 2.3 again.

Tidied in **1.11.9**: a parameter the receiver refuses (one 400 was seen; which one, the status now says) no longer ends
the pipe, only no answer at all does; "ldrcpipe on" while already joined (the menu re-entered from one of its pages)
makes the screen say "ready" again instead of leaving the menu on "Bluetooth: joining"; and leaving the pages now says a
proper goodbye to the receiver (its log had "disconnected (reason 0x08)", a timeout) so it advertises again at once.

## A failed Rotorflight enquiry no longer un-Rotorflights a model (V2 B46, 6 Oct 2026, late)

Malcolm: "the tx enquires about Rotorflight as soon as they connect and if it fails then it assumes no Rotorflight -
wrongly in this case." The receiver's telemetry item 31 carries the flight controller's Rotorflight version (0 none,
1 = 2.2, 2 = 2.3+), and it says 0 while the flight controller has not answered the receiver's own enquiry, not only when
there is no Rotorflight. The transmitter took that 0 as gospel, so Black Thunder 2's arming channel stopped following
the safety switch (FixArmingChannel) and its menu said 0.0. **B46:** a 0 from the receiver does not clear what the model's
file knows; a real answer still rules and is saved with the model as before.

## A refusal explains itself (V2 B45 + screen 1.11.8 + receiver 0.9.876, 6 Oct 2026, late)

Malcolm, in the Rotorflight menu with a Bluetooth link at last: "when I try to read PIDs, it thinks arming is on or
safety is off ... arming is in fact off, safety is on". The test behind "Model is armed and dangerous" was *arming
channel above 1000*, and since B40 a front switch with another job parks its channel at its CENTRE (1500); a model whose
Rotorflight version is not set (Black Thunder 2 shows 0.0) has nothing else driving that channel. **B45:** one helper,
`ModelSeemsArmed`, for the PID, rates and governor pages: when the transmitter drives the arming channel (a Rotorflight
version set, FixArmingChannel) armed means *the safety is off*; otherwise only the channel's upper third (1800 up)
counts. The message names what was seen: "Model may be armed: channel 6 (arming) is at 1500. Move it low first." The
menu's own entry message says which of the two it saw (motor enabled, or safety off).

**Receiver 0.9.876:** when the transmitter's Bluetooth ask cannot be honoured, the events log says why ("not while armed
(channel 6 at 1503)", or a receiver update), and state.json's `ble.tx_ask` shows the ask. **Screen 1.11.7:** `/status`
gains `rst`, why the screen last started (1 power, 3 its own restart, 4 panic, 5-7 watchdogs, 9 brown-out): it restarted
once in the evening's session, cause unknown; the Bluetooth task's stack goes from 8 to 12 kB. **Screen 1.11.8:** `/status` also
shows `stack` (the least each task has ever had spare: `loop`, `ble`).

**Still open (7 Oct morning):** the receiver did not open its Bluetooth when asked, minutes after power-on. Suspect: the
receiver's own arming channel (6) reads the parked centre as "armed" (its rule is above 1500). The bench order that
shows everything: model on FIRST with the transmitter off (it joins the house WiFi, so its events can be read), then the
transmitter on, then the Rotorflight menu; read `/api/events.json` on the receiver and `/status` on the screen.

## The transmitter asks the receiver for Bluetooth (V2 B44 + screen 1.11.6 + receiver 0.9.875, 6 Oct 2026)

Malcolm, with 1.11.5 and the door open: "I'm getting still by Radio Link". The screen's status said why: the scan found
no receiver at all. **The receiver shuts its Bluetooth 30 seconds after it hears the transmitter at its power-on**, and
keeps it shut while a model with no arming channel is connected (its flying rule, from the days when only a phone
would ever join it). The first live session had worked because the menu was opened within those 30 seconds.

So the transmitter now asks. **B44** sends a new parameter over the radio link, 36 "Bluetooth wanted" (321, 1), when the
Rotorflight menu opens and again every five seconds while it stays open and the transmitter is on the ground by its
own rule; (321, 0) on leaving. Version 1 receivers and older Version 2 receivers ignore it. **Receiver 0.9.875** honours
it while not armed by its own knowledge: Bluetooth comes up (with the usual pardon to the transmitter for the keying
stall), the boot window and the no-arming-channel flying rule stand down while the asks keep coming, and the ordinary
rules take it down again once they stop. **Screen 1.11.6** scans for up to fifteen seconds instead of 2.5, since the
receiver needs a second or two to come up, and stops at once if the menu is left.

## The firmware write checks itself and tries again (screen 1.11.5, 6 Oct 2026)

Malcolm's install of 1.11.4 stopped at the last step: "The new firmware was not accepted by the flash (Could Not
Activate The Firmware)." The file had reached the card whole (its CRC checked twice) and every byte given to the flash
had the right CRC: it was the chip's own check of what it had just written (header, segments, SHA-256) that said no,
and the reason it logged went out on UART0, the wire to the main board, where nobody reads it.

Three changes:
- **The written half is read back** and compared with what was written before the chip is asked. A flash that did not
  keep what it was given is named as such ("the flash did not keep what was written").
- **A second attempt by itself**: the whole write again from the file on the card, before anyone is told. The message
  names both reasons if they differ.
- **The system's own lines come to the screen**, not to the main board (esp_log_set_vprintf): the last eight at the end
  of `/recent`, the last one in `/status` as "sys", and those logged while the chip checks a new firmware go into the
  failure message, e.g. "Could Not Activate The Firmware: esp_image: Image hash failed - image is corrupt".

Also: **the corner holds run on through dropped touch samples** (the GT911 drops a sample now and then mid-press, and
each one began the hold again: "I held for three seconds, no banner"). A finger is up only after 120 ms up, as the
flight screen's long press has had since 1.10.3.

## A Workshop door button (screen 1.11.4, 6 Oct 2026)

Malcolm: "you could create an ordinary button that switches it on, which I can find perhaps bottom left on the
transmitter setup screen." Done: "Workshop door" at the bottom left of Transmitter setup opens or shuts it, with the
banner saying which. The corner hold stays.

## The door on every page, and the pipe's state in plain sight (screen 1.11.3, 6 Oct 2026)

Malcolm, trying to open the workshop door on the defined front screen and then on Transmitter setup: "no banner".
The corner holds (the door at the top right, the radios at the top left) were checked only after the screen's own
pages had taken the touch, so they never worked over the defined front screen; now they come first, on every page,
and the page underneath sees no press. The Bluetooth pipe's state (state, why, the receiver wanted and joined, the
receivers seen) is on /status, which answers with the door shut; and a failed join keeps its reason instead of
putting the stack away at once.

## Help comes back to the page it was opened from (V2 B43, 6 Oct 2026)

Malcolm: "on returning from help, it goes all the way back to the front screen, which it should not do." A Version 1
habit: every page without a special case of its own went to the front screen after help ("might fix later"). Now
every page stays where help was opened; the screen gives it back every value it had.

## Which way the values travel (V2 B42, 6 Oct 2026)

Malcolm, on the first live session (a bench Nexus, PIDs read and written): "What I don't know for sure is whether
it's using BLE or the old method." The Rotorflight menu now says, at the right of its message line: "Bluetooth:
joining", then "By Bluetooth", or "By radio link" / "By radio link (no Bluetooth)".

## The Bluetooth pipe, steps 2 and 3 (B41 + screen 1.11.2 + receiver 0.9.874, 6 Oct 2026)

The receiver's identity: no change to its Bluetooth advertisement is needed. The screen tries the receivers in reach,
strongest first, reads each one's board identity from its state page and keeps the one the main board named, which is
what it learned at binding. The receiver gains two endpoints feeding its existing, proven parameter code: the words of a
packet in, the block being read out. The screen relays: "ldrcpipe on <id>" from the main board joins the receiver,
"ldrctx id,w1..w11" packets go across, and while a read is open the block comes back as "ldrctel" items into the same
telemetry parser the radio link's acks use. The main board sends the Rotorflight parameters (IDs 9-21, 27-33) by the
pipe only while the screen says it is ready, and by the radio link as ever otherwise; the pages, values, save and
restore are untouched. Released the same afternoon; the first live session on a bench Nexus read the PIDs and wrote one over
Bluetooth (the write landed in every bank: the bench Nexus had no profile switching set up, as Malcolm found).

## The Bluetooth pipe, step 1 (screen 1.11.0, 6 Oct 2026)

Malcolm: the Rotorflight editing "should go via Bluetooth rather than the current method which can be removed",
with the processing kept on the Teensy, "where I believe we still have plenty of room". Step 1 of four: the screen
can find a Version 2 receiver, join its Bluetooth bridge (the one the phone app uses) and relay a request. The
framing is lib/LdrcBle, tested on the Mac; the radio is src/ble_device.h, NimBLE in a task of its own so the
Nextion wire is never starved; the stack comes up only when asked and goes down after, and never while the model
could be flying. Nothing uses it yet but the bench, through the workshop door (/ble/on, /ble/status, /ble/req,
/ble/reply). Flash: 1.60 MB -> 1.80 MB of the 1.97 MB slot. Next: the receiver's identity in its advertisement,
then the Teensy's pages over this pipe instead of the radio link, then the old path removed.

## Cell voltage big (screen 1.10.9, 6 Oct 2026)

Malcolm: "In those boxes which show voltage please make the PER CELL voltage big, and the total voltage smaller."
Both battery boxes: the cell voltage big, and below it "7.82 V total  78 %". The small line says "total" so that it
cannot be read as the cell, which is what went wrong the last time the cell was big (10-04).

## "6 defined front screens" (screen 1.10.8, 6 Oct 2026)

Malcolm: "Please change defined front screen into '6 defined front screens'." The Appearance page's button says so,
and the help texts that point to it.

## Tabs easier to hit (screen 1.10.7, 6 Oct 2026)

Malcolm: "Because they are so close to the top of the screen they were quite difficult to hit with a finger ... but
they're okay now... Just!" A tab now answers to a touch up to 10 px below its drawn edge and 2 px either side,
without looking any different.

## The same tabs, and "Defined screens" (screen 1.10.6, 6 Oct 2026)

Malcolm: "They are still smaller! Please make them the same size as setup area. Also please change Defined screen to
Defined screens." The flight screen's strip was 44 high, the setup page's 58, so its tabs were clipped to 28; the
strip is 50 now and the tabs 38 by 42 on both pages. The front page's middle button says "Defined screens", there
being six, and the help texts follow.

## Bigger tabs (screen 1.10.5, 6 Oct 2026)

Malcolm: "The six little buttons for selecting which defined screen on the front screen are a bit too small. Please
make them the same size as the ones in the definition area." Done: 38 by 42, four apart, on both pages.

## The lift after the long press (screen 1.10.4, 5 Oct 2026)

Malcolm: "It does now go to the select screen after two seconds, but when I lift my finger it goes instantly back to
the front screen. If I slide my finger elsewhere before lifting it works better!" The finger that opened the chooser
was still down, over whatever button the chooser had put there, and its lift chose that. The chooser now ignores that
finger until it has really lifted; the next touch counts.

## The long press that did nothing (screen 1.10.3, 5 Oct 2026)

Malcolm: "I held my finger still on a box for over three seconds but it did nothing" (1.10.2, screen lit, safety
on). The touch chip drops the odd sample in the middle of a press - the screen has always known, a lift counts only
after 80 ms with no samples - and the long press's clock restarted at every dropped sample, so two seconds never
came. It now runs on through a dropped sample and restarts only at a real lift.

## A long press on a box (screen 1.10.2, 5 Oct 2026)

Malcolm: "While on a defined front screen, a long press on a box allows that box to be redefined. Possible? But not
a short tap. A very long press." Two full seconds on a box, without moving, and that box's chooser opens from the
flight screen itself; the choice made (or OK, or its theme page done), the flight screen is straight back and the
change is kept. A tap or a slide does nothing, as before. Only on the ground: in flight setup pages close by rule, so
a held finger does nothing then. The Appearance page's way in is unchanged.

## The tabs on the screen itself (screen 1.10.1, 5 Oct 2026)

Malcolm: "when a defined front screen is in view, please try to squeeze in those 6 buttons so that a user can
rapidly switch to another defined screen. We might need to omit an element from the top bar." The clock goes from
the top line (it is a box you can add, and the original screen still shows it) and the six tabs take its place,
before Help; the bank sits between the name and the tabs. A warning (BATTERY LOW, NO LINK) shows alone, centred
before the tabs. A tab touched in flight switches at once and the choice is kept.

## The six screens explained (help files, 5 Oct 2026)

Malcolm: "let us explain the functionality of the six definable front screens in the help text." The Appearance help
has a paragraph of its own on the six screens (tabs, the yellow one in use, what each keeps, why: one design for
the simulator, one for a helicopter, one for a glider), and the defined screen's own help points to the tabs.

## Six defined front screens (screen 1.10.0, 5 Oct 2026)

Malcolm: "Currently one defined screen is all we can have. Perhaps we can allow a choice? I suggest perhaps 6 slots
each of which can hold a different screen definition. Then a user can easily switch from one good definition to
another without needing to laboriously redesign it." Six definitions, each with its own boxes, sizes and themes,
chosen by tabs 1 to 6 in the strip of the Defined front screen setup page; the one in use is yellow. Touching a tab
switches at once, and the boxes below show that design. Each is kept in the chip; the one definition of 1.6.0-1.9.15
becomes screen 1, so an update changes nothing. Whether the defined or the original front screen shows (the two
buttons) is the pilot's choice, not a slot's, and goes along when the tab changes.

## "Defined front screen" (screen 1.9.15, 5 Oct 2026)

Malcolm: "Front screen needs to say Defined front screen for greater clarity." The Appearance page's button and the
title of its setup pages say so; the help texts follow.

## Which themes the other boxes wear (screen 1.9.14, 5 Oct 2026)

Malcolm: "when choosing a theme it would be quite nice to know while choosing which themes have already been used."
On a box's theme page, a theme other boxes wear carries their numbers in a small dark pill, top right ("2 5"). The
box's own theme keeps its yellow frame. (A host test had walked a scene's buttons while asking for the scene again,
which rebuilds it; it only showed when the button record grew. The test copies the scene first now.)

## The Motor box in the safety's colours (screen 1.9.13, 5 Oct 2026)

Malcolm: "The Motor option in a screen box does not convey the state of Safety yet as on the original screen. I
suggest the use of green if safety is on, otherwise red, overriding user colour selection there." The original
page's motor button is coloured by the main board as the safety switch moves (Motor_sign.h ShowSafety: red with
white words while the safety is on, green with black words when it is off). The Motor box now takes exactly those
colours, over whatever theme it was given, whenever the main board has written them; with no safety switch, or the
motor kill off, it keeps its theme. The box's theme page still shows the theme being chosen.

## What the other boxes show (screen 1.9.12, 5 Oct 2026)

Malcolm: "When choosing the contents of one of the new screen boxes, it's easy to forget which ones have already
been selected. Perhaps we can put some marker on the buttons to indicate which has been used already." In the
chooser, a thing another box already shows is a shade darker and carries that box's number in a small disc, top
right. The box's own choice stays yellow.

## The picture alone (screen 1.9.11, 5 Oct 2026)

Malcolm: "If I select model image, I get the name as well as the image. But I only want the image, so if we remove
the name, we can have a bigger image!" The Model image box shows the picture alone, as big as the box allows, its
shape kept. The model's name stays in the strip at the top of the screen. A box with no picture to show keeps its
"Model image" label and says which picture is missing.

## A switch does one thing (V2 B40, 5 Oct 2026)

Malcolm set switch 8 to move channel 15: "it did move channel 15, but it also moved channel 8 as well, which I think
it should not have done." B32's rule had a front switch keep feeding its own channel whatever job it had. Now a front
switch given any other job (a special job, or another channel) lets go of its own channel, whose input sits at its
centre, as "Not used" does. The B32 note below about a front switch feeding its channel no longer applies.

## A renamed channel by its name (V2 B39, 5 Oct 2026)

Malcolm: "it is possible that channel 5, 6, 7 or 8 might have been renamed flaps or gear. In which case, let's
display that instead." On the Switches page and the job page a channel shows its name where the pilot has renamed
it, else "Channel N". The names a model starts with ("Ch 5", "AUX1", and the old "Gear" of channel 5) count as not
renamed, so B34's "by number" still holds for them.

## A front switch's marking is its channel (V2 B38, 5 Oct 2026)

Malcolm: "the default markings for channels 5, 6, 7 and 8 is Not Used. This is not strictly true, because by default
they are still controlling channels 5, 6, 7 and 8 ... If anyone actually does select not used (pretty unlikely) then
I guess they should do nothing at all." A front switch with no job now shows "Channel 5" (to 8) on the Switches page,
and that radio is the one selected on its job page. Choosing it is the default (nothing is stored as a job, so a knob
there stays a knob). "Not used", chosen on purpose, is kept (TX_EXT_ADDR + 11, outside the checksum) and parks that
channel's input at its centre. The fingerprint folds the flag in only when it is set.

## Near, mid, away (V2 B37 + screen files, 5 Oct 2026)

Malcolm: "that last swap of directions was a mistake. My mistake. Perhaps up and down is not the ideal way of
describing their positions. Towards the pilot and away from the pilot makes better sense." B36's swap is undone (a
high reading is position 3 again, as B35 had it), and the words beside each switch are now "near" (towards you),
"mid" and "away" for all eight: position 3 is near, 1 is away. The help texts say which position does what in those
words. If a switch reads the other way round, Reversed turns it.

## The front switches the right way up (V2 B36, 5 Oct 2026)

B35 installed and ran ("it looks very good indeed"). Malcolm: the front switches "say they are up when they are down
and down when they are up". Their analogue reading is low with the lever up; B35 had taken a high reading as up. B36
turns the reading's order round for switches 5-8, so up is up; Reversed still turns it round again for odd wiring.

## The refused update, and the fingerprint (V2 B35, 5 Oct 2026)

Malcolm's first install of B34 was refused by the transmitter's own guard: "2.5.6 B34 read this model's settings
differently from 2.5.6 B31 ... It was NOT kept." He suspected the saved parameters' layout ("the replacement
parameters must be precisely the same size"). It was not that: the transmitter block's sequence is untouched and the
new bytes sit at fixed spare addresses outside it. It was the settings FINGERPRINT (FlightGuard.h): B32 had made it
cover eight reversed flags and twelve switch inputs instead of four and four, so B34 gave a different number for
settings that had not changed, and the guard did what it is for. B35 computes version 1's sequence exactly as B31
did, and folds the new settings in only when one of them is in use: a setup an earlier firmware could hold gives the
number it always gave, so the update is compared and kept. The rule in FlightGuard.h now says so: never put a new
setting inside the sequence, never widen a loop in it. The extension also gained a second marker byte and a check
of every value, so a stale byte on an old card cannot pass for ours.

## Channels by number (V2 B34, 5 Oct 2026)

Malcolm: "I note you put Gear instead of Channel 5. Please call it channel 5 as it's only rarely gear." The job page
and the Switches page say "Channel 5" to "Channel 16", never the channel's name.

## A switch as the input of any channel, 5 to 16 (V2 B33 + screen files, 5 Oct 2026)

Malcolm: "you said channels 9-12 are offered. Can we make that 5 to 16, I wonder? That would be complete!" The
"Channel N" job now runs from 5 to 16. A switch given channel 5 to 8 takes the place of the front switch or knob
there (the mixer reads the switch instead of the analogue input); 13 to 16 had no input at all before. The switches
of channels 9-12 keep their four bytes of the transmitter block; the other eight are in the block's extension
(TX_EXT_ADDR + 3 .. + 10, outside the checksum, like the reversed flags). The job page shows the twelve channels in two
columns on the right, the special jobs down the left; the Switches page names the job "<channel name> (Ch N)".
Help texts SWITCHES, ONESWICH and INPUTS say so.

## Any switch, any job (V2 B32 + screen files, 5 Oct 2026)

Malcolm: "It has eight switches. Four of them simply are the sources for channels 5678. The other four on the top of
the transmitter handle special functions like safety, buddy, motor, etc. ... Ideally, it should be possible to
designate any of these eight to any of those functions."

The two groups are different hardware: the top edge's four are digital (two contacts each), the front four are the
analogue inputs of channels 5-8 (so a knob can take a switch's place). Every job (Safety, Buddy, Banks 1 2 3, Bank 4 &
Motor, Rates, Channel 9-12) already went through one routine, GetSwitchPosition(), so:

- **GetSwitchPosition() answers for switches 5-8 too**, from the front inputs' readings and their calibration: thirds
  of the travel, with a dead band of a twelfth either side of each threshold so a reading near one does not flicker.
  The four readings are taken once a frame, and only when a job uses a front switch (or the Switches page shows).
- **The Switches page shows all eight**, the top edge's four as before and the front four below, and beside each
  where it is now: up, mid or down (the main board writes p1..p8 while the page shows). Move a switch to see which
  number it is. Touching a number or its job opens the same job page as before.
- **Reversed** works for all eight. The four new flags live near the end of the transmitter block (TX_EXT_ADDR 500:
  two marker bytes, the flags, then B33's eight switch bytes), read and written outside the checksummed sequence, so
  a models.dat from before B32 loads as it always did, and a build before B32 never looks at them. The sequence of
  the block itself is untouched: nothing moved, nothing changed size.
- The pre-flight motor check (CheckMotorOff) and the Channel 9-12 reader accept switches 5-8.
- A switch edit now saves the transmitter block at once (it used to wait for the next switch-off).
- Help texts SWITCHES, ONESWICH and INPUTS say all this.

**What changes in an existing setup: nothing.** The jobs belong to the transmitter, not to the model, and every job
stays on the switch it had. Only when a job is moved onto a front switch:

- that switch goes on feeding its channel's input (5-8). If the channel is in use, give it another input on the
  Inputs page, or an unused one;
- a Version 1 transmitter, or this one on a build before B32, reads a job on a front switch as a switch that does not
  exist: Safety reads as permanently on, Banks stays on bank 1, and with the Bank & Motor job there the motor stays off. The jobs are
  the transmitter's own and are not in a model file, so a model copied to another transmitter is unaffected.

A top-edge switch driving a channel is unchanged: give it the job "Channel 9" (to "Channel 12"), then on the Inputs
page give the channel that input number.

## The Models page in two colours (screen files, 5 Oct 2026)

Malcolm: "the heading Models should become Models Loaded. And the heading Backups should become Backup Files ... the
left-hand side should adopt a colour for the headings and the buttons and the models, which looks unified. The
right-hand side, which handles the backup files and functions connected with them, should also use a unified colour,
but a different one." Done as hmi/colour_models_page.py: the left side (the models in the transmitter) in blue, the
right (the backup files on the card) in amber: each heading a solid strip in its deep colour, its list bordered in it
on a pale tint, its buttons the pale tint. The middle column, the picture, the name and OK are as they were. Page
file only: no new firmware.

## Lists centred again (screen 1.9.10, 5 Oct 2026)

Malcolm: "The model names and the back-up file names in version one were centred rather than left justified, which
I think I preferred." Every scrolling list (the Models page's two, the log files, the bank names, the rates, the
model IDs) centres its rows again, as the Nextion's wheel did; a name too long for its box still ends in "...".

## The Front screen setup page's row (screen 1.9.9, 5 Oct 2026)

Malcolm: "The three remaining buttons now look as if there's one just missing! I think they should be evenly spaced
and perhaps a little larger." Box sizes, Stays lit and OK are now three equal buttons across the width, as the front
screens' own row is (250 wide, where the old four-slot row had them 180).

## The front screens: the buttons choose, nothing else (screen 1.9.8, 5 Oct 2026)

Malcolm: "The When: Never etc button I think ought to go because we just hit a button to swap." Gone, and with it
the rule behind it: until now a take-off or a landing put the rule back ("When: flying" showed the defined screen in
the air and the original on the ground, whatever had been chosen). Now the front page's "Defined screen" and the
defined screen's "Original screen" are the whole story: the choice stays, through take-offs, landings and switching
off, until the other button is pressed. A transmitter that has never chosen shows the original. The Front screen
setup page's bottom row is Box sizes, Stays lit, OK. The old setting is still written and read, so that older and
newer screens read each other's settings; nothing looks at it. Help texts FLIGHT, APPEAR and FRONT say so.

## The exchange from a Version 1 transmitter (V2 B31, 5 Oct 2026)

Malcolm: "I just tried to send a model memory from a V1 transmitter. Unfortunately, it failed." Four packets came
(112 bytes), then the V1 sender said "not ready". B27's four-byte ack was the cause: a Version 1 sender reads one byte
of each ack, and the nRF24 keeps a partly read ack in its receive FIFO, which holds three; after three acks it was
full, the fourth could not land, and the sender's radio gave up. So "a Version 1 sender reads the first byte as ever"
was wrong on the real chip. A B27+ receiver now answers a Version 1 sender with the one byte, as Version 1 always
did, and a B27+ sender with the four; it knows which from the first packet, so the first ack payload is loaded after
that packet is read. Everything else of B27 stands.

## The scores' blue (screen 1.9.7, 5 Oct 2026)

Malcolm: "the score has a coloured background, which I haven't seen before!" The score boxes take their colours from
the front page's global variables, which the main board writes once at its own power-on (black). An update restarts
only the screen; the write was lost, and since 1.9.4 a never-written global reads as its page file has it: 214, an old
blue from the Nextion days. Two things: the last values written to global variables are now kept in the screen's RTC
memory through its own restarts, as the model's picture name is; and the front page's starting value is black anyway.

## The clock (V2 B30 + screen 1.9.6, 5 Oct 2026)

Malcolm: "the real-time clock ... occasionally simply refuses to give us any time and has to be reset ... when we
boot up we check that we can see the time and if not send the real-time clock a reset ... we could use our access to
the Internet to set the time correctly automatically."

- **At power-on** the clock is asked for the time. If it does not answer, the I2C bus is clocked clear (nine pulses
  with the bus released, then a stop: the standard cure for a chip left half-way through a byte by a brown-out) and
  it is asked again. The front page then says so: "The clock had stopped answering and was started again. The time
  is put right by itself from WiFi, or from a phone." (or "The clock does not answer" if it still will not).
- **From the internet:** whenever the screen is on a network it asks SNTP for the time, in the UK's time zone, summer
  time and all, and gives the main board the word TIME=<local seconds>; the main board sets its clock by it when ten
  seconds or more adrift, exactly as it does with a phone's time through the receiver. Again every hour. A clock that
  does not answer is written all the same: the write is what starts a halted one.

## The model's picture kept; the log folder tidied (V2 B29, 5 Oct 2026)

Malcolm: "occasionally when I returned to the front screen, the image for the model has been forgotten or cannot be
read." The transmitter asks the screen whether the picture is there (findfile, then get sys0) and gives it 500 ms to
answer. It asked right after loading the front page, and a page just loaded, with the front screen's boxes to draw
and a picture to read, sometimes answered later than that; silence was taken for "no", and the name was replaced by
"Noimage" for good. Now only a definite "no" loses the name; silence keeps it. The question is asked where the name
can have changed (a model loaded, a picture chosen), before a page is loaded, with a second to answer; the front page,
and a model regained after a lost link, just show the name they have, with no question and no wait.

Malcolm: "there is a maximum number of log files which I allowed for when setting up the arrays. I made no provision
for what happens when this is exceeded." The list has room for 96 and a day's flying makes one log, so the newest
dropped off the list after a season. At power-on, before the radio starts, the log folder is tidied: more than 90 of
them and the oldest go (by the date in the name; NO_CLOCK.LOG first), down to 80. LOGFILES.TXT says so.

## The phone's hotspot without being asked (screen 1.9.5, 5 Oct 2026)

Malcolm: "in the bedroom, the Wi-Fi is very weak. The last update, it's been ages, trying to connect to house and never
did. Eventually I forced it to join my phone's hotspot ... perhaps it could have tried automatically after a timeout
on its attempt to connect to house?" It tried: after 12 s it looks around and tries the strongest network it knows -
but a quick look shows only what beacons loudly, so it saw the house's network (too weak to join) and nothing else,
and tried the house again, and again. Now a network it knows that the look did not show is tried all the same, by
name, before the failing one is tried again: a phone's hotspot answers a direct call. A radio that says "no such
network" is not waited for; every step of the automatic joining goes in the boot log; and the update's "No WiFi"
note says to open the phone's hotspot page. Simulated in test_device: joined in 17 s where it never was.

## Pong's scores (screen 1.9.4, 5 Oct 2026)

Malcolm: "the score is missing at the top" - then, after a restart, "now the score is visible!! But the digits are
clipped at their bottom." Two things. The score boxes take their colours from FrontView.ForeGround, which the main
board tells the screen once at power-on; when only the screen had restarted, that was unknown and read as 0: black
digits on black. The screen now reads a never-written global as its page file has it, as a Nextion does; every page
that reads another page's variable gains the same. And the court's layer began 12 px above the court, over the bottom
of the score boxes: it begins just under them now, and a paddle pushed beyond the court's lines slides behind the
frame instead of over the scores or the buttons.

## Pong, smoothly (V2 B28 + screen 1.9.3, 5 Oct 2026)

Malcolm: "I provided a little game of pong! It works, but it's not very well optimised, particularly for this new
screen. I wonder if you can optimise it better so that the ball appears to move a little more smoothly?" The game
stays on the main board (the sticks, the physics, the scores, the sounds). It used to draw the court itself: nine
drawing commands a frame, a hundred frames a second, erase then draw. The screen shows a page at most 40 times a
second and holds a burst back until it has all arrived, so the ball moved in lumps and flickered. Now the main board
sends one line a frame, "pong=x,y,ly,ry", and the screen draws the court in a layer of its own: in memory, shown at
once, with the ball and paddles gliding between the main board's 5-pixel steps (each pass draws where they were
15 ms ago, between the two frames either side of that moment). A yellow ball with a rounded edge, 6-pixel paddles, a
dashed centre line. The scores, OK and Help are the page's, as before. The two halves go together: a B28 main board
with an older screen shows an empty court.

(From this release the transmitter is called V2. The folders and the update address stay as they were.)

## Model exchange hardened (B27, 5 Oct 2026)

Malcolm: "One of my favourite features of Ldrc is the copying of model memories to another transmitter without wires
or moving sd cards! But I think my 'protocol' is not really bullet proof - yet ... we MUST remain compatible with
version 1." Everything Version 1 reads on the air is as it was; B27 uses the bytes Version 1 never reads:

- **Packet 1, byte 21:** the protocol (Version 1 sends 0, B27 sends 1); **bytes 22-23:** a CRC-16 of the whole file.
- **Data packets, bytes 28-31:** the packet's number and its complement (Version 1 stores only the 28 bytes of data).
- **The ack:** B27 answers with four bytes (1, 'B', the count stored so far); a Version 1 sender reads the first byte
  as ever. A B27 sender shows the count in its debug print.
- **The receiver**, from a B27 sender, drops a packet sent twice, gives up on one out of order ("lost sync") and checks
  the whole file before writing. From a Version 1 sender it takes the file as before.
- **Local, whoever sends:** the receiver gives up after 3 s without a packet (it used to wait for ever); the file goes
  to the card as ~RECV.MOD, is read back as a model, and only then put over the old one (a bad transfer used to destroy
  the old file first); no padding is written; the name is read with a 15-character limit, and a sender refuses a
  longer name; the "Waiting N..." text is written once a second, not a thousand times.
- Sender messages tell "not ready" from "stopped answering".

Not yet tried between two transmitters: Malcolm has the pair.

## Cancel no longer starts something else (screen 1.9.2, 5 Oct 2026)

Malcolm: "If I press cancel after invoking a function, such as delete a file or send a file, I end up going round
in an endless loop of more and more cancels ... Each press of cancel seems to invoke an unasked for function!" The
popup's OK and Cancel print on press, so the main board loads the Models page while the finger is still down. The
screen kept the pressed component as a place in the page's list, and on the lift ran the release script of whatever
sat at that place in the new page's list: Backup, Delete, Receive, the picture chooser. Each of those asks a question
with a Cancel, and round it went. A page that changes under the finger now drops the press, as a Nextion does.

## Frame rate (B26 + screen 1.9.0, 4 Oct 2026)

Malcolm: "Please add another box option 'Frame rate'." The frame rate (packets a second) was only ever shown on the
Data page. B26 writes it to the front page as "pps" once a second while a model is connected (GetFrameRate); the page
has no such box, but the 5-inch screen keeps every value the main board writes, and the front screen's new "Frame
rate" box reads it. "no model" without a model, "--" until the first second's count.

## A switch the finger flipped comes back with its page (screen 1.8.9, 4 Oct 2026)

Malcolm: "On the Wireless buddy screen, on return from 'select channels to pass to buddy' master gets turned off even
if it was on." The main board goes back to the buddy page without sending the switches (BuddyChViewEnd), relying on
the Nextion's global components to keep their values. The screen keeps values the main board writes, but a switch
flipped by a finger (or a slider moved, or a row picked in a list) was not remembered, so the page came back with the
main board's last write: master off. Now every value the finger changes is remembered like a write.

## A picture asked for again; the battery boxes the right way up (screen 1.8.8, 4 Oct 2026)

Malcolm: "just occasionally, when I select a new model, which has an image, when I return to the front screen, it
says there's no image. I can reselect it and then it's okay again." A box is drawn again only when something in it
changes, so one failed read of the card (SPI, 40 MHz: the odd one fails) left "no picture" standing. The picture is
now asked for again, up to eight times 600 ms apart, and each failure is logged with its reason (the boot log).

And: "the transmitter battery per cell voltage and total voltage seem to be the wrong way around." The cell voltage
was the big number with "per cell  8.18 V" below, which read as if the total were per cell. Now the pack is the big
number and "4.09 V per cell  100 %" sits below, as the front page says it.

## The screen you were using comes back (screen 1.8.7, 4 Oct 2026)

Malcolm: "when I boot up, it always starts with a defined front screen, even if I had been using the default when I
switched off. I think it should boot up with whichever I was using last time." The choice of the moment (Original
screen / Defined screen) is kept with the front screen's settings (a token " m:1" / " m:2"), written when it is made
(when the wire is quiet, never in flight) and cleared, as before, by a take-off or landing. Older screens ignore the
token.

## The front screens' buttons (screen 1.8.6, 4 Oct 2026)

Malcolm: "The front screen buttons at the bottom ought to say Transmitter / Original screen / Model, or Transmitter /
Defined screen / Model." Done, on both: the original front page's row is three equal buttons now (38 to 765), with
"Defined screen" in the middle; the pilot's own front screen has "Original screen" in the middle. Help texts follow.

## Blue LED while updating (B25, 4 Oct 2026)

Malcolm: "the other convention I forgot to mention is the 3-colour LED: RED means trying to connect. GREEN means
connected. BLUE means busy and not even trying to connect. Hence when we are updating the firmware etc. that LED
ought to be blue." While the screen has the link open (the transmitter's update, its help files, the pilot's files
copied or put back) the radio is idle and the LED is now blue (LinkMode.h); the main loop puts red back when the link
closes. The receiver's update goes over the radio with a model connected, so green stays right there.

## OK at the bottom right (screen 1.8.5, 4 Oct 2026)

Malcolm: "For consistency with the rest of the system, let's rename the button OK and put it on the right, which is
where all the other OK buttons are. 'Same as screens' can move over to the left. And if there are other screens where
the accepting and departing from the screen is not an OK bottom right, then I think it should be." Every page of the
screen's own now leaves by OK at the bottom right: a box's theme page (Same as screens on the left), the box chooser
(Theme on the left), the box sizes, Appearance, the WiFi list and a known network's page, a photo from a phone, and
the versions list. Cancel stays where a job is being stopped (joining a network, fetching an update).

## Themes (screen 1.8.4, 4 Oct 2026)

Malcolm: "I don't think we need both panels and text because the text is displayed within the panels. So perhaps the
subheadings are not needed. And I don't think we need 'hints look like this'. We have here 12 themes that can be edited
each with a foreground and background colour. A further six are appearing below, and I don't think these are needed, and
I'm not sure what they do! Perhaps the original 12 that we can edit are sufficient." And: "Perhaps it's good to call
them themes rather than colours, because each has two colours."

- **Themes:** twelve, each a panel colour with its own text colour. The Themes page shows twelve big swatches, each
  number in its theme's text colour on its panel colour; no headings, no hint line. One theme is the screens'.
- **Edit themes:** touch a theme, then 'Panel colour' or 'Text colour' and the bars. The six separate text colours are
  gone: a text colour belongs to its theme.
- **Front screen boxes** take a theme ('Theme' in the box chooser; 'Same as screens'). Settings from before are read:
  a box's panel becomes its theme.
- The screens' setting from before is read too: the panel colours as they were, the screens' text colour kept on the
  screens' theme, the other themes with the text colours they came with.
- Appearance's button is 'Themes'; help (APPEAR.TXT, TXSETUP.TXT, FLIGHT.TXT) says themes; COLOURS.TXT (never shown) removed.

## "Example text" (screen 1.8.3, 4 Oct 2026)

Malcolm: "I think it's working well now, bravo!! I suggest we should change 'Words  a hint' into 'Example text'." Done:
the sample in Edit colours shows Title, Example text and Model name.

## The bars away from the edge (screen 1.8.2, 4 Oct 2026)

Malcolm, on 1.8.1: "the three sliders are very close to the right hand edge of the screen, which makes it difficult to
slide it all the way to the right ... putting their descriptor words on the other side". And: "when I press okay, the
selected text colour sometimes fails to appear as the colour in use on that selected colour number."

- The bars now run from 400 to 682, their names to their right.
- A reading far from the finger's last place is not followed unless the next reading agrees: the touch chip gives the
  odd stray point, worst at the edge of the glass, and the last reading before a lift decided the colour. The likely
  cause of a colour that was not the one dialled; not seen on the Mac, to be confirmed on the transmitter.

## Edit colours keeps still (screen 1.8.1, 4 Oct 2026)

Malcolm, on 1.8.0: "editing the panel colour works very well. But when I edit the text colour, things go very strange:
The background colour all over the screen changes as I edit ... the colour of the text in the example box should change
to match what I have selected, but the background colour should not change at all." Two causes:

- The page repainted itself in a panel just made only at the next touch of a swatch, so a panel edit landed as a
  whole-page colour change when "Text colour" was pressed. Edit colours now keeps the colours it opened with; the work
  shows in the sample and the swatches, and the Colours page takes it at OK.
- The sample's ground (and the edited swatch's) swapped to a grey whenever the colour stopped reading on the panel, so
  it flipped back and forth along the colour bar. The sample now always sits on the screens' panel, reads or not; the
  swatch's grey is chosen when the colour is picked and kept. The numbers on the panel swatches are plain black or
  white while editing, so only the colour being made moves.

## Appearance (screen 1.8.0, 4 Oct 2026)

Malcolm: "Background and colours, and flight screen, are very closely associated, and yet they are separated on the
transmitter set up screen. I think they merit their own subcategory: appearance. Also, I think flight screen should be
renamed front screen." And: "Editing the text colour does not seem possible yet, and I'm not sure what you mean by
quieter words. The model image is still not showing in more than one box."

- **Transmitter setup > Appearance:** one button where Background was, opening a page of three: "Background picture"
  (the main board's own page: its old button is pressed for the pilot, out of sight), "Colours" and "Front screen";
  Back, and Help at the top right (APPEAR.TXT, new). Each comes back to Appearance when it is done. Transmitter updates
  is two wide again, on one line. The Background page loses its Colours button (one row, as before 1.7.0).
- **Front screen:** the flight screen's new name, on its pages and in the help (TXSETUP, FRONT, FLIGHT, COLOURS).
- **Edit colours:** sliding the colour bar did nothing to white (no strength) or black (no light), so text colour 1
  (white) seemed not to edit. The colour bar now gives a colour without strength or light some of each. The bars are
  named on the page: Colour, Strength, Light. The sample's grey words are "hints", not "quieter words".
- **Two picture boxes:** on the Mac the picture shows in every box. The box chooser's "Model" (the model's name, next
  to "Model image") is now "Model name", the likely cause of the second box showing the name, not the picture.
- How the Appearance page goes and comes back (the main board changing page, a blank screen, flying, a page that never
  comes) is in lib/LdrcTheme and tested on the Mac (test_theme: 1108 checks).

## The picture in every box (screen 1.7.9, 4 Oct 2026)

Malcolm: "The image does appear! But I noticed if I put it into two boxes, I only get the image in the first." (So the
1.7.7 fix for the picture box after an update worked.) On the Mac every box showed it; on the transmitter the card was
not read a second time. The picture is now read once into memory and every box that shows it draws from that copy;
it is forgotten when the flight screen goes, so a new photo of the same name is read afresh.

## Colours by number (screen 1.7.8, 4 Oct 2026)

Malcolm: "It might be better to give our colours numbers rather than names. Because if I define green to be blue
instead, the name will look a bit wrong!" The swatches on the Colours page, in Edit colours and on a box's colour page
show numbers: panels 1 to 12, text colours 1 to 6, each in a colour that reads on it.

## Text colour button, and the picture box after an update (screen 1.7.7, 4 Oct 2026)

Malcolm: "Model image does not yet appear in the box. The defined colours area is good, but it lacks a button to define
the text colour."

- **Edit colours:** two buttons above the bars, "Panel colour" and "Text colour", say which is being made and switch
  between them (each goes back to the one last touched); touching a colour still picks it too.
- **The picture box:** the screen forgot the model picture's name at its own restart (after an update) until the main
  board showed its front page again, so the box (and the setup page's) had nothing to show. The name is now kept in RTC
  memory through our own restarts (as the page to come back to is). Not seen failing on the Mac, so not proven on the
  transmitter: a box that cannot find its picture now says which ("Raw420: no picture").

## One set of colours, made on the Colours page; the model's picture in a box (screen 1.7.6, 4 Oct 2026)

Malcolm, with a photo of the Colours page on the transmitter: "It works beautifully! But I had thought the option to
define the colours would occur on this screen so that it can affect all of the backgrounds, and these options would
simply be reused for the individual boxes on the defined front screen." And: "can we add to the available box options
'model image'".

- **The Colours page holds the colours:** twelve panel colours and six text colours, now eight dark panels plus red,
  white, yellow and sky, and white, cream and lemon plus black, burgundy and navy for text. **Edit colours** there
  changes any of the eighteen to any colour (colour, strength, light: three bars that follow the finger; a sample page
  shows it; Cancel, Defaults, OK). One panel and one text colour are the screens'.
- **Light screens work:** on a light panel the model's name takes the text colour (yellow would not read on white),
  the quieter words and the strip are worked out from the colours, and the text colours that suit a light panel are
  shown on a light ground on the page.
- **The flight screen's boxes reuse them:** touch a box, then Colour: the twelve panel colours and six text colours,
  the box as it will look beside them, Same as screens, Done. A box given only a colour takes the screens' text colour
  where it reads, else black or white. The flight screen's own Edit colours page (1.7.5) is gone; its choices are read
  as the same colours where they exist.
- **Model image:** a new thing for a box - the front page's own model picture, as big as the box allows, the model's
  name above it.
- Settings: the screens' colours "t2 P I" (+ the pilot's own colours when changed; 1.7.0's names still read); a box's
  colours "b:F.I,...".
- Navy and white: all 183 page pictures of the scenarios byte-identical to before.

## Colour pairs of your own (screen 1.7.5, 4 Oct 2026)

Malcolm: "We have several 'mild' colour options that are not very dissimilar. I'd like to use some brighter options - eg
red with white text; white with burgundy text... but we mustn't have too many options... Hence can we have an area that
allows our selection of colour options to be itself defined from infinite colour options?"

- A box colour is now a pair: the box and its words. Still twelve to choose from when a box is touched, each shown as
  "Aa" in its own two colours. The defaults: six dark with white words (navy, teal, forest, wine, plum, black) and six
  bright (red with white, white with burgundy, yellow with black, sky with navy, green with black, silver with black) -
  every pair 5:1 or better.
- **Edit colours** (beside Done when a box is touched): the twelve pairs on the left, the chosen one as a box on the
  right, Box / Text for which of its colours to change, and three bars: colour (the rainbow), strength (grey to vivid),
  light (black to bright) - any colour at all. The bars follow the finger. Cancel puts the twelve back, Defaults gives
  the twelve as they came, OK keeps them.
- In a light box, "ON" and "--" take the box's own text colour (green and grey would not read on white or yellow);
  amber and red still take over a box whose value needs a look.
- Settings: "c:" now numbers the pairs (1.7.4's colour names still read, as the pair with that box colour); "p:" holds
  the pilot's own twelve, written only when they differ from the defaults.

## A colour for each box (screen 1.7.4, 4 Oct 2026)

Malcolm: "When clicking a box to define its contents, can we also pick a colour for that box?"

- Touching a box on the setup page now offers its colour too: the twelve panel colours of the Colours page in a row
  under the things it can show. A colour is kept at once and the page stays (then a thing, or Done). The box's own is
  marked. Picking the Colours page's current panel colour makes the box follow the Colours page again.
- Every writing colour reads on every one of them (they are the Colours page's dark panels); amber and red still take
  over a box whose value needs a look.
- Settings: a token of its own at the end ("... c:,teal,,,wine,,,,"), so a screen before 1.7.4 reads the rest as
  before and ignores it.

## Use defined, and Help on the flight screen (screen 1.7.3, 4 Oct 2026)

Malcolm: "On the original screen let's add 'use defined' as a middle button and on the defined let's add help button
top right."

- **Front screen:** "Use defined" in the middle of the bottom row, between Transmitter and Model. The link (the word
  "Connected" or "Sending Parameters ..." and the green quality bar) moved up into the band just above the buttons, side
  by side, the bar out to the Model button's right edge; the buttons came down 4 pixels. Same boxes, same names: the
  main board writes them as before.
- **The choice now lasts:** "Use original" keeps the front screen until its "Use defined" is pressed, or until the next
  take-off or landing (then the When rule again). No more ten-second return. "Use defined" works on the ground too, and
  with When: never.
- **Help** at the top right of the flight screen, as on the front screen: its own help file, FLIGHT.TXT (new).

## Flight screen buttons (screen 1.7.2, 4 Oct 2026)

Malcolm: "When flying with newly defined screen, any press returns to default. Instead, let's include 'use original' as
an option, and on the defined front screen add the 'model setup' and 'transmitter setup' buttons."

- Three buttons along the bottom of the flight screen: Transmitter setup (left, as on the front screen), Use original
  (the front screen for ten seconds, longer while it is being touched), Model setup (right). A touch anywhere else does
  nothing. The two setups press the front screen's own buttons for the pilot (b0 "Transmitter", b1 "Model": the main
  board hears exactly what it always hears); never while the screen's link is busy with the main board.
- The boxes give up 56 pixels at the bottom for the buttons; every layout still fits (host tests).

## Box sizes on the flight screen (screen 1.7.1, 4 Oct 2026)

Malcolm: "It would also be great if a user could define the relative sizes of these boxes as inevitably some will be
more important. Box size should be linked to font size."

- **Box sizes:** the setup page's "Boxes: 6" button became "Box sizes": twelve layouts, each shown as its boxes - one
  box, two, four, six or nine equal ones, one big with two, four or six small, one wide with three or four small, two
  big with three or four small. Box 1 is always the biggest; what each box shows is kept when the layout changes (a box
  beyond the new layout's keeps its choice for a bigger one). Settings "f2 w1 big4 s1 ..."; the old "f1 ... b6 ..." is
  still read.
- **Numbers grow with their box:** each box's number is as big as the box allows, up to three times the 64-pixel font
  (192 pixels), drawn from the font's own smooth letters (scaled, made once for each size and kept). The size comes
  from the widest value the box can expect ("88:88" for the timer, "8888 RPM" for the head speed), so it does not jump
  as the value changes. Boxes of one size show their numbers at one size; words (bank, model) as big as their box allows
  but never bigger than the numbers beside them. A big box's name and small line are bigger too.
- Host tests: every layout inside its area, no overlaps, box 1 the biggest, 92 % of the area used; sizes with
  made-up fonts (1113 checks in all).

## Colours and centre bars (screen 1.7.0, 4 Oct 2026)

Malcolm, in the morning: "Because the dark blue and white are becoming ubiquitous around this firmware, let's make
these colours user-definable somewhere." And: "your style of making the channel bars move out from the centre ... should
be imitated on the default front screen as well as the channels screen."

- **Colours:** Transmitter setup > Background and colours > Colours. Twelve panel colours (Navy, Royal, Slate, Teal,
  Forest, Olive, Brown, Wine, Plum, Grey, Midnight, Black) and six text colours (White, Cream, Lemon, Mint, Sky,
  Silver). The page is drawn in the colours as they are touched; OK keeps them, Cancel leaves things as they were.
  Only dark panels and light text are offered: all 72 pairs read well (contrast 5.8:1 or better) with everything that
  keeps its own colour - the buttons, the white boxes you type into, yellow, red and green words, the pictures.
- **How:** the restyled pages use two navies nothing else uses (panel 0x114A, strip 0x08A6). When a page is loaded,
  a component whose background is one of them follows the chosen panel colour, and its white and light grey words the
  chosen text colour (lib/LdrcTheme). The main board is not involved and nothing new crosses the wire. The flight
  screen and the screen's own pages (WiFi, updates, model pictures, the link panel, messages) take the same colours.
  Navy and white draw every page exactly as before (all 197 test pictures compared).
- **Centre bars:** the channel bars on the front screen and the Channels screen grow from a middle line, as on the
  flight screen. The bar's end is where it always was: only where the colour starts has changed.
- Teensy unchanged (still B24); help texts: TXSETUP, COLOURS (rewritten: the old one described RGB sliders), CHANNELS,
  FRONT.

## The flight screen (screen 1.6.0, 3-4 Oct 2026)

Malcolm: "could you create a user definable alternative front screen? This screen could be put up instead of our
default front screen while flying containing those items of information that the user has selected."

- **What it shows:** 4, 6 or 9 boxes, each the pilot's choice of timer, flight battery, transmitter battery, link,
  head speed, ESC temperature, current, capacity used, bank, rate, motor, clock, model, or the channel bars
  (1-8, or all 16 in two columns: each bar grows from a centre line, normal travel reaching the side; Malcolm,
  10-03: "Please make one of the front screen options 'Channel bars' (first 8 or all 16)"). A strip along the top:
  the model, the bank, the time. Numbers are big (64 pixels); a box turns amber or red when its value needs a look
  (battery 40 % / 20 %, link 75 % / 50 %, ESC 80 / 95 degrees); "--" when there is nothing to show.
- **When:** while flying (the main board's own rule: safety off, or the motor on where no safety switch is defined),
  always in place of the front screen, or never. A touch shows the front screen for ten seconds (longer while it is
  being used). "Stays lit" keeps the screen saver away while it shows.
- **Warnings stay seen:** the front screen's BATTERY LOW and a lost link in flight turn the strip red; the power-off
  countdown (TURN OFF?!) takes the flight screen away so the front screen's countdown shows (until 1.5 s after the
  last second is written: the words stay in the box when the button is let go). Stays lit also for a minute after
  the link goes, and while armed.
- **Setup:** Transmitter setup > Flight screen: the screen as it will look, live. Touch a box to choose what it
  shows; When / Boxes / Stays lit; OK. Kept in the screen's chip, written only when the wire is quiet and never in
  flight.
- **The main board does nothing new.** The flight screen is made of what it already sends to its front page, and
  drawn by the screen on its own layer ("the Teensy flies, the screen talks"). Nothing is sent to the main board but
  the usual "someone is here" word every 20 s.
- Code: lib/LdrcFlight (host-tested, hmi/test_flight), src/flight_draw.h, src/flight_source.h,
  src/flight_device.h; the Mac renderer draws it too (`@flight`, `@flightsetup` in hmi/render_host).
- **Teensy B24 (display only), found on the way:** on a Rotorflight model the front screen's Warning box showed the
  ESC temperature ten times a second, so a low battery only showed whatever words were last in the box, and the
  battery check hid the box once a second (the ESC temperature blinked). Now a low battery puts "Battery LOW" in the
  box and the ESC temperature waits; with the battery fine, the box is hidden only when there is no ESC temperature.
  And the current ("Amps:") no longer overwrites the power-off countdown in the same box while the button is held.
- **Checked before release (a read-only review of the flight screen):** its own layer numbers (it had borrowed the
  picture chooser's, so the setup page's buttons would not have answered); taps settled over 80 ms like every other
  page of ours (one tap could have counted twice); the setup page goes when the main board leaves its page; the
  flight screen is in place before the front page is drawn (no flash on the way back); nothing of ours over a
  blanked screen (the screen saver, "Closing down ..."); a waking touch does nothing more.

## Tidied overnight (B23 + screen 1.5.6, 3 Oct 2026)

Malcolm, at bedtime: "The screens are good!! But some need tidying ... perhaps you might examine each for visual
imperfections." Every restyled page was rendered on the Mac by the screen's own drawing code
(`hmi/render_host` in the screen's project), filled with what the Teensy really sends (`hmi/scenarios`, written
from this code, worst cases included), and checked by eye and by `hmi/lint_pages.py`.

- **Screen firmware 1.5.6.** Sliders, the empty model-picture frame and other see-through parts show the card
  they sit on, not the background picture (red bands behind the sliders). A line too long for its box ends in
  "..." (long model and owner names). Centred words ignore trailing spaces ("Not used" sat 31 px left of centre).
  A box marked "fresh" starts from its page's own words at every visit (Set trim directions came back saying
  "... is defined!").
- **Pages.** Nothing clipped or touching the card's edge any more (Inputs Ch10-16, Telemetry, the bank-copy
  hint, GPS coordinates, the Rates page's channel names, Mixes' bank name, Rename on two lines); lists framed like
  the other white boxes; sliders grey and white like the switches; the yes/no question wraps and keeps a visible
  edge over the Models page; "File error!" can be seen on the Models page.
- **Page script repairs:** Failsafe All/None now save channels 9 and 10 (the script spelled them "sf9sg10");
  editing D gain on Governor (profile) brings up Save; Rates + reports its collective box; the bank-copy Governor
  switch greys its own label; no blank row in the bank-name lists.
- **Teensy B23 (display only):** Trims labels follow their sliders in stick mode 2; the countdown minutes box is
  white when the timer counts down; Max safe ESC current shows 0 rather than nothing; "No model ID found.";
  "Gear down" and "Gear up" the right way round.

Found and NOT changed (for Malcolm to decide): "Stop Bind" stays after a successful bind (main.cpp:300); after
the Switches page's OK, and on Batteries, a screen timeout returns to the wrong page; Help then back goes to the
front page from the channel pages; an empty macro shows "Aileron"; Rotorflight rates may be scaled for the
Rotorflight rates type whatever type is set (Actual); log files sort by day number; files of 1000 KB or more run
into their names in the Files list.

## The new look (screen files, 3 Oct 2026)

Malcolm asked for the three System pages to look better "without altering its functionality" (screen 1.5.4), then for
"the same clean style on the remaining pages". 44 pages now share one style: a navy title strip with Help at its right,
one navy card, and the buttons in four places along the bottom (Back, second, Next, OK). Every scrolling list shows
whole rows with a margin (screen 1.5.5).

**The pages behave exactly as before.** Each is restyled by a script from its original (`hmi/originals/<id>.json` in
the screen's project) and `hmi/pagestyle.py` checks it: every component keeps its name, id, type, events, keyboard,
rules and starting values; only places, sizes, fonts, colours and fixed words change.

- **Kept on purpose:** the Rotorflight colours (Roll, Pitch, Yaw, Collective; the olive headers) and the white value
  boxes, which the Teensy colours while it reads. The two bank-copy dialogs stay light, red for restore and green for
  backup, because their switches colour the labels black or grey.
- **Not restyled:** the front page, keyboards, splash, Pong, graphs, scan, calibration, sticks, gaps, the help viewer,
  the picture page (the chooser covers it) and the Models page (tidied before).
- **Fixed on the way:** Governor (global) showed "x10" labels with a broken sign (the "×" was lost when the HMI was
  turned into pages). They now read "x10", like "Hold timeout x10".
- **The Teensy's messages fit:** each "Reading values ..." box was measured against its longest message in the
  screen's own fonts (`hmi/fontw.py`).

Releases: "2.5.6 B22 (screen 1.5.5) new style 1", "... 2" and "... 3" (files only).

## Dark at power-on (screen 1.5.3, 3 Oct 2026)

Malcolm: "When turning on the transmitter, it flashes brightly before the front screen appears. I wonder if it could
start up with zero brightness and then fade in gently while the opening screen is in view?" The Teensy already does
that fade (setup: `SetBrightness(1)`, `page SplashView`, dim 1 to 99), but the screen lit itself fully at power-on and
showed its own start-up text until the Teensy's first `dim=`. Now the backlight stays off until that first `dim=`;
a restart of the screen alone (an update) fades back to the brightness it had (RTC memory); a screen with no Teensy
lights up by itself after 6 s.

## Model pictures: the screen's own chooser, and photos from a phone (B21 + screen 1.5.0, 3 Oct 2026)

Malcolm: "Can we add a feature that allows a user to add a photograph of a model easily, and adjust it on arrival so
that the dimensions and pixel count are ok?" And: "I put those images onto both discs, because the teensy was not able
to give me the directory from the Nextion and the Nextion could not display quickly from the teensy! ... you might be
able to find an altogether better way of managing the pictures."

- **One copy, on the screen's card.** `/images/<name>.565` (the release's) and `/images/mine/<name>.565` (the pilot's
  own, found first, never touched by an update). 320 x 200, RGB565. The Teensy keeps only each model's picture NAME
  (8 characters, as before); its own `/Images/` folder is no longer needed.
- **The chooser.** When the Teensy shows "Choose image" (ImageView), the screen covers it: thumbnails, 8 to a page with
  arrows, Help (the Teensy's own help, run from its hidden Help button), **Add photo**, **Delete** (the pilot's own
  photos only, and it asks first), **Cancel**, **OK**. OK answers `LDRCIMG <name>`, Cancel `LDRCIMG` alone. The answer
  is said again every 0.7 s until the Teensy leaves its page; it saves the model and goes back, as its OK did. A Teensy
  before B21 never answers: after 4 s the chooser steps aside and its old page is underneath.
- **Add photo.** A QR code for `http://<screen>/photo?k=<key>`. The key is made for each chooser and works only while
  it is open. The phone's page (`hmi/web/photo.html` on the screen's card): choose a photo, drag and pinch it into the
  frame, a name of 8 letters at most, Send. The PHONE makes it exactly 320 x 200 RGB565 (dithered) and sends it to
  `/photo/put`; the screen checks its size and header and keeps it as `/images/mine/<name>.565`. The chooser asks for
  the WiFi while it waits (as the update panel does), never while the radios must be off.
- **Code.** Screen: `lib/LdrcPics` (the thinking, `hmi/test_pics`: 153 checks), `src/pics_device.h` (card, thumbnails,
  drawing, web), `sd/hmi/web/photo.html`. Teensy: `ChooseImage.h` (`ChooseImageFromScreen`), the hook beside the
  receiver-update word in `main.cpp`, `LDRC_IMAGE_WORD` in `LdrcLink.h`. Help: `IMAGE.TXT` rewritten.
- **Proven the same evening** (Malcolm's first photo: the 1960 control-line Viscount). Then: "it briefly displays my
  old screen ... could then be erased from our memory?" **B22 + screen 1.5.1:** the screen opens the chooser inside
  `loadPage()`, before anything of the old page is drawn; the Teensy names the model and its picture BEFORE the page
  (`ImageView.t0.txt=`, `ImageView.exp0.path=`; the screen now keeps a picture named before its page is shown) and no
  longer lists `/Images` on its card. The old page is never seen.
- Then "about 2/3 of a second pause ... perhaps ... a little please wait banner?" **Screen 1.5.2:** the chooser's frame
  ("Opening...") appears the moment the button is released; the card's picture list is read by name only and kept; the
  thumbnails of the page it will open on are made in the background on RXOptionsView and ModelsView.

## Louder sound without distortion (screen 1.4.7, 3 Oct 2026)

Malcolm, on the first transmitter built with the new screen: the speaker distorted as the volume went up, yet the
same speaker on a Nextion had been louder and clean. Two causes:

- **The amplifier has less power.** The CrowPanel's NS4168 runs from 3.3 V (R10 fitted, R45 not). At 5 V its inputs
  would want 3.5 V, more than the ESP32's 3.3 V signals, so the board's own choice is the safe one. Its anti-clipping
  (NCN) turns it down smoothly when it cannot follow.
- **The screen bent the sound.** Screens 1.0 to 1.4.6 multiplied the clips by up to 3 (volume 100) into a limiter that
  squashed every sample that came out too big: 19 % of the sound at volume 20, 45 % at 100. That was the distortion.

Now the screen's gain is at most 1 and no sample is ever bent. The loudness is in the clips themselves, processed once
on the Mac by `hmi/loud_audio.py` (in the screen's project, used by `build_sd.py`): a 250 Hz high-pass (the small
speaker cannot play lower), a phase rotator, a gentle compressor and a look-ahead limiter, then the loudest sample at
-1 dBFS. Speech is 5 dB louder on average; clicks and beeps are left byte for byte. Volume 100 plays as loud as the old
50, clean. The same day Malcolm found it "extremely toppy": evening out the loudness had lifted the quiet consonants,
which are treble (8 kHz +4 dB), and the 250 Hz high-pass had thinned the voice. The release "2.5.6 B20 (screen 1.4.7)
warmer sound" (sound files only) cuts at 100 Hz instead, and after the limiter puts in a -6 dB treble shelf at 4 kHz
and a 9 kHz low-pass: every octave band within about 1 dB of the original clips. Then "less top, less distortion,
more volume": the release "darker sound" cuts treble from 2.5 kHz (8 kHz about 6 dB below the original) at the same
loudness, with gentler gain changes. Steady tones come out of the processing with 0.01 % harmonics, so the distortion
left is the amplifier's. The Nextion's speaker output gives up to 1.5 W from 5 V; this amplifier about 0.5 W from
3.3 V. A 4 Ω speaker of the same size doubles its power, within its rating. Then Malcolm found the edge by ear: "about
33% it's fine - but distorts if I go higher". The clips peak at -1 dBFS, so the amplifier runs out of room at about
half of full scale. Screen 1.4.8 makes volume 100 send what 30 sent before (`AUDIO_MAX_GAIN` 0.55): the whole slider
is clean, and the pilot sets it to 100. More loudness would need more limiting (`DRIVE_DB`: 13 instead of 10 gives 1 dB more, with three times as
much limiting) or more amplifier power.

## The slow update of 2 October, and what it was (B20 + screen 1.4.5)

Malcolm's update to B19 paused so long on "Installing" that he thought it had hung. The screen's record (/update/log.txt)
put the time not in the install but in sending the firmware: 99 s for 348 kB, where every earlier install took 6-10 s.
A speed test from the Mac (`teensy_ota.py put` of the same file) took 128 s with **121 requests repeated**, each after a
1-second timeout. The cause was mine: B15 copied the breadcrumb to the clock's battery-backed registers (SNVS) every
50 ms, and each write holds up the next access to the peripheral bus - long enough for the Teensy's serial port to drop
bytes from the screen. B20 writes the breadcrumb only when one crumb has lasted 2 s (what a hang looks like), once, and
clears it at a clean power-off: the same test then took **6.9 s with 1 repeat**. (B15-B19 also lost bytes from the
screen's touches the same way, and stalled the bus 20 times a second in flight: B20 is an important fix.)

Screen 1.4.5: a step of the transmitter's that lasts more than 3 s shows its seconds ("Waiting for the transmitter to
restart  (8 s)"), so it is never taken for a hang; and **Install again** on the "Up to date" panel puts every part of the
same release in again (Malcolm: "a reinstall option, so that we can install the same update more than once for our
tests") - files still go only where they differ, and firmware proven here needs no trial.

## Firmware that has proved itself here is not tried again (B18 + screen 1.4.4)

Malcolm: *"testing new firmware is good - but only needed for the first installation. After that we can KNOW it's ok
and not test that one again."* The 30-second trial only ever runs straight after an install; it would repeat only when
going back to an earlier version and forward again. Now `/FW/PROVEN.TXT` on the Teensy's card lists every firmware
that has passed its trial on this transmitter, by the CRC-32 of its package (a rebuilt firmware that kept an old name
is a different program and is tried like any other); `/FW/STAGED.TXT` says which package went in, so that the firmware
on trial can add itself when accepted. Installing a package on the list writes "confirmed" at once (whatever the
firmware's age: older firmware reads "confirmed" and starts no trial), and the screen sees it straight after the
restart and skips the wait. The comparison of how the model's settings are read still follows every install.
Only firmware accepted by B18 or later is on the list: older versions are tried once more when installed.

## The pilot's own files: copied first, never written by an update

On the Teensy's card the pilot's own files are `models.dat` (every model, **and the transmitter's own settings**: they are
its first 512 bytes), the model files he has exported, `/mod/*.MOD`, and the logs, `/log/*.LOG`.

- **No update writes or deletes any of them.** The release tool refuses a release that names one, the screen refuses
  such a list, and the Teensy refuses the write.
- **Before new firmware goes into the Teensy, a copy is made on the screen's card:** every file of the card's own folder
  (so `models.dat`, and a settings file too if one is ever added, whatever it is called), every `*.MOD` of `/mod`, and
  every `*.LOG` of `/log`.
  **If the copy cannot be made, no firmware goes in.**
- **A copy counts only when it has been read back from the screen's card** and agrees with the Teensy's checksum (a full card
  does not say so when a file is closed). `models.dat` is made sure of once more: the Teensy is asked for its size and
  checksum, and the copy is read again. A file that is listed and cannot be fetched stops the job. A folder that cannot be
  *read* is an error, not an empty folder. What is not copied (a file over 4 MB, a name the link cannot use) is said by name,
  on the green panel too.
- **Models and settings: a new folder each time**, `/teensy/backup/<number> <the firmware it ran>/`, with `about.txt`
  saying when and why. A copy is never written over an older copy. The newest 12 are kept.
- **Logs: one store that grows**, `/teensy/backup/log/`. They are many (110, 4.5 MB on Malcolm's card) and never change,
  so a log of which a copy of the same size is held is not fetched again: 163 s the first time, 16 s after that.
  A log is compared by size **and checksum**. A copy is replaced only by a file that *begins with all of it* (the log has
  grown). Anything else (smaller, or begun again under the same name) leaves the copy where it is, as `<name>.older`,
  `.older2` ...: a copy once taken is never removed.
- The green panel says so: *Your models, settings and logs were copied first: 145 files.*
- If a future firmware changes the format of the model files, going back to an earlier version will need the copy of
  the models made before that update: `restore`, below.

From the Mac (`ESP32-board2/board4/nextion-emulator`):

```
dev/teensy_ota.py backup            # a copy now: to the screen's card and to ~/Documents/LDRC backups
dev/teensy_ota.py sets              # the copies on the screen's card
dev/teensy_ota.py restore "0002 2.5.6 B6 29-09-26"    # models.dat and the *.MOD files of that copy, back onto the Teensy's card
dev/teensy_ota.py list /mod         # what is in a folder of the Teensy's card
```

`backup` also brings the logs to `~/Documents/LDRC backups/log` (only the new ones). A file on the Mac is never emptied or
written over by one that is not the same file grown: what the Mac held stays, as `<name>.older`.

`restore` sends `models.dat` and the `*.MOD` files of a copy that is whole (it has its `about.txt`), and only what differs.
Never the logs. **The transmitter restarts when the link closes**: what it held in memory is no longer what its card holds.
From the moment one of the pilot's files has been replaced it saves nothing (the power button included), so the settings
of before cannot be written over the ones put back. There is no restore button on the screen yet.

*Why that matters (found by review, 29 Sep 2026, proved on the real SdFat):* until 2.5.6 B7 the Teensy kept `models.dat`
open while the link replaced it. The save at power-off then wrote through the old handle, into clusters that by then
belonged to other files: `models.dat` could not be read to its end and a model file was damaged. `restore` had been run
once on the transmitter, with files that were "already the same", so nothing was written and nothing was harmed.

## WiFi: Transmitter > WiFi

The transmitter knows up to eight networks (the house, the phone, the club) and joins the best one it can hear.
**No network name and no password is in the firmware**: they are typed on the screen, once, and kept in the screen's chip.

| On the page | What it does |
|---|---|
| The list | The networks in range, the strongest first; the ones the transmitter knows come before the strangers. Bars = signal, a padlock = needs a password. Until the radio has looked, a known network says *Checking*; the one joined says *Joined* at once. |
| A touch on a new network | The keyboard: `abc`, `ABC`, `#+=` are three layers of keys, **Delete** goes on deleting while held, **Hide** shows stars instead of the password. **Join** wakes up at eight characters. |
| A touch on a known network | **Join**, **New password** (the router's password has changed), **Forget**. |
| **Look again** | Looks around afresh (a phone's hotspot that has just been switched on). |
| **WiFi off / WiFi on** | The pilot's own switch. (Whatever it says, the radio is off while it must be: below.) |

- A wrong password is said in words, and the transmitter goes back to the network it had.
- **At the field:** the phone's hotspot is a network like any other. Switch it on, **Look again**, touch it, type its
  password, once. From then on the transmitter joins it by itself when the house's WiFi is out of range.
  An iPhone must have *Maximise Compatibility* switched on (Settings, Personal Hotspot): the screen's radio is 2.4 GHz
  only, and the phone shows its hotspot to new devices only while that page of its settings is open.
- The page is the screen's own: it works on a new screen whose card is empty. "Check for update" offers **WiFi setup** when there is no WiFi.
- No picture of the screen can be fetched from the Mac while the keyboard is up; `GET /wifi/status` gives names, never a password.
- The list of networks is written to the chip as **one value**: after a power cut the transmitter knows the old list or the
  new one, never a name with another network's password. A network that refuses the password waits its turn, so the phone
  is joined although the house is stronger. One handshake that times out (a weak signal) is not a wrong password.

## When the screen's radios are off

**The pilot's rule** (Malcolm, 29 Sep 2026): *"Motor ON to kill wifi only if no safety switch was defined. If safety switch is
defined then safety off should kill wifi and ble irrespective of motor status."*

| A safety switch is | WiFi and Bluetooth are off while |
|---|---|
| defined | the safety is **off**, whatever the motor switch says |
| not defined | the motor is **on** |

The rule is decided in ONE place, on the main board (`RadiosMustBeOff()`, `FlightGuard.h`), and sent to the screen once a
second and at once when anything changes: `ldrcst=<bits>`.

| Bit | Means |
|---|---|
| 1 | the motor is enabled |
| 2 | the safety is off |
| 4 | a model is connected |
| 8 | a safety switch is defined |
| 16 | a model was connected less than a minute ago |
| 32 | **the screen's radios must be off** |

The screen obeys bit 32 on every page (until now it read the front page's "Motor is ON" text, so with another page showing
its WiFi stayed on in flight). At start-up its radio waits for the main board's word, or 8 s: a screen that restarts in
flight does not come up with its WiFi on. A main board older than 2.5.6 B8 says no `ldrcst`; the text is used as before.
The same rule shuts the file link on the Teensy's side (`LinkRefusal()`), whatever the screen believes.

## 29 Sep 2026: the passwords that went to the website, and what was done

The first screen firmwares (1.0.0 to 1.0.3) had the house's WiFi password and the phone's hotspot password compiled in
(`include/secrets.h`), and were published on messiter.com for the button "Check for update". They could be downloaded by
anybody from about 19:10 to 20:12 BST. Found the same evening while the WiFi page was being begun, and:

1. the five files were taken off the website (`dev/release_v1b.py purge`), each address proven to answer 404;
2. `release_v1b.py` searches every file for the texts of `secrets.h` at `stage` and at `publish`, and refuses.
   *The review found that this gate read only one form of line* (`#define NAME "value"` with nothing behind it, a name with
   PASS in it, 8 bytes or more). Now every string literal of the file counts, whatever its line looks like
   (`dev/test_release_gate.py`), every file below the staging folder is searched (the upload takes them all), and
   **the screen's firmware is built in a copy of its project that has no `secrets.h` in it** (`dev/out/screen_build`);
3. from 1.1.0 the firmware holds no network at all (the WiFi page, above); 1.2.0 also erases the copy of the last network
   that the radio's driver had kept in the chip since 1.0.x;
4. **owed:** the host's log (archived daily about 13:10 to `~/logs/` on the FTP account) shows who fetched those five files.
   Only the house's own address should be there. **Malcolm has decided (29 Sep, 22:40) not to change the passwords.**

## The workshop door

Everything the Mac can do to the screen (push firmware, put files, press buttons, replace the Teensy's firmware) used to
be open to anybody on the same network. Fine at home; not on a club's network.

- **The firmware that is published has the door shut.** It answers `GET /status` and nothing else, and takes no firmware
  from the Mac.
- **The pilot opens it on the screen:** hold the **top right corner** for three seconds while on the WiFi. A banner says
  *Workshop door OPEN on House*. It is open on that network only, and stays so across power cycles, until the corner is
  held again.
- A request that changes anything must carry the header `X-LDRC: 1` (the tools in `dev/` do).
- Bench builds (`pio run -e ota_dev`) have it open always. They are never published.
- From the Mac, through a door that is open: `curl -X POST -H "X-LDRC: 1" "http://<screen>/door?on=1"` opens it on the
  network the screen is on, and it is remembered. Done on a bench build BEFORE the transmitter updates itself to the
  published firmware, the door is open when that firmware starts. `on=0` shuts it.
- `GET /status` says `"door":true` or `false`.

## A new screen, a new transmitter

1. **The screen, once by USB:** `cd ESP32-board2/board4/nextion-emulator && pio run -e crowpanel50 -t upload`.
2. **A card** in the screen: FAT32, empty. At power-on the screen finds no pages, so there is no button to press:
   it opens the panel by itself. It knows no network yet: **WiFi setup**, choose the network, type its password, **Done**.
   The panel comes back and offers the files. **Install now**: 40 MB, a few minutes, then it restarts with its pages.
   (The one case in which the panel opens unasked.)
3. **The Teensy, once by USB:** `cd TXV1B/TransmitterCode && pio run -t upload` (B4 or later).
4. From then on: **Transmitter > Check for update**.

## Publishing a release (from `TXV1B`)

```
dev/release_v1b.py stage "what is new"   # builds both firmwares, collects every file, stages the release
dev/release_v1b.py publish               # uploads (files first, latest.txt last), reads EVERY file back and compares
dev/release_v1b.py status                # what is live, what is staged
dev/release_v1b.py latest "2.5.6 B3 (screen 1.0.0)"   # an earlier release becomes the latest again; then publish
```

- Bump `TXVERSION_EXTRA` (Teensy, `1Definitions.h`) and/or `SCREEN_VERSION` (screen, `src/main.cpp`): firmware is compared **by version text**.
  Different firmware under the same number is never offered to anybody.
- The files (help texts from `Help files for SD`, the screen's card from the screen project's `sd/`) are compared by content:
  change a file, stage, publish.
- The pilot's models and logs are never in a release: the tool refuses, the screen refuses, the Teensy refuses.
- The screen's own parser reads the staged release before anything is uploaded; what it would refuse is not published.
- On the site: `https://messiter.com/txv1b/release/` — `latest.txt` (what the screen reads), `manifest.json` (for people),
  `v/<release>/`, and `files/<CRC32>-<size>.bin` (every file once, under the name of its content).
- The site's certificate is checked against the roots in the screen's `include/ca_bundle.h` (Let's Encrypt, Sectigo).

## From the Mac, for development (from `ESP32-board2/board4/nextion-emulator`)

```
dev/teensy_ota.py hello          # who is there
dev/teensy_ota.py install        # new Teensy firmware (after: pio run, then TXV1B/dev/make_fw_package.py)
dev/teensy_ota.py help-files     # the help texts in "Help files for SD" to /help on the Teensy's card
dev/teensy_ota.py backup         # MODELS.DAT to ~/Documents/LDRC backups, dated
dev/teensy_ota.py rollback       # the previous firmware back
dev/teensy_ota.py confirm        # accept the firmware that is running (clears "rolledback")
```

`hello` is answered even while a model is connected: the Teensy says who it is and keeps the link shut.

Every job ends with one line: `DONE ...` or `FAILED at <stage>: <why>`.

## How the Teensy's firmware is replaced, and why it is safe to try

1. The new firmware travels as an ordinary **file** to the Teensy's card, in 1 kB blocks each checked by CRC-32,
   and the whole file is read back from the card and checked again.
2. `MODELS.DAT` is copied to the screen's card first. The firmware now running is copied to `/FW/PREVIOUS.BIN`.
3. The new image is written to the **upper half of the flash** and read back. Up to here nothing is lost
   if power fails or anything goes wrong.
4. With every interrupt off, a routine in RAM copies it over the program and restarts. About two seconds:
   **the only moment at which a power cut means "connect USB"**. The screen says *Do not switch off*.
5. The new firmware is **on trial**. Thirty seconds of running *as a transmitter* (its main loop; time
   spent serving files does not count) = accepted, by the Teensy itself. If it restarts three times
   without that (a crash, the watchdog), the start-up code puts `PREVIOUS.BIN` back by itself.
6. The screen does not take the Teensy's word at once: it checks the version after the restart, hands
   the transmitter back for the length of the trial, then asks again. An install therefore takes
   about 70 seconds and ends `DONE: the transmitter runs ...`, or says that the previous firmware
   came back.

What this cannot cure: firmware so broken that it dies before it has found its SD card, or a power cut in
step 4. Then: USB and the Teensy loader (the button on the Teensy), as ever. A Teensy cannot be bricked.

## The first time, and only then: USB

The firmware in the transmitter today knows nothing of all this. Once:

1. USB cable from the Teensy to the Mac.
2. `cd TXV1B/TransmitterCode && pio run -t upload` — PlatformIO with the Teensy loader app, as ever.
   (The command-line loader fails with "error writing to Teensy" while that app is running.)
3. From then on, `dev/teensy_ota.py install`.

## Where things are

| What | Where |
|---|---|
| The protocol (frames, CRC, package header), shared | `TransmitterCode/lib/LdrcLink/LdrcLink.*` — the master copy; `dev/sync_link.sh` in the screen's project copies it |
| The Teensy's file server (portable, tested on the Mac) | `TransmitterCode/lib/LdrcLink/LinkServer.*` |
| The Teensy's card, flash and start-up trial | `TransmitterCode/include/LinkMode.h` |
| Hooks in the old code | `main.cpp` (setup, loop, the knock in `ButtonWasPressed`), `Nextion.h` (`GetButtonPress`), `Utilities.h` (`KickTheDog`, `GetYesOrNo`) — each marked `V1B` |
| The screen's job engine (portable, tested on the Mac) | `ESP32-board2/board4/nextion-emulator/lib/LdrcLink/LinkMaster.*` |
| The tests | `ESP32-board2/board4/nextion-emulator/hmi/test_link/run.sh`, `hmi/test_update/run.sh`; the wire loses and damages bytes |
| Packages | `dev/make_fw_package.py` → `dev/out/TXFW.BIN` |
| "Check for update": the thinking (portable, tested on the Mac) | `ESP32-board2/board4/nextion-emulator/lib/LdrcUpdate/` |
| "Check for update": the panel, the downloads, the screen's own firmware | `ESP32-board2/board4/nextion-emulator/src/update_device.h` |
| The WiFi page: the thinking (portable, tested on the Mac) | `ESP32-board2/board4/nextion-emulator/lib/LdrcWifi/` |
| The WiFi page: the radio, the store in the chip, the drawing | `ESP32-board2/board4/nextion-emulator/src/wifi_device.h` |
| The button itself | `hmi/overrides.json` (`"+"`), event `ldrc update` |
| Releases | `dev/release_v1b.py` → `NewWebSite/public_html/txv1b/release/` (not in git) → messiter.com |

## Two changes to the old code worth knowing

- **`KickTheDog()` runs on the CPU's cycle counter**, not `millis()`. Flash work holds interrupts off for tens
  of milliseconds at a time and `millis()` stands nearly still meanwhile.
- **Serial1 has 4 kB more receive memory** (`addMemoryForRead`), for a whole frame.

## Status

**29 Sep 2026, evening: proven on the transmitter, from the Mac and from the button. It runs Teensy 2.5.6 B7 and a bench build of the screen ("dev"); the last release installed by the button was B7 with screen 1.1.1.**

| Test | Result |
|---|---|
| Knock at the old firmware (2.5.6 P) | no answer, plain message, not one frame sent, display undisturbed |
| First load of 2.5.6 B1 by USB | link open at once |
| Backup of `MODELS.DAT` to the Mac | 272 kB in 8.5 s, checksum agreed |
| 43 help files compared | 2.1 s; the 2 that differed were sent |
| Install B2, then B3 (from the Mac) | 70 s: sent, staged, swapped, restarted, on trial, accepted by itself |
| Install a build that hangs 8 s after start (`-DLDRC_TEST_FALL_OVER`) | three starts, then the Teensy put B3 back by itself; the screen said so |
| **First release published** (B3, screen 1.0.0: 284 files, 42 MB) | every file read back from messiter.com and compared |
| **Check for update**, first time | offered the files; 281 files compared on the card, none needed fetching, help files' mark written: *Update complete* |
| **Check for update** again | *Up to date* in under a second |
| **Second release** (B4, screen 1.0.1: version numbers, and the idle clock) | offered with both versions |
| **Install now** | 103 s from the button to *Update complete*: 2 files fetched (1.6 MB, 12 s), models kept, Teensy installed and through its trial (70 s), screen firmware written (8 s), restart, accepted |
| **By Malcolm's own finger** (screen 1.0.1 to 1.0.2) | 36 s from *Install now* to *Update complete* |
| The keep-awake, with a panel left waiting | the Teensy's screen saver (120 s) held off while the panel was fresh, then came as designed; a touch woke the screen, the panel still there |
| A screen build made to **fail its trial** (`ota_test_fail_trial`) | gave its place back after 75 s; the previous firmware started and said: *could not join the WiFi, the previous screen firmware (1.0.1) is back* |
| A screen build made to **fall over** 6 s after every start (`ota_test_fall_over`) | the boot loader put the previous firmware back at the next start, and that one said: *the new firmware (9.9.9-test) did not start* |
| **The WiFi page** (screen 1.1.0), tried from the Mac with the remote finger | the list in 3 to 7 s, House *Joined* first; a **wrong password** on House: *Not joined, the password was not accepted*, and back on House by itself 2 s later; the **right password** typed on the screen's keyboard, hidden: *Joined* in 3 s; remembered in the chip |
| The network of the firmware before (1.0.2) | taken over at the first start of 1.1.0: the transmitter never left the house's WiFi |
| A picture of the screen asked for while a password could be read in the box | refused (423) |
| **Release B6 + screen 1.1.0** installed by the button | 155 s: Teensy B4 to B6, screen to 1.1.0 (no network in it), the setup page with its WiFi button fetched as a file; *Update complete* |
| The firmware as served by messiter.com, fetched from outside | the checksums of the description; no password in it |
| **The pilot's files copied first** (release B7 + screen 1.1.1, by the button) | 35 files in 20 s before the firmware went in: `models.dat` (272 kB), 32 model files of `/mod`, 2 small files; then B6 to B7 and screen 1.1.1; 124 s in all; the panel said so |
| The same files fetched again AFTER the update and compared on the Mac with the copy made before it | all 35 byte for byte the same |
| **The logs copied too** (bench build) | 110 logs, 4.5 MB: 163 s the first time; 16 s the second time, none fetched again |
| The WiFi list while the radio is still looking (bench build) | *Checking*, and *Joined* for the house at once |
| Transmitter setup laid out afresh (bench build) | one grid, four columns; seen on the screen by Malcolm |
| **Earlier versions** (1.2.0) | NOT YET on the transmitter: tested on the Mac only (157 checks); staged, not published |
| `restore`, tried with a test file added to a copy | the 35 real files "already the same", the test file written to `/mod`; then removed from both cards |
| A screenshot fetched over a slow WiFi in the middle of the Teensy's files (the screen's loop held for 33 s) | the job failed cleanly: *Update failed*, where and why, nothing harmed. Cured: long web jobs now keep the wire read (`breathe()`) |

### 29 Sep 2026, night: three reviews, and what they changed

Three independent reviews of the day's code (`reviews/2026-09-29/`: the link and the copies, the update engine, the WiFi
page) found 45 things. The worst: the restore fault above; a first install that stopped on every new screen (two sounds
with the same content); a motor rule that only worked on the front page; a secrets gate that could be fooled; open doors.
**Every one has a host test that failed before it was put right** (`reviews/2026-09-29/WHAT-WAS-DONE.md`).
None of it has run on the transmitter yet: see the list below.

Host tests, all of them with `hmi/test_all.sh`:

| Suite | Checks | What it runs |
|---|---|---|
| `hmi/test_link` | 207 | the screen's LinkMaster against the Teensy's real LinkServer, over a wire that loses bytes |
| `hmi/test_link/sdfat` | 29 | the restore on the **real SdFat** of Teensyduino, as it was (must show the damage) and as it is |
| `hmi/test_update` | 255 | "Check for update" from the button to the verdict; the radio rule (`TxState.h`) |
| `hmi/test_wifi` | 96 | the WiFi page |
| `hmi/test_device` | 42 | `src/wifi_device.h` as it is, on a make-believe ESP32: power cuts in the store, joining by itself |
| `TXV1B/dev/test_release_gate.py` | 29 | the secrets gate, against a make-believe `secrets.h` |

### 30 Sep 2026, morning: proven on the transmitter

| Test | Result |
|---|---|
| Teensy B8 from the Mac (`teensy_ota.py install`) | 89 s: 145 files copied and read back (models.dat "read back from both cards"), B8 on trial, accepted; "the settings could not be compared: B7 did not say" (as expected) |
| **The same B8 installed again** | "reads the model's settings exactly as 2.5.6 B8 did (1.16890A8B)": the fingerprint does not change by itself |
| **The safety switch, on the Transmitter setup page** | safety off: `tx=42`, "Safety off: WiFi and Bluetooth OFF" within a second; safety on: "WiFi back ON" 7 s later (GET /radiolog) |
| `restore` of a copy that is the same | every file "already the same", nothing written, the transmitter did NOT restart |
| **Release 2.5.6 B8 + screen 1.2.0 published** | 284 files read back from messiter.com; three releases can be gone back to |
| **Install by the button** (screen only: the Teensy had B8) | 77 s from Install now to green; screen 1.2.0, the door still open on House (opened from the Mac beforehand) |
| **Earlier versions** > B7 + 1.1.1 > Install now (driven from the Mac) | 2 min 15 s: 146 files copied first, B7 through its trial, screen 1.1.1; green |
| Forward again from 1.1.1 (the OLD updater) to B8 + 1.2.0 | 2 min: green; the fingerprint the same as before the round trip |

| **The phone's hotspot** (its real name has "Max" at the end; the seeded name had not) | learned on the WiFi page, joined; *Check for update* over the phone: *Up to date*; back on House when the hotspot went |
| A receiver switched on, then *Check for update* | *A model is connected: switch the model off, then check again* |
| **Release 2.5.6 B10 + screen 1.2.1 published**, installed by the button | 2 min 11 s; the green panel photographed for 50 s: nothing drew over it; "reads your model's settings exactly as the old one did" |

**Open: the transmitter switched itself off twice while idle** (between 07:35 and 07:50, and between 08:05 and 08:40),
long before its 60-minute inactivity time; 25 minutes idle measured afterwards without a switch-off. Since B9 every way
out writes why to the EEPROM, and the hello says it (`off=`, `rst=`): the next time, `dev/teensy_ota.py hello` first.

Still to be tried: a real `restore` (the transmitter restarts by itself); the door shut on another network.

Not yet done: a restore button on the screen.
