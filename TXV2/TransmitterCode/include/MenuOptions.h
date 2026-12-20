// *************************************** MenuOptions.h  *****************************************
#include <Arduino.h>
#include "1Definitions.h"

#ifndef MENUOPTIONS_H
#define MENUOPTIONS_H

/*********************************************************************************************************************************/

void SystemPage1Start()
{
    char lpm[] = "c0"; // Auto model selection
    char Bwn[] = "Bwn";
    char n0[] = "n0";
    char ScreenViewTimeout[] = "Sto"; // needed for display info
    char Pto[] = "Pto";
    char dGMT[] = "dGMT";
    char Tx_Name[] = "TxName";
    char Tx_Tag[] = "TxTag"; // B216: the transmitter's own name (TransmitterName.h)

    FixDeltaGMTSign();
    if (CurrentView == OPTIONVIEW2)
    {
        const uint32_t gv = GetValue(dGMT);
        if (gv != 65535) // B211: no answer from the screen (65535) is not a time zone - see NO ANSWER IS NOT A NUMBER, Nextion.h
            DeltaGMT = gv;
    }
    SendCommand(pOptionsViewS); // TX options view
    SendValue(n0, SticksMode);
    SendValue(ScreenViewTimeout, ScreenTimeout);
    SendValue(Pto, (Inactivity_Timeout / TICKSPERMINUTE));
    SendText(Tx_Name, TxName);
    SendText(Tx_Tag, TransmitterName); // B216
    SendValue(lpm, AutoModelSelect);
    SendValue(Bwn, LowBattery);
    CurrentView = OPTIONS_VIEW;
    ClearText();
}

/*********************************************************************************************************************************/

// THE STICK MODE FROM THE OPTIONS PAGE (3 Dec 2026, the review of stick modes 3 and 4). Two faults of the page, as old as stick mode 2:
//  - THE PINS FOLLOWED LATE: the mode changed here and the pins at the page's end, five answers from the screen and two saves to the card later -
//    and the sticks are sent all through those waits: for that long the new mode's sense was put on the old mode's pins (a throttle read backwards).
//    Now the mode, the levers' map and the pins change together.
//  - WITH A MODEL CONNECTED: the sticks changed places under the pilot's hands - the throttle on another stick, at once. Now the mode stays, and the
//    pilot is told (a sound; and a box when the model cannot be flying - a box holds the switches, so none while it may fly). CONNECTED = the radio
//    has its model (a test build: or what the lines under its #ifdef say).
// No answer from the screen (65535) is not a mode. Returns true when a new mode was asked for and refused.
FLASHMEM static bool SticksModeMustStay()
{
#ifdef ELRS_TEST
    return (BoundFlag && ModelMatched) || ElrsModelThere(); // (TEST 36: it was ElrsFlies() - true for every ELRS memory, its model on or off)
#else
    return BoundFlag && ModelMatched;
#endif
}
FLASHMEM static bool TakeSticksMode(uint32_t gv)
{
    if (gv == 65535)
        return false;
    const uint8_t wanted = CheckRange(gv, 1, 4); // (modes 3 and 4: 3 Dec 2026)
    if (wanted == SticksMode)
        return false;
    if (SticksModeMustStay())
        return true;
    SticksMode = wanted;
    ResetAllTrims(); // B38: the trim levers follow the sticks (their map is built per stick mode)
    ConfigureStickMode();
    return false;
}
// B216: THE TRANSMITTER'S OWN NAME FROM THE PAGE (TransmitterName.h). It is kept in the Teensy's EEPROM, and a write there can hold the loop for some
// milliseconds: so, as the stick mode, it is not changed while a model is connected, and the pilot is told. Returns true when a new name was refused.
FLASHMEM static bool TakeTransmitterName(const char *typed)
{
    char clean[TXTAG_MAX + 1];
    TxTagClean(clean, typed);
    if (strcmp(clean, TransmitterName) == 0)
        return false;
    if (SticksModeMustStay())
        return true;
    SaveTransmitterName(clean);
    return false;
}
void SystemPage1End()
{
    char ProgressStart[] = "vis Progress,1";
    char ProgressEnd[] = "vis Progress,0";
    char Progress[] = "Progress";
    char TxNme[] = "TxName";
    char TxTag[] = "TxTag"; // B216
    char tnv[] = "tnv";     // B216: 1 on a page file that has the box TxTag
    char lpm[] = "c0";
    char Bwn[] = "Bwn";
    char n0[] = "n0";
    char ScreenViewTimeout[] = "Sto"; // needed for display info
    char Pto[] = "Pto";
    char change[] = "change";
    char cleared[] = "XX:";

    SendCommand(ProgressStart);
    // ClaudeFix-16-7-2026 same guard as EndAudioVisualView: a comms error (65535)
    // must keep the previous setting, not become one (the low-battery
    // threshold could silently revert, among others).
    uint32_t gv;
    bool SticksModeRefused = false;
    gv = GetValue(n0);  if (gv != 65535) SticksModeRefused = TakeSticksMode(gv); // (THE STICK MODE FROM THE OPTIONS PAGE, above)
    SendValue(Progress, 20);
    { // B211: the name into a copy first - no answer from the screen ("") is not a name (the transmitter's name was wiped, and saved)
        char nm[sizeof(TxName)];
        const uint32_t lost = BoxesLost;
        GetText(TxNme, nm, sizeof(nm)); // ClaudeFix-2-7-2026
        if (BoxesLost == lost)
            strcpy(TxName, nm);
    }
    bool TxTagRefused = false;
    if (GetValue(tnv) == 1) // B216: the page HAS the box (a page file from before B216 answers 0 for a part it has not: its "" would be taken for a name wiped)
    {                       // ... and, as the owner's name above, no answer from the screen is not a name
        char nm[TXTAG_MAX + 10];
        const uint32_t lost = BoxesLost;
        GetText(TxTag, nm, sizeof(nm));
        if (BoxesLost == lost)
            TxTagRefused = TakeTransmitterName(nm);
    }
    SendValue(Progress, 40);
    gv = GetValue(lpm); if (gv != 65535) AutoModelSelect = gv;
    SendValue(Progress, 50);
    gv = GetValue(Bwn); if (gv != 65535) LowBattery = CheckRange(gv, 10, 100);
    SendValue(Progress, 60);
    gv = GetValue(ScreenViewTimeout); if (gv != 65535) ScreenTimeout = gv;
    SendValue(Progress, 80);
    gv = GetValue(Pto); if (gv != 65535) Inactivity_Timeout = gv * TICKSPERMINUTE; // B211: (no answer became the longest time there is)
    if (Inactivity_Timeout < INACTIVITYMINIMUM)
        Inactivity_Timeout = INACTIVITYMINIMUM;
    if (Inactivity_Timeout > INACTIVITYMAXIMUM)
        Inactivity_Timeout = INACTIVITYMAXIMUM;
    SendValue(Progress, 90);
    FixDeltaGMTSign();
    SaveTransmitterParameters();
    SaveOneModel(ModelNumber); // ClaudeFix-16-7-2026 LowBattery is stored per-model — persist the new threshold NOW, not just at power-off
    SendText(change, cleared);
    SendValue(Progress, 100);
    CurrentView = TXSETUPVIEW;
    SendCommand(pTXSetupView);
    LastTimeRead = 0;
    SendCommand(ProgressEnd);
    UpdateModelsNameEveryWhere();
    ClearText();
    ConfigureStickMode();
    if (SticksModeRefused)
    {
        PlaySound(WHAHWHAHMSG);
        if (!RadiosMustBeOff())
            MsgBox(pTXSetupView, (char *)"A model is connected.\r\nThe stick mode was not changed.\r\nSwitch the model off first.");
    }
    if (TxTagRefused) // B216
    {
        PlaySound(WHAHWHAHMSG);
        if (!RadiosMustBeOff())
            MsgBox(pTXSetupView, (char *)"A model is connected.\r\nThe transmitter's name was not changed.\r\nSwitch the model off first.");
    }
}

/*****************************************************************************************************/
void Blank()
{
    return;
}

/*********************************************************************************************************************************/

void EndReverseView()
{ // channel reverse flags are 16 individual BITs in var 'ReversedChannelBITS'
    char fs[16][5] = {"fs1", "fs2", "fs3", "fs4", "fs5", "fs6", "fs7", "fs8", "fs9", "fs10", "fs11", "fs12", "fs13", "fs14", "fs15", "fs16"};
    uint8_t i;
    char ProgressStart[] = "vis Progress,1";
    char Progress[] = "Progress";
    bool Altered = false;
    char chgs[512];
    char change[] = "change";
    char cleared[] = "XX:";
    for (uint16_t i = 0; i < 500; ++i)
    { // get copy of any changes
        chgs[i] = TextIn[i + 4];
        chgs[i + 1] = 0;
    }
    SendCommand(ProgressStart);
    for (i = 0; i < 16; ++i)
    {
        SendValue(Progress, (i * (100 / 16)));
        if (InStrng(fs[i], chgs))
        {
            Altered = true;
            uint32_t RevVal = GetValue(fs[i]);
            if (RevVal == 65535)
                continue; // comms error -- ClaudeFix-2-7-2026 do NOT flip a channel's direction on garbage
            if (RevVal)
                ReversedChannelBITS |= 1 << i; // set a BIT
            else
                ReversedChannelBITS &= ~(1 << i); // clear a BIT
        }
    }
    SendText(change, cleared);
    if (Altered)
    {
        SaveOneModel(ModelNumber);
    }
    SendCommand(pRXSetupView);
    CurrentView = RXSETUPVIEW;
    UpdateModelsNameEveryWhere();
}

/*********************************************************************************************************************************/

void StartReverseView()
{ // channel reverse flags are 16 individual BITs in ReversedChannelBITS
    char pReverseView[] = "page ReverseView";
    char fs[16][5] = {"fs1", "fs2", "fs3", "fs4", "fs5", "fs6", "fs7", "fs8", "fs9", "fs10", "fs11", "fs12", "fs13", "fs14", "fs15", "fs16"};
    uint8_t i;
    char ProgressStart[] = "vis Progress,1";
    char ProgressEnd[] = "vis Progress,0";
    char Progress[] = "Progress";

    CurrentView = REVERSEVIEW;
    SendCommand(pReverseView);
    UpdateButtonLabels();
    SendCommand(ProgressStart);
    for (i = 0; i < 16; ++i)
    {
        SendValue(Progress, (i * (100 / 16)));
        if (ReversedChannelBITS & 1 << i)
        { // is BIT set??
            SendValue(fs[i], 1);
        }
        else
        {
            SendValue(fs[i], 0);
        }
    }
    SendCommand(ProgressEnd);
    UpdateModelsNameEveryWhere();
}

/*********************************************************************************************************************************/

void FixCHNames() // channel names on Mix screen now with Bank name and enabled status too.
{
    char MixesView_chM[] = "chM";
    char MixesView_chS[] = "chS";
    char BankNameLable[] = "t10";
    char All[] = "All banks";
    SendText(MixesView_chM, ChannelNames[ScreenData[MASTERCHANNEL] - 1]); // show master channel
    SendText(MixesView_chS, ChannelNames[ScreenData[SLAVECHANNEL] - 1]);  // show slave channel
    if (ScreenData[BANK] > 0)
    {
        SendText(BankNameLable, BankNames[BanksInUse[ScreenData[BANK] - 1]]); // Show bank name
    }
    else
    {
        SendText(BankNameLable, All);
    }
}

/*********************************************************************************************************************************/

void ReadMixValues() // just reads from the screen and saves to Mixes array

{
    Mixes[MixNumber][M_MIX_INPUTS] = ScreenData[0];
    Mixes[MixNumber][M_MIX_OUTPUTS] = ScreenData[1];
    Mixes[MixNumber][M_Bank] = ScreenData[2];
    Mixes[MixNumber][M_MasterChannel] = CheckRange(ScreenData[3], 1, 16); // B11: 17-32 wrote past the channel memory every loop
    Mixes[MixNumber][M_SlaveChannel] = CheckRange(ScreenData[4], 1, 16);
    Mixes[MixNumber][M_ONEDIRECTION] = ScreenData[5];
    Mixes[MixNumber][M_Reversed] = ScreenData[6];
    Mixes[MixNumber][M_OFFSET] = constrain((int)(int16_t)ScreenData[7], -100, 100) + 127; // because it's unsigned (B32: signed now, and within -100..100)
    Mixes[MixNumber][M_Percent] = ScreenData[8];
    FixCHNames();
}

/*********************************************************************************************************************************/

void ShowMixValues() // sends mix values to Nextion screen
{
    char MixesView_MixOutput[] = "Enabled";
    char MixesView_MixInput[] = "c0";
    char MixesView_Bank[] = "FlightMode";
    char MixesView_MasterChannel[] = "MasterChannel";
    char MixesView_SlaveChannel[] = "SlaveChannel";
    char MixesView_Reversed[] = "Reversed";
    char MixesView_Percent[] = "Percent";
    char MixesView_chM[] = "chM";
    char MixesView_chS[] = "chS";
    char MixesView_od[] = "od";
    char MixesView_offset[] = "Offset";

    SendValue(MixesView_MixOutput, Mixes[MixNumber][M_MIX_OUTPUTS]); //  load the ScreenData array with the mix values tomorrow
    ScreenData[MIXINPUT] = Mixes[MixNumber][M_MIX_INPUTS];
    SendValue(MixesView_MixInput, Mixes[MixNumber][M_MIX_INPUTS]);
    ScreenData[MIXOUTPUT] = Mixes[MixNumber][M_MIX_OUTPUTS]; // B05: was M_MIX_INPUTS - a typo that switched the mix's output on or off
    SendValue(MixesView_Bank, Mixes[MixNumber][M_Bank]);
    ScreenData[BANK] = Mixes[MixNumber][M_Bank];
    if (Mixes[MixNumber][M_MasterChannel] == 0)
        Mixes[MixNumber][M_MasterChannel] = 1;
    SendValue(MixesView_MasterChannel, Mixes[MixNumber][M_MasterChannel]);
    ScreenData[MASTERCHANNEL] = Mixes[MixNumber][M_MasterChannel];
    if (Mixes[MixNumber][M_SlaveChannel] == 0)
        Mixes[MixNumber][M_SlaveChannel] = 1;
    SendValue(MixesView_SlaveChannel, Mixes[MixNumber][M_SlaveChannel]);
    ScreenData[SLAVECHANNEL] = Mixes[MixNumber][M_SlaveChannel];
    SendValue(MixesView_Reversed, Mixes[MixNumber][M_Reversed]);
    ScreenData[REVERSED] = Mixes[MixNumber][M_Reversed];
    if (Mixes[MixNumber][M_Percent] == 0)
        Mixes[MixNumber][M_Percent] = 100;
    if (Mixes[MixNumber][M_SlaveChannel] == Mixes[MixNumber][M_MasterChannel])
    {
        Mixes[MixNumber][M_SlaveChannel]++;
        SendValue(MixesView_SlaveChannel, Mixes[MixNumber][M_SlaveChannel]);
        ScreenData[SLAVECHANNEL] = Mixes[MixNumber][M_SlaveChannel];
    }
    SendValue(MixesView_Percent, Mixes[MixNumber][M_Percent]);
    ScreenData[PERCENT] = Mixes[MixNumber][M_Percent];
    SendValue(MixesView_od, Mixes[MixNumber][M_ONEDIRECTION]);
    ScreenData[ONEDIRECTION] = Mixes[MixNumber][M_ONEDIRECTION];
    if (((Mixes[MixNumber][M_OFFSET]) > 227) || ((Mixes[MixNumber][M_OFFSET]) < 27))
        Mixes[MixNumber][M_OFFSET] = 127;                          // zeroed if out of range
    SendValue(MixesView_offset, Mixes[MixNumber][M_OFFSET] - 127); // because it's 'unsigned'
    ScreenData[OFFSET] = Mixes[MixNumber][M_OFFSET] - 127;
    SendText(MixesView_chM, ChannelNames[Mixes[MixNumber][M_MasterChannel] - 1]);
    SendText(MixesView_chS, ChannelNames[Mixes[MixNumber][M_SlaveChannel] - 1]);
}

/***************************************************** ShowChannelName ****************************************************************************/

void ShowChannelName()
{
    char MoveToChannel[] = "Mch";
    char MacrosView_chM[] = "chM";
    const uint32_t gv = GetValue(MoveToChannel);
    if (gv == 65535)
        return; // B211: no answer: the name shown stays
    uint8_t ch = gv;
    if (ch > 0)
        --ch; // no zero
    if (ch > 15)
        ch = 0; // ClaudeFix-2-7-2026 ChannelNames is [16][11]; a comms error gave 254
    SendText(MacrosView_chM, ChannelNames[ch]);
}
/*********************************************************************************************************************************/

static uint8_t MacroValue(char *box, uint8_t old, int lo, int hi)
{ // B33: a typed value beyond its range is cut to the range (a position over 180 drove the servo past its end and then wiped every macro); a comms error keeps the old value
    const uint32_t v = GetValue(box);
    if (v == 65535)
        return old;
    return (uint8_t)constrain((int)v, lo, hi);
}

FLASHMEM void ExitMacrosView() // (B211: in flash, as the other pages' routines are)
{
    char MacroNumber[] = "Mno";
    char TriggerChannel[] = "Tch";
    char MoveToChannel[] = "Mch";
    char MoveToPosition[] = "Pos";
    char Delay[] = "Del";
    char Duration[] = "Dur";
    // B211 (the eleventh review's check of every routine that asks for more than one box): A MACRO IS TAKEN WHOLE, OR NOT AT ALL. Its five boxes
    // went in one by one, each keeping what it had when its box had no answer - a channel newly chosen with the POSITION of the channel before
    // is another macro (the throttle's channel, say, with the position typed for the undercarriage). With a box unanswered nothing is taken,
    // nothing saved, and the page stays (he is told, and presses again).
    // AND ITS BOXES ARE TAKEN ONLY INTO THE MACRO WHOSE VALUES THIS BOARD PUT INTO THEM (PreviousMacroNumber: PopulateMacrosView). The page moves
    // its number by itself and then says so; when that word never came, or the page was never filled (its first question had no answer), the
    // number on the page stands over another macro's boxes - or the card's - and OK took them into the macro of that number. Then nothing is
    // taken: the page is drawn as it is in hand (a sound says so) and stays.
    KEEP_WHOLE(macros, MacrosBuffer);
    const uint32_t shown = GetValue(MacroNumber);
    if (shown == 65535)
        return; // (no answer: he is told, and presses again)
    if (PreviousMacroNumber >= MAXMACROS || shown != (uint32_t)PreviousMacroNumber + 1)
    {
        PlaySound(WHAHWHAHMSG);
        if (PreviousMacroNumber < MAXMACROS)
        {
            const uint8_t was = PreviousMacroNumber;
            SendValue(MacroNumber, was + 1);
            SendValue(TriggerChannel, MacrosBuffer[was][MACROTRIGGERCHANNEL]);
            SendValue(MoveToChannel, MacrosBuffer[was][MACROMOVECHANNEL]);
            SendValue(MoveToPosition, MacrosBuffer[was][MACROMOVETOPOSITION]);
            SendValue(Delay, MacrosBuffer[was][MACROSTARTTIME]);
            SendValue(Duration, MacrosBuffer[was][MACRODURATION]);
            ShowChannelName();
        }
        else
            PopulateMacrosView(); // (never filled: now, for the number it shows)
        return;
    }
    const uint8_t n = PreviousMacroNumber;
    MacrosBuffer[n][MACROTRIGGERCHANNEL] = MacroValue(TriggerChannel, MacrosBuffer[n][MACROTRIGGERCHANNEL], 0, 16);
    MacrosBuffer[n][MACROMOVECHANNEL] = MacroValue(MoveToChannel, MacrosBuffer[n][MACROMOVECHANNEL], 0, 16);
    MacrosBuffer[n][MACROMOVETOPOSITION] = MacroValue(MoveToPosition, MacrosBuffer[n][MACROMOVETOPOSITION], 0, 180);
    MacrosBuffer[n][MACROSTARTTIME] = MacroValue(Delay, MacrosBuffer[n][MACROSTARTTIME], 0, 255);
    MacrosBuffer[n][MACRODURATION] = MacroValue(Duration, MacrosBuffer[n][MACRODURATION], 0, 255);
    if (WorkLostABox())
        return;
    UseMacros = true;
    SaveOneModel(ModelNumber);
    SendCommand(pRXSetupView);
    CurrentView = RXSETUPVIEW;
    UpdateModelsNameEveryWhere();
}

/*********************************************************************************************************************************/
void EndWifiScan()
{
    CurrentView = TXSETUPVIEW;
    SendCommand(pTXSetupView);
    LastTimeRead = 0;
    DoScanEnd();
    UpdateModelsNameEveryWhere();
    ClearText();
}
/*********************************************************************************************************************************/

void StartWifiScan()
{
    if (ModelMatched && BoundFlag)
    { // B24: refused while a model is connected (a scan stops the link and the model goes to failsafe), as Calibrate and Pong refuse
        MsgBox(pTXSetupView, (char *)"The model is connected.\r\nA scan stops its radio link.\r\nSwitch the model off first.");
        return;
    }

    SendCommand(pFhssView);
    DrawFhssBox();
    DoScanInit();
    CurrentMode = SCANWAVEBAND;
    CurrentView = SCANVIEW;
    BlueLedOn();
    ClearText();
}

/***************************************************** Populate Macros View ****************************************************************************/

FLASHMEM void PopulateMacrosView() // (B211: in flash, as the other pages' routines are)
{
    char MacroNumber[] = "Mno";
    char TriggerChannel[] = "Tch";
    char MoveToChannel[] = "Mch";
    char MoveToPosition[] = "Pos";
    char Delay[] = "Del";
    char Duration[] = "Dur";
    // B211 (the eleventh review's check of every routine that asks for more than one box): A MACRO IS TAKEN WHOLE, OR NOT AT ALL (ExitMacrosView says
    // why) - AND THE PAGE'S NUMBER AND ITS BOXES STAY ONE MACRO. The page has moved to another macro's number by itself, and its five boxes still
    // hold the macro before: this routine takes them into that macro, then writes the new macro's values into them. When it could not (the
    // number had no answer - or, now, any box) it went back with the page on the NEW number over the OLD macro's boxes: OK then took those boxes
    // into the macro of that number. The page's number is put back to the macro whose boxes it shows.
    KEEP_WHOLE(macros, MacrosBuffer);
    uint8_t n = PreviousMacroNumber;

    if (n < 8)
    { // Read previous values before moveing to next
        MacrosBuffer[n][MACROTRIGGERCHANNEL] = MacroValue(TriggerChannel, MacrosBuffer[n][MACROTRIGGERCHANNEL], 0, 16);
        MacrosBuffer[n][MACROMOVECHANNEL] = MacroValue(MoveToChannel, MacrosBuffer[n][MACROMOVECHANNEL], 0, 16);
        MacrosBuffer[n][MACROMOVETOPOSITION] = MacroValue(MoveToPosition, MacrosBuffer[n][MACROMOVETOPOSITION], 0, 180);
        MacrosBuffer[n][MACROSTARTTIME] = MacroValue(Delay, MacrosBuffer[n][MACROSTARTTIME], 0, 255);
        MacrosBuffer[n][MACRODURATION] = MacroValue(Duration, MacrosBuffer[n][MACRODURATION], 0, 255);
    }
    const uint32_t shown = GetValue(MacroNumber);
    if (WorkLostABox() || shown < 1 || shown > MAXMACROS)
    { // (a box with no answer: nothing was taken - the keep. He is told, and taps again)
        if (PreviousMacroNumber < MAXMACROS)
            SendValue(MacroNumber, PreviousMacroNumber + 1);
        return;
    }
    n = (uint8_t)(shown - 1);
    SendValue(TriggerChannel, MacrosBuffer[n][MACROTRIGGERCHANNEL]);
    SendValue(MoveToChannel, MacrosBuffer[n][MACROMOVECHANNEL]);
    SendValue(MoveToPosition, MacrosBuffer[n][MACROMOVETOPOSITION]);
    SendValue(Delay, MacrosBuffer[n][MACROSTARTTIME]);
    SendValue(Duration, MacrosBuffer[n][MACRODURATION]);
    ShowChannelName();
    PreviousMacroNumber = n;
}

/******************************************************************************************************************************/
void GotoMacrosView()
{
    char pMacrosView[] = "page MacrosView";
    PreviousMacroNumber = 200; // i.e. no usable number
    SendCommand(pMacrosView);  // Display MacroView
    CurrentView = MACROS_VIEW;
    DelayWithDog(200); // allow enough time for screen to display
    UpdateModelsNameEveryWhere();
    PopulateMacrosView();
}

// ******************************************************************************************************************************
// B216 (ModelNote.h): THE MODEL'S NOTE ON THE MODELS PAGE - the note of the model in hand, in the box MNote, which shows only when there is one.
// (One read of the card, of the slot's small file, when the model in hand is another. A page file from before B216 has no such box: the two
// commands name nothing there and are let go.)
FLASHMEM void ShowModelNote()
{
    MNoteLoad();
    SendText((char *)"MNote", ModelNote);
    SendCommand((char *)(ModelNote[0] ? "vis MNote,1" : "vis MNote,0"));
}
// B216 (Malcolm, 13 Dec 2026: "since tap on the image allows the selection of a new image, let's add a touch on the note allows it to be edited"):
// the Models page's note box opens the screen's keyboard by itself; after its OK the page sends the button code 13 (128 + 13, main.cpp's short list). Only then, and only on that
// page, the box is asked for; taken only when it answered (no answer is not an empty note); a note that is another now is saved with the
// model, as Rename saves the name. The box is then written again from memory, so the page shows what was kept (cleaned, cut).
FLASHMEM void ModelNoteFromModelsPage()
{
    if (CurrentView != MODELSVIEW)
        return; // a late word finds another page: ignored
    char nt[MNOTE_MAX + 12];
    const uint32_t lostBefore = BoxesLost;
    GetText((char *)"MNote", nt, sizeof(nt));
    if (BoxesLost == lostBefore && MNoteSet(nt))
        SaveOneModel(ModelNumber);
    ShowModelNote();
}
// ******************************************************************************************************************************
void ShowModelImage() // the picture the model has, named to the page showing: no question asked (V2 B29)
{
    char temp[60];
    strcpy(temp, "exp0.path=\"sd0/images/");
    strcat(temp, ModelImageFileName);
    strcat(temp, ".jpg\"");
    SendCommand(temp);
    if (CurrentView == MODELSVIEW)
        ShowModelNote(); // B216: on the Models page the model's note lies over the picture's foot - drawn after the picture, each time the picture is
}
void DisplayModelImage() // asked for and shown: where the name can have changed (a model loaded, a picture chosen)
{
    CheckModelImageFileName();
    ShowModelImage();
}

/******************************************************************************************************************************/
void GotoModelsView()
{
    char prompt[] = "The model is connected.\r\n\r\nOpen Models anyway?";
    if (ModelMatched && BoundFlag)
    {
        if (!GetConfirmation(pRXSetupView, prompt))
            return;
    }

    CheckModelImageFileName(); // (before the page, not after: a page just loaded answers late)
    SendCommand(pModelsView);
    CurrentView = MODELSVIEW;
    ShowModelImage();
    UpdateModelsNameEveryWhere();
    strcpy(MOD, ".MOD");
    BuildDirectory();
    strcpy(Mfiles, "Mfiles");
    LoadFileSelector();
    ShowFileNumber();
    PreviousModelNumber = ModelNumber; // save number
    LoadModelSelector();
}
// B211 (Malcolm, 18 Nov 2026: "opening the models page while armed should be disabled. I.e. impossible, not merely discouraged."): THE SCREEN'S
// MODELS BUTTON (function 4, main.cpp) DOES NOTHING WHILE THE MODEL MAY FLY. The page reads other models' memories into the one in use (its
// list every slot, its wheel the row it rests on) - "Open Models anyway?" was a question, answered in a hurry. The test is the transmitter's
// own, the one the Rotorflight pages refuse a save by: the safety off (no safety switch: the motor switch on), or an arming channel the
// transmitter does not manage standing high. No box - a box that waits does not read the switches: the warning sound, a line for the log.
// (GotoModelsView itself - the page's own returns to itself after a new name or a model exchange - is as it was.)
// (e100b: with NO safety switch defined ModelSeemsArmed's own "the safety is off" stands for good for a Rotorflight model - the button was
// refused on the bench at every start. It is asked only where a safety switch is defined; with none the motor switch decides, as everywhere.)
FLASHMEM bool ModelsPageRefused()
{
    char why[128];
    if (!RadiosMustBeOff() && !(SafetyIsDefined() && ModelSeemsArmed(why, sizeof(why))))
        return false;
    PlaySound(WHAHWHAHMSG);
    KeepScreenNote("Models page not opened: it may fly", false);
    return true;
}
FLASHMEM void GotoModelsViewAsked()
{
    if (ModelsPageRefused())
        return;
    const uint8_t from = CurrentView;
    GotoModelsView();
    if (CurrentView == MODELSVIEW)
        ViewCallPush(MODELSVIEW, from); // B216 (ViewReturn.h): the page did open (no "No" to "Open Models anyway?") - its OK goes back to the Model menu
}

/******************************************************************************************************************************/
void DoLastTimeRead()
{
    LastTimeRead = 0;
}
/******************************************************************************************************************************/

void ModelViewEnd()
{
    char pr[] = "Select ";
    char buf[60];
    char q[] = "?";
    if (PreviousModelNumber != ModelNumber)
    {
        strcpy(buf, pr);
        strcat(buf, ModelName);
        strcat(buf, q);
        if (!GetConfirmation(pModelsView, buf)) // (B211: the answer as the question gave it - Confirmed may have been written over by a later box)
        {
            ModelNumber = PreviousModelNumber;
            ReadOneModel(ModelNumber);
        }
        else
            CentreNotePending = true; // B126: the model chosen is looked at on the front page (CentreNoteTick)
    }
    SaveAllParameters();
    // B216 (Malcolm, 13 Dec 2026: OK goes back to the page that called): the Model menu opened this page, and OK goes back there - WHEN THE MODEL IS
    // THE ONE IT WAS. Another model chosen (and confirmed: a "No" above put the old number back) is looked at on the front page, as ever: its name,
    // its picture, its bank, and the centre note (CentreNoteTick waits for that page).
    if (PreviousModelNumber != ModelNumber || !ViewReturnFrom(MODELSVIEW))
        GotoFrontView();
    ModelMatchFailed = false; // allows us to match with selected model.
}

/******************************************************************************************************************************/

// B169 (Malcolm, 2 Nov 2026: "if the user double taps on the name of a backup file on the right-hand side of this screen, I would
// like it to put up a little box which shows the date and time that that file was written"). Both lists of the Models page send
// the same code (1); where the finger lifted (the screen's tch2, its x) says which list it was: the backup list is x 498-788.
// Two taps on the same backup file within a second open the box. The list is a wheel: the first tap turns it so that the file
// tapped sits in the highlighted band, so the second tap is on that band (the help says so). The date is the card's own (the
// file's modify time), right from B169 on: ReadTheRTC now sets the Teensy's clock from the clock chip, and the card's library
// dates every file it writes from that clock (it started at 1 Jan 2019 at every power-up before, so a file written before B169
// carries no real date). B171: tch2 is asked for by its bare name (GetSysValue) - as "tch2.val" the screen answered 0 and no tap
// counted - and a tap's time is when its code arrived, before the 100 ms wait and the reads: the gap between two taps is the
// pilot's, not ours.
// B212 (Malcolm, 24 Nov 2026): the box says when the model in the file was last EDITED - the time kept in the file's own data (SDcard.h, at
// MODEL_EDITED_LEN), which a copy to another transmitter's card does not change. The card's date is "now" on every card the file is written
// to: it is shown only for a file that carries no edited time, and called what it is. The same box, for the model in memory, on two taps
// on its name in the left list.
FLASHMEM static void EpochWords(char *out, size_t n, uint32_t when) // "23 Nov 2026 at 15:42" (FLASHMEM, as the two boxes below: a page's words, not the loop's - RAM1 keeps its room)
{
    static const char Months[12][4] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    tmElements_t tm;
    breakTime((time_t)when, tm);
    snprintf(out, n, "%u %s %u at %02u:%02u", (unsigned)tm.Day, Months[(tm.Month + 11) % 12], (unsigned)tm.Year + 1970, (unsigned)tm.Hour, (unsigned)tm.Minute);
}
FLASHMEM static uint32_t ModFileEditedEpoch(File &f) // looks along the file for its mark and the edited time after it; the model in memory is not touched
{
    uint8_t w[MODEL_MARK_LEN + MODEL_EDITED_LEN];
    int have = 0;
    f.seek(0);
    for (uint32_t i = 0; i < 16384; ++i) // (a .MOD is under 4000 bytes)
    {
        const int b = f.read();
        if (b < 0)
            break;
        if (have == (int)sizeof(w))
        {
            memmove(w, w + 1, sizeof(w) - 1);
            --have;
        }
        w[have++] = (uint8_t)b;
        uint32_t when = 0;
        if (have == (int)sizeof(w) && i + 1 >= MODEL_MARK_FLOOR + sizeof(w) && ModelMarkInWindow(w, &when))
            return when; // the file's own mark: the time its block holds, or none (a file from a firmware that kept no edited time)
        if ((i & 255) == 255)
            KickTheDog();
    }
    return 0;
}
FLASHMEM static void ShowModelEditedDate() // the model in memory (two taps on its name in the left list)
{
    char msg[160], when[40];
    if (ModelEditedEpoch)
    {
        EpochWords(when, sizeof(when), ModelEditedEpoch);
        snprintf(msg, sizeof(msg), "%s\r\nLast edited %s", ModelName, when);
    }
    else
        snprintf(msg, sizeof(msg), "%s\r\nLast edited: not recorded yet.\r\nIts next change records it.", ModelName);
    MsgBox(pModelsView, msg);
}
FLASHMEM static void ShowBackupFileDate(uint32_t row)
{
    if (row >= 150 || TheFilesList[row][0] <= ' ')
        return;
    char name[14];
    int n = 0;
    while (n < 12 && TheFilesList[row][n] > ' ' && TheFilesList[row][n] < 127)
    { // (as ShowFileNumber reads the list: up to 12 characters, to the first blank)
        name[n] = TheFilesList[row][n];
        ++n;
    }
    name[n] = 0;
    AddPath(name); // /mod/NAME.MOD into SearchFile
    char msg[160];
    File f = SD.open(SearchFile, FILE_READ);
    if (!f)
        snprintf(msg, sizeof(msg), "%s\r\nThe file could not be opened.", name);
    else
    {
        static const char Months[12][4] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
        DateTimeFields dt;
        const uint32_t size = f.size();
        const bool dated = f.getModifyTime(dt) && dt.year >= 124; // 2024 or later: a date from a clock that was set
        const uint32_t edited = ModFileEditedEpoch(f);            // B212: the time kept in the file's own data
        f.close();
        if (edited)
        {
            char when[40];
            EpochWords(when, sizeof(when), edited);
            snprintf(msg, sizeof(msg), "%s\r\nLast edited %s\r\n(%lu bytes)", name, when, (unsigned long)size);
        }
        else if (dated) // (the card's date: when the file was written to THIS card - not when the model was edited)
            snprintf(msg, sizeof(msg), "%s\r\nLast edited: not recorded in this file.\r\nWritten to this card %u %s %u at %02u:%02u\r\n(%lu bytes)", name, (unsigned)dt.mday, Months[dt.mon % 12], (unsigned)dt.year + 1900, (unsigned)dt.hour, (unsigned)dt.min, (unsigned long)size);
        else
            snprintf(msg, sizeof(msg), "%s\r\nNo date recorded: it was written before\r\nthe clock reached the card.\r\n(%lu bytes)", name, (unsigned long)size);
    }
    MsgBox(pModelsView, msg);
}
static void BackupFileTapped(uint32_t at) // at = millis() when the tap's code arrived
{
    static uint32_t lastTapMs = 0;
    static uint32_t lastRow = 0xFFFFFFFF;
    static uint32_t lastModelTapMs = 0; // B212: the left list - two taps on the model that is chosen say when it was last edited
    static uint32_t lastModel = 0;
    const uint32_t x = GetSysValue(SCREEN_X); // where the finger lifted (B171: by its bare name)
    if (x == 65535)
    { // a reply that never came
        lastTapMs = 0;
        lastModelTapMs = 0;
        return;
    }
    if (x < 490)
    { // the left list: the model memories (the first tap has chosen the model - CheckModelName, before this)
        const bool again = ModelNumber == lastModel && lastModelTapMs != 0 && (at - lastModelTapMs) < 1000;
        lastTapMs = 0;
        lastModel = ModelNumber;
        lastModelTapMs = again ? 0 : at;
        if (again)
            ShowModelEditedDate();
        return;
    }
    lastModelTapMs = 0;
    const uint32_t row = GetValue((char *)"Mfiles");
    if (row == 65535)
        return;
    const bool twice = row == lastRow && lastTapMs != 0 && (at - lastTapMs) < 1000;
    lastRow = row;
    lastTapMs = at;
    if (!twice)
        return;
    lastTapMs = 0;
    ShowBackupFileDate(row);
}
void DoMFName()
{
    const uint32_t at = millis(); // B171: the tap's time is now, not after the wait and the reads below
    DelayWithDog(100);
    CheckModelName();
    if (CurrentView == MODELSVIEW)
        BackupFileTapped(at); // B169: two quick taps on a backup file say when it was written
}

/******************************************************************************************************************************/
// This function receives upto 50 data elements from the Nextion display and loads it into ScreenData array of uint16_t

void ReceiveLotsofData()
{
    int i = 0;
    union
    {
        uint8_t First4Bytes[4];
        uint32_t FirstDWord;
    } NextionData;

    for (int field = 1; field < 49; ++field)
    {
        int offset = field * 4;
        for (int p = 0; p < 4; ++p)
            NextionData.First4Bytes[p] = TextIn[offset + p];
        const int32_t sv = (int32_t)NextionData.FirstDWord;
        if (NextionData.FirstDWord < 0xFFFF || (CurrentView == MIXESVIEW && i == 7 && sv < 0 && sv >= -200))
        { // B32: a negative Offset arrived as a huge unsigned number and ended the read here, so neither it nor the Percent after it was stored
            ScreenData[i] = (uint16_t)(int16_t)sv;
            ++i;
        }
        else
        {
            break;
        }
    }
    switch (CurrentView)
    {
    case MIXESVIEW:
        ReadMixValues();
        break;
    case DUALRATESVIEW:
        DualRatesRefresh();
        break;
    default:
        break;
    }
}

/******************************************************************************************************************************/

void SaveSwitches()
{
    SaveTransmitterParameters();
    DelayWithDog(100);
    char pTXSetupView[] = "page TXSetupView";
    SendCommand(pTXSetupView);
    CurrentView = TXSETUPVIEW; // B216 (13 Dec 2026): the view stayed the Switches page's behind Transmitter setup - its live switch words went on being
                               // written to that page, and Help or the screen saver "came back" to a page that was not showing
}

/******************************************************************************************************************************/

void StartTXSetupView()
{
    CurrentView = TXSETUPVIEW;
    SendCommand(pTXSetupView);
    UpdateModelsNameEveryWhere();
    ClearText();
}

/******************************************************************************************************************************/

void StartAudioVisualView()
{

    char n0[] = "n0";
    char n2[] = "n2";
    char n3[] = "n3";
    char h0[] = "h0";
    char Ex1[] = "Ex1"; // slider
    char c0[] = "c0";
    char c1[] = "c1";
    char c2[] = "c2"; // now its variometer
    char c3[] = "c3";
    char c4[] = "c4";
    char c5[] = "c5";
    CurrentView = AUDIOVIEW;
    SendCommand(pAudioView);
    SendValue(Ex1, AudioVolume);
    VariometerBank = CheckRange(VariometerBank, 0, 3);
    SendValue(n2, VariometerBank);
    VariometerThreshold = CheckRange(VariometerThreshold, 0, 1000);
    SendValue(n0, VariometerThreshold);
    VariometerSpacing = CheckRange(VariometerSpacing, 50, 1000);
    SendValue(n3, VariometerSpacing);
    SendValue(h0, Brightness);
    SendValue(c0, PlayFanfare);
    SendValue(c1, TrimClicks);
    SendValue(c2, UseVariometer);
    SendValue(c3, SpeakingClock);
    SendValue(c4, AnnounceBanks);
    SendValue(c5, AnnounceConnected);
    SetAudioVolume(AudioVolume);
    ClearText();
}

/******************************************************************************************************************************/

void EndAudioVisualView()
{
    char n0[] = "n0";
    char n2[] = "n2";
    char n3[] = "n3";
    char c0[] = "c0";
    char c1[] = "c1";
    char c2[] = "c2";
    char c3[] = "c3";
    char c4[] = "c4";
    char c5[] = "c5";
    char Ex1[] = "Ex1"; // slider
    char h0[] = "h0";
    // ClaudeFix-16-7-2026 A comms error (65535) was being STORED: checkboxes flipped
    // themselves on and sliders jumped ("settings spontaneously change").
    // Before the 2-July read-back fix a bad read returned a stale-but-sane
    // value, which hid this; now an error keeps the previous setting.
    // B177 (Malcolm, 4 Nov 2026: "all sound switches had been spontaneously turned off. I had not moved them"): this ran
    // on a 24-bit code 3 that was no press - the tail of a split burst from the log page (Nextion.h) - with another page
    // showing, and the screen answers 0 for every box it has not got: volume 0, the six switches off, the variometer's
    // numbers 0 (the bytes that changed in models.dat on 3 Nov). Split bursts are gone; and this now reads nothing unless
    // this board is on the Sounds page AND the screen shows it: the brightness box is never 0 there (10 at least).
    if (CurrentView != AUDIOVIEW)
    {
        LogSoundsLine("Sounds page OK refused: not on the Sounds page");
        ClearText();
        return;
    }
    uint32_t gv;
    gv = GetValue(h0);
    if (gv == 0)
    {
        LogSoundsLine("Sounds page OK refused: the screen answered 0 for the brightness - it is not showing the page");
        ClearText();
        return;
    }
    if (gv != 65535) Brightness = gv;
    const uint8_t wasVolume = AudioVolume;
    const bool was[6] = {PlayFanfare, TrimClicks, UseVariometer, SpeakingClock, AnnounceBanks, AnnounceConnected};
    gv = GetValue(Ex1); if (gv != 65535) AudioVolume = gv;
    gv = GetValue(n2);  if (gv != 65535) VariometerBank = CheckRange(gv, 0, 3);
    gv = GetValue(n0);  if (gv != 65535) VariometerThreshold = CheckRange(gv, 0, 1000);
    gv = GetValue(n3);  if (gv != 65535) VariometerSpacing = CheckRange(gv, 50, 1000);
    gv = GetValue(c0);  if (gv != 65535) PlayFanfare = gv;
    gv = GetValue(c1);  if (gv != 65535) TrimClicks = gv;
    gv = GetValue(c2);  if (gv != 65535) UseVariometer = gv;
    gv = GetValue(c3);  if (gv != 65535) SpeakingClock = gv;
    gv = GetValue(c4);  if (gv != 65535) AnnounceBanks = gv;
    gv = GetValue(c5);  if (gv != 65535) AnnounceConnected = gv;
    if (wasVolume != AudioVolume || was[0] != PlayFanfare || was[1] != TrimClicks || was[2] != UseVariometer || was[3] != SpeakingClock || was[4] != AnnounceBanks || was[5] != AnnounceConnected)
    { // B177: a change of the sounds is written down, old > new
        char line[140];
        snprintf(line, sizeof(line), "Sounds saved: volume %u>%u fanfare %u>%u clicks %u>%u vario %u>%u clock %u>%u banks %u>%u connected %u>%u",
                 (unsigned)wasVolume, (unsigned)AudioVolume, (unsigned)was[0], (unsigned)PlayFanfare, (unsigned)was[1], (unsigned)TrimClicks, (unsigned)was[2], (unsigned)UseVariometer,
                 (unsigned)was[3], (unsigned)SpeakingClock, (unsigned)was[4], (unsigned)AnnounceBanks, (unsigned)was[5], (unsigned)AnnounceConnected);
        LogSoundsLine(line);
    }
    SetAudioVolume(AudioVolume);
    CurrentView = TXSETUPVIEW;
    SendCommand(pTXSetupView);
    LastTimeRead = 0;
    SaveTransmitterParameters();
    UpdateModelsNameEveryWhere();
    Variometer_InitDone = false; // re-initialise variometer in case settings were changed
    ClearText();
}

// ********************************************************************************************************************************************

void DeleteModel()
{

    char Prompt[60];
    char del[] = "Delete ";
    char ques[] = "?";
    char MMems[] = "MMems";
    char msg[] = "Model deleted!";
    strcpy(Prompt, del);
    strcat(Prompt, ModelName);
    strcat(Prompt, ques);
    const uint32_t Named = ModelNumber; // (10 Nov 2026) the model the question names: ModelName is the one loaded, ModelNumber's
    (void)MMems;
    if (GetConfirmation(pModelsView, Prompt))
    {
        // (10 Nov 2026, the code review) THAT model, not the screen asked again: a missed reply (65535) became model 1 - the
        // wrong model erased -, and a wheel turned meanwhile chose a model the question never named
        if (Named < 1 || Named >= MAXMODELNUMBER)
        {
            ClearText();
            return;
        }
        ModelNumber = Named;
        SetDefaultValues();
        SaveOneModel(ModelNumber);
        LoadModelSelector();
        MsgBox(pModelsView, msg);
    }
    ClearText();
}

// ********************************************************************************************************************************************

FLASHMEM void InputsViewEnd() // (B211: in flash, as the other pages' routines are - the fast memory has under a kilobyte left before its next 32 kB block)
{
    char ProgressStart[] = "vis Progress,1";
    char Progress[] = "Progress";
    char InputStick_Labels[16][4] = {"c1", "c2", "c3", "c4", "c5", "c6", "c7", "c8", "c9", "c10", "c11", "c12", "c13", "c14", "c15", "c16"};
    char OutputStick_Labels[16][4] = {"n4", "n5", "n6", "n7", "n8", "n9", "n10", "n11", "n12", "n13", "n14", "n15", "n16", "n17", "n18", "n19"};
    char InputTrim_labels[4][4] = {"n0", "n1", "n2", "n3"};
    char changes[260];
    char changes_label[] = "change";
    char ChangesCleared[] = "XX:"; // clear the changes label The two Xs are just so that I can see it even when blank
    bool Altered = false;

    for (uint16_t i = 0; i < 250; ++i) // get the changes from the Nextion TextIn
    {
        changes[i] = TextIn[i + 4];
        changes[i + 1] = 0;
    }

    SendCommand(ProgressStart);
    // B211 (the eighth review, 15 Nov 2026): WHICH STICK DRIVES WHICH CHANNEL is taken whole, or not at all. Each box went
    // straight into the map, and a box with no answer (65535: a missed reply, the screen's keyboard up, the page gone) was
    // "checked" into a channel: a stick on another channel, saved. Now the page is read into copies, and the copies become the
    // map only when every box asked for has answered (the pilot is told otherwise: Utilities.h CheckForNextionButtonPress).
    uint8_t in[16], out[16], trim[4];
    memcpy(in, InPutStick, sizeof(in));
    memcpy(out, ChannelOutPut, sizeof(out));
    memcpy(trim, InputTrim, sizeof(trim));
    const uint32_t lost = BoxesLost;
    for (uint8_t i = 0; i < 16; ++i)
    {
        if (InStrng(InputStick_Labels[i], changes)) // if this input stick has changed
        {
            in[i] = CheckRange((GetValue(InputStick_Labels[i]) - 1), 0, 15); // get the value and check it
            Altered = true;                                                  // set the flag
        }
        if (InStrng(OutputStick_Labels[i], changes)) // if this output channel has changed
        {
            out[i] = CheckRange((GetValue(OutputStick_Labels[i]) - 1), 0, 15); // get the value and check it
            Altered = true;                                                    // set the flag
        }
        if (i < 4)
        {
            if (InStrng(InputTrim_labels[i], changes)) // if this  trim output has changed
            {
                trim[i] = CheckRange((GetValue(InputTrim_labels[i]) - 1), 0, 15); // get the value and check it
                Altered = true;                                                  // set the flag
            }
        }
        if (Altered)
            SendValue(Progress, (((i + 1) * 100) / 16) - 1);
    }
    if (BoxesLost != lost)
        Altered = false; // a box gave no answer: nothing of this page is taken
    if (Altered)
    {
        memcpy(InPutStick, in, sizeof(in));
        memcpy(ChannelOutPut, out, sizeof(out));
        memcpy(InputTrim, trim, sizeof(trim));
        SendValue(Progress, 95);
        SendText(changes_label, ChangesCleared);
        CheckOutPutChannels();
        SaveOneModel(ModelNumber);
    }
    SendValue(Progress, 100);
    UpdateButtonLabels();
    CurrentView = RXSETUPVIEW;
    SendCommand(pRXSetupView);
    LastTimeRead = 0;
    ClearText();
}
/*********************************************************************************************************************************/
FLASHMEM void StartBuddyView() // (B216: in flash, as the other pages' routines are - it makes the room in the fast memory for the few lines B216 adds elsewhere)
{
    ViewCallPush(BUDDYVIEW, CurrentView); // B216 (ViewReturn.h): its OK goes back to Transmitter setup, which opened it
    char BuddyM[] = "BuddyM";
    char BuddyP[] = "BuddyP";
    char pBuddyView[] = "page BuddyView";
    char cb0[] = "cb0";
    char cb1[] = "cb1";
    char cb2[] = "cb2";

    char VisCommand[512];   // Large enough to hold the full command string
    char InVisCommand[512]; // Large enough to hold the full command string

    const char *visCommands[] = {
        "vis t1,1",
        "vis t2,1",
        "vis t3,1",
        "vis t6,1",
        "vis t7,1",
        "vis b0,1",
        "vis cb0,1",
        "vis cb1,1",
        "vis cb2,1"};

    const char *invisCommands[] = {
        "vis t1,0",
        "vis t2,0",
        "vis t3,0",
        "vis t6,0",
        "vis t7,0",
        "vis b0,0",
        "vis cb0,0",
        "vis cb1,0",
        "vis cb2,0"};

    VisCommand[0] = '\0';   // Start with an empty string
    InVisCommand[0] = '\0'; // Start with an empty string

    for (uint8_t i = 0; i < 9; ++i)
    {
        strcat(VisCommand, visCommands[i]);
        strcat(VisCommand, "\xFF\xFF\xFF");
        strcat(InVisCommand, invisCommands[i]);
        strcat(InVisCommand, "\xFF\xFF\xFF");
    }

    SendCommand(pBuddyView); // load the Buddy screen.
    CurrentView = BUDDYVIEW;

    SendValue(BuddyM, BuddyMasterOnWireless);
    SendValue(BuddyP, BuddyPupilOnWireless);
    SendValue(cb0, Buddy_Low_Position);
    SendValue(cb1, Buddy_Mid_Position);
    SendValue(cb2, Buddy_Hi_Position);

    if (BuddyMasterOnWireless)
        SendCommand(VisCommand); // Master options become visible if Master is ON.
    else
        SendCommand(InVisCommand); // master options are invisible if Master is NOT ON.
}

/******************************************************************************************************************************/

void EndBuddyView()
{
    char BuddyM[] = "BuddyM";
    char BuddyP[] = "BuddyP";
    char cb0[] = "cb0";
    char cb1[] = "cb1";
    char cb2[] = "cb2";
    char Prompt[] = "Middle and Up both give control\r\nto the instructor (Master).\r\nKeep these switch positions?";

    {
        const uint32_t p = GetValue(BuddyP), m = GetValue(BuddyM);   // B156: a reply that never came (65535) changes nothing
#ifdef ELRS_TEST // (17 Dec 2026) not made a pupil while its own ELRS model may fly: the model would get no more sticks, and the module would stay on beside the master's
        if (p != 65535 && p && !BuddyPupilOnWireless && !ElrsMayBePupil())
        {
            SendValue(BuddyP, 0);
            SendValue(BuddyM, BuddyMasterOnWireless); // (ticking the one may have cleared the other)
            PlaySound(WHAHWHAHMSG);
            return;
        }
#endif
        if (p != 65535)
            BuddyPupilOnWireless = p;
        if (m != 65535)
            BuddyMasterOnWireless = m;
        if (!BuddyMasterOnWireless)
            BuddyState = BUDDY_OFF; // (17 Dec 2026) no master, no pupil flying: with the buddy switch held at Buddy or Nudge as Master was unticked this stood for good (ReadBuddySwitch reads
                                    // it for a master only), and FixMotorChannel then left the throttle to the stick with the motor switch off
    }
    WirelessBuddy = BuddyPupilOnWireless || BuddyMasterOnWireless;
    if (WirelessBuddy)
        FHSS_data::PaceMaker = 5; // only 200 HZ for Buddy
    else
        FHSS_data::PaceMaker = PACEMAKER; // flat out speed without buddy

    { // B18: a list closed without a choice says 255 (and a comms error 65535): the old value stays
        uint32_t v;
        v = GetValue(cb0); if (v <= 3) Buddy_Low_Position = v; // here we read what to do at each switch position
        v = GetValue(cb1); if (v <= 3) Buddy_Mid_Position = v;
        v = GetValue(cb2); if (v <= 3) Buddy_Hi_Position = v;
    }

    if (BuddyMasterOnWireless && (!Buddy_Mid_Position && !Buddy_Hi_Position))
    { // Bottom can be master but -- maybe not both top two.
        if (!GetConfirmation(pBuddyView, Prompt))
            return;
    }
    SaveAllParameters();
    UpdateModelsNameEveryWhere();
    RationaliseBuddy();
    // B216 (Malcolm, 13 Dec 2026: OK goes back to the page that called): Transmitter setup opened this page. (What the front page did for the buddy -
    // the two counts at 0, the mode, a pupil's listening begun - RationaliseBuddy has just done itself, the line above.)
    if (!ViewReturnFrom(BUDDYVIEW))
        GotoFrontView();
}

/******************************************************************************************************************************/
void LoadModelSelector()
{
    char MMemsp[] = "MMems.path=\"";
    char MMems[] = "MMems";
    char crlf[] = {13, 10, 0};
    char lb[] = " (";
    char rb[] = ")";
    char nb[4];
    char buf[MAXBUFFERSIZE];
    char mn[] = "modelname";

    int32_t SavedModelNumber = ModelNumber;
    char mark[] = {(char)0x7F, 0}; // B170: a name begun with DEL is drawn in orange by the screen (1.11.157)
    buf[0] = 0;
    for (ModelNumber = 1; ModelNumber < MAXMODELNUMBER; ++ModelNumber)
    {
        ReadOneModel(ModelNumber);
        if (!ModelsMacUnionSaved.Val64)
        {
            strcpy(lb, " [");
            strcpy(rb, "]");
        }
        else
        {
            strcpy(lb, " (");
            strcpy(rb, ")");
        }
        // B170 (Malcolm, 2 Nov 2026): a model changed since it was last backed up or restored - its record's content CRC is
        // not the one its mark remembers - is shown in orange: the backup is behind. Never backed up: plain.
        if (ModelBackupCrc != 0 && ModelBackupCrc != ModelContentCrc)
            strcat(buf, mark);
        NoteModelFileKey(ModelNumber, ModelName); // B216 (main.cpp, "the other way round"): the file name a backup of this memory is first given
        strcat(buf, ModelName);
        strcat(buf, lb);
        Str(nb, ModelNumber, 0);
        strcat(buf, nb);
        strcat(buf, rb);
        strcat(buf, crlf);
    }
    // B211 (the eleventh review; released code had it): THE PILOT'S MODEL IS BACK IN MEMORY BEFORE ANYTHING IS SENT. The list was sent first - and
    // every send waits, flying a connected model (Nextion.h EndSend): from the settings of the LAST slot read for the list, whatever that model is
    // (the Models page is opened with a model connected only after "Open Models anyway?" - which says nothing of another model's mixes).
    ModelNumber = SavedModelNumber;
    ReadOneModel(ModelNumber);
    SendOtherText(MMemsp, buf);
    SendValue(MMems, ModelNumber - 1);
    SendText(mn, ModelName);
}

/******************************************************************************************************************************/
void SetupViewFM()
{
    SaveAllParameters();
    CurrentView = RXSETUPVIEW;
    SendCommand(pRXSetupView);
    UpdateModelsNameEveryWhere();
}

/******************************************************************************************************************************/
void Options2End()
{ // back to setup?
    char dGMT[] = "dGMT";
    char pTXSetupView[] = "page TXSetupView";
    {
        const uint32_t gv = GetValue(dGMT);
        if (gv != 65535) // B211: no answer is not a time zone
            DeltaGMT = gv;
    }
    SaveTransmitterParameters();
    CurrentView = TXSETUPVIEW;
    SendCommand(pTXSetupView);
    UpdateModelsNameEveryWhere();
}
/******************************************************************************************************************************/

FLASHMEM void OptionView3End() //
{
    char TxVCorrextion[] = "t2";
    char n1[] = "n1";
    char n2[] = "n2";
    char n3[] = "n3";
    char n4[] = "n4";
    char pTXSetupView[] = "page TXSetupView";
    char QNH[] = "Qnh";

    char sw0[] = "sw0";
    char sw1[] = "sw1";
    char n0[] = "n0";

    // B211 (the eighth review, 15 Nov 2026): NO ANSWER IS NOT A NUMBER (Nextion.h). Every box here went straight into its
    // setting: with no answer from the screen (65535) the pressure at sea level became 65535 and was SENT TO THE RECEIVER,
    // the log was switched on, the gap became 255 ... Each setting now stays as it is when its box has no answer.
    uint32_t gv;
    gv = GetValue(TxVCorrextion); if (gv != 65535) TxVoltageCorrection = gv;
    gv = GetValue(n2);            if (gv != 65535) { PowerOffWarningSeconds = gv; PowerOffWarningSeconds = CheckRange(PowerOffWarningSeconds, 1, 10); }
    gv = GetValue(QNH);           if (gv != 65535) Qnh = (uint16_t)gv;
    gv = GetValue(n1);            if (gv != 65535 && LEDBrightness != gv) UpdateLED();
    gv = GetValue(n3);            if (gv != 65535) { ConnectionAssessSeconds = gv; ConnectionAssessSeconds = CheckRange(ConnectionAssessSeconds, 1, 6); }
    gv = GetValue(n4);            if (gv != 65535) { ScanSensitivity = gv; ScanSensitivity = CheckRange(ScanSensitivity, 1, 255); }
    gv = GetValue(n0);            if (gv != 65535) { MinimumGap = gv; if (MinimumGap < 10) MinimumGap = 10; }
    gv = GetValue(sw0);           if (gv <= 1) UseLog = gv;
    gv = GetValue(sw1);           if (gv <= 1) LogRXSwaps = gv;
    SaveTransmitterParameters();
    CloseModelsFile();
    AddParameterstoQueue(QNH_SETTING); // 2
    AddParameterstoQueue(QNH_SETTING); // repeat it to ensure that it really is sent
    SendCommand(pTXSetupView);
    CurrentView = TXSETUPVIEW;
    UpdateModelsNameEveryWhere();
}

/******************************************************************************************************************************/

void OptionView3Start()
{
    char TxVCorrextion[] = "t2";
    char n1[] = "n1";
    char n2[] = "n2";
    char n3[] = "n3";
    char n4[] = "n4";
    char lpm[] = "c0"; // Low power mode
    char OptionV3Start[] = "page OptionView3";
    char QNH[] = "Qnh";
    char sw0[] = "sw0";
    char sw1[] = "sw1";
    char n0[] = "n0";

    CurrentView = OPTIONVIEW3;
    SendCommand(OptionV3Start);
    DelayWithDog(250);
    SendValue(TxVCorrextion, TxVoltageCorrection);
    SendValue(n2, PowerOffWarningSeconds);
    SendValue(n3, ConnectionAssessSeconds);
    SendValue(n4, ScanSensitivity);
    SendValue(lpm, AutoModelSelect);
    if (LEDBrightness < 15)
        LEDBrightness = DEFAULTLEDBRIGHTNESS;
    SendValue(n1, LEDBrightness);
    SendValue(QNH, Qnh);
    SendValue(sw0, UseLog);
    SendValue(sw1, LogRXSwaps);
    SendValue(n0, MinimumGap);
}

/******************************************************************************************************************************/

void OptionView2Start()
{
    char dGMT[] = "dGMT"; // Time zone
    char n1[] = "n1";
    char n2[] = "n2";
    char n3[] = "n3";

    char OptionV2Start[] = "page OptionView2";
    char TxVCorrextion[] = "t2";

    if (CurrentView == OPTIONVIEW3)
    { //  TODO: And what if was Options 1??

        uint32_t gv; // B211: no answer (65535) is not a number - each setting stays as it is (as OptionView3End)
        gv = GetValue(TxVCorrextion); if (gv != 65535) TxVoltageCorrection = gv;
        gv = GetValue(n2);            if (gv != 65535) { PowerOffWarningSeconds = gv; PowerOffWarningSeconds = CheckRange(PowerOffWarningSeconds, 1, 10); }
        gv = GetValue(n1);            if (gv != 65535 && LEDBrightness != gv) UpdateLED();
        gv = GetValue(n3);            if (gv != 65535) { ConnectionAssessSeconds = gv; ConnectionAssessSeconds = CheckRange(ConnectionAssessSeconds, 1, 6); }
        SaveAllParameters();
    }

    CurrentView = OPTIONVIEW2;
    LastTimeRead = 0;
    SendCommand(OptionV2Start);
    DelayWithDog(100);
    SendValue(dGMT, DeltaGMT);
}

/******************************************************************************************************************************/
void ResetClock()
{

    char Prompt[] = "Set clock to firmware build time?";
    char Done[] = "Clock set to firmware build time.";

    if (GetConfirmation(pOptionView2, Prompt))
    {
        SetDS1307ToCompilerTime();
        MsgBox(pOptionView2, Done);
    }
}

/******************************************************************************************************************************/

void BuddyChViewStart()
{
    char pBuddyChView[] = "page BuddyChView";
    char fs[16][5] = {"fs1", "fs2", "fs3", "fs4", "fs5", "fs6", "fs7", "fs8", "fs9", "fs10", "fs11", "fs12", "fs13", "fs14", "fs15", "fs16"};
    char mSwitch[] = "mSwitch";
    SendCommand(pBuddyChView);
    CurrentView = BUDDYCHVIEW;
    UpdateButtonLabels();
    SendValue(mSwitch, BuddyHasAllSwitches);

    for (int i = 0; i < 16; ++i)
    {
        if (BuddyControlled & 1 << i)
        {
            SendValue(fs[i], 1);
        }
        else
        {
            SendValue(fs[i], 0);
        }
    }
}

/******************************************************************************************************************************/

void BuddyChViewEnd()
{
    char Progress[] = "Progress";
    char ProgressStart[] = "vis Progress,1";
    char fs[16][5] = {"fs1", "fs2", "fs3", "fs4", "fs5", "fs6", "fs7", "fs8", "fs9", "fs10", "fs11", "fs12", "fs13", "fs14", "fs15", "fs16"};
    char mSwitch[] = "mSwitch";
    char mSwi[] = "mSwi"; // not sure why we need this but the full length string is not always found
    bool Altered = false;
    char chgs[512];
    char change[] = "change";
    char cleared[] = "XX:";
    for (uint16_t i = 0; i < 500; ++i)
    { // get copy of any changes
        chgs[i] = TextIn[i + 4];
        chgs[i + 1] = 0;
    }
    SendCommand(ProgressStart);
    // B211 (the eighth review, 15 Nov 2026): a tick is 0 or 1. No answer from the screen (65535) counted as ticked: "the pupil
    // has all switches", and every channel named in the change list given to the pupil - saved.
    if (InStrng(mSwi, chgs))
    {
        const uint32_t gv = GetValue(mSwitch);
        if (gv <= 1)
        {
            BuddyHasAllSwitches = (gv == 1);
            Altered = true;
        }
    }
    for (int i = 0; i < 16; ++i)
    {
        if (InStrng(fs[i], chgs))
        {
            const uint32_t gv = GetValue(fs[i]);
            if (gv <= 1)
            {
                if (gv)
                    BuddyControlled |= 1 << i;
                else
                    BuddyControlled &= ~(1 << i);
                Altered = true;
            }
        }
        SendValue(Progress, i * (100 / 16));
    }
    if (Altered)
    {
        SendText(change, cleared);
        SaveOneModel(ModelNumber);
        CloseModelsFile();
    }
    SendCommand(pBuddyView);
    CurrentView = BUDDYVIEW;
}

// *******************************************************************************************************************************/
void CheckModelImageFileName() // If the file doesn't exist then set to Noimage .
                               // This also covers zero length name and non ascii characters in the name which also are not found.
{ // V2 B29 (Malcolm, 5-10-2026: "occasionally when I returned to the front screen, the image for the model has been
  // forgotten"): the screen is asked whether the picture is there and given 500 ms to answer; busy with a page just
  // loaded, it sometimes answered later, and silence was taken for "no" - the picture's name was thrown away. Now a
  // picture that is NOT there is the only thing that loses the name; silence keeps it (the screen shows its own
  // "no picture" for a name it cannot find). And the asking is done where the name can have changed - a model loaded,
  // a picture chosen - before a page is loaded, not after; the front page shows the name it has (ShowModelImage).
    char temp[30];
    strncpy(temp, ModelImageFileName, sizeof(temp) - 1);
    temp[sizeof(temp) - 1] = '\0';
    if (strlen(temp) <= 8)
        strcat(temp, ".jpg");
    const int answer = NextionFileExistsOnSD3(temp);
    if (answer == 0)
        strcpy(ModelImageFileName, "Noimage");
}
/******************************************************************************************************************************/

void RXOptionsViewStart() // model Options screen
{
    ViewCallPush(RXSETUPVIEW1, CurrentView); // B216 (ViewReturn.h): opened from the Model menu, its OK goes back there (drawn again from any other page: no call)
    CheckModelImageFileName(); // (before the page, not after: a page just loaded answers late)
    char UseKill[] = "c0";
    char Mchannel[] = "n1";
    char Mvalue[] = "n0";
    char t10[] = "t10";
    char Vbuf[15];
    char RxVCorrextion[] = "n2";
    char c1[] = "c1";
    char n3[] = "n3";
    char Max_Amps[] = "t12";
    char n4[] = "n4"; // TimerDownwards timer minutes
    char c2[] = "c2"; // TimerDownwards timer on off

    SendCommand(pRXSetup1);
    CurrentView = RXSETUPVIEW1;
    SendValue(c1, CopyTrimsToAll);
    SendValue(n3, TrimMultiplier);
    snprintf(Vbuf, 5, "%1.2f", StopFlyingVoltsPerCell);
    SendText(t10, Vbuf);
    
    SendValue(Mvalue, MotorOffMicros()); // B129: in microseconds (it was -100..100: -67 = 833)
    SendValue(Mchannel, MotorChannel + 1);
    SendValue(UseKill, UseMotorKill);
    SendValue(RxVCorrextion, RxVoltageCorrection);
    SendValue(c2, TimerDownwards);
    SendValue((char *)"c3", SixBanks ? 1 : 0); // B130: six banks
    SendCommand((char *)"click c2,0"); // V1B B23: its script shades the minutes box by c2 (the page's start-up ran before c2 came: on, it stayed grey)
    SendValue(n4, TimerStartTime / 60);
    SendValue((char *)"sw0", 1); // redundant
    snprintf(Vbuf, 15, "%d", Max_Safe_Amps); // V1B B23: was "%3.0d", which prints nothing for 0 (the box was blank)
    SendText(Max_Amps, Vbuf);
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: "ELRS receiver (off: LDRC)" - the page hides it unless it is shown here (ElrsCrsf.h)
    ElrsOptionShow();
#endif
    MNoteLoad(); // B216 (ModelNote.h): the model's note, from its slot's file when it has not been looked at yet (one small read of the card)
    SendText((char *)"Note", ModelNote);
    ShowModelImage();
    UpdateModelsNameEveryWhere();
}

/******************************************************************************************************************************/

// B216 (ModelNote.h): THE MODEL'S NOTE, when Model options has the box (its variable nov says 1; a page file from before B216 has neither, answers 0,
// and the note stays as it is). Taken only when the box answered. A note that is another now is saved with the model by whoever called
// ReadRXOptionsView and then saves (OK, Servo types, Model picture; Help does not save: the page is drawn afresh with the note and OK saves it) -
// into the slot's small file, not into the record.
FLASHMEM static void ReadModelNoteBox()
{
    if (GetValue((char *)"nov") == 1)
    {
        char nt[MNOTE_MAX + 12];
        const uint32_t lostBefore = BoxesLost;
        GetText((char *)"Note", nt, sizeof(nt));
        if (BoxesLost == lostBefore)
            MNoteSet(nt);
    }
}
FLASHMEM void ReadRXOptionsView() // B23: the page's values into memory (RXOptionsViewEnd reads them and leaves; Help, Model picture and Servos read them and stay)
{
    char UseKill[] = "c0";
    char Mchannel[] = "n1";
    char Mvalue[] = "n0";
    char t10[] = "t10";
    char fbuf[16];
    char RxVCorrextion[] = "n2";
    char c1[] = "c1";
    char n3[] = "n3";
    char n4[] = "n4"; // TimerDownwards timer minutes
    char c2[] = "c2"; // TimerDownwards timer on off

    char ProgressStart[] = "vis Progress,1";
    char Progress[] = "Progress";

    // (10 Nov 2026, the code review) EVERY box here keeps the value it had when the screen's reply is missed (GetValue gives
    // 65535, GetText ""), as the motor-off value and Six banks already did. Before: a missed trim step became 65535 - any trim
    // off centre then drove its channel to the end of its travel until the model was next loaded -, a missed motor channel
    // became channel 3 (the motor's real channel then followed its stick), and a missed 'Stop flying volts' became 0 (no
    // low-battery warning).
    // B211 (the ninth review, 15 Nov 2026): ... AND THE PAGE IS TAKEN WHOLE, OR NOT AT ALL (Nextion.h KEEP_WHOLE). After the first box
    // with no answer every box behind it has none either - so the page was taken in part: the motor-off value typed, say, and
    // not the motor's channel typed with it. Each of these goes back to what it was when a box asked for here had no answer;
    // and the two that are more than a number (six banks; a test build's receiver switch) are asked for LAST, so that nothing can be lost
    // behind them.
    KEEP_WHOLE(trims, CopyTrimsToAll);
    KEEP_WHOLE(step, TrimMultiplier);
    KEEP_WHOLE(volts, StopFlyingVoltsPerCell);
    KEEP_WHOLE(amps, Max_Safe_Amps);
    KEEP_WHOLE(sfv, SFV);
    KEEP_WHOLE(zero, MotorChannelZero);
    KEEP_WHOLE(corr, RxVoltageCorrection);
    KEEP_WHOLE(kill, UseMotorKill);
    KEEP_WHOLE(motor, MotorChannel);
    KEEP_WHOLE(down, TimerDownwards);
    KEEP_WHOLE(timer, TimerStartTime);
    SendCommand(ProgressStart);
    {
        const uint32_t v = GetValue(c1);
        if (v <= 1)
            CopyTrimsToAll = (v == 1);
    }
    SendValue(Progress, 5);
    {
        const uint32_t v = GetValue(n3);
        if (v != 65535)
            TrimMultiplier = CheckRange((int)v, 0, 25); // (as a model's load holds it, SDcard.h)
    }
    NextionTextMissed = false;
    GetText(t10, fbuf, sizeof(fbuf));  // ClaudeFix-2-7-2026
    TextMustBeNumber(t10, fbuf); // B211: A NUMBER FIELD'S TEXT THAT IS NO NUMBER IS NO ANSWER (Nextion.h)
    if (!NextionTextMissed)
        StopFlyingVoltsPerCell = atof(fbuf);

    NextionTextMissed = false;
    GetText((char *)"t12", fbuf, sizeof(fbuf)); // MCMFix-2-7-2026
    TextMustBeNumber("t12", fbuf); // B211: A NUMBER FIELD'S TEXT THAT IS NO NUMBER IS NO ANSWER (Nextion.h)
    if (!NextionTextMissed)
        Max_Safe_Amps = atoi(fbuf);
    NextionTextMissed = false;

    SFV = StopFlyingVoltsPerCell * 100; // this makes it a 16 bit value I can save easily
    SendValue(Progress, 15);
    {
        int32_t mv = (int32_t)GetValue(Mvalue); // B04: below -100 the byte wrapped round to full throttle
        if (mv >= -9999 && mv <= 9999)          // B211: only a number someone could have typed is taken (four digits; held to 500..2500 as ever, B129).
                                                // A comms error (65535) keeps the old value, as before - and so does any other number that is no typed
                                                // one: a misread in the millions would have made 'motor off' 2500 us, which is full throttle
            MotorChannelZero = MotorOffFromMicros(mv); // B129: microseconds, 500 to 2500, to the byte's 0 to 180
    }
    SendValue(Progress, 30);
    {
        const uint32_t v = GetValue(RxVCorrextion);
        if (v != 65535)
            RxVoltageCorrection = (short int)v;
    }
    SendValue(Progress, 40);
    {
        const uint32_t v = GetValue(UseKill);
        if (v <= 1)
            UseMotorKill = (v == 1);
    }
    SendValue(Progress, 50);
    {
        const uint32_t v = GetValue(Mchannel); // ClaudeFix-2-7-2026 a comms error returned 65535 -> 254 -> OOB writes every loop pass
        if (v >= 1 && v <= 16)
            MotorChannel = (uint8_t)(v - 1);
    }
    SendValue(Progress, 60);
    {
        const uint32_t v = GetValue(c2);
        if (v <= 1)
            TimerDownwards = (v == 1);
    }
    SendValue(Progress, 70);
    {
        const uint32_t v = GetValue(n4);
        if (v != 65535)
            TimerStartTime = (uint16_t)(v * 60);
    }
    { // (B211: these two last - see above. The tenth review: BOTH are asked before either is applied - six banks was set, and then a test build's
      //  box behind it had no answer: the eleven settings above went back, six banks did not)
        const uint32_t lostBefore = BoxesLost;
        const uint32_t six = GetValue((char *)"c3"); // B130: six banks (a comms error, 65535, keeps it as it was)
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: "ELRS receiver (off: LDRC)" (ElrsCrsf.h)
        const uint32_t elrs = GetValue((char *)"c4");
#endif
        if (BoxesLost == lostBefore)
        {
            if (six <= 1)
                SixBanksSet(six == 1);
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY
            ElrsOptionSet(elrs);
#endif
        }
    }
    ReadModelNoteBox(); // B216: the model's note, last of all (nothing of the page can be lost behind it)

}

/******************************************************************************************************************************/
void RXOptionsViewEnd()
{
    char Progress[] = "Progress";
    char change[] = "change";
    char cleared[] = "XX:";
    ReadRXOptionsView();
    SendValue(Progress, 100);
    CurrentView = RXSETUPVIEW;
    PreviousBank = 42;
    BankSoundHeld = true;  // B212 (Malcolm, 20 Nov 2026: "on returning to the front screen the transmitter announces 'Bank 4!' unnecessarily"): the bank
    GetBank();             // is SHOWN again behind Model options - it has not changed, so it is not said (as B147 behind the screen's restart)
    BankSoundHeld = false; // ... and the hold never outlives this call (GetBank returns early outside the normal mode)
    SaveOneModel(ModelNumber);
    SendText(change, cleared);
    UpdateModelsNameEveryWhere();
    if (!ViewReturnFrom(RXSETUPVIEW1)) // B216 (Malcolm, 13 Dec 2026: OK goes back to the page that called): the Model menu, when it opened this page
        GotoFrontView();
    DelayWithDog(200);
    SendInitialSetupParams();
}

/******************************************************************************************************************************/

void StartServosTypeView() // Frequency and centre pulse width
{
    if (CurrentView == RXSETUPVIEW1)
    { // B23: what was typed on Model options goes with us (the page is drawn afresh afterwards)
        ReadRXOptionsView();
        SaveOneModel(ModelNumber);
    }
    ViewCallPush(SERVOTYPESVIEW, CurrentView); // B216 (ViewReturn.h): its OK goes back to Model options, which opened it
    char n_labels[22][5] = {{"n0"}, {"n1"}, {"n2"}, {"n3"}, {"n4"}, {"n5"}, {"n6"}, {"n7"}, {"n16"}, {"n18"}, {"n20"}, {"n8"}, {"n9"}, {"n10"}, {"n11"}, {"n12"}, {"n13"}, {"n14"}, {"n15"}, {"n17"}, {"n19"}, {"n21"}};
    char ch_labels[11][5] = {{"ch1"}, {"ch2"}, {"ch3"}, {"ch4"}, {"ch5"}, {"ch6"}, {"ch7"}, {"ch8"}, {"t13"}, {"t14"}, {"t16"}}; // 11
    char GoServoTypesView[] = "page ServosTypeView";

    SendCommand(GoServoTypesView);

    for (int i = 0; i < 11; ++i)
    {
        SendValue(n_labels[i], ServoFrequency[i]);
        SendValue(n_labels[i + 11], ServoCentrePulse[i]);
        SendText(ch_labels[i], ChannelNames[i]);
    }
    CurrentView = SERVOTYPESVIEW;
    UpdateModelsNameEveryWhere();
}

/******************************************************************************************************************************/

void EndServoTypeView()
{ // Frequency and centre pulse width

    char n_labels[22][5] = {{"n0"}, {"n1"}, {"n2"}, {"n3"}, {"n4"}, {"n5"}, {"n6"}, {"n7"}, {"n16"}, {"n18"}, {"n20"}, {"n8"}, {"n9"}, {"n10"}, {"n11"}, {"n12"}, {"n13"}, {"n14"}, {"n15"}, {"n17"}, {"n19"}, {"n21"}};
    char ProgressStart[] = "vis Progress,1";
    char ProgressEnd[] = "vis Progress,0";
    char Progress[] = "Progress";
    bool Altered = false;
    char chgs[512];
    char change[] = "change";
    char cleared[] = "XX:";
    for (uint16_t i = 0; i < 500; ++i)
    { // get copy of any changes
        chgs[i] = TextIn[i + 4];
        chgs[i + 1] = 0;
    }
    SendCommand(ProgressStart);
    { // B211 (the twelfth review): A CHANNEL'S FREQUENCY AND ITS CENTRE PULSE ARE A PAIR - and the page's whole list is one change: taken whole, or not
      // at all (it was: box by box, "no answer keeps the one in hand" - half a pair saved, and sent to the receiver). (The keeps end with this block:
      // what is done below - the save, the way to the front page - is behind them.)
    KEEP_WHOLE(freq, ServoFrequency);
    KEEP_WHOLE(pulse, ServoCentrePulse);
    for (int i = 0; i < 11; ++i)
    {
        if (InStrng(n_labels[i], chgs))
        { // B211 (the eighth review, 15 Nov 2026): no answer from the screen (65535) is not a frequency. It was stored as one,
          // saved, and SENT TO THE RECEIVER - 65535 Hz, and a centre pulse of 65535 us (found by a run: OK, then a touch on a
          // number box - the screen's keyboard came up, and the boxes still to be read had no answer)
            const uint32_t gv = GetValue(n_labels[i]);
            if (gv != 65535)
            {
                ServoFrequency[i] = gv;
                Altered = true;
            }
        }
        if (InStrng(n_labels[i + 11], chgs))
        {
            const uint32_t gv = GetValue(n_labels[i + 11]);
            if (gv != 65535)
            {
                ServoCentrePulse[i] = gv;
                Altered = true;
            }
        }
        SendValue(Progress, (i + 1) * (100 / 11));
    }
    if (WorkLostABox())
    { // a box had no answer: nothing is taken, nothing saved, nothing sent - and the page is not left (he is told, and presses again; the page's list of
      // what was changed still stands)
        SendCommand(ProgressEnd);
        return;
    }
    }
    if (ServoFrequency[3] != ServoFrequency[2] || ServoFrequency[9] != ServoFrequency[6])
    { // B51: channel 4 shares channel 3's timer and channel 10 channel 7's (the page shows them in grey; they never came through the change list)
        ServoFrequency[3] = ServoFrequency[2];
        ServoFrequency[9] = ServoFrequency[6];
        Altered = true;
    }
    SendValue(Progress, 100);
    SendCommand(ProgressEnd);
    if (Altered)
    {
        SaveOneModel(ModelNumber);
        SendText(change, cleared);
        AddParameterstoQueue(SERVO_FREQUENCIES);  // SERVO_FREQUENCIES
        AddParameterstoQueue(SERVO_PULSE_WIDTHS); // SERVO_PULSE_WIDTHS
        SendText(change, cleared);
    }
    if (!ViewReturnFrom(SERVOTYPESVIEW)) // B216 (Malcolm, 13 Dec 2026: OK goes back to the page that called): Model options, drawn afresh from memory
        GotoFrontView();
}
//******************************************************************************************************************************/
void ReturnToModelSetupView()
{
    RXOptionsViewStart();
}

#endif
