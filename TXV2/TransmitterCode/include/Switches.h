// *************************************** Switches.h  *****************************************

// This is the code for reading the switch positions and dealing with them

#include <Arduino.h>
#include "1Definitions.h"
#ifndef SWITCHES_H
#define SWITCHES_H

/************************************************************************************************************/

// B32: is any job on one of the front switches (5-8)? Then their analogue inputs are read every frame, as the top ones are.
bool AnyJobOnFrontSwitch()
{
    if (SafetySwitch >= 5 || BuddySwitch >= 5 || BankSwitch >= 5 || Autoswitch >= 5 || DualRatesSwitch >= 5)
        return true;
    for (uint8_t k = 0; k < SWITCH_INPUTS; ++k)
        if (TopChannelSwitch[k] >= 5)
            return true;
    return false;
}

// B33: is this input device (0-15) a switch's? Inputs 5-16 can be (index 4-15); a switch on 5-8 takes the front input's place.
bool InputIsSwitch(uint8_t InputDevice)
{
    if (InputDevice < 4 || InputDevice > 15)
        return false;
    const uint8_t sw = TopChannelSwitch[InputDevice - 4];
    if (InputDevice <= 7 && sw == InputDevice + 1)
        return false; // (B38) a front switch given its own channel is simply its channel's input: read as the analogue input, so a knob there stays a knob
    return sw >= 1 && sw <= 8;
}
// B40 (Malcolm: switch 8 given channel 15 "did move channel 15, but it also moved channel 8 as well, which I think it should
// not have done"): a front switch does ONE thing. Given any job other than its own channel, it lets go of that channel.
bool FrontSwitchHasOtherJob(uint8_t n) // n 5-8
{
    if (SafetySwitch == n || BuddySwitch == n || BankSwitch == n || Autoswitch == n || DualRatesSwitch == n)
        return true;
    for (uint8_t k = 0; k < SWITCH_INPUTS; ++k)
        if (TopChannelSwitch[k] == n && k != (uint8_t)(n - 5))
            return true;
    return false;
}
bool InputUnused(uint8_t InputDevice)
{
    if (InputDevice < 4 || InputDevice > 7 || InputIsSwitch(InputDevice))
        return false;
    const uint8_t n = InputDevice + 1; // the front switch that is this input
    return ((FrontSwitchUnused >> (InputDevice - 4)) & 1) || FrontSwitchHasOtherJob(n);
}
bool FrontSwitchIsDefault(uint8_t n)
{
    if (n < 5 || n > 8)
        return false;
    if ((FrontSwitchUnused >> (n - 5)) & 1)
        return false; // marked Not used
    if (SafetySwitch == n || BuddySwitch == n || BankSwitch == n || Autoswitch == n || DualRatesSwitch == n)
        return false; // a job
    for (uint8_t k = 0; k < SWITCH_INPUTS; ++k)
        if (TopChannelSwitch[k] == n)
            return false; // the input of another channel
    return TopChannelSwitch[n - 5] == 0; // (and its own channel's input is not another switch)
}

// B32: the front switches' readings. Switch 5 is the input of channel 5 (A6), 6 of channel 6, and so on: the same inputs the
// channel mixer reads, so a knob in one of those places reads as a three-position switch too.
FASTRUN void ReadFrontSwitches()
{
    for (uint8_t k = 0; k < 4; ++k)
        FrontSwitchRaw[k] = adc->analogRead(AnalogueInput[4 + k]);
}

FASTRUN void ReadTheSwitchesAndTrims() // and indeed read digital trims if these are fitted
{
    CRUMB(CRUMB_SWITCHES);
    byte flag = 0;
    static uint8_t PreviousTrim = 255;
    if (AnyJobOnFrontSwitch() || CurrentView == SWITCHES_VIEW)
        ReadFrontSwitches(); // B32 (the page shows every switch's position live)
    for (int i = 0; i < 8; ++i)
    {
        Switch[i] = !digitalRead(SwitchNumber[i]);   // These are reversed because they are active low
        TrimSwitch[i] = !digitalRead(TrimNumber[i]); // These are reversed because they are active low
        if (TrimSwitch[i])
            ++flag; // A finger is on a trim lever...
        if ((TrimSwitch[i]) && (PreviousTrim != i))
        {                     // is it a new one?
            TrimTimer = 0;    // it IS a new one, so no delay please.
            PreviousTrim = i; // remember which trim it was
        }
    }
    if (flag > 1)
    {                                             // One at a time please!!
        TrimRepeatSpeed = DEFAULTTRIMREPEATSPEED; // Restore default trim repeat speed
        for (int i = 0; i < 8; ++i)
        {
            (TrimSwitch[i]) = 0;
            flag = 0;
        }
    }
    if (!flag)
    {
        PreviousTrim = 254;                       // Previous trim must now match none
        TrimRepeatSpeed = DEFAULTTRIMREPEATSPEED; // Restore default trim repeat speed
    }
}

/************************************************************************************************************/

void ReadSafetySwitch()
{
    SafetyON = (SafetySwitch && GetSwitchPosition(SafetySwitch) != 3); // if the switch is not defined or is in position three safety is off
}

/************************************************************************************************************/
// if one or more of the switches is defined as a channel 5 to 16 (B33; it was 9 to 12), this function reads that switch as channel value: three positions only of course.
void ReadChannelSwitches9to12()
{
    uint8_t Values[3] = {0, 90, 180};
    for (uint8_t ChSwith = 0; ChSwith < SWITCH_INPUTS; ChSwith++)
    {
        if (TopChannelSwitch[ChSwith] >= 1 && TopChannelSwitch[ChSwith] <= 8)                            // if this switch is defined.... 1-8 (B32: the front four too) ... (ClaudeFix-2-7-2026 a corrupt config byte made GetSwitchPosition return 0 and Values[-1] was read)
        {
            uint8_t SwPos = GetSwitchPosition(TopChannelSwitch[ChSwith]);
            if (SwPos >= 1 && SwPos <= 3)
                TopChannelSwitchValue[ChSwith] = Values[SwPos - 1]; // get its position
        }
    }
}

/************************************************************************************************************/

void ViewSwitches() // shows state of all 8 switches' pin numbers (DEBUG TESTS ONLY)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        Look1("Switch");
        Look1(i);
        Look1(": ");
        Look(Switch[i]);
    }
    Look("");
}

/************************************************************************************************************/
uint8_t GetSwitchPosition(uint8_t ThisSwitchNumber) // returns 1,2, or 3 for any of the EIGHT switches and handles reversed too. :-)
{
    static const uint8_t Pin[4][2] = {
        {7, 6},  // Switch 1
        {5, 4},  // Switch 2
        {1, 0},  // Switch 3
        {3, 2}}; // Switch 4

    if (ThisSwitchNumber >= 5 && ThisSwitchNumber <= 8)
    { // B32: a front switch, from its analogue reading and the calibration of its input (channel 5-8's): thirds of the travel,
      // with a dead band of a twelfth either side of each threshold so a reading that sits near one does not flicker
        const uint8_t k = ThisSwitchNumber - 5, in = 4 + k;
        const int lo = min(ChannelMin[in], ChannelMax[in]), hi = max(ChannelMin[in], ChannelMax[in]);
        const int span = hi - lo;
        if (span < 200)
            return 0; // not calibrated: no position (the job behaves as with no switch)
        const int t1 = lo + span / 3, t2 = lo + (2 * span) / 3, band = span / 12, v = FrontSwitchRaw[k];
        uint8_t pos = FrontSwitchPos[k];
        if (pos < 1 || pos > 3)
            pos = v < t1 ? 1 : (v < t2 ? 2 : 3); // the first reading: no history to hold on to
        else if (pos == 1 && v > t1 + band)
            pos = v < t2 + band ? 2 : 3;
        else if (pos == 3 && v < t2 - band)
            pos = v > t1 - band ? 2 : 1;
        else if (pos == 2 && v < t1 - band)
            pos = 1;
        else if (pos == 2 && v > t2 + band)
            pos = 3;
        FrontSwitchPos[k] = pos;
        // A high reading is position 3 (B36 turned this round and B37 turned it back: Malcolm, "that last swap of
        // directions was a mistake"). The words on the Switches page describe a position as near (towards you), mid or
        // away, not up or down, which meant nothing for a lever on the front. Reversed turns the order round.
        return SwitchReversed[ThisSwitchNumber - 1] ? (uint8_t)(4 - pos) : pos;
    }
    if (ThisSwitchNumber < 1 || ThisSwitchNumber > 4)
        return 0; // or some error code

    uint8_t top = Pin[ThisSwitchNumber - 1][0];
    uint8_t bottom = Pin[ThisSwitchNumber - 1][1];

    if (SwitchReversed[ThisSwitchNumber - 1])
        swap(&top, &bottom);

    if (Switch[top])
        return 3; // top
    else if (!Switch[bottom])
        return 2; // middle
    else
        return 1; // bottom
}

/************************************************************************************************************/
void ReadBuddySwitch()
{
    if (!BuddyMasterOnWireless) // ????
        return;

    static uint8_t LastBuddyState = BUDDY_OFF;

    switch (GetSwitchPosition(BuddySwitch))
    {
    case 1:
        BuddyState = Buddy_Low_Position;
        break;
    case 2:
        BuddyState = Buddy_Mid_Position;
        break;
    case 3:
        BuddyState = Buddy_Hi_Position;
        break;
    default:
        return; // Ignore other values
    }

    if (BuddyState != LastBuddyState)
    {
        LastBuddyState = BuddyState;
        LogBuddyChange();
    }
}
/************************************************************************************************************/
void ReadBankSwitch()
{
    // Safety net (ClaudeFix 25-8-2026, Malcolm's field report: banks 2/3
    // unselectable in flight): if the block is set but NO parameter transfer
    // is running and we are in NORMAL mode, it is a stale latch (a screen was
    // left before its clear ran) — release it after 5 s rather than leaving
    // the bank switch dead until reboot. Genuine transfers (params queued, or
    // a save/restore sweep) keep the block as long as they need it.
    static uint32_t blockedQuietSince = 0;
    if (BlockBankChanges)
    {
        if (ParametersToBeSentPointer || CurrentMode != NORMAL || CopyBankRunning() || EasyHoldsBanks())
            blockedQuietSince = 0;                    // real transfer — block is doing its job (B45: a bank copy over the pipe too; B104: Easy tuning's banks)
        else if (!blockedQuietSince)
            blockedQuietSince = millis();
        else if (millis() - blockedQuietSince > 5000)
        {
            BlockBankChanges = false;                 // stale — self-heal
            blockedQuietSince = 0;
        }
    }
    else
        blockedQuietSince = 0;
    if (BlockBankChanges || RescueHoldsBanks() || RfSaveHoldsBank()) // do not change bank if blocked (B211: nor while the Rescue page's save runs - RF_Rescue.h; e101: nor behind a bank page's save that is read back - RF_Verify.h)
        return;
    Bank = GetSwitchPosition(BankSwitch);
    if (!Bank)
        Bank = 1; // If no bank switch was defined, use Bank 1 by default
}

/************************************************************************************************************/
uint8_t BanksCount() { return SixBanks ? 6 : 4; } // B130: the banks this model uses
uint8_t BankOf123()                                // B130: what the 'Banks 1 2 3' switch says (1 when there is none)
{
    const uint8_t b = GetSwitchPosition(BankSwitch);
    return (b >= 1 && b <= 3) ? b : 1;
}
// B130 (Malcolm, 19 Oct 2026: "We could re-define the switch which currently handles 'motor off', 'bank 4', 'motor on' ...
// the switch would select bank 4 only if the switch handling banks 1, 2 & 3 is in the Bank 1 position. Thus, it would
// convert that switch in selecting banks 4, 5, 6"): with 'Six banks' on (Model options), the middle and the near positions
// of the 'Bank 4 & Motor' switch pick bank 4, 5 or 6 by the 'Banks 1 2 3' switch. With it off, bank 4 as ever.
static uint8_t UpperBank() { return SixBanks ? (uint8_t)(3 + BankOf123()) : 4; }
void ReadAutoAndMotorSwitch()
{
    // Motor state must always reflect the physical switch — never gate on
    // BlockBankChanges, or a stale block leaves the motor sign reading "ON"
    // after the pilot has switched it off. Only the Bank=4 forcing respects
    // the block, since that is what BlockBankChanges actually exists to gate.
    switch (GetSwitchPosition(Autoswitch))
    {
    case 1:
        MotorEnabled = true;
        break;
    case 2:
        if (!BlockBankChanges && !RescueHoldsBanks() && !RfSaveHoldsBank()) // B211 (the seventeenth review): THIS SWITCH MOVES THE BANK TOO - and the Rescue page's save held the
            Bank = UpperBank();                       // other one only: bank 1's block went into bank 4 (with six banks: 4's into 5) - RF_Rescue.h
        MotorEnabled = true;
        break;
    case 3:
        if (!BlockBankChanges && !RescueHoldsBanks() && !RfSaveHoldsBank())
            Bank = UpperBank();
        MotorEnabled = false;
        break;
    default:
        break;
    }
}
/************************************************************************************************************/
void ReadDualRateSwitch()
{
    if (!BuddyPupilOnWireless || BuddyHasAllSwitches)
    {
        // Read hardware switch only when allowed
        DualRateInUse = GetSwitchPosition(DualRatesSwitch);
        if (DualRateInUse == 0) // if switch not used
            DualRateInUse = 4;
        if (Bank >= 1 && Bank <= BANKS_USED && DualRateRate[Bank - 1] >= 1 && DualRateRate[Bank - 1] <= 3)
            DualRateInUse = DualRateRate[Bank - 1]; // B10: the Rates page's "Bank N will use rate X" (it went missing in June 2025; the page kept offering it)
    }

    if (LinkRatesToBanks && RotorFlight_V)
    {
        DualRateInUse = Bank; // if linked, DualRateInUse is the same as Bank number
    }

    // Assign actual dual rate value
    switch (DualRateInUse)
    {
    case 1:
        DualRateValue = Drate1;
        break;
    case 2:
        DualRateValue = Drate2;
        break;
    case 3:
        DualRateValue = Drate3;
        break;
    case 4:
    default:
        DualRateValue = 100;
        break;
    }

    if (RotorFlight_V)
    {
        DualRateValue = 100;
    }

    // Respond to a change
    if (PreviousDualRateInUse != DualRateInUse)
    {
        //AddParameterstoQueue(MSP_RATES_CHANGE); //
        PreviousDualRateInUse = DualRateInUse;
        if (UseLog)
            LogNewRateInUse();
        LastShowTime = 0;
        LastTimeRead = 0; // heer

        if (CurrentView == RATESVIEW_RF)
        {
            ShowRatesBank();
        }
        if (CurrentView == RATESADVANCEDVIEW) // heer
        {
            ShowRatesAdvancedBank();
        }
        if (CurrentView == ROTORFLIGHTVIEW)
        {
            ShowRFRate();
        }
        if (CurrentView == EASYVIEW && !(LinkRatesToBanks && RotorFlight_V))
            EasyBankChanged(); // B104: the new rates bank's numbers (linked to the banks: BankHasChanged does it)

        if (AnnounceBanks)
        {
            switch (DualRateInUse)
            {
            case 1:
                PlaySound(RATE1);
                break;
            case 2:
                PlaySound(RATE2);
                break;
            case 3:
                PlaySound(RATE3);
                break;
            default:
                break;
            }
        }
    }
}

/*********************************************************************************************************************************/

FASTRUN uint16_t ReadThreePositionSwitch(uint8_t InputDevice)
{

    if (InputIsSwitch(InputDevice)) // B33: any input 5-16 that a switch serves (it was 9-12)
    {
        uint8_t switchIndex = InputDevice - 4; // index 0 = input 5
        uint16_t value = TopChannelSwitchValue[switchIndex];
        if (value == 0)
            return ChannelMin[InputDevice];
        else if (value == 90)
            return ChannelCentre[InputDevice];
        else if (value == 180)
            return ChannelMax[InputDevice];
    }

    return 1500; // Default for channels 12+
}

/************************************************************************************************************/
void CalibrateEdgeSwitches()
{ // This function avoids the need to rotate the four edge switches if installed backwards: the position each top switch is
  // held in while the sticks are centred ("fully AWAY") becomes position 1, by swapping a pair's pins when the other contact
  // is the closed one. B124: only when exactly ONE contact of the pair is closed. It ran on every pass of the centring step
  // and swapped whenever the even pin read open, so a switch left in its MIDDLE (both contacts open) was swapped on every
  // pass and kept whichever order the last pass left - a coin toss that could turn a switch's sense round (the safety's, the
  // motor's). A switch in its middle now keeps the sense it had.
    for (int i = 0; i < 8; i += 2)
    {
        const bool evenClosed = !digitalRead(SwitchNumber[i]), oddClosed = !digitalRead(SwitchNumber[i + 1]); // (active low)
        if (oddClosed && !evenClosed)
            swap(&SwitchNumber[i], &SwitchNumber[i + 1]); // the closed contact becomes the even pin: this position reads 1
    }
}
// ClaudeFix-8-12-2026 (Blue, 8 Dec 2026: an edge switch replaced by a spring-return on-off-on, which rests in its MIDDLE). B124 stopped the coin toss, but
// a calibration still begins by throwing the switch directions away (ResetSwitchNumbers): a switch that rests in its middle all through it - both
// contacts open, nothing to learn from - came out in the DEFAULT order, whatever order it had before. So:
//  - what stands when a calibration begins is kept (the eight switch pins, and the sticks' and knobs' limits);
//  - at Finish a pair that was never seen with exactly one contact closed gets the order it had before (a switch held at an end, or flicked
//    there once during the centring step, is learned as before);
//  - a calibration left before Finish puts all of it back (main.cpp CalibrationAbandon), also when the card cannot give it back.
// (CalibrateEdgeSwitches itself is as B124 left it: which pairs were seen at an end is watched beside it, CalibrationSwitchesSeen.)
static uint8_t SwitchPairsTaught = 0; // bit n: pair n was seen with exactly one contact closed in this calibration's centring step
static uint8_t SwitchNumberBefore[8];
DMAMEM static uint16_t LimitsBefore[5][CHANNELSUSED + 1];
static bool CalibrationKept = false;
bool CalibrationOpen = false; // from a calibration's start to its Finish, or to its being put back
FLASHMEM __attribute__((noinline)) void CalibrationSwitchesSeen() // every pass of the centring step (main.cpp loop), beside CalibrateEdgeSwitches
{
    for (uint8_t i = 0; i < 8; i += 2)
        if (digitalRead(DefaultSwitchNumber[i]) != digitalRead(DefaultSwitchNumber[i + 1]))
            SwitchPairsTaught |= (uint8_t)(1u << (i / 2));
}
FLASHMEM void CalibrationKeep() // a calibration begins: before SetDefaultValues, ResetSwitchNumbers and ReduceLimits
{
    for (uint8_t i = 0; i < 8; ++i)
        SwitchNumberBefore[i] = SwitchNumber[i];
    for (uint8_t i = 0; i <= CHANNELSUSED; ++i)
    {
        LimitsBefore[0][i] = ChannelMin[i];
        LimitsBefore[1][i] = ChannelMidLow[i];
        LimitsBefore[2][i] = ChannelCentre[i];
        LimitsBefore[3][i] = ChannelMidHi[i];
        LimitsBefore[4][i] = ChannelMax[i];
    }
    SwitchPairsTaught = 0;
    CalibrationKept = true;
    CalibrationOpen = true;
}
FLASHMEM void CalibrationPutBack() // a calibration left before Finish
{
    CalibrationOpen = false;
    if (!CalibrationKept)
        return;
    for (uint8_t i = 0; i < 8; ++i)
        SwitchNumber[i] = SwitchNumberBefore[i];
    for (uint8_t i = 0; i <= CHANNELSUSED; ++i)
    {
        ChannelMin[i] = LimitsBefore[0][i];
        ChannelMidLow[i] = LimitsBefore[1][i];
        ChannelCentre[i] = LimitsBefore[2][i];
        ChannelMidHi[i] = LimitsBefore[3][i];
        ChannelMax[i] = LimitsBefore[4][i];
    }
}
FLASHMEM void CalibrationSwitchesFinish() // Finish: before the calibration is saved
{
    CalibrationOpen = false;
    if (!CalibrationKept)
        return;
    for (uint8_t i = 0; i < 8; i += 2)
    {
        if (SwitchPairsTaught & (1u << (i / 2)))
            continue; // learned in this calibration
        const uint8_t a = SwitchNumberBefore[i], b = SwitchNumberBefore[i + 1];
        if ((a == SwitchNumber[i] && b == SwitchNumber[i + 1]) || (a == SwitchNumber[i + 1] && b == SwitchNumber[i]))
        { // (the same two pins, in the order they had)
            SwitchNumber[i] = a;
            SwitchNumber[i + 1] = b;
        }
    }
}


//************************************************************************************************************/
// This function is called when the bank has changed - and when the bank is to be SHOWN AGAIN (the motor switch moved: main.cpp GetBank).
// B211 (the thirteenth review): SHOWN AGAIN IS NOT CHANGED. With the bank the same as it was, the trims, the bank's name and the model's name are
// drawn again and that is all: no page is read again, none loses what was typed on it, nothing is taken into a bank. (PreviousBank is the bank
// that was left, or a number that is no bank: 250 behind the screen's restart, 42 behind the receiver options - both mean "show everything".)
void BankHasChanged()
{
    const bool sameBank = Bank == PreviousBank;

    if ((CurrentView == FRONTVIEW) || (CurrentView == TRIM_VIEW))
    {
        for (int pp = 0; pp <= CHANNELSUSED; ++pp)
            LastTrim[Bank][pp] = 0; // force a trimview update (B211: every channel a trim may move - it was the first four, and Trim setup may give a trim any)
        UpdateTrimView();
    }

    if (RotorFlight_V)
    { // msp bank change
       // AddParameterstoQueue(MSP_BANK_CHANGE);
        if (LinkRatesToBanks)
        {
            DualRateInUse = Bank;                   // if linked, DualRateInUse is the same as Bank number
          //  AddParameterstoQueue(MSP_RATES_CHANGE); // and maybe rates change too if linked
            if (!sameBank)
                ShowRatesBank(); // (the Rates page reads the flight controller again: only for a bank that changed)
        }
        // BankCheckIsNeeded = true; // this tells the Ack payload parser to check that the bank change was successful
    }

    if (UseLog)
        LogNewBank();
    if (MotorEnabled == MotorWasEnabled)
    { // When turning off motor, don't sound bank too.
        if (AnnounceBanks && !BankSoundHeld) // B147: a forced redraw (the screen back from a restart) is not a change worth saying
            SoundBank();
    }
    BankSoundHeld = false;
    if (CurrentView == FRONTVIEW)
    {
        ShowBank();
    }
    else
    {
        UpdateModelsNameEveryWhere();
    }
    if (sameBank)
        return; // B211: nothing changed - every page below keeps what it shows and what was typed on it
    if (CurrentView == GRAPHVIEW)
    { // B179 (Malcolm, 4 Nov 2026: "I am more used to simply switching to another bank and assuming that my edits for that bank have
      // been saved"): the curve edits go to the card now, as the page's OK puts them (WriteNewCurve) - not while a model is connected,
      // when the card's write would hold the packets. Then the new bank's curve.
        if (!(BoundFlag && ModelMatched))
            SaveOneModel(ModelNumber);
        DisplayCurveAndServoPos();
    }
    if (CurrentView == SLOWSERVOVIEW)
    { // B211 (the twelfth review): this is the MAIN LOOP's own work, counted as a button's is (Utilities.h CheckForNextionButtonPress) - it was counted
      // against whatever button came last, and told nobody
        const uint32_t lost = BoxesLost;
        BoxesLostAtWork = BoxesLost;
        ReadSpeedsScreen(PreviousBank - 1, true); // B37: with the edits made so far - whole, or not at all (a number that is no bank: nothing is read)
        if (BoxesLost != lost)
            NoteBoxesLost(); // (the speeds edited in the bank that was left are NOT taken: said - a sound, a line)
        UpdateSpeedScreen();
    }
    if (CurrentView == DUALRATESVIEW)
    {
        DisplayNewDualRateBank();
    }
    if (CurrentView == PIDVIEW)
    {
        ShowPIDBank();
    }
    if (CurrentView == RFGOVERNORVIEW_PROFILE)
    {
        ShowGOVBank();
    }
    if (CurrentView == PIDADVANCEDVIEW)
    {
        ShowPIDAdvancedBank();
    }
    if (CurrentView == RESCUEVIEW || CurrentView == RESCUE2VIEW)
        RescueBankChanged(); // B54: the new bank's rescue values
    if (CurrentView == EASYVIEW)
        EasyBankChanged(); // B104: the new bank's numbers under the sliders
    if (CurrentView == ROTORFLIGHTVIEW || CurrentView == RFBACKUP_RESTOREVIEW)
    {
        ShowRFBank();
        ShowRFRate();
    }
    if ((CurrentView == PICKBANKVIEW1) || (CurrentView == PICKBANKVIEW2))
    {
        SendValue((char *)"n0", Bank);
        SendValue((char *)"n1", Bank);
    }
}

#endif