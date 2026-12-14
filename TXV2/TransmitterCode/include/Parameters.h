#include <Arduino.h>
#include "1Definitions.h"
#ifndef PARAMETERS_H
#define PARAMETERS_H

/*********************************************************************************************************************************/

void LoadOneParameter();
bool RfParamOverPipe(uint8_t id) { return (id >= 9 && id <= 21) || (id >= 27 && id <= 33); }
void SendParameterByPipe(uint8_t id)
{
    Parameters.ID = id;
    LoadOneParameter(); // the same words the radio link would carry
    char b[100];
    int n = snprintf(b, sizeof(b), "ldrctx %u", (unsigned)id);
    for (int i = 1; i < 12 && n < (int)sizeof(b) - 6; ++i)
        n += snprintf(b + n, sizeof(b) - n, ",%u", (unsigned)(Parameters.word[i] & 0xFFF));
    SendCommand(b);
}
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (x20, 21 Nov 2026. Malcolm: "I'd like to see the transmitter use ELRS to fly and also edit the Rotorflight
// details when a dongle is connected.") AN ELRS MODEL'S PIPE IS ITS DONGLE: a receiver board in dongle mode on the flight controller's spare port, with
// the same Bluetooth bridge an LDRC receiver has. It never speaks on LDRC's radio, so its board id cannot come by the acks: it is PAIRED once (the page
// "ELRS settings", its row "Rotorflight dongle") and kept where an LDRC model keeps its receiver's id - the model's stored Model ID.
// PipeCan: the connected model has something that can carry the pipe. (These three live in flash: the fast memory's code is within a few hundred
// bytes of its next 32 kB step, and none of them is called more than once a second.)
// (the second review of x20, S2) A PAIRING HAS ITS MARK: the stored ID's eighth byte is PIPE_DONGLE_MARK, written by the pairing and by nothing else.
// A memory that was an LDRC model once (or was copied from one) has that receiver's id stored - it is no dongle of this model's.
#define PIPE_DONGLE_MARK 0xD0
FLASHMEM bool PipeDonglePaired() { return ModelsMacUnionSaved.Val8[7] == PIPE_DONGLE_MARK && (ModelsMacUnionSaved.Val64 & 0x0000FFFFFFFFFFFFULL) != 0; }
FLASHMEM bool PipeCan()
{
    if (ElrsCarries())
        return PipeDonglePaired() && BoundFlag && ModelMatched; // (an ELRS model: its dongle is paired - AND THE MODEL IS CONNECTED. Malcolm, 21 Nov 2026,
                                                                // back from PIDs read from the backup file with the model off: "it started trying to connect
                                                                // on Bluetooth, which I suggest it should not even try" - the dongle has its power from the
                                                                // model. An LDRC receiver's word below is a connected one's by itself: it is 5 s old at most.)
    return RxHasPipe();
}
// (the second review of x20, S3) LET GO, THEN JOIN - NOT IN ONE BREATH: the screen answers an "on" that comes while it is still letting a bridge go with
// "joined" (the old one's) and the "on" is lost. So the moment of every letting-go is kept (PipeOff), and nothing is asked to join within PIPE_REST_MS of it.
uint32_t PipeOffAtMs = 0;
static const uint32_t PIPE_REST_MS = 3000;
FLASHMEM bool PipeRested() { return !PipeOffAtMs || (uint32_t)(millis() - PipeOffAtMs) >= PIPE_REST_MS; }
// Whose id the screen is given to join: an ELRS model's paired dongle (true), or the receiver's as the acks carried it
FLASHMEM static bool PipeIds(uint32_t &a, uint32_t &c)
{
    const bool dongle = ElrsCarries();
    a = dongle ? ModelsMacUnionSaved.Val32[0] : ModelsMacUnion.Val32[0];
    c = dongle ? ModelsMacUnionSaved.Val32[1] : ModelsMacUnion.Val32[1];
    return dongle;
}
// (the second review of x20, B1) WHOSE BRIDGE THE SCREEN WAS ASKED TO JOIN - and "it is not this model's any more": another model memory chosen while the
// pipe was up (Model setup -> Models -> back: the front page, where the pipe is let go, is not passed). The screen, already joined, answers a new "on"
// with "joined" and stays where it was - and the pages of the model now in memory would read and SAVE into the other helicopter. Asked for an ELRS
// model's dongle, or now wanted for one, and the ids differ: stale. (Two LDRC models: as the transmitter always was - their id comes by the radio.)
static uint32_t PipeAskedA = 0, PipeAskedC = 0;
static bool PipeAskedDongle = false;
FLASHMEM bool PipeStale()
{
    if (!PipeState || ElrsDongleLooking())
        return false; // (no pipe; or the page's own look for a dongle, which asked for no address)
    uint32_t a, c;
    const bool dongle = PipeIds(a, c);
    if (dongle != PipeAskedDongle)
        return true;
    return dongle && (a != PipeAskedA || (c & 0xFFFF) != (PipeAskedC & 0xFFFF));
}
// What an ELRS model's Rotorflight page is missing when it has no pipe: its dongle - not paired yet, or not joined (false: not an ELRS model)
FLASHMEM static bool PipeDongleWhy(char *why, size_t n)
{
    if (!ElrsCarries())
        return false;
    if (!PipeDonglePaired())
        snprintf(why, n, "No dongle is paired for this model.\r\nModel options, ELRS ...:\r\ntap 'Rotorflight dongle' (model on).");
    else
        snprintf(why, n, "No Bluetooth link to the dongle.\r\nModel on? Phone app closed?\r\nIt is tried again.");
    return true;
}
#endif
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (x20): in flash - the fast memory's code stands a few bytes from its next 32 kB step, and this is called once a second at most
FLASHMEM
#endif
void PipeOn()
{ // the model's receiver, by the board id it gave at binding (the two halves as the acks carried them)
    char b[40];
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (x20): an ELRS model's dongle, by the id it was paired with (the #else is the transmitter as it was)
    uint32_t a, c;
    const bool dongle = PipeIds(a, c);
    PipeAskedA = a; // (B1 of the second review: whose bridge is asked for - PipeStale)
    PipeAskedC = c;
    PipeAskedDongle = dongle;
#else
    const uint32_t a = ModelsMacUnion.Val32[0], c = ModelsMacUnion.Val32[1];
#endif
    // B44: the receiver shuts its Bluetooth 30 s after it hears us at its power-on (and keeps it shut while a model with
    // no arming channel is connected): so it is ASKED to open it, over the radio link, while this menu is open and we
    // are on the ground by our own rule. The screen's scan runs on for a while, to give the receiver time to come up.
    PipeWanted = true;
    PipeAskedMs = millis();
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (x20): a dongle is not asked over LDRC's radio - it has none, and its Bluetooth is open whenever its flight controller is disarmed
    if (!RadiosMustBeOff() && !dongle)
#else
    if (!RadiosMustBeOff())
#endif
        AddParameterstoQueue(BLUETOOTH_WANTED);
    snprintf(b, sizeof(b), "ldrcpipe on %02X%02X%02X%02X%02X%02X", (unsigned)(a & 0xFF), (unsigned)((a >> 8) & 0xFF), (unsigned)((a >> 16) & 0xFF), (unsigned)((a >> 24) & 0xFF), (unsigned)(c & 0xFF), (unsigned)((c >> 8) & 0xFF));
    SendCommand(b);
}
// B49 (Malcolm, 7 Oct: "when safety is on, we could quietly try to connect Bluetooth in the background so that the
// connection banner and pause are eliminated or at least reduced"): the screen joins the receiver as soon as the pilot
// is in Model setup, one step before the Rotorflight menu, so the menu usually opens already joined. Not sooner: the
// receiver takes one Bluetooth client at a time, and the phone app must find it free the rest of the time. The pipe is
// let go on the way back to the front page (GotoFrontView), and at once when the safety goes off (the screen's rule).
bool PipePageShowing()
{
    switch (CurrentView)
    {
    case RXSETUPVIEW:
    case RXSETUPVIEW1:
    case ROTORFLIGHTVIEW:
    case PIDVIEW:
    case RATESVIEW_RF:
    case RATESADVANCEDVIEW:
    case PIDADVANCEDVIEW:
    case RFBACKUP_RESTOREVIEW:
    case RFGOVERNORVIEW_PROFILE:
    case RFGOVERNORVIEW_GLOBAL:
    case RESCUEVIEW:
    case RESCUE2VIEW:
    case SERVOVIEW:
    case RFSETUPVIEW:
    case TRAVELVIEW:
    case TRAVEL2VIEW:
    case FILTERVIEW:
    case FILTER2VIEW:
    case TRAVEL3VIEW:
    case TRAVEL4VIEW:
    case BASICSVIEW:
    case BASICS2VIEW:
    case PORTSVIEW:
    case ESCCALVIEW:
    case ADJUSTVIEW:
    case ADJPICKVIEW:
    case SWITCHVIEW:
    case SWITCHPICKVIEW:
    case COPYBANKVIEW:
    case TOOLSVIEW:     // B196: Guide & checks and its pages - all of them ask the flight controller
    case CHECKVIEW:
    case DIRVIEW:
    case CHANGESVIEW:
    case GUIDEVIEW:
        return true;
    default:
        return false;
    }
}
void BakOfferTick();   // RF_Backup.h (B71)
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (x20): in flash - the fast memory's code stands a few bytes from its next 32 kB step, and this is called once a second at most
FLASHMEM
#endif
void PipeTick() // B44: once a second from the main loop: the ask is renewed every five seconds while the menu is open (the receiver forgets it after twenty)
{
    static uint32_t PipeFailedAt = 0;
    BakOfferTick();
    if (RadiosMustBeOff())
    { // B49 (Malcolm: "Turning safety off should instantly turn Bluetooth and WiFi off"): the screen does that by itself
      // the moment it hears; the receiver is told at once too, instead of waiting twenty seconds for the ask to lapse
        if (PipeWanted)
            PipeOff();
        return;
    }
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (x20): PipeCan - an ELRS model's paired dongle too; and (the second review) a pipe that is another model's is let go
    // first, and nothing is asked to join until the screen has had its time to let go
    if (PipeStale())
    {
        PipeOff();
        return;
    }
    if (PipePageShowing() && BoundFlag && ModelMatched && PipeCan() && (PipeState != 0 || PipeRested()))
#else
    if (PipePageShowing() && BoundFlag && ModelMatched && RxHasPipe()) // B49: the join begins on Model setup, and is tried again after a failure
#endif
    {
        if (PipeState == 0)
        {
            PipeOn();
            PipeState = 1;
            ShowPipeState();
        }
        else if (PipeState == 3)
        {
            if (!PipeFailedAt)
                PipeFailedAt = millis();
            else if (millis() - PipeFailedAt > 15000)
            {
                PipeFailedAt = 0;
                PipeState = 0; // (asked again next second)
            }
        }
        else
            PipeFailedAt = 0;
    }
    if (!PipeWanted)
        return;
    if (millis() - PipeAskedMs < 5000)
        return;
    PipeAskedMs = millis();
    AddParameterstoQueue(BLUETOOTH_WANTED);
}
bool BakHaveFile();   // RF_Backup.h (B70)
void ShowPipeState() // B42: on the Rotorflight menu, which way the values travel
{
    if (CurrentView != ROTORFLIGHTVIEW)
        return;
    static const char *words[4] = {"No Bluetooth", "Connecting Bluetooth: wait", "By Bluetooth", "Bluetooth: not joined"};   // B48: no radio-link fallback
    if (!(BoundFlag && ModelMatched) && BakHaveFile()) { SendText((char *)"pipe", (char *)"From the backup file"); return; }   // B70
    SendText((char *)"pipe", (char *)words[PipeState <= 3 ? PipeState : 0]);
}
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (x20): in flash - the fast memory's code stands a few bytes from its next 32 kB step, and this is called once a second at most
FLASHMEM
#endif
void PipeOff()
{
    if (PipeWanted)
    {
        PipeWanted = false;
        AddParameterstoQueue(BLUETOOTH_WANTED); // B44: ... and the receiver may shut it again (word 2 = 0)
    }
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (x20, S3 of the second review): when the screen was told to let go
    if (PipeState)
        PipeOffAtMs = millis() ? millis() : 1;
#endif
    if (PipeState)
        SendCommand((char *)"ldrcpipe off");
    PipeState = 0;
}

// B45: "Model is armed and dangerous" was said with the safety on and the model disarmed (Malcolm, 6 Oct). The test was
// "arming channel above 1000", and B40 parks a front switch's channel at its CENTRE (1500) once the switch has another
// job - and a model whose Rotorflight version is not set (RotorFlight_V 0) has its arming channel driven by nothing
// else. So: when this transmitter drives the arming channel (FixArmingChannel: a Rotorflight version set), armed means
// the safety is off, which is what drives it. Otherwise only the channel's upper third counts as armed. Either way the
// message says what was seen, so a refusal explains itself.
// B209 (Malcolm, 11 Nov 2026: with no Rotorflight found "any other arming channel functions are not needed"): no arming
// channel is asked about then - the safety (or the motor switch) still guards the radios through RadiosMustBeOff.
bool ModelSeemsArmed(char *why, size_t n)
{
    if (!ArmingManaged())
        return false;
    const bool inRange = ArmingChannel >= 1 && ArmingChannel <= CHANNELSUSED;
    const bool managed = inRange && !BindingEnabled && !BuddyPupilOnWireless;
    const uint16_t v = inRange ? SendBuffer[ArmingChannel - 1] : 0;
    const bool armed = managed ? !SafetyON : (v >= 1800);   // B156: the switch itself (Armed is set only when the switch CHANGES: a power-up with the safety off left it false)
    if (!armed)
        return false;
    if (managed)
        snprintf(why, n, "Model is armed: the safety is off.\r\nSafety on first.");
    else
        snprintf(why, n, "Model may be armed: channel %u\r\n(arming) is at %u. Move it low first.", (unsigned)ArmingChannel, (unsigned)v);
    return true;
}
// B47 (Malcolm, 7 Oct: "It's very easy to try to view the PIDs while it says Bluetooth connecting. Probably we should wait
// for it to finish connecting before attempting to read them"): the Rotorflight pages wait while the screen is joining.
bool PipeJoining(char *why, size_t n)
{
    if (PipeState != 1)
        return false;
    snprintf(why, n, "Connecting Bluetooth.\r\nPlease wait a moment.\r\nIf it goes on: close the phone app\r\nif it is running (one at a time).");
    return true;
}
// B48 (Malcolm, 7 Oct: "I think we can remove the By radio fallback. I think Rotorflight editing should be entirely over
// Bluetooth"): with a model connected, the Rotorflight pages and their writes need the pipe. Without a model they work
// on the transmitter's own copies (the local banks), as before.
// B60 (Malcolm: "if I try to read travel extents when not connected it seems to crash the screen"): the pages that keep
// no copy on the card - rescue, servos, travel extents, filters - have nothing to show without a model.
bool RfNeedsModel(char *why, size_t n)
{
    if (BoundFlag && ModelMatched)
        return false;
    if (BakHaveFile())
        return false;   // B70: no model, but its backup on the card: the pages read and edit that
    snprintf(why, n, "No model, and no backup of it on the\r\ncard. Back it up once (Rotorflight,\r\nBackup & restore) to edit it here.");   // (B72: within the callers' 120 characters)
    return true;
}
bool RfPipeBlocked(char *why, size_t n)
{
    if (!BoundFlag || !ModelMatched)
        return false; // no model: the local banks
    if (PipeJoining(why, n))
        return true;
    if (PipeState == 2)
        return false;
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (x20): what an ELRS model is missing is its dongle - not paired yet, or not joined
    if (PipeDongleWhy(why, n))
        return true;
#endif
    snprintf(why, n, "No Bluetooth link to the receiver.\r\nRotorflight needs a Version 2 receiver\r\n(0.9.874 or later), in reach.");
    return true;
}
// B71: the Rotorflight parameter words wait on a small stack of their own and go out from ManageTransmitter (PipeFlush),
// LAST IN FIRST OUT like the radio queue they replaced. The pages were written for that: a multi-part write queues its
// trigger part first so that it is SENT last, after the parts it completes. B41-B70 sent each part the moment it was
// queued, so over the pipe the trigger went FIRST and the receiver could write the rest of the block from what it held
// before (stale, or zero after its power-up). With no model connected but the model's backup file on the card, the same
// words go to the file instead (RF_Backup.h BakOfflineWords): the pages read the backup and their saves edit it.
bool BakOffline();                  // RF_Backup.h (B70)
bool BakOfflineWords(uint8_t id);   // RF_Backup.h (B71)
static const uint8_t PIPE_STACK_MAX = 8;
static uint8_t PipeStack[PIPE_STACK_MAX];
static uint8_t PipeStackN = 0;
void PipeFlush()
{
    while (PipeStackN)
    {
        const uint8_t id = PipeStack[--PipeStackN];
        if (BakOffline())
            BakOfflineWords(id);
        else if (PipeState == 2 && ModelMatched && BoundFlag)
            SendParameterByPipe(id);
    }
}
// The pages that keep a copy of their values in the model file (PIDs, rates, governor) work on LIVE values - the flight
// controller's, over the pipe, or the backup file's when no model is connected - and on the model file's copies only
// when there is neither (B71).
bool RfLive() { return LedWasGreen || BakOffline(); }
bool PipeReadRefused = false;   // B80: a page asked for its block with no pipe: read again when the pipe is back (RfPipeBack)
void AddParameterstoQueue(uint8_t ID) // this queue is essentially a LIFO stack
{
    if (RfParamOverPipe(ID)) // B41/B48: the Rotorflight ones travel by the screen's Bluetooth pipe and by nothing else; B71: or into the backup file
    {
        const bool sendMe = ID == SEND_PID_VALUES || ID == SEND_RATES_VALUES || ID == SEND_RATES_ADVANCED_VALUES || ID == SEND_PID_ADVANCED_VALUES || ID == SEND_GOV_VALUES || ID == SEND_GOV_CONFIG_VALUES;
        if (sendMe) { BlockSeen = 0; BlockShown = false; FcBankAskAt = millis() + 900; FcBankAskAt2 = millis() + 2200; }   // B79: a fresh set is awaited; B82: and the FC's bank checked
        if (sendMe && ModelMatched && BoundFlag && !BakOffline() && PipeState != 2)
        { // B80: no pipe - the page used to show "Loading ..." for the window and then its OLD numbers, with nothing said (Malcolm, 8 Oct: "whenever I put the switch on any bank, nothing changes")
            Reading_PIDS_Now = Reading_RATES_Now = Reading_RATES_Advanced_Now = Reading_PIDS_Advanced_Now = Reading_GOV_Now = Reading_GOV_Config_Now = false;
            BlockBankChanges = false;
            PipeReadRefused = true;
            SendText((char *)(CurrentView == RFGOVERNORVIEW_GLOBAL ? "t4" : "busy"), (char *)(PipeState == 1 ? "Bluetooth is joining: not read yet. If the phone app is open, close it (one at a time), then read again." : "No Bluetooth to the receiver: NOT read. Close the phone app if it is running. It is tried again."));   // B179: the joining line says it too (Malcolm, 4 Nov 2026: "It has trouble connecting Bluetooth even when 1 foot away" - the app was open)
            SendCommand((char *)(CurrentView == RFGOVERNORVIEW_GLOBAL ? "vis t4,1" : "vis busy,1"));
            return;
        }
        if (ID && (BakOffline() || (ModelMatched && BoundFlag && PipeState == 2)) && PipeStackN < PIPE_STACK_MAX)
            PipeStack[PipeStackN++] = ID;
        return; // (no pipe: the pages refuse first, RfPipeBlocked; a packet that slips past them is dropped, never sent by radio)
    }
    if (!ModelMatched || !BoundFlag || ID == 0)
        return;
    for (int i = 0; i < PARAMETER_SEND_REPEATS; ++i)
    {
        if (ParametersToBeSentPointer < PARAMETER_QUEUE_MAXIMUM)
        {
            ++ParametersToBeSentPointer;
            ParametersToBeSent[ParametersToBeSentPointer] = ID;
        }
    }
    // Look1("Queued: ");
    // Look1(ID);
    // Look1(" ");
    // Look(ParaNames[ID - 1]);
}

/*********************************************************************************************************************************/
void SendInitialSetupParams() // This function sends the initial setup parameters.
{                             // Failsafe and stabilisation parameters are NOT sent here because they are sent separately

   // AddParameterstoQueue(MSP_BANK_CHANGE);    // for Rotorflight MSP Bank change
    // AddParameterstoQueue(MSP_RATES_CHANGE);   // for Rotorflight MSP Bank change
    AddParameterstoQueue(SERVO_PULSE_WIDTHS); // Servo Pulse Widths 7
    AddParameterstoQueue(SERVO_FREQUENCIES);  // Servo Frequencies 6
    AddParameterstoQueue(QNH_SETTING);        // QNH 2
    AddParameterstoQueue(GEAR_RATIO);         // Gear Ratio 8
    AddParameterstoQueue(RTC_TIME_SETTING);   // Time of day 34 — dates the RX's flight logs (RXV2)
}
// ****************************************************************************
void EncodeAFloat(float value)
{
    // Encode a float value into the first four words of the parameter structure (we cannot use the high 4 bits)
    union
    {
        float f = 0.0f;
        byte b[4];
    } floatUnion;
    floatUnion.f = value;
    for (int i = 0; i < 4; ++i)
        Parameters.word[i + 1] = (uint16_t)(floatUnion.b[i]);
}

/************************************************************************************************************/
// NB ONLY THE LOW 12 BITS ARE ACTUALLY SENT! (Because of the compression) so don't use the high four BITs!

FLASHMEM void LoadOneParameter() // todo: return length of this parameter (avoid using MAX 12 always)
{
    uint16_t Twobytes = 0;
    uint8_t FS_Byte1;
    uint8_t FS_Byte2;

    switch (Parameters.ID)
    {                                             // ID is the parameter number. Each has 8 elements
    case FAILSAFE_SETTINGS:                       // 1 = FailSafeChannels
        Twobytes = MakeTwobytes(FailSafeChannel); // 16 bool values compressed to 16 bits
        FS_Byte1 = uint8_t(Twobytes >> 8);        // Send as two bytes
        FS_Byte2 = uint8_t(Twobytes & 0x00FF);
        Parameters.word[1] = FS_Byte1; // These are failsafe flags
        Parameters.word[2] = FS_Byte2; // These are failsafe flags
        break;
    case QNH_SETTING: // 2 = QNH
        Parameters.word[1] = (uint16_t)Qnh;
        Parameters.word[2] = 1234;
        break;
    case GPS_MARK_LOCATION: // 3 = GPSMarkHere
        if (GPSMarkHere)
        {
            Parameters.word[1] = 0;
            Parameters.word[2] = GPSMarkHere;
            GPSMarkHere = 0;
            GPS_RX_MaxDistance = 0;
        }
        break;
    case SERVO_FREQUENCIES: // 6 = Servo Frequencies
        for (int i = 0; i < 11; ++i)
            Parameters.word[i + 1] = ServoFrequency[i];
        break;
    case SERVO_PULSE_WIDTHS: // 7 = Servo Pulse Widths
        for (int i = 0; i < 11; ++i)
            Parameters.word[i + 1] = ServoCentrePulse[i];
        break;
    case GEAR_RATIO: // 8 = Gear Ratio
        EncodeAFloat(GearRatio);
        break;
    case SEND_PID_VALUES:
        Parameters.word[1] = 321;               // Please send PID values
        Parameters.word[2] = PID_Send_Duration; // 1000 - how many milliseconds to send these
        break;
    case GET_FIRST_6_PID_VALUES: // 10 = I'm sending first 9 PID values (TX->RX) (Because we cannot fit > 11 in one go)
        for (int i = 0; i < 6; ++i)
        {
            Parameters.word[i + 1] = PID_Values[i]; // 0 to 5
        }
        break;
    case GET_SECOND_11_PID_VALUES:  // 11 = I'm sending second 11 PID values (TX->RX) (Because we cannot fit > 11 in one go)
        for (int i = 0; i < 6; ++i) //
        {
            Parameters.word[i + 1] = PID_Values[i + 6];
        }
        Parameters.word[7] = PID_Boost_Values[0];       // PID_Roll_Boost
        Parameters.word[8] = PID_Boost_Values[1];       // PID_Pitch_Boost
        Parameters.word[9] = PID_Boost_Values[2];       // PID_Yaw_Boost these were tacked on
        Parameters.word[10] = PID_HSI_Offset_Values[0]; // PID_Roll_HSI_Offset
        Parameters.word[11] = PID_HSI_Offset_Values[1]; // PID_Pitch_HSI_Offset
        break;
    case SEND_RATES_VALUES:                       // 12 = Please send RATES values
        Parameters.word[1] = 321;                 // confirms request for RATES values
        Parameters.word[2] = RATES_Send_Duration; // 1000 - how many milliseconds to send these
        break;
    case GET_FIRST_7_RATES_VALUES: // 13 = I'm sending first 7 RATES values (TX->RX) (Because we cannot fit all 12 in one go)
        for (int i = 0; i < 7; ++i)
            Parameters.word[i + 1] = Rate_Values[i]; // 0 to 6
        break;
    case GET_SECOND_6_RATES_VALUES: // 14 = I'm sending second 6 RATES values (TX->RX) (Because we cannot fit all 12 in one go)
        for (int i = 0; i < 6; ++i)
        {
            Parameters.word[i + 1] = Rate_Values[i + 7]; // 7 to 12
        }
        Parameters.word[7] = Wait_for_Advanced_Rates_to_Be_Sent_Too; // this flag tells the Ack payload parser whether to wait until these have been sent before allowing bank changes again because rates changes can cause problems if a bank change happens while they are being sent
        break;
    case SEND_RATES_ADVANCED_VALUES:                       // 15 = Please send RATES ADVANCED values
        Parameters.word[1] = 321;                          // confirms request for RATES ADVANCED values
        Parameters.word[2] = Rates_Advanced_Send_Duration; // 1000 - how many milliseconds to send these
        break;
    case GET_RATES_ADVANCED_VALUES_SECOND_8: // 16 = I'm sending last 8 RATES ADVANCED values (TX->RX) (Because we cannot fit all 15 in one go)
        for (int i = 0; i < 8; ++i)
            Parameters.word[i + 1] = Rate_Advanced_Values[i + 7]; // 7 to 14
        break;
    case GET_RATES_ADVANCED_VALUES_FIRST_7: // 17 = I'm sending first 7 RATES ADVANCED values (TX->RX) (Because we cannot fit all 15 in one go)
        for (int i = 0; i < 7; ++i)
            Parameters.word[i + 1] = Rate_Advanced_Values[i]; // 0 to 6
        break;
    case SEND_PID_ADVANCED_VALUES:                       // 18 = Please send PID ADVANCED values
        Parameters.word[1] = 321;                        // confirms request for PID ADVANCED values
        Parameters.word[2] = PID_Advanced_Send_Duration; // 1000 - how many milliseconds to send these
        break;
    case GET_FIRST_9_ADVANCED_PID_VALUES: // 19 = I'm sending first 9 ADVANCED PID values (TX->RX) (Because we cannot fit all 26 in one go)
        for (int i = 0; i < 9; ++i)
            Parameters.word[i + 1] = PID_Advanced_Values[i]; // 0 to 8
        break;
    case GET_SECOND_9_ADVANCED_PID_VALUES: // 20 = I'm sending second 9 ADVANCED PID values (TX->RX) (Because we cannot fit all 26 in one go)
        for (int i = 0; i < 9; ++i)
            Parameters.word[i + 1] = PID_Advanced_Values[i + 9]; // 9 to 17
        break;
    case GET_THIRD_8_ADVANCED_PID_VALUES: // 21 = I'm sending last 8 ADVANCED PID values (TX->RX) (Because we cannot fit all 26 in one go)
        for (int i = 0; i < 8; ++i)
            Parameters.word[i + 1] = PID_Advanced_Values[i + 18]; // 18 to 25
        break;
    // case MSP_BANK_CHANGE: // 22 = I'm sending the current bank number to the RX (TX->RX)
    //     Parameters.word[1] = 1;
    //     Parameters.word[2] = Bank; // 0 to 3 new bank number
    //                                //  Look1("Sent MSP_BANK_CHANGE with value: ");
    //                                //  Look(Bank);
    //     break;
    // case MSP_RATES_CHANGE: // 23 = I'm sending the current rates number to the RX (TX->RX)
    //     Parameters.word[1] = 1;
    //     Parameters.word[2] = DualRateInUse | 0x80; // 0 to 3 new rates number RATES = BANK | 128 for now....
    //                                                //  Look1("Sent MSP_RATES_CHANGE with value: ");
    //                                                //  Look(Parameters.word[2]);
    //     break;
    case MSP_INHIBIT_TELEMETRY:   // 25 = Inhibit telemetry for a short time to allow MSP data to be exchanged without interference from telemetry data (TX->RX)
        Parameters.word[1] = 123; // this is just a flag to say "inhibit telemetry now"
        break;
    case MSP_ENABLE_TELEMETRY:    // 26 = ENABLE telemetry after MSP data has been sent (TX->RX)
        Parameters.word[1] = 123; // this is just a flag to say "enable telemetry now"
        break;
    case SEND_GOV_VALUES:                       // 27 = Please send Rotorflight Governor values
        Parameters.word[1] = 321;               // confirms request for RFGOV values
        Parameters.word[2] = GOV_Send_Duration; // 1000 - how many milliseconds to send these
        break;
    case SEND_GOV_CONFIG_VALUES:                       // 28 = Please send Rotorflight Governor CONFIG values
        Parameters.word[1] = 321;                      // confirms request for RFGOV CONFIG values
        Parameters.word[2] = GOV_Config_Send_Duration; // how many milliseconds to send these
        break;

    case SEND_GOV_WRITE_PROFILE1:                  // 29 — profile bytes 1-11
        Parameters.word[1] = GovWritePayload[1];   // Headspeed lo
        Parameters.word[2] = GovWritePayload[2];   // Headspeed hi
        Parameters.word[3] = GovWritePayload[3];   // Gain
        Parameters.word[4] = GovWritePayload[4];   // P
        Parameters.word[5] = GovWritePayload[5];   // I
        Parameters.word[6] = GovWritePayload[6];   // D
        Parameters.word[7] = GovWritePayload[7];   // F
        Parameters.word[8] = GovWritePayload[8];   // TTA gain
        Parameters.word[9] = GovWritePayload[9];   // TTA limit
        Parameters.word[10] = GovWritePayload[10]; // Max throttle
        Parameters.word[11] = GovWritePayload[11]; // Min throttle
        break;

    case SEND_GOV_WRITE_PROFILE2:                 // 30 — profile bytes 12-17
        Parameters.word[1] = GovWritePayload[12]; // Fallback drop
        Parameters.word[2] = GovWritePayload[13]; // Yaw weight
        Parameters.word[3] = GovWritePayload[14]; // Cyclic weight
        Parameters.word[4] = GovWritePayload[15]; // Collective weight
        Parameters.word[5] = GovWritePayload[16]; // Flags lo
        Parameters.word[6] = GovWritePayload[17]; // Flags hi
        break;

    case SEND_GOV_WRITE_CONFIG1:                   // 31 — config bytes 18-28
        Parameters.word[1] = GovWritePayload[18];  // Gov mode
        Parameters.word[2] = GovWritePayload[19];  // Handover throttle
        Parameters.word[3] = GovWritePayload[20];  // Startup lo
        Parameters.word[4] = GovWritePayload[21];  // Startup hi
        Parameters.word[5] = GovWritePayload[22];  // Spoolup lo
        Parameters.word[6] = GovWritePayload[23];  // Spoolup hi
        Parameters.word[7] = GovWritePayload[24];  // Spooldown lo
        Parameters.word[8] = GovWritePayload[25];  // Spooldown hi
        Parameters.word[9] = GovWritePayload[26];  // Tracking lo
        Parameters.word[10] = GovWritePayload[27]; // Tracking hi
        Parameters.word[11] = GovWritePayload[28]; // Recovery lo
        break;

    case SEND_GOV_WRITE_CONFIG2:                   // 32 — config bytes 29-39
        Parameters.word[1] = GovWritePayload[29];  // Recovery hi
        Parameters.word[2] = GovWritePayload[30];  // Hold timeout lo
        Parameters.word[3] = GovWritePayload[31];  // Hold timeout hi
        Parameters.word[4] = GovWritePayload[32];  // Autorot timeout lo
        Parameters.word[5] = GovWritePayload[33];  // Autorot timeout hi
        Parameters.word[6] = GovWritePayload[34];  // RPM filter
        Parameters.word[7] = GovWritePayload[35];  // Pwr filter
        Parameters.word[8] = GovWritePayload[36];  // D filter
        Parameters.word[9] = GovWritePayload[37];  // FF filter
        Parameters.word[10] = GovWritePayload[38]; // TTA filter
        Parameters.word[11] = GovWritePayload[39]; // Throttle type
        break;

    case SEND_GOV_WRITE_CONFIG3:                  // 33 — config bytes 40-45
        Parameters.word[1] = GovWritePayload[40]; // Idle throttle
        Parameters.word[2] = GovWritePayload[41]; // Auto throttle
        Parameters.word[3] = GovWritePayload[42]; // Volt comp flag
        Parameters.word[4] = GovWritePayload[43]; // PID spoolup flag
        Parameters.word[5] = GovWritePayload[44]; // Fallback precomp flag
        Parameters.word[6] = GovWritePayload[45]; // Dyn min thr flag
        break;

    case RTC_TIME_SETTING:            // 34 — our RTC, so the RX can date its flight logs
        if (RTC.read(tm))             // FRESH I2C read — ReadTheRTC only decodes the last-read tm,
            ReadTheRTC();             // which could be minutes stale (or zeros before any read)
        Parameters.word[1] = Gyear;   // 2-digit (26 = 2026); RX adds 2000
        Parameters.word[2] = Gmonth;
        Parameters.word[3] = GmonthDay;
        Parameters.word[4] = Ghour;   // LOCAL wall time — RX applies its phone-taught TZ offset
        Parameters.word[5] = Gminute;
        Parameters.word[6] = Gsecond;
        Parameters.word[7] = 321;     // sanity magic (matches the read-request convention)
        break;

    case RX_UPDATE_ORDER:             // 35 - V1B: "install this release" (RxUpdate.h); 321 at both ends
        Parameters.word[1] = 321;
        Parameters.word[2] = RxUpdWantMaj;
        Parameters.word[3] = RxUpdWantMin;
        Parameters.word[4] = RxUpdWantMinimus; // 12 bits: up to 4095
        Parameters.word[5] = 321;
        Parameters.word[6] = 0;
        Parameters.word[7] = 0;
        break;

    case BLUETOOTH_WANTED:            // 36 - B44: the Rotorflight menu is open (1) or has been left (0): the receiver opens or may shut its Bluetooth
        Parameters.word[1] = 321;
        Parameters.word[2] = PipeWanted ? 1 : 0;
        for (int i = 3; i < 12; ++i)
            Parameters.word[i] = 0;
        break;

    default:
        break;
    }
}

/************************************************************************************************************/

void DebugParamsOut()
{
    Look1("Parameter ID: ");
    Look1(Parameters.ID);
    Look1(" ");
    Look(ParaNames[Parameters.ID - 1]);
    for (int i = 0; i < 12; ++i)
    {
        Look1("  Word[");
        Look1(i);
        Look1("]: ");
        Look(Parameters.word[i]);
    }
}

/************************************************************************************************************/

void LoadRawDataWithParameters()
{
    RawDataBuffer[0] = Parameters.ID; // copy current parameter values into the rawdatabuffer instead of the channels
    for (int i = 1; i < 12; ++i)
    {
        RawDataBuffer[i] = Parameters.word[i]; // copy current parameter values into the rawdatabuffer instead of the channels
    }
}
/************************************************************************************************************/
int GetExtraParameters() // This gets extra parameters ready for sending and returns the number that will be sent.
{                        // Only the >>LOW 12 BITS<< of each parameter are actually sent because of compression which loses the highest 4 bits

    Parameters.ID = ParametersToBeSent[ParametersToBeSentPointer];
    if ((Parameters.ID == 0) || (Parameters.ID > PARAMETERS_MAX_ID))
    {
        Look1("Parameter error: ID is ");
        Look(Parameters.ID);
        DataTosend.ChannelBitMask = 0; // IMPORTANT! This flag stops these data being seen as channel data at the RX!
        return 8;
    }
    LoadOneParameter();
    LoadRawDataWithParameters();
    DataTosend.ChannelBitMask = 0; // IMPORTANT! This flag stops these data being seen as channel data at the RX!
                                   //  DebugParamsOut();              // long
    //  Look1(Parameters.ID);
    //  Look1(" ");
    //  Look(ParaNames[Parameters.ID - 1]); // brief

    return 12; //  was 8 - this is the max extent of a parameter
}

/*********************************************************************************************************************************/

void ShowSendingParameters()
{
    char FrontView_Connected[] = "Connected"; // this is the name of the Nextion screen's text box
    char msg[] = "Sending parameters ...";
    if (!LedWasGreen || (millis() - LedGreenMoment) > 5000) // if no connection or connection isn't new any more then return
        return;
    SendText(FrontView_Connected, msg); // show that we are sending parameters
}
/************************************************************************************************************/
void ActuallySendParameters(uint32_t RightNow)
{
    CRUMB(CRUMB_PARAMS);
    static uint32_t LastParameterSent = 0;

    if (RightNow - LedGreenMoment < PAUSE_BEFORE_PARAMETER_SEND) // wait a little before sending parameters to allow the RX to Bind
        return;

    ShowSendingParameters();
    if ((RightNow - LastParameterSent >= PARAMETER_SEND_FREQUENCY)) // if it's time to send the next parameter and we're not paused
    {
        ParamPause = false; // Reset pause flag to allow the parameters to be sent
        LastParameterSent = RightNow;
        // Look("Sending parameters... ");
    }
    else if (RightNow - LastParameterSent >= PARAMETER_SEND_DURATION) // it would just keep sending parameters so we must pause it for a while
    {
        if (!ParamPause)
        {
            ParamPause = true; // Pause sending parameters briefly so we can send data to control the model ! :-)
            LastConnectionQuality = 0;
            // Look("Paused sending parameters: ");
        }
    }
}
#endif
