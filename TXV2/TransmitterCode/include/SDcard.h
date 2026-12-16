// ********************** SDcard.h ***********************************************
// This file contains  the functions for reading and writing to the SD card for MODEL MEMORIES and TRANSMITTER PARAMETERS

#include <Arduino.h>
#include "1Definitions.h"
#include <SPI.h>

#ifndef SD_CARD_H
#define SD_CARD_H

/*********************************************************************************************************************************/
void SaveCheckSum32()
{ // uses 5 bytes. Last one is indicator of use.

    DoingCheckSm = true;
    SDUpdate32BITS(SDCardAddress, FileCheckSum); //
    SDCardAddress += 4;
    SDUpdate8BITS(SDCardAddress, 0xFF); // indicator
    SDCardAddress++;
    DoingCheckSm = false;

#ifdef DB_CHECKSUM
    Serial.print("Writing: ");
    Serial.println(FileCheckSum);
#endif
}

/*********************************************************************************************************************************/
void ReadCheckSum32()
{ // uses 5 bytes. Last one is indicator of use.
  // This function sets ErrorState to a non zero value if there'a a file error

    bool UseCheckSm = false;
    DoingCheckSm = true;
    uint32_t ch;
    ch = SDRead32BITS(SDCardAddress);
    SDCardAddress += 4;
    if (SDRead8BITS(SDCardAddress) == 0xFF)
        UseCheckSm = true; // if this byte isn't 0xFF then checksum was never written here.
    ++SDCardAddress;
    DoingCheckSm = false;
    if (UseCheckSm)
    {
        if (ch != FileCheckSum)
        {
            ErrorState = CHECKSUMERROR;
        }
#ifdef DB_CHECKSUM
        Serial.print("Read from file: ");
        Serial.println(ch);
        if (ch == FileCheckSum)
        {
            Serial.println("FILE CHECKSUM IS GOOD :-) ! ");
        }
        else
        {
            Serial.print("FILE CHECKSUM WAS ");
            Serial.println(FileCheckSum);
        }
#endif
    }
}

/*********************************************************************************************************************************/
bool CheckDuplicate(uint8_t ch, int8_t j)
{
    for (int i = 0; i < j; ++i)
    {
        if (ch == ChannelOutPut[i])
            return false; // no duplicate output channels allowed
    }
    return true;
}

/*********************************************************************************************************************************/

void CheckOutPutChannels() // This function checks for bad or duplicate output channels and resets them if found
{
    bool resetit = false;
    for (int i = 0; i < 16; ++i)
    {
        if ((ChannelOutPut[i] > 15) || (!CheckDuplicate(ChannelOutPut[i], i)))
        {
            resetit = true;
            break;
        }
    }
    if (resetit)
    {
        for (int i = 0; i < 16; ++i)
        {
            ChannelOutPut[i] = i;
        }
    }
}

/*********************************************************************************************************************************/
void CheckServoSpeeds()
{ // for slow servos

    for (int j = 0; j < BANKS_USED + 1; ++j)
    {
        for (int i = 0; i < CHANNELSUSED + 1; ++i)
        {
            if ((ServoSpeed[j][i] > 100) || (!ServoSpeed[j][i]))
                ServoSpeed[j][i] = 100; // B35: only the value that is out of range (0 or over 100) goes to full speed - it used to reset every servo in every bank
        }
    }
}

/*********************************************************************************************************************************/

void CheckServoType()
{
    for (int i = 0; i < 11; ++i)
    {
        if (ServoFrequency[i] > 1000)
            ServoFrequency[i] = 50;
        if (ServoFrequency[i] < 50)
            ServoFrequency[i] = 50;
        if (ServoCentrePulse[i] > 2500)
            ServoCentrePulse[i] = 1500;
        if (ServoCentrePulse[i] < 300)
            ServoCentrePulse[i] = 760;
    }
    ServoFrequency[3] = ServoFrequency[2]; // B51: channel 4 shares channel 3\'s timer, channel 10 channel 7\'s
    ServoFrequency[9] = ServoFrequency[6];
}

/************************************************************************************************************************************************/
/**********************************  READ A MODEL ***********************************************************************************************/
/************************************************************************************************************************************************/

FLASHMEM bool ReadOneModel(uint32_t Mnum)
{
    uint16_t j;
    uint16_t i;
    char NoModelYet[] = "File error?";
    ModelMemoryHold reading; // B211: nothing is flown from the memory while it is being read into, and nothing saved from it (1Definitions.h, at ModelMemoryBusy: the waits below - half a second at most)

    // ClaudeFix-8-12-2026 (SdHealth.h): A CARD THAT HAS STOPPED IS NOT READ. Every byte of it came back 255 - "Not in use" for every model, each after
    // a second's wait - and nothing told a slot that was never written from a card that could not be read. Now the model in memory is left exactly
    // as it is (only its name says "File error?"), no time is spent, and that memory is never saved over the card's model (ModelNotLoaded).
    if (SdCardBad())
    {
        strcpy(ModelName, NoModelYet);
        ModelNotLoaded = true;
        return false;
    }

    // static int Counter = 0;

    FileCheckSum = 0;
    MixNumber = 0;
    MaxRangeNarrow = 0; // B113: until this model's own extension is read (a slot never written stays 500 to 2500)
    ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = 0; // B170: until its mark is read
    ModelEditedEpoch = 0;                                    // B212: ... and its edited time
    for (uint8_t c = 0; c <= CHANNELSUSED; ++c)
        CurvePointCount[c] = 5; // B118: five points until the model's own extension says otherwise
    if ((Mnum > 90) || (Mnum <= 0))
        Mnum = 1; // ClaudeFix-2-7-2026 clamp the SLOT too: the old code clamped only the global, then read the out-of-range slot anyway -- and the next save wrote that slot's data over model 1
    if ((ModelNumber > 90) || (ModelNumber <= 0))
        ModelNumber = 1;

    OpenModelsFile();

    if (!ModelsFileOpen)
    {
        DelayWithDog(300);
        OpenModelsFile();
    }

    if (!ModelsFileOpen)
    {
        strcpy(ModelName, NoModelYet); // indicator of error or no model
        ModelNotLoaded = true;         // ClaudeFix-8-12-2026: ... and what is in memory is not this slot's model: never saved into it
        return false;
    }

    MNoteSlotNow = SingleModelFlag ? 0 : (uint8_t)Mnum; // B216 (ModelNote.h): the slot's own number (Mnum is 1 to 90 here)
    MNoteUnknown(); // B216 (ModelNote.h): another model is coming into memory - the note known till now was not its (ReadModelExtension says whose is owed)
    SDCardAddress = TXSIZE;
    if (SingleModelFlag)
        SDCardAddress = 0; // MODELOFFSET;   // Changed from 250 to 0
    SDCardAddress += ((Mnum - 1) * MODELSIZE);
    StartLocation = SDCardAddress;
    if (!SdModelRecordReadable(StartLocation))
    { // ClaudeFix-8-12-2026: the whole record is read once before any of it is taken (SdHealth.h): a card that stops in the middle of a model leaves no half of it in memory
        strcpy(ModelName, NoModelYet);
        ModelNotLoaded = true;
        return false;
    }
    ModelDefined = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    if (ModelDefined != 42)
    {
        ModelNotLoaded = SdCardBad(); // ClaudeFix-8-12-2026: a slot never written is what it says (a card that stopped at this very byte is not)
        // ClaudeFix-14-7-2026 slot never written (reads past EOF as 255): present it as free.
        // Without this the PREVIOUS model's name stayed in ModelName, so the
        // models list repeated the last real model all the way down.
        strcpy(ModelName, "Not in use");
        strcpy(ModelImageFileName, "Noimage"); // B174 (Malcolm, 2 Nov 2026: "if I pause on a 'not in use' memory it shows the model image from the most recent model"): a free slot has no picture - the name stayed the last model's
        ModelsMacUnionSaved.Val64 = 0;
        return false;
    }
    for (j = 0; j < 30; ++j)
    {
        ModelName[j] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }

    for (i = 0; i < CHANNELSUSED; ++i)
    {
        for (j = 1; j <= 4; ++j)
        {
            // B118: the five of old into points 4 .. 0 (ReadModelExtension may then bring the model's own count and points)
            CurvePoint[j][i][4] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
            CurvePoint[j][i][3] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
            CurvePoint[j][i][2] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
            CurvePoint[j][i][1] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
            CurvePoint[j][i][0] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
            CurveStoreClear(j, i); // B121: the five of old are the eighths 0, 2, 4, 6, 8 of the store; nothing else until the extension
            for (uint8_t k = 0; k < 5; ++k)
                CurveStore[j][i][k * 2] = CurvePoint[j][i][k];
        }
    }
    for (j = 0; j < MAXMIXES; ++j)
    {
        for (i = 0; i < CHANNELSUSED + 1; ++i)
        {
            Mixes[j][i] = SDRead8BITS(SDCardAddress); // Read mixes
            ++SDCardAddress;
        }
        // ClaudeFix-2-7-2026 A mix is only usable when BOTH channels are 1..16 -- a corrupt slave
        // wrote SendBuffer[-1] (or far beyond) every loop. Disable junk mixes.
        if (Mixes[j][M_MasterChannel] > 16 || Mixes[j][M_SlaveChannel] > 16 || Mixes[j][M_SlaveChannel] == 0)
            Mixes[j][M_MasterChannel] = 0;
    }

    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
    {
        for (i = 0; i < CHANNELSUSED + 1; ++i)
        {
            Trims[j][i] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
        }
    }
    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
    {
        for (i = 0; i < CHANNELSUSED + 1; ++i)
        {
            ServoSpeed[j][i] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
        }
    }
    CheckServoSpeeds();
    RXCellCount = SDRead8BITS(SDCardAddress);
    if (RXCellCount < 1 || RXCellCount > 12)
        RXCellCount = 2; // ClaudeFix-2-7-2026 divisor -- 0 made volts-per-cell infinite
    ++SDCardAddress;
    TrimMultiplier = SDRead16BITS(SDCardAddress);
    TrimMultiplier = CheckRange(TrimMultiplier, 0, 25);
    ++SDCardAddress;
    ++SDCardAddress;
    // ClaudeFix-16-7-2026 LowBattery byte lives in every model file, but the user sets it
    // ONCE on the transmitter-settings screen and expects it to be global —
    // every model load was silently reverting it to that model's old value
    // (the "low-battery warning mysteriously stopped" bug). Load it from the
    // BOOT model only; after that the in-RAM value rules, and every model
    // save stamps it back, so the files converge to the latest setting.
    {
        static bool LowBatteryLoaded = false;
        uint8_t lb = SDRead8BITS(SDCardAddress);
        if (!LowBatteryLoaded) {
            LowBatteryLoaded = true;
            LowBattery = (lb > 100 || lb < 10) ? LOWBATTERY : lb;
        }
    }
    ++SDCardAddress;
    CopyTrimsToAll = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;

    for (i = 0; i < CHANNELSUSED; ++i)
    {
        SubTrims[i] = SDRead8BITS(SDCardAddress);
        if ((SubTrims[i] < 10) || (SubTrims[i] > 244))
            SubTrims[i] = 127; // centre if undefined or zero
        ++SDCardAddress;
    }
    ReversedChannelBITS = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    for (i = 0; i < 4; ++i)
    {
        InputTrim[i] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }
    RxVoltageCorrection = SDRead16BITS(SDCardAddress);

    ++SDCardAddress;
    ++SDCardAddress;
    CheckSavedTrimValues();
    BuddyControlled = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    SavedSticksMode = SDRead8BITS(SDCardAddress); // save sticks mode in case of rf transfer
    ++SDCardAddress;

    for (i = 0; i < CHANNELSUSED; ++i)
    {
        InPutStick[i] = SDRead8BITS(SDCardAddress);
        if (InPutStick[i] > 16)
            InPutStick[i] = i; // reset if nothing was saved!
        ++SDCardAddress;
    }

    for (i = 0; i < 4; ++i)
    {
        DualRateRate[i] = SDRead8BITS(SDCardAddress);
        if (DualRateRate[i] > 3)
            DualRateRate[i] = 0;
        ++SDCardAddress;
    }

    BuddyHasAllSwitches = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    GearRatio = SDReadFLOAT(SDCardAddress);
    if (!(GearRatio > 0.0f && GearRatio < 1000.0f))
        GearRatio = 10.3f; // B211 (the thirteenth review; the released code had it): a card that holds no number there (FF FF FF FF reads as "nan") - the settings
                           // page showed "nan", and its OK then refused for good: a number box that holds no number is no answer. The usual ratio, as a new model has
    ++SDCardAddress;
    ++SDCardAddress;
    ++SDCardAddress;
    ++SDCardAddress;
    ArmingChannel = SDRead8BITS(SDCardAddress);
    if (ArmingChannel < 1 || ArmingChannel > CHANNELSUSED)
        ArmingChannel = 6; // ClaudeFix-2-7-2026 self-heal: old model files (or ones saved while the
                           // GetText desync bug was corrupting this) can hold 0 or
                           // nonsense -- restore the Rotorflight default instead
    ++SDCardAddress;

    for (i = 0; i < CHANNELSUSED; ++i)
    {
        FailSafeChannel[i] = bool(SDRead8BITS(SDCardAddress));
        if (int(FailSafeChannel[i]) > 1)
            FailSafeChannel[i] = 0;
        ++SDCardAddress;
    }
    for (i = 0; i < CHANNELSUSED; ++i)
    {
        for (j = 0; j < 10; ++j)
        {
            ChannelNames[i][j] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
        }
    }

    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
    {
        for (i = 0; i < CHANNELSUSED + 1; ++i)
        {
            Exponential[j][i] = SDRead8BITS(SDCardAddress);
            if (Exponential[j][i] >= 201 || Exponential[j][i] == 0)
            {
                Exponential[j][i] = DEFAULT_EXPO;
            }
            ++SDCardAddress;
        }
    }
    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
    {
        for (i = 0; i < CHANNELSUSED + 1; ++i)
        {
            InterpolationTypes[j][i] = SDRead8BITS(SDCardAddress);
            if (InterpolationTypes[j][i] < 0 || InterpolationTypes[j][i] > 2)
            {
                InterpolationTypes[j][i] = EXPONENTIALCURVES;
            }
            ++SDCardAddress;
        }
    }
    for (j = 0; j < BYTESPERMACRO; ++j)
    {
        for (i = 0; i < MAXMACROS; ++i)
        {
            MacrosBuffer[i][j] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
        }
    }
    for (i = 0; i < 8; ++i)
    {
        ModelsMacUnionSaved.Val8[i] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }
    UseMotorKill = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    MotorChannelZero = SDRead8BITS(SDCardAddress);
    if (MotorChannelZero > 180)
        MotorChannelZero = 0; // B04: a wrapped value goes to the LOW end, never to full throttle
    ++SDCardAddress;
    MotorChannel = SDRead8BITS(SDCardAddress);
    if (MotorChannel > 15)
        MotorChannel = 2; // ClaudeFix-2-7-2026 self-heal like ArmingChannel: a corrupt byte made FixMotorChannel write OOB every loop pass
    ++SDCardAddress;

    // TREX
    ++SDCardAddress;

    SFV = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    StopFlyingVoltsPerCell = float(SFV) / 100;
    // if (StopFlyingVoltsPerCell < 3 || StopFlyingVoltsPerCell > 4)
    //     StopFlyingVoltsPerCell = 3.50; // a useful default stop time?!
    Drate2 = SDRead8BITS(SDCardAddress);
    if (Drate2 > 200)
        Drate2 = 100; // B36: 0-9 % is allowed on the page; it used to become 100 % at the next load
    ++SDCardAddress;
    Drate3 = SDRead8BITS(SDCardAddress);
    if (Drate3 > 200)
        Drate3 = 100; // B36: 0-9 % is allowed on the page; it used to become 100 % at the next load
    ++SDCardAddress;
    Drate1 = SDRead8BITS(SDCardAddress);
    if (Drate1 > 200)
        Drate1 = 100; // B36: 0-9 % is allowed on the page; it used to become 100 % at the next load
    ++SDCardAddress;
    for (int i = 0; i < 8; ++i)
    {
        DualRateChannels[i] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }
    CheckDualRatesValues();

    Max_Safe_Amps = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;

    for (i = 0; i < 4; ++i)
    {
        BanksInUse[i] = SDRead8BITS(SDCardAddress);
        if (BanksInUse[i] >= BANK_NAMES_N)
            BanksInUse[i] = i + 4; // ClaudeFix-2-7-2026 BankNames is [BANK_NAMES_N]; corrupt index strcpy'd garbage into a stack buffer on bank change
        ++SDCardAddress;
    }

    for (i = 0; i < 12; ++i)
    {
        // 12 Spare bytes was 16
        ++SDCardAddress;
    }
    ServoCentrePulse[0] = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    ServoFrequency[0] = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;

    TimerDownwards = (bool)SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    TimerStartTime = SDRead16BITS(SDCardAddress);
    if (TimerStartTime > 120 * 60)
        TimerStartTime = 5 * 60;
    ++SDCardAddress;
    ++SDCardAddress;
    ++SDCardAddress; // spare
                     //  LevelledBank = SDRead8BITS(SDCardAddress);
    ++SDCardAddress; // spare
    ++SDCardAddress; // spare

    for (i = 0; i < 16; ++i)
    {
        ChannelOutPut[i] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }
    for (int i = 0; i < 11; ++i)
    {
        ServoFrequency[i] = SDRead16BITS(SDCardAddress);
        ++SDCardAddress;
        ++SDCardAddress;
        ServoCentrePulse[i] = SDRead16BITS(SDCardAddress);
        ++SDCardAddress;
        ++SDCardAddress;
    }

    for (j = 0; j < 4; ++j)
    {
        for (i = 0; i < MAX_PID_WORDS + 5; ++i)
        {
            Saved_PID_Values[i][j] = SDRead16BITS(SDCardAddress);
            ++SDCardAddress;
            ++SDCardAddress;
        }
        for (i = 0; i < MAX_RATES_BYTES; ++i)
        {
            Saved_Rate_Values[i][j] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
        }
        for (i = 0; i < MAX_RATES_ADVANCED_BYTES; ++i)
        {
            Saved_Rate_Advanced_Values[i][j] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
        }
        for (i = 0; i < MAX_PIDS_ADVANCED_BYTES; ++i)
        {
            Saved_PID_Advanced_Values[i][j] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
        }
    }
    for (i = 0; i < 8; ++i)
    {
        ModelImageFileName[i] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }
    LinkRatesToBanks = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;

    RotorFlight_V = RfFlagAfterRead(Mnum, SDRead8BITS(SDCardAddress)); // B209: the current model's session keeps what it knows (1Definitions.h ARMRULE)
    // Look(RotorFlight_V);
    ++SDCardAddress;

    // Governor profile saved values — 17 bytes x 4 banks = 68 bytes
    for (j = 0; j < 4; ++j)
        for (i = 0; i < GOV_PROFILE_PAYLOAD_SIZE; ++i)
        {
            Saved_GOV_Profiles_Values[i][j] = SDRead8BITS(SDCardAddress);
            ++SDCardAddress;
        }
    for (j = KEPT_BANKS_ON_CARD; j < BANKS_USED; ++j)
    { // B211 (the fourteenth review; the released code had it): THE RECORD HOLDS THESE COPIES FOR BANKS 1 TO 4 (RF_Kept.h) - banks 5 and 6 kept, in
      // memory, whatever the model BEFORE had put there, and this model showed them as its own. Nothing of them is this model's: cleared.
        for (i = 0; i < MAX_PID_WORDS + 5; ++i)
            Saved_PID_Values[i][j] = 0;
        for (i = 0; i < MAX_RATES_BYTES; ++i)
            Saved_Rate_Values[i][j] = 0;
        for (i = 0; i < MAX_RATES_ADVANCED_BYTES; ++i)
            Saved_Rate_Advanced_Values[i][j] = 0;
        for (i = 0; i < MAX_PIDS_ADVANCED_BYTES; ++i)
            Saved_PID_Advanced_Values[i][j] = 0;
        for (i = 0; i < GOV_PROFILE_PAYLOAD_SIZE; ++i)
            Saved_GOV_Profiles_Values[i][j] = 0;
    }

    // Read config values for RF Governor global (no bank dimension)
    for (i = 0; i < GOV_CONFIG_PAYLOAD_SIZE; ++i)
    {
        Saved_GOV_Config_Values[i] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }

    CheckOutPutChannels();
    CheckServoType();
    // **************************************
    ReadCheckSum32();
    ReadModelExtension(); // B113: after the sequence, outside its checksum
    OneModelMemory = SDCardAddress - StartLocation;

#ifdef DB_SD
    Serial.print(MemoryForTransmtter);
    Serial.println(" bytes were  used for TX data.");
    Serial.print(TXSIZE);
    Serial.println(" bytes had been reserved.");
    Serial.print("So ");
    Serial.print(TXSIZE - MemoryForTransmtter);
    Serial.println(" spare bytes still remain for TX params.");
    Serial.print("Loaded model number: ");
    Serial.println(ModelNumber);
    Serial.print("Model name: ");
    Serial.println(ModelName);
    Serial.println(" ");
    Serial.print(OneModelMemory);
    Serial.println(" bytes used per model.");
    Serial.print(MODELSIZE - OneModelMemory);
    Serial.println(" spare bytes per model.");
    Serial.print(MODELSIZE);
    Serial.println(" bytes reserved per model.)");
    Serial.println(" ");
#endif // defined DB_SD

#ifdef DB_CHECKSUM
    Serial.print("Read Model: ");
    Serial.print(ModelName);
    Serial.print(" Calculated model checksum: ");
    Serial.println(FileCheckSum);
    Serial.println(" ");
#endif

    ModelNotLoaded = SdCardBad(); // ClaudeFix-8-12-2026: the model in memory is the card's - unless the card stopped while it was being taken (after the whole
    if (ModelNotLoaded)           // record had been read once: a moment's chance). Then its name says so and it is never saved; the ONE way out below stands
        strcpy(ModelName, NoModelYet); // (the open Sub-trim page is written out behind every read: dev/test_wholepage)
    UpdateButtonLabels();
    CheckMacrosBuffer();
    return true;
}

/*********************************************************************************************************************************/

void CloseModelsFile()
{
    if (SdFault)
    { // ClaudeFix-8-12-2026: no word to a card that has stopped (a close writes; SdHealth.h let the handle go already)
        ModelsFileOpen = false;
        return;
    }
    if (ModelsFileOpen)
    {
        ModelsFileNumber.close();
        ModelsFileOpen = false;
        delayMicroseconds(500);
    }
}

/*********************************************************************************************************************************/

void ShortDelay()
{
    delayMicroseconds(10);
}

void ShortishDelay()
{
    delayMicroseconds(1750);
}

/*********************************************************************************************************************************/

void BuildCheckSum(int p_address, short int p_value)
{
    if (!DoingCheckSm)
        FileCheckSum += (p_value * (p_address + 1)); // don't include checksum in its own calculation
}

/*********************************************************************************************************************************/
// B170: the content CRC (1Definitions.h ModelCrcOn). CRC-32 (reflected, 0xEDB88320) a byte at a time: a record is some 2100
// bytes, nothing to notice. Folded by the writers below while the checked sequence is written (not the checksum: DoingCheckSm),
// then by SaveModelExtension over the extension's content in one canonical form, whatever blocks the record has or gets.
static void ModelCrcByte(uint8_t b)
{
    uint32_t c = ModelCrcAcc ^ b;
    for (int k = 0; k < 8; ++k)
        c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    ModelCrcAcc = c;
}
static void ModelCrcFold(const uint8_t *p, int n)
{
    for (int i = 0; i < n; ++i)
        ModelCrcByte(p[i]);
}
static uint32_t BackupEpochNow()
{
#if defined(ARDUINO)
    const uint32_t t = Teensy3Clock.get(); // (B169: follows the clock chip)
    return t >= 1704067200u ? t : 0;       // 2024 or later, else unknown
#else
    return 0;
#endif
}
#define MODEL_MARK_LEN 15 // 0x5A 0xC9, the content CRC, the backup CRC, the backup's time (4 bytes each), a checksum byte
// B212 (Malcolm, 24 Nov 2026: "when looking at the date and time a .MOD file was last edited, this is of course updated when writing the
// file to another transmitter which can be misleading ... explicitly write or update the date and time into the file data each time it's
// modified. Then this data would not change but would be carried with the file to another transmitter. Otherwise when using several
// different transmitters it is hard to know which has the latest"): WHEN THE MODEL'S CONTENT LAST CHANGED IS KEPT IN THE MODEL'S OWN DATA.
// A second small block straight after the mark - so a firmware that knows nothing of it reads exactly what it read: 0x5A 0xCA, the content
// CRC the time belongs to, the time, a checksum byte.
//  - The time moves ONLY when a save's content CRC is not the one the content had when it was read or last saved (SaveModelExtension). The
//    transmitter saves the model at every switch-off, at a backup, a restore, a send: none of those is an edit, and the time stays.
//  - It is this transmitter's clock at that save; a clock that was never set gives 0 = not known (the old time is no longer true).
//  - It travels: a slot and a .MOD carry the same block (a .MOD gets its extension for it), and a restore or a model received saves the same
//    content, so the time read from the file stays.
//  - A firmware without it rewrites the mark and leaves these bytes: when it CHANGED the content, the block's CRC is no longer the mark's -
//    the time is not this content's, and is not known (ModelEditedTake). Never a wrong time: no time.
#define TX_EXT_MAGIC10 0xCA
#define MODEL_EDITED_LEN 11 // 0x5A 0xCA, the content CRC it belongs to, when that content was made (4 bytes each), a checksum byte
// ClaudeFix-8-12-2026 (SdHealth.h): THE BYTE ROUTINES OF THE MODELS FILE KNOW A CARD THAT HAS STOPPED. Each asks first whether the card's driver has
// failed (SdCardBad: two bytes looked at) and then touches nothing - a read says 255, as a failed read always did. So the byte AFTER the one a card
// stopped at is not waited for (a model is some 2,100 of them, each good for a second's wait). They are in flash now (they were in the fast memory;
// the attribute stands with their prototypes in 1Definitions.h, their own lines are as they were): they wait for the card.
void SDUpdateFLOAT(int p_address, float p_value)
{
    union
    {
        float f;
        uint8_t b[4];
        uint32_t u32;
    } converter;
    converter.f = p_value;
    BuildCheckSum(p_address, converter.u32);
    if (ModelCrcOn && !DoingCheckSm)
        ModelCrcFold(converter.b, 4); // B170
    if (SdCardBad())
        return;
    ModelsFileNumber.seek(p_address);
    ShortDelay();
    for (int i = 0; i < 4; ++i)
    {
        ModelsFileNumber.write(converter.b[i]);
        ShortDelay();
    }
}
//*********************************************************************************************************************************/
float SDReadFLOAT(int p_address)
{
    union
    {
        float f;
        uint8_t b[4];
        uint32_t u32;
    } converter;
    if (SdCardBad())
        return 0; // (four bytes of 255 are not a number)
    ModelsFileNumber.seek(p_address);
    ShortDelay();
    for (int i = 0; i < 4; ++i)
    {
        converter.b[i] = ModelsFileNumber.read();
        ShortDelay();
    }
    BuildCheckSum(p_address, converter.u32);
    return converter.f;
}
/*********************************************************************************************************************************/

void SDUpdate32BITS(int p_address, uint32_t p_value)
{
    BuildCheckSum(p_address, p_value);
    if (ModelCrcOn && !DoingCheckSm)
    { // B170
        ModelCrcByte((uint8_t)p_value);
        ModelCrcByte((uint8_t)(p_value >> 8));
        ModelCrcByte((uint8_t)(p_value >> 16));
        ModelCrcByte((uint8_t)(p_value >> 24));
    }
    if (SdCardBad())
        return;
    ModelsFileNumber.seek(p_address);
    ShortDelay();
    ModelsFileNumber.write(uint8_t(p_value));
    ShortDelay();
    ModelsFileNumber.write(uint8_t(p_value >> 8));
    ShortDelay();
    ModelsFileNumber.write(uint8_t(p_value >> 16));
    ShortDelay();
    ModelsFileNumber.write(uint8_t(p_value >> 24));
    ShortDelay();
}

/*********************************************************************************************************************************/

uint32_t SDRead32BITS(int p_address)
{
    if (SdCardBad())
        return 0xFFFFFFFFu;
    ModelsFileNumber.seek(p_address);
    uint32_t r = ModelsFileNumber.read();
    r += ModelsFileNumber.read() << 8;
    r += ModelsFileNumber.read() << 16;
    r += ModelsFileNumber.read() << 24;
    return r;
}
/*********************************************************************************************************************************/

void SDUpdate16BITS(int p_address, short int p_value)
{
    BuildCheckSum(p_address, p_value);
    if (ModelCrcOn && !DoingCheckSm)
    { // B170
        ModelCrcByte((uint8_t)p_value);
        ModelCrcByte((uint8_t)(p_value >> 8));
    }
    if (SdCardBad())
        return;
    ModelsFileNumber.seek(p_address);
    ShortDelay();
    ModelsFileNumber.write(uint8_t(p_value));
    ShortDelay();
    ModelsFileNumber.write(uint8_t(p_value >> 8));
    ShortDelay();
}
/*********************************************************************************************************************************/

void SDUpdate8BITS(int p_address, uint8_t p_value)
{
    BuildCheckSum(p_address, p_value);
    if (ModelCrcOn && !DoingCheckSm)
        ModelCrcByte(p_value); // B170
    if (SdCardBad())
        return;
    ModelsFileNumber.seek(p_address);
    ShortDelay();
    ModelsFileNumber.write(uint8_t(p_value));
    ShortDelay();
}

/*********************************************************************************************************************************/

short int SDRead16BITS(int p_address)
{
    if (SdCardBad())
        return -1;
    ModelsFileNumber.seek(p_address);
    short int r = ModelsFileNumber.read();
    r += ModelsFileNumber.read() << 8;
    BuildCheckSum(p_address, r);
    return r;
}

/*********************************************************************************************************************************/

uint8_t SDRead8BITS(int p_address)
{
    if (SdCardBad())
        return 0xFF;
    ModelsFileNumber.seek(p_address);
    uint8_t r = ModelsFileNumber.read();
    BuildCheckSum(p_address, r);
    return r;
}

/*********************************************************************************************************************************/
// B113: each model's own extension - what its record keeps AFTER the checksummed sequence: the transmitter block's two
// marker bytes, then the max range (0 or 1), at the address where the sequence's checksum ends (SDCardAddress as
// SaveCheckSum32 / ReadCheckSum32 leave it). Read and written with the checksum off, so a record from before B113 still
// passes its checksum and reads 500 to 2500 (after its checksum: the file's end, or a gap's bytes - not the markers).
// B114: at the sequence's end, not at a fixed offset near the record's end as B113 had it - the card library refuses a
// seek beyond a file's end (SdFat FatFile::seekSet: pos > m_fileSize fails, the position stays), so B113's place could be
// written only inside models.dat, never into a .MOD backup or the file's last record (there the bytes landed at the
// position the seek left: right after the checksum - where this reads first). B113's place is still read, as a fallback,
// when the file reaches it. Here the write is an append at most. Written only when there is something to say, or when it
// is already there: a model never set does not lengthen its file.
#define MODEL_EXT_OFFSET_B113 3064 // (B113's place in the record: read as a fallback)
// B118/B121: after the max range's three bytes, the curves' block. B121's: 0x5A 0xC6, the count of every channel (16), the
// STORE of every bank and channel (4 x 16 x 13: every height a curve of any count has been given, 255 where never set), and
// a checksum byte (the sum of all after the markers) - 851 bytes; written when any channel has other than five points, or any
// height beyond the five of old is remembered, or once it is there; taken on reading only whole and sound (the markers, the
// checksum, every count 3 5 7 or 9, the five of old's places set, every height 0 .. 180 or 255). B118's block (0x5A 0xC5,
// the count and nine points a bank and channel, 595 bytes) is still read, as a fallback: its points become the store.
#define MODEL_EXT2_LEN (2 + CHANNELSUSED + 4 * CHANNELSUSED * CURVE_STORE_MAX + 1)
#define MODEL_EXT2_AT(b, c, s) (2 + CHANNELSUSED + ((b) * CHANNELSUSED + (c)) * CURVE_STORE_MAX + (s))
#define MODEL_EXT2_LEN_B118 (2 + CHANNELSUSED + 4 * CHANNELSUSED * CURVE_POINTS_MAX + 1)
#define MODEL_EXT2_AT_B118(b, c, k) (2 + CHANNELSUSED + ((b) * CHANNELSUSED + (c)) * CURVE_POINTS_MAX + (k))
static uint8_t Ext2Sum(const uint8_t *p, int n)
{
    uint8_t s = 0;
    for (int i = 0; i < n; ++i)
        s += p[i];
    return s;
}
static bool CurveCountOk(uint8_t n) { return n == 3 || n == 5 || n == 7 || n == 9; }
// B212: the edited-time block (at MODEL_EDITED_LEN) - its bytes for a content CRC and a time ...
static void ModelEditedBuild(uint8_t *ed, uint32_t crc, uint32_t when)
{
    ed[0] = TX_EXT_MAGIC;
    ed[1] = TX_EXT_MAGIC10;
    for (int i = 0; i < 4; ++i)
    {
        ed[2 + i] = (uint8_t)(crc >> (8 * i));
        ed[6 + i] = (uint8_t)(when >> (8 * i));
    }
    ed[MODEL_EDITED_LEN - 1] = Ext2Sum(ed + 2, MODEL_EDITED_LEN - 3);
}
// ... and the time a block holds FOR THIS CONTENT (crc: the mark's content CRC): 0 = not known - no block, a block that is not sound, a time
// before 2024 (a clock never set), or a block that belongs to other content (a firmware without it changed the model since)
static uint32_t ModelEditedTake(const uint8_t *ed, uint32_t crc)
{
    if (ed[0] != TX_EXT_MAGIC || ed[1] != TX_EXT_MAGIC10 || Ext2Sum(ed + 2, MODEL_EDITED_LEN - 3) != ed[MODEL_EDITED_LEN - 1])
        return 0;
    uint32_t c = 0, when = 0;
    for (int i = 0; i < 4; ++i)
    {
        c |= (uint32_t)ed[2 + i] << (8 * i);
        when |= (uint32_t)ed[6 + i] << (8 * i);
    }
    return (crc != 0 && c == crc && when >= 1704067200u) ? when : 0;
}
// A window of MODEL_MARK_LEN + MODEL_EDITED_LEN bytes of a file: true when it BEGINS WITH A SOUND MARK - and then *when is the edited time its
// block holds for that mark's content (0: no block after it, or not this content's). The Models page's box for a backup file looks along the
// file with this, and stops at the first mark: nothing of the model in memory is touched. The first mark is the file's own - a file written
// over a longer one keeps the longer one's last bytes (an older mark and block among them) AFTER its own, never before.
#define MODEL_MARK_FLOOR 2000 // no mark lies before this in a file: the checked sequence alone is 2111 bytes (bytes that only look like a mark are not asked)
static bool ModelMarkInWindow(const uint8_t *w, uint32_t *when)
{
    if (w[0] != TX_EXT_MAGIC || w[1] != TX_EXT_MAGIC9 || Ext2Sum(w + 2, MODEL_MARK_LEN - 3) != w[MODEL_MARK_LEN - 1])
        return false;
    uint32_t crc = 0;
    for (int i = 0; i < 4; ++i)
        crc |= (uint32_t)w[2 + i] << (8 * i);
    *when = ModelEditedTake(w + MODEL_MARK_LEN, crc);
    return true;
}
// B130 (Malcolm, 19 Oct 2026: six banks). Banks 5 and 6 have no room in the record (3072 bytes: 2111 the checked sequence,
// 854 the max range and the curves, 107 left), so they live in a block of their own, BANKS_BLOCK_LEN bytes: the markers 0x5A
// 0xC8, a version, the model's name (30), the two banks' names and rates, then for each of the two banks the trims, servo
// speeds, expo and curve types of the 16 channels and the curve store (13 heights) of every channel, and a checksum byte. In
// models.dat the block is a file of its own, /banks56/<slot>.b56 (SDFiles.h), with the model's name inside so that a stale
// file of another model once in the same slot is never taken; in a .MOD (a backup, an exchange) it follows in-line, so that
// a copy carries everything. The record itself keeps a four-byte header after the curves' block - 0x5A 0xC7 flags sum, flags
// bit 0 = this model uses six banks. A firmware before B130 reads none of this and flies the four banks it knows.
#define TX_EXT_MAGIC7 0xC7 // the six-banks header
#define TX_EXT_MAGIC8 0xC8 // the banks 5 and 6 block
#define BANKS_BLOCK_LEN (37 + 4 * 2 * CHANNELSUSED + 2 * CHANNELSUSED * CURVE_STORE_MAX + 1) // 582
static uint8_t BanksSlot() { return SingleModelFlag ? 0 : (uint8_t)((StartLocation - TXSIZE) / (MODELSIZE) + 1); } // (MODELSIZE is 1024 * 3, unbracketed: the brackets matter)
// B217 (found 13 Dec 2026): StartLocation was 16 bits wide to B216, and a record's place is more than that from slot 23 on (512 +
// 22 * 3072). So for slots 23 to 90 BanksSlot() gave a LOW slot's number - 23 gave 1, 24 gave 2 ... 43 gave 21, 44 gave 1 ... - and
// a six-bank model up there kept its banks 5 and 6 in that low slot's file, sharing it with the low slot's own model (the last to
// save had it; the other read bank 4's twins, by the name inside). The same wrapped place was what the record's first read
// looked at (SdModelRecordReadable) and where the B113 fallback looked. StartLocation is 32 bits now: every slot has its own file.
// A file an older firmware wrote for a high slot is still under the low number: it is read when the slot's own file gives nothing,
// and taken only when it carries this model's name (as ever). The next save writes the slot's own file; the old one is left alone
// (it may be the low slot's own).
static uint8_t BanksSlotOld(uint8_t slot) { return slot ? (uint8_t)(((uint16_t)(TXSIZE + (uint32_t)(slot - 1) * (MODELSIZE)) - TXSIZE) / (MODELSIZE) + 1) : 0; } // (the number B130 to B216 gave the slot's file)
FLASHMEM void BanksCopy(uint8_t from, uint8_t to) // one bank's trims, speeds, expo, curve types and curves into another (in memory)
{
    if (from < 1 || from > BANKS_USED || to < 1 || to > BANKS_USED || from == to)
        return;
    for (int i = 0; i < CHANNELSUSED + 1; ++i)
    {
        Trims[to][i] = Trims[from][i];
        ServoSpeed[to][i] = ServoSpeed[from][i];
        Exponential[to][i] = Exponential[from][i];
        InterpolationTypes[to][i] = InterpolationTypes[from][i];
        for (int k = 0; k < CURVE_POINTS_MAX; ++k)
            CurvePoint[to][i][k] = CurvePoint[from][i][k];
        for (int s = 0; s < CURVE_STORE_MAX; ++s)
            CurveStore[to][i][s] = CurveStore[from][i][s];
    }
}
FLASHMEM static void BanksFromFour() // banks 5 and 6 as bank 4's twins, named after the four's pattern (Flight mode 5, Bank 5 or Profile 5 ...)
{
    BanksCopy(4, 5);
    BanksCopy(4, 6);
    const uint8_t n4 = BanksInUse[3];
    BanksInUse[4] = n4 == 3 ? 32 : n4 == 31 ? 36 : 34;
    BanksInUse[5] = (uint8_t)(BanksInUse[4] + 1);
    DualRateRate[4] = DualRateRate[5] = 0;
}
FLASHMEM static int BanksBlockBuild(uint8_t *blk) // banks 5 and 6 into the block; its length
{
    memset(blk, 0, BANKS_BLOCK_LEN);
    blk[0] = TX_EXT_MAGIC;
    blk[1] = TX_EXT_MAGIC8;
    blk[2] = 1;
    strncpy((char *)blk + 3, ModelName, 30);
    blk[33] = BanksInUse[4];
    blk[34] = BanksInUse[5];
    blk[35] = DualRateRate[4];
    blk[36] = DualRateRate[5];
    int p = 37;
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c)
            blk[p++] = (uint8_t)Trims[b][c];
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c)
            blk[p++] = ServoSpeed[b][c];
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c)
            blk[p++] = Exponential[b][c];
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c)
            blk[p++] = InterpolationTypes[b][c];
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c)
            for (int s = 0; s < CURVE_STORE_MAX; ++s)
                blk[p++] = CurveStore[b][c][s];
    blk[p] = Ext2Sum(blk + 2, p - 2); // (p is BANKS_BLOCK_LEN - 1)
    return BANKS_BLOCK_LEN;
}
FLASHMEM static bool BanksBlockTake(const uint8_t *blk, bool checkName) // a block into banks 5 and 6: false, nothing changed, unless it is whole and sound
{
    if (blk[0] != TX_EXT_MAGIC || blk[1] != TX_EXT_MAGIC8 || blk[2] != 1)
        return false;
    if (Ext2Sum(blk + 2, BANKS_BLOCK_LEN - 3) != blk[BANKS_BLOCK_LEN - 1])
        return false;
    if (checkName && strncmp((const char *)blk + 3, ModelName, 30) != 0)
        return false;
    const int st = 37 + 4 * 2 * CHANNELSUSED; // the curve store
    for (int k = 0; k < 2 * CHANNELSUSED * CURVE_STORE_MAX; ++k)
    {
        const uint8_t v = blk[st + k];
        const int s = k % CURVE_STORE_MAX;
        if (v > 180 && v != CURVE_UNSET)
            return false;
        if (s <= 8 && (s % 2) == 0 && v == CURVE_UNSET) // (the five of old are always set)
            return false;
    }
    for (int b = 0; b < 2; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c)
            for (uint8_t k = 0; k < CurveN(c); ++k)
                if (blk[st + (b * CHANNELSUSED + c) * CURVE_STORE_MAX + CurveStorePos(CurveN(c), k)] == CURVE_UNSET)
                    return false; // (a height the count needs, never set)
    // whole and sound: taken, each value kept in its range as the sequence's reader keeps them
    BanksInUse[4] = blk[33] < BANK_NAMES_N ? blk[33] : 34;
    BanksInUse[5] = blk[34] < BANK_NAMES_N ? blk[34] : 35;
    DualRateRate[4] = blk[35] <= 3 ? blk[35] : 0;
    DualRateRate[5] = blk[36] <= 3 ? blk[36] : 0;
    int p = 37;
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c, ++p)
            Trims[b][c] = (blk[p] >= 40 && blk[p] <= 120) ? blk[p] : 80;
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c, ++p)
            ServoSpeed[b][c] = (blk[p] >= 1 && blk[p] <= 100) ? blk[p] : 100;
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c, ++p)
            Exponential[b][c] = (blk[p] >= 1 && blk[p] <= 200) ? blk[p] : DEFAULT_EXPO;
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c, ++p)
            InterpolationTypes[b][c] = blk[p] <= 2 ? blk[p] : EXPONENTIALCURVES;
    for (int b = 5; b <= 6; ++b)
        for (int c = 0; c < CHANNELSUSED; ++c)
        {
            for (int s = 0; s < CURVE_STORE_MAX; ++s)
                CurveStore[b][c][s] = blk[p++];
            for (uint8_t k = 0; k < CURVE_POINTS_MAX; ++k) // the active points: the count's view of the store
                CurvePoint[b][c][k] = k < CurveN(c) ? CurveStore[b][c][CurveStorePos(CurveN(c), k)] : 0;
        }
    for (int b = 5; b <= 6; ++b) // (the spare 17th column)
    {
        Trims[b][CHANNELSUSED] = 80;
        ServoSpeed[b][CHANNELSUSED] = 100;
        Exponential[b][CHANNELSUSED] = DEFAULT_EXPO;
        InterpolationTypes[b][CHANNELSUSED] = EXPONENTIALCURVES;
    }
    return true;
}
FLASHMEM static bool BanksFromFile(uint8_t slot) // banks 5 and 6 of a model in models.dat, from the card: the slot's own file, else the one an older firmware wrote for it. false: nothing changed
{
    uint8_t blk[BANKS_BLOCK_LEN];
    if (BanksFileRead(slot, blk, BANKS_BLOCK_LEN) && BanksBlockTake(blk, true))
        return true;
    const uint8_t old = BanksSlotOld(slot);
    return old != slot && BanksFileRead(old, blk, BANKS_BLOCK_LEN) && BanksBlockTake(blk, true);
}
FLASHMEM void SixBanksSet(bool on) // Model options: on, banks 5 and 6 from their file if it is there (turned off and on again: nothing lost), else bank 4's twins
{
    if (on == SixBanks)
        return;
    if (on)
    {
        if (!(ModelNumber >= 1 && ModelNumber <= MAXMODELNUMBER && BanksFromFile((uint8_t)ModelNumber))) // (B217: the slot's own file, else the one an older firmware wrote for it)
            BanksFromFour();
    }
    SixBanks = on;
}
FLASHMEM void ReadModelExtension()
{
    const int a = SDCardAddress; // (just past the checksum)
    DoingCheckSm = true;         // (BuildCheckSum() skips while this is set)
    uint8_t m0 = SDRead8BITS(a), m1 = SDRead8BITS(a + 1), r = SDRead8BITS(a + 2);
    const bool first = m0 == TX_EXT_MAGIC && m1 == TX_EXT_MAGIC2;
    if (!first)
    {
        const int b = StartLocation + MODEL_EXT_OFFSET_B113;
        if ((int)ModelsFileNumber.size() >= b + 3)
        {
            m0 = SDRead8BITS(b);
            m1 = SDRead8BITS(b + 1);
            r = SDRead8BITS(b + 2);
        }
    }
    MaxRangeNarrow = (m0 == TX_EXT_MAGIC && m1 == TX_EXT_MAGIC2 && r == 1) ? 1 : 0;
    const int size = (int)ModelsFileNumber.size();
    int pos = a + 3; // B130: where the six-banks header follows (after the curves' block when there is one, sound or not)
    if (first && size >= a + 5 && SDRead8BITS(a + 3) == TX_EXT_MAGIC && SDRead8BITS(a + 4) == TX_EXT_MAGIC4 && size >= a + 3 + MODEL_EXT2_LEN)
    { // B121: the count and the store
        pos = a + 3 + MODEL_EXT2_LEN;
        uint8_t blk[MODEL_EXT2_LEN];
        for (int i = 0; i < MODEL_EXT2_LEN; ++i)
            blk[i] = SDRead8BITS(a + 3 + i);
        bool ok = Ext2Sum(blk + 2, MODEL_EXT2_LEN - 3) == blk[MODEL_EXT2_LEN - 1];
        for (int c = 0; ok && c < CHANNELSUSED; ++c)
        {
            if (!CurveCountOk(blk[2 + c]))
                ok = false;
            for (int b = 0; ok && b < 4; ++b)
                for (int s = 0; s < CURVE_STORE_MAX; ++s)
                {
                    const uint8_t v = blk[MODEL_EXT2_AT(b, c, s)];
                    if (v > 180 && v != CURVE_UNSET)
                        ok = false;
                    if (s <= 8 && (s % 2) == 0 && v == CURVE_UNSET) // (the five of old are always set)
                        ok = false;
                }
        }
        if (ok)
            for (int c = 0; c < CHANNELSUSED; ++c)
            {
                CurvePointCount[c] = blk[2 + c];
                for (int b = 0; b < 4; ++b)
                {
                    for (int s = 0; s < CURVE_STORE_MAX; ++s)
                        CurveStore[b + 1][c][s] = blk[MODEL_EXT2_AT(b, c, s)];
                    for (uint8_t k = 0; k < CURVE_POINTS_MAX; ++k) // the active points: the count's view of the store
                        CurvePoint[b + 1][c][k] = k < CurveN(c) ? CurveStore[b + 1][c][CurveStorePos(CurveN(c), k)] : 0;
                }
                for (int b = 1; b <= 4; ++b) // (a never-set height among the active points: this channel back to the five of old)
                    for (uint8_t k = 0; k < CurveN(c); ++k)
                        if (CurvePoint[b][c][k] == CURVE_UNSET)
                        {
                            CurvePointCount[c] = 5;
                            for (int bb = 1; bb <= 4; ++bb)
                                for (uint8_t kk = 0; kk < CURVE_POINTS_MAX; ++kk)
                                    CurvePoint[bb][c][kk] = kk < 5 ? CurveStore[bb][c][kk * 2] : 0;
                            b = 5;
                            break;
                        }
            }
    }
    else if (first && size >= a + 5 && SDRead8BITS(a + 3) == TX_EXT_MAGIC && SDRead8BITS(a + 4) == TX_EXT_MAGIC3 && size >= a + 3 + MODEL_EXT2_LEN_B118)
    { // B118's block: the count and the active points - into the store
        pos = a + 3 + MODEL_EXT2_LEN_B118;
        uint8_t blk[MODEL_EXT2_LEN_B118];
        for (int i = 0; i < MODEL_EXT2_LEN_B118; ++i)
            blk[i] = SDRead8BITS(a + 3 + i);
        bool ok = Ext2Sum(blk + 2, MODEL_EXT2_LEN_B118 - 3) == blk[MODEL_EXT2_LEN_B118 - 1];
        for (int c = 0; ok && c < CHANNELSUSED; ++c)
        {
            const uint8_t n = blk[2 + c];
            if (!CurveCountOk(n))
                ok = false;
            for (int b = 0; ok && b < 4; ++b)
                for (int k = 0; k < n; ++k)
                    if (blk[MODEL_EXT2_AT_B118(b, c, k)] > 180)
                        ok = false;
        }
        if (ok)
            for (int c = 0; c < CHANNELSUSED; ++c)
            {
                CurvePointCount[c] = blk[2 + c];
                for (int b = 0; b < 4; ++b)
                {
                    for (int k = 0; k < CURVE_POINTS_MAX; ++k)
                        CurvePoint[b + 1][c][k] = blk[MODEL_EXT2_AT_B118(b, c, k)];
                    CurveStoreSync(b + 1, c); // (the five of old stay in the store from the read above; the count's points join them)
                }
            }
    }
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: bit 1 of the six-banks header's flags = this model's receiver is an ELRS one (ElrsCrsf.h). No header, or one
                 // that is not sound: LDRC. A firmware without this reads bit 0 alone, and writes the byte without bit 1 at its next save.
    // (x19) ... and bits 2 to 7 the model's NUMBER for the module, 0 to 62 - of an ELRS model only (an LDRC model's byte is as it always
    // was; an ELRS model from before there were numbers reads 0, which is what the module was always told). Both in one go, from one
    // look at the byte: nothing flies an ELRS model between the two (ElrsLink is called from this transmitter's every wait).
    {
        const bool sound = first && size >= pos + 4 && SDRead8BITS(pos) == TX_EXT_MAGIC && SDRead8BITS(pos + 1) == TX_EXT_MAGIC7 &&
                           SDRead8BITS(pos + 3) == (uint8_t)(TX_EXT_MAGIC7 + SDRead8BITS(pos + 2));
        const uint8_t elrsByte = sound ? SDRead8BITS(pos + 2) : 0;
        const uint8_t number = (uint8_t)(elrsByte >> ELRS_MODEL_ID_SHIFT);
        ElrsModelId = ((elrsByte & ELRS_MODEL_FLAG) && number <= ELRS_MODEL_ID_MAX) ? number : 0;
        ElrsModel = (elrsByte & ELRS_MODEL_FLAG) != 0;
    }
    if (!SingleModelFlag && (uint32_t)a > StartLocation && (uint32_t)a - StartLocation < (uint32_t)(MODELSIZE))
        ElrsSeqLen = (uint16_t)((uint32_t)a - StartLocation); // (AMS for ELRS: where a record's extension begins - ElrsSlotPeek looks there in the other memories)
#endif
    // B130: the six-banks header, then banks 5 and 6 - in-line in a .MOD, from the slot's own file in models.dat
    bool six = false, taken = false;
    if (first && size >= pos + 4 && SDRead8BITS(pos) == TX_EXT_MAGIC && SDRead8BITS(pos + 1) == TX_EXT_MAGIC7)
    {
        const uint8_t flags = SDRead8BITS(pos + 2), sum = SDRead8BITS(pos + 3);
        if (sum == (uint8_t)(TX_EXT_MAGIC7 + flags))
            six = (flags & 1) != 0;
        pos += 4;
    }
    if (six)
    {
        uint8_t blk[BANKS_BLOCK_LEN];
        if (SingleModelFlag)
        {
            if (size >= pos + BANKS_BLOCK_LEN)
            {
                for (int i = 0; i < BANKS_BLOCK_LEN; ++i)
                    blk[i] = SDRead8BITS(pos + i);
                taken = BanksBlockTake(blk, false);
            }
        }
        else
            taken = BanksFromFile(BanksSlot()); // (B217: the slot's own file, else the one an older firmware wrote for it)
    }
    // B170: the mark, after the banks' part (in-line in a .MOD): the content CRC as saved, the CRC as last backed up, when
    ModelContentCrc = ModelBackupCrc = ModelBackupEpoch = 0;
    ModelEditedEpoch = 0; // B212: when the content last changed - the block after the mark, when it is this content's (at MODEL_EDITED_LEN)
    // B216 (ModelNote.h): THE MODEL'S NOTE. From models.dat it is only OWED, from the slot's own file (no read of the card here: the Models page's list
    // reads all ninety); in a .MOD it follows the edited block in-line, when the mark before it is sound - else this model has none.
    if (SingleModelFlag)
        MNoteKnown("");
    else
        MNoteFromSlot(MNoteSlotNow, ModelName);
    {
        const int q = pos + ((six && SingleModelFlag) ? BANKS_BLOCK_LEN : 0);
        if (first && size >= q + MODEL_MARK_LEN && SDRead8BITS(q) == TX_EXT_MAGIC && SDRead8BITS(q + 1) == TX_EXT_MAGIC9)
        {
            uint8_t mk[MODEL_MARK_LEN];
            for (int i = 0; i < MODEL_MARK_LEN; ++i)
                mk[i] = SDRead8BITS(q + i);
            if (Ext2Sum(mk + 2, MODEL_MARK_LEN - 3) == mk[MODEL_MARK_LEN - 1])
            {
                for (int i = 0; i < 4; ++i)
                {
                    ModelContentCrc |= (uint32_t)mk[2 + i] << (8 * i);
                    ModelBackupCrc |= (uint32_t)mk[6 + i] << (8 * i);
                    ModelBackupEpoch |= (uint32_t)mk[10 + i] << (8 * i);
                }
                if (size >= q + MODEL_MARK_LEN + MODEL_EDITED_LEN)
                { // B212
                    uint8_t ed[MODEL_EDITED_LEN];
                    for (int i = 0; i < MODEL_EDITED_LEN; ++i)
                        ed[i] = SDRead8BITS(q + MODEL_MARK_LEN + i);
                    ModelEditedEpoch = ModelEditedTake(ed, ModelContentCrc);
                }
                const int np = q + MODEL_MARK_LEN + MODEL_EDITED_LEN; // B216: the note's block, in a .MOD
                if (SingleModelFlag && size >= np + 4)
                {
                    uint8_t nb[MNOTE_INLINE_MAX];
                    const int avail = (size - np) < MNOTE_INLINE_MAX ? (size - np) : MNOTE_INLINE_MAX;
                    for (int i = 0; i < avail; ++i)
                        nb[i] = SDRead8BITS(np + i);
                    char text[MNOTE_MAX + 1];
                    if (MNoteInlineUnpack(nb, avail, ModelContentCrc, text)) // (the block of THIS mark's content: an older file's, left behind a newer mark, is not)
                        MNoteKnown(text);
                }
            }
        }
    }
    SixBanks = six;
    if (!taken)
        BanksFromFour(); // (four banks, or the block missing or unsound: banks 5 and 6 are bank 4's twins until set)
    DoingCheckSm = false;
}
#ifdef ELRS_TEST
// AMS FOR ELRS (24 Nov 2026, stage 1 - elrs_tx23/AMS_ELRS_DESIGN.md): A MEMORY'S ELRS SETTING AND NUMBER, WITHOUT READING THE MEMORY INTO THIS
// BOARD. The search must know which memories are ELRS ones and their numbers before it tries any (ElrsCrsf::amsCandidates); reading all
// ninety with ReadOneModel would take seconds and change the model in memory ninety times. This looks at one byte's place in models.dat,
// found by exactly ReadModelExtension's rules: the extension begins where the checked sequence ends (ElrsSeqLen: as the last ReadOneModel
// of a models.dat slot measured it - every slot's sequence is the same length); then the curves' block when there is one; then the
// six-banks header, sound, whose flags byte holds "ELRS" (bit 1) and the number (bits 2 to 7). False: the memory is not in use, or nothing
// can be said (no sequence measured yet, a .MOD in hand, the file not open) - such a memory is not tried.
FLASHMEM bool ElrsSlotPeek(uint32_t mnum, bool *isElrs, uint8_t *number)
{
    *isElrs = false;
    *number = 0;
    if (!ElrsSeqLen || SingleModelFlag || mnum < 1 || mnum >= MAXMODELNUMBER)
        return false;
    OpenModelsFile();
    if (!ModelsFileOpen)
        return false;
    const bool was = DoingCheckSm;
    DoingCheckSm = true; // (BuildCheckSum() skips: nothing of this is a model being read)
    const int start = TXSIZE + (int)(mnum - 1) * MODELSIZE;
    const int size = (int)ModelsFileNumber.size();
    bool used = size > start && SDRead8BITS(start) == 42;
    if (used)
    {
        const int a = start + ElrsSeqLen;
        const bool first = size >= a + 2 && SDRead8BITS(a) == TX_EXT_MAGIC && SDRead8BITS(a + 1) == TX_EXT_MAGIC2;
        int pos = a + 3;
        if (first && size >= a + 5 && SDRead8BITS(a + 3) == TX_EXT_MAGIC && SDRead8BITS(a + 4) == TX_EXT_MAGIC4 && size >= a + 3 + MODEL_EXT2_LEN)
            pos = a + 3 + MODEL_EXT2_LEN;
        else if (first && size >= a + 5 && SDRead8BITS(a + 3) == TX_EXT_MAGIC && SDRead8BITS(a + 4) == TX_EXT_MAGIC3 && size >= a + 3 + MODEL_EXT2_LEN_B118)
            pos = a + 3 + MODEL_EXT2_LEN_B118;
        const bool sound = first && size >= pos + 4 && SDRead8BITS(pos) == TX_EXT_MAGIC && SDRead8BITS(pos + 1) == TX_EXT_MAGIC7 &&
                           SDRead8BITS(pos + 3) == (uint8_t)(TX_EXT_MAGIC7 + SDRead8BITS(pos + 2));
        const uint8_t elrsByte = sound ? SDRead8BITS(pos + 2) : 0;
        const uint8_t n = (uint8_t)(elrsByte >> ELRS_MODEL_ID_SHIFT);
        *isElrs = (elrsByte & ELRS_MODEL_FLAG) != 0;
        *number = (*isElrs && n <= ELRS_MODEL_ID_MAX) ? n : 0;
    }
    DoingCheckSm = was;
    return used;
}
#endif
FLASHMEM void SaveModelExtension()
{
    const int a = SDCardAddress; // (just past the checksum: at most the file's end, so the write is an append, never a seek beyond it)
    int size = (int)ModelsFileNumber.size();
    bool curves = false, had2 = false;
    if (SingleModelFlag)
        MNoteLoad(); // B216 (ModelNote.h): a .MOD carries the model's note in-line - an owed one is fetched from its slot's file now (a backup, a send: never in the air)
    if (SingleModelFlag && ModelNote[0] != 0 && size <= a)
        size = a + 1; // ... and A NOTE IS A REASON FOR A .MOD'S EXTENSION, as a known edited time is: a bare file (nothing behind its checksum) is taken as
                      // having something there, which is all "size > a" asks below. One byte more than there is: every look at what the file
                      // holds behind the checksum asks for two bytes or more, and still finds none.
    for (int c = 0; c < CHANNELSUSED; ++c)
    {
        if (CurveN(c) != 5)
            curves = true;
        for (int b = 1; b <= 4; ++b)
            for (int s = 0; s < CURVE_STORE_MAX; ++s)
                if (!(s <= 8 && (s % 2) == 0) && CurveStore[b][c][s] != CURVE_UNSET)
                    curves = true; // (a height remembered beyond the five of old)
    }
    // B170: the extension's content into the content CRC, in one canonical form whatever blocks the record has or gets (a slot
    // and a .MOD of the same model give the same CRC)
    if (ModelCrcOn)
    {
        ModelCrcByte(MaxRangeNarrow ? 1 : 0);
        for (int c = 0; c < CHANNELSUSED; ++c)
        {
            ModelCrcByte(CurveN(c));
            for (int b = 1; b <= 4; ++b)
                ModelCrcFold(CurveStore[b][c], CURVE_STORE_MAX);
        }
        ModelCrcByte(SixBanks ? 1 : 0);
        if (SixBanks)
        {
            uint8_t blk[BANKS_BLOCK_LEN];
            BanksBlockBuild(blk);
            ModelCrcFold(blk, BANKS_BLOCK_LEN);
        }
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: a model set to ELRS has that in its content (an LDRC model's CRC is as it always was)
        if (ElrsModel)
            ModelCrcByte(ELRS_MODEL_FLAG);
        if (ElrsModel && ElrsModelId)
        {   // (x19) ... and its number, when it has one (number 0: the CRC of an ELRS model from before there were numbers stands)
            ModelCrcByte(0xE1);
            ModelCrcByte(ElrsModelId);
        }
#endif
    }
    // B212: WHEN THE CONTENT LAST CHANGED (at MODEL_EDITED_LEN). The content CRC of this save is whole here. It is not the one this content had
    // when it was read or last saved = the model was changed: the time is now (0 when this clock was never set: not known - the time it had
    // is no longer true). The same CRC = nothing changed: the time stays, whatever this save is for (switching off, a backup, a restore, a
    // model received). No CRC to compare with (a record with no mark): nothing is known to have changed, the time is left as it was read.
    if (ModelCrcOn && ModelContentCrc != 0 && (uint32_t)~ModelCrcAcc != ModelContentCrc)
        ModelEditedEpoch = BackupEpochNow();
    DoingCheckSm = true;
    if (size >= a + 5)
        had2 = SDRead8BITS(a + 3) == TX_EXT_MAGIC && (SDRead8BITS(a + 4) == TX_EXT_MAGIC4 || SDRead8BITS(a + 4) == TX_EXT_MAGIC3);
    int pos = a + 3; // B130: where the six-banks header goes
    int end = pos;   // B170: where the mark goes - after everything else
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: a model set to ELRS has something to say here too (the #else is the transmitter as it was)
    if (MaxRangeNarrow || curves || had2 || size > a || SixBanks || ElrsModel || ModelEditedEpoch != 0) // (B212: a known edited time is carried, in a bare .MOD too)
#else
    if (MaxRangeNarrow || curves || had2 || size > a || SixBanks || ModelEditedEpoch != 0) // (B212: a known edited time is carried, in a bare .MOD too)
#endif
    {
        SDUpdate8BITS(a, TX_EXT_MAGIC);
        SDUpdate8BITS(a + 1, TX_EXT_MAGIC2);
        SDUpdate8BITS(a + 2, MaxRangeNarrow ? 1 : 0);
        if (curves || had2)
        {
            uint8_t blk[MODEL_EXT2_LEN];
            blk[0] = TX_EXT_MAGIC;
            blk[1] = TX_EXT_MAGIC4;
            for (int c = 0; c < CHANNELSUSED; ++c)
                blk[2 + c] = CurveN(c);
            for (int b = 0; b < 4; ++b)
                for (int c = 0; c < CHANNELSUSED; ++c)
                    for (int s = 0; s < CURVE_STORE_MAX; ++s)
                        blk[MODEL_EXT2_AT(b, c, s)] = CurveStore[b + 1][c][s];
            blk[MODEL_EXT2_LEN - 1] = Ext2Sum(blk + 2, MODEL_EXT2_LEN - 3);
            for (int i = 0; i < MODEL_EXT2_LEN; ++i)
                SDUpdate8BITS(a + 3 + i, blk[i]);
            pos = a + 3 + MODEL_EXT2_LEN;
            end = pos;
        }
        // B130: the six-banks header - written when the model uses six banks, and kept (saying four) once it is there - then
        // the banks 5 and 6 block: in-line in a .MOD, in the slot's own file for models.dat. A four-bank model that never had
        // the header writes exactly what B129 wrote.
        const bool hadC7 = size >= pos + 2 && SDRead8BITS(pos) == TX_EXT_MAGIC && SDRead8BITS(pos + 1) == TX_EXT_MAGIC7;
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: the header's flags carry "ELRS receiver" in bit 1 (the #else is the transmitter as it was)
        if (SixBanks || hadC7 || ElrsModel)
        {
            const uint8_t flags = (uint8_t)((SixBanks ? 1 : 0) | (ElrsModel ? (ELRS_MODEL_FLAG | ((ElrsModelId <= ELRS_MODEL_ID_MAX ? ElrsModelId : 0) << ELRS_MODEL_ID_SHIFT)) : 0)); // (x19: the number in bits 2 to 7)
#else
        if (SixBanks || hadC7)
        {
            const uint8_t flags = SixBanks ? 1 : 0;
#endif
            SDUpdate8BITS(pos, TX_EXT_MAGIC);
            SDUpdate8BITS(pos + 1, TX_EXT_MAGIC7);
            SDUpdate8BITS(pos + 2, flags);
            SDUpdate8BITS(pos + 3, (uint8_t)(TX_EXT_MAGIC7 + flags));
            end = pos + 4;
            if (SixBanks)
            {
                uint8_t blk[BANKS_BLOCK_LEN];
                BanksBlockBuild(blk);
                if (SingleModelFlag)
                {
                    for (int i = 0; i < BANKS_BLOCK_LEN; ++i)
                        SDUpdate8BITS(pos + 4 + i, blk[i]);
                    end = pos + 4 + BANKS_BLOCK_LEN;
                }
                else
                    BanksFileWrite(BanksSlot(), blk, BANKS_BLOCK_LEN);
            }
        }
        // B170: the mark - this save's content CRC, the CRC the content had when the model was last backed up or restored (this
        // save, when it is one) and the time of that - after everything else, so an older firmware reads exactly what it read.
        if (ModelCrcOn)
        {
            ModelCrcOn = false;
            ModelContentCrc = ~ModelCrcAcc;
        }
        if (MarkBackedUp)
        {
            ModelBackupCrc = ModelContentCrc;
            ModelBackupEpoch = BackupEpochNow();
        }
        else if (MNoteEdited && ModelBackupCrc != 0)
            ModelBackupCrc = ((uint32_t)~ModelContentCrc) ? (uint32_t)~ModelContentCrc : 1; // B216 (ModelNote.h): the note typed is another than the backup's, and the note is no
                                                                                             // part of the content CRC: the mark is made to say "changed since its backup" (the
                                                                                             // Models page's orange) until the next backup or restore
        MNoteEdited = false;
        uint8_t mk[MODEL_MARK_LEN];
        mk[0] = TX_EXT_MAGIC;
        mk[1] = TX_EXT_MAGIC9;
        for (int i = 0; i < 4; ++i)
        {
            mk[2 + i] = (uint8_t)(ModelContentCrc >> (8 * i));
            mk[6 + i] = (uint8_t)(ModelBackupCrc >> (8 * i));
            mk[10 + i] = (uint8_t)(ModelBackupEpoch >> (8 * i));
        }
        mk[MODEL_MARK_LEN - 1] = Ext2Sum(mk + 2, MODEL_MARK_LEN - 3);
        for (int i = 0; i < MODEL_MARK_LEN; ++i)
            SDUpdate8BITS(end + i, mk[i]);
        // B212: the edited time, for THIS content, straight after the mark (always written with it: a block left by an earlier save is replaced)
        uint8_t ed[MODEL_EDITED_LEN];
        ModelEditedBuild(ed, ModelContentCrc, ModelEditedEpoch);
        for (int i = 0; i < MODEL_EDITED_LEN; ++i)
            SDUpdate8BITS(end + MODEL_MARK_LEN + i, ed[i]);
        // B216 (ModelNote.h): THE NOTE, in a .MOD, straight after the edited block. No note: nothing is written (exactly what B215 wrote) - unless a
        // note's block stands at this place already (the file is written over an earlier backup of this name: "a file written over a longer one
        // keeps the longer one's last bytes"), which is then replaced by an empty one, or a restore would bring the old note back.
        if (SingleModelFlag)
        {
            const int np = end + MODEL_MARK_LEN + MODEL_EDITED_LEN;
            const bool had = size >= np + 2 && SDRead8BITS(np) == MNOTE_MARK0 && SDRead8BITS(np + 1) == MNOTE_MARK1;
            if (ModelNote[0] || had)
            {
                uint8_t nb[MNOTE_INLINE_MAX];
                const int n = MNoteInlinePack(nb, ModelNote, ModelContentCrc);
                for (int i = 0; i < n; ++i)
                    SDUpdate8BITS(np + i, nb[i]);
            }
        }
    }
    if (!SingleModelFlag)
        MNoteSaveSlot(MNoteSlotNow, ModelName); // B216: into models.dat - the slot's own note file, touched only when the note, the name or the slot is another (ModelNote.h)
    if (ModelCrcOn)
    { // (nothing after the checksum: a bare .MOD) the CRC is still this save's
        ModelCrcOn = false;
        ModelContentCrc = ~ModelCrcAcc;
    }
    DoingCheckSm = false;
}
/*********************************************************************************************************************************/
// B32: the transmitter block's extension. Two bytes at a fixed place near the end of the block (TXSIZE is 512, the sequence
// above ends near 276): a marker, then the reversed flags of switches 5-8 in bits 0-3. Read and written with the checksum
// switched off, so a models.dat from before B32 (which never wrote them) still passes its checksum, and a build before B32
// never looks at them. No marker: nothing reversed.
void ReadTxExtension()
{
    // B35 layout: 500 0x5A, 501 0xC3 (two marker bytes: a stale byte on an old card is not mistaken for ours), 502 the
    // reversed flags of switches 5-8 in bits 0-3 (bits 4-7 must be 0), 503-510 the switches of inputs 5-8 and 13-16 (0-8).
    static const uint8_t idx[8] = {0, 1, 2, 3, 8, 9, 10, 11};
    DoingCheckSm = true; // (BuildCheckSum() skips while this is set)
    const uint8_t m0 = SDRead8BITS(TX_EXT_ADDR), m1 = SDRead8BITS(TX_EXT_ADDR + 1), bits = SDRead8BITS(TX_EXT_ADDR + 2);
    uint8_t sw[8];
    bool good = (m0 == TX_EXT_MAGIC) && (m1 == TX_EXT_MAGIC2) && ((bits & 0xF0) == 0);
    for (uint8_t k = 0; k < 8; ++k)
    {
        sw[k] = SDRead8BITS(TX_EXT_ADDR + 3 + k);
        if (sw[k] > 8)
            good = false;
    }
    const uint8_t unused = SDRead8BITS(TX_EXT_ADDR + 11); // B38: bits 0-3 = front switches marked Not used (a B35-B37 file has 0 or stale there)
    DoingCheckSm = false;
    for (uint8_t k = 0; k < 4; ++k)
        SwitchReversed[4 + k] = good && ((bits >> k) & 1);
    for (uint8_t k = 0; k < 8; ++k)
        TopChannelSwitch[idx[k]] = good ? sw[k] : 0;
    FrontSwitchUnused = (good && (unused & 0xF0) == 0) ? unused : 0;
}
void SaveTxExtension()
{
    static const uint8_t idx[8] = {0, 1, 2, 3, 8, 9, 10, 11};
    uint8_t bits = 0;
    for (uint8_t k = 0; k < 4; ++k)
        if (SwitchReversed[4 + k])
            bits |= (1 << k);
    DoingCheckSm = true;
    SDUpdate8BITS(TX_EXT_ADDR, TX_EXT_MAGIC);
    SDUpdate8BITS(TX_EXT_ADDR + 1, TX_EXT_MAGIC2);
    SDUpdate8BITS(TX_EXT_ADDR + 2, bits);
    for (uint8_t k = 0; k < 8; ++k)
        SDUpdate8BITS(TX_EXT_ADDR + 3 + k, TopChannelSwitch[idx[k]]);
    SDUpdate8BITS(TX_EXT_ADDR + 11, FrontSwitchUnused & 0x0F); // B38
    DoingCheckSm = false;
}
/*********************************************************************************************************************************/
/******************************************* LOAD ALL PARAMS *********************************************************************/
/*********************************************************************************************************************************/

// NB This starts with transmitter params and then calls the model params load function

FLASHMEM bool LoadAllParameters()
{
    CRUMB(CRUMB_LOAD);
    int j = 0;
    int i = 0;
    FileCheckSum = 0;
    if (SdCardBad())
        return false; // ClaudeFix-8-12-2026: a card that has stopped is not read (SdHealth.h): the settings in memory stay as they are
    if (!ModelsFileOpen)
        OpenModelsFile();
    if (!ModelsFileOpen)
        return false;
    SDCardAddress = 0;
    if ((SDRead16BITS(SDCardAddress)) != 12345)
        return false; // not a good file?!
    SDCardAddress += 2;
    for (i = 0; i < CHANNELSUSED; ++i)
    {
        ChannelMin[i] = SDRead16BITS(SDCardAddress);
        SDCardAddress += 2;
        ChannelMidLow[i] = SDRead16BITS(SDCardAddress);
        SDCardAddress += 2;
        ChannelCentre[i] = SDRead16BITS(SDCardAddress);
        SDCardAddress += 2;
        ChannelMidHi[i] = SDRead16BITS(SDCardAddress);
        SDCardAddress += 2;
        ChannelMax[i] = SDRead16BITS(SDCardAddress);
        SDCardAddress += 2;
    }
    ++SDCardAddress;
    ++SDCardAddress;
    ModelNumber = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    ScreenTimeout = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    Inactivity_Timeout = SDRead8BITS(SDCardAddress) * TICKSPERMINUTE;
    if (Inactivity_Timeout < INACTIVITYMINIMUM)
        Inactivity_Timeout = INACTIVITYMINIMUM;
    if (Inactivity_Timeout > INACTIVITYMAXIMUM)
        Inactivity_Timeout = INACTIVITYMAXIMUM;
    ++SDCardAddress;
    for (j = 0; j < 30; ++j)
    {
        TxName[j] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }
    Qnh = (float)SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    DeltaGMT = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    //  BackGroundColour = SDRead16BITS(SDCardAddress);
    BackGroundSelection = SDRead8BITS(SDCardAddress);

    ++SDCardAddress; // needed
    ++SDCardAddress; // spare
                     //  ForeGroundColour = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    //  SpecialColour = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    //  HighlightColour = SDRead16BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    SticksMode = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    AudioVolume = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    Brightness = SDRead8BITS(SDCardAddress);
    if (Brightness < 10)
        Brightness = 10;
    ++SDCardAddress;
    PlayFanfare = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    TrimClicks = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    UseVariometer = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    SpeakingClock = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    AnnounceBanks = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    for (i = 0; i < 8; ++i)
    {
        j = SDRead8BITS(SDCardAddress);
        if ((j >= SWITCH7) && (j <= SWITCH0))
        {
            SwitchNumber[i] = j;
        }
        ++SDCardAddress;
    }
    ScanSensitivity = SDRead8BITS(SDCardAddress);
    ScanSensitivity = CheckRange(ScanSensitivity, 1, 255);
    ++SDCardAddress;
    MinimumGap = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    LogRXSwaps = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    UseLog = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    AnnounceConnected = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    for (j = 0; j < 8; ++j)
    {
        TrimNumber[j] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }
    TxVoltageCorrection = SDRead16BITS(SDCardAddress);
    if ((TxVoltageCorrection > 20) || (TxVoltageCorrection < 0))
        TxVoltageCorrection = 0;
    ++SDCardAddress;
    ++SDCardAddress;
    PowerOffWarningSeconds = SDRead8BITS(SDCardAddress);
    PowerOffWarningSeconds = CheckRange(PowerOffWarningSeconds, 1, 30);
    ++SDCardAddress;
    LEDBrightness = SDRead8BITS(SDCardAddress);
    LEDBrightness = CheckRange(LEDBrightness, 1, 254);
    ++SDCardAddress;
    WirelessBuddy = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    ConnectionAssessSeconds = SDRead8BITS(SDCardAddress);
    ConnectionAssessSeconds = CheckRange(ConnectionAssessSeconds, 1, 6);
    ++SDCardAddress;
    AutoModelSelect = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    TXLiPo = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    ++SDCardAddress;
    BuddyPupilOnWireless = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    ++SDCardAddress;
    for (int q = 0; q < 5; ++q)
    {
        BuddyMacAddress[q] = SDRead8BITS(SDCardAddress);
        ++SDCardAddress;
    }
    BuddyMasterOnWireless = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    // ************************** READ THE SWITCHES NOW PER TX !*********************************
    BankSwitch = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    Autoswitch = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    TopChannelSwitch[Ch9_SW] = SDRead8BITS(SDCardAddress);
    if (TopChannelSwitch[Ch9_SW] > 8)
        TopChannelSwitch[Ch9_SW] = 0; // ClaudeFix-2-7-2026 switches are 1..4 (B32: 1..8); 0 = unused
    ++SDCardAddress;
    TopChannelSwitch[Ch10_SW] = SDRead8BITS(SDCardAddress);
    if (TopChannelSwitch[Ch10_SW] > 8)
        TopChannelSwitch[Ch10_SW] = 0; // ClaudeFix-2-7-2026 switches are 1..4 (B32: 1..8); 0 = unused
    ++SDCardAddress;
    TopChannelSwitch[Ch11_SW] = SDRead8BITS(SDCardAddress);
    if (TopChannelSwitch[Ch11_SW] > 8)
        TopChannelSwitch[Ch11_SW] = 0; // ClaudeFix-2-7-2026 switches are 1..4 (B32: 1..8); 0 = unused
    ++SDCardAddress;
    TopChannelSwitch[Ch12_SW] = SDRead8BITS(SDCardAddress);
    if (TopChannelSwitch[Ch12_SW] > 8)
        TopChannelSwitch[Ch12_SW] = 0; // ClaudeFix-2-7-2026 switches are 1..4 (B32: 1..8); 0 = unused
    ++SDCardAddress;
    SwitchReversed[0] = bool(SDRead8BITS(SDCardAddress));
    ++SDCardAddress;
    SwitchReversed[1] = bool(SDRead8BITS(SDCardAddress));
    ++SDCardAddress;
    SwitchReversed[2] = bool(SDRead8BITS(SDCardAddress));
    ++SDCardAddress;
    SwitchReversed[3] = bool(SDRead8BITS(SDCardAddress));
    ++SDCardAddress;
    BuddySwitch = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    DualRatesSwitch = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    SafetySwitch = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    VariometerBank = SDRead8BITS(SDCardAddress);
    VariometerBank = CheckRange(VariometerBank, 0, 3);
    ++SDCardAddress;
    VariometerSpacing = SDRead16BITS(SDCardAddress);
    VariometerSpacing = CheckRange(VariometerSpacing, 50, 1000);
    ++SDCardAddress;
    ++SDCardAddress;
    VariometerThreshold = SDRead16BITS(SDCardAddress);
    VariometerThreshold = CheckRange(VariometerThreshold, 0, 1000);
    ++SDCardAddress;
    ++SDCardAddress;
    Buddy_Low_Position = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    Buddy_Mid_Position = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;
    Buddy_Hi_Position = SDRead8BITS(SDCardAddress);
    ++SDCardAddress;

    ReadCheckSum32();
    ReadTxExtension(); // B32: the front switches' reversed flags, outside the checksummed sequence (an older file has none)
    CheckTrimValues();
    MemoryForTransmtter = SDCardAddress;
    if ((ModelNumber < 1) || (ModelNumber > 90))
        ModelNumber = 1; // ClaudeFix-2-7-2026 was 99: slots 91-99 do not exist; loading one clobbered model 1 on the next save
    ReadOneModel(ModelNumber);
    return true;
}

/*********************************************************************************************************************************/
/******************************************** SAVE ONLY THE TRANSMITTER PARAMS ****************************************************/
/*********************************************************************************************************************************/

FLASHMEM void SaveTransmitterParameters()
{
    bool EON = false;
    int j = 0;
    int i = 0;
    if (LinkChangedUserData)
        return; // V1B: models.dat has just been replaced through the file link (a restore). What is in memory is the OLD settings: they must not go over the new file. The transmitter restarts when the link closes.
    if (SdCardBad())
        return; // ClaudeFix-8-12-2026: nothing is written to a card that has stopped (SdHealth.h)
    if (!ModelsFileOpen)
        OpenModelsFile();

    SDCardAddress = 0;
    FileCheckSum = 0;

    SDUpdate16BITS(SDCardAddress, 12345); // marker that file exists!

    SDCardAddress += 2;
    for (i = 0; i < CHANNELSUSED; ++i)
    {
        SDUpdate16BITS(SDCardAddress, ChannelMin[i]); // Stick min output of pot
        SDCardAddress += 2;
        SDUpdate16BITS(SDCardAddress, ChannelMidLow[i]); //
        SDCardAddress += 2;
        SDUpdate16BITS(SDCardAddress, ChannelCentre[i]); // Stick Centre output of pot
        SDCardAddress += 2;
        SDUpdate16BITS(SDCardAddress, ChannelMidHi[i]); //
        SDCardAddress += 2;
        SDUpdate16BITS(SDCardAddress, ChannelMax[i]); // Stick max output of pot
        SDCardAddress += 2;
    }
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, ModelNumber);
    ++SDCardAddress;
    SDUpdate16BITS(SDCardAddress, ScreenTimeout);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, (Inactivity_Timeout / TICKSPERMINUTE));
    ++SDCardAddress;
    for (j = 0; j < 30; ++j)
    {
        if (EON)
            TxName[j] = 0;
        SDUpdate8BITS(SDCardAddress, TxName[j]);
        if (TxName[j] == 0)
            EON = true;
        ++SDCardAddress;
    }
    SDUpdate16BITS(SDCardAddress, (uint16_t)Qnh);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate16BITS(SDCardAddress, DeltaGMT);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, BackGroundSelection);
    //  SDUpdate16BITS(SDCardAddress, BackGroundColour);
    ++SDCardAddress; // needed
    ++SDCardAddress; // spare ....
                     //  SDUpdate16BITS(SDCardAddress, ForeGroundColour);
    ++SDCardAddress;
    ++SDCardAddress;
    //  SDUpdate16BITS(SDCardAddress, SpecialColour);
    ++SDCardAddress;
    ++SDCardAddress;
    //  SDUpdate16BITS(SDCardAddress, HighlightColour);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, SticksMode);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, AudioVolume);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, Brightness);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, PlayFanfare);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, TrimClicks);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, UseVariometer);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, SpeakingClock);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, AnnounceBanks);
    ++SDCardAddress;
    for (i = 0; i < 8; ++i)
    {
        SDUpdate8BITS(SDCardAddress, SwitchNumber[i]);
        ++SDCardAddress;
    }
    SDUpdate8BITS(SDCardAddress, ScanSensitivity);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, MinimumGap);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, LogRXSwaps);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, UseLog);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, AnnounceConnected);
    ++SDCardAddress;
    for (j = 0; j < 8; ++j)
    {
        SDUpdate8BITS(SDCardAddress, TrimNumber[j]);
        ++SDCardAddress;
    }
    SDUpdate16BITS(SDCardAddress, TxVoltageCorrection);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, PowerOffWarningSeconds);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, LEDBrightness); // ClaudeFix-2-7-2026 was SDUpdate16BITS with a 1-step advance: the stray high byte only worked because the next field immediately overwrote it
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, WirelessBuddy);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, ConnectionAssessSeconds);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, AutoModelSelect);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, TXLiPo);
    ++SDCardAddress;
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, BuddyPupilOnWireless);
    ++SDCardAddress;
    ++SDCardAddress;
    for (i = 0; i < 5; ++i)
    {
        SDUpdate8BITS(SDCardAddress, BuddyMacAddress[i]);
        ++SDCardAddress;
    }
    SDUpdate8BITS(SDCardAddress, BuddyMasterOnWireless);
    ++SDCardAddress;

    // WRITE THE SWITCHES NOW PER TX ***

    SDUpdate8BITS(SDCardAddress, BankSwitch);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, Autoswitch);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, TopChannelSwitch[Ch9_SW]);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, TopChannelSwitch[Ch10_SW]);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, TopChannelSwitch[Ch11_SW]);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, TopChannelSwitch[Ch12_SW]);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, SwitchReversed[0]);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, SwitchReversed[1]);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, SwitchReversed[2]);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, SwitchReversed[3]);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, BuddySwitch);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, DualRatesSwitch);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, SafetySwitch);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, VariometerBank);
    ++SDCardAddress;
    SDUpdate16BITS(SDCardAddress, VariometerSpacing);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate16BITS(SDCardAddress, VariometerThreshold);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, Buddy_Low_Position);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, Buddy_Mid_Position);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, Buddy_Hi_Position);
    ++SDCardAddress;

    SaveCheckSum32(); // Save the Transmitter parametres checksm
    SaveTxExtension(); // B32: the front switches' reversed flags (outside the checksum)
    CloseModelsFile();
    SdCardBad(); // ClaudeFix-8-12-2026: a write the card did not take shows at the close: known at once
}

/*********************************************************************************************************************************/
/****************************************** END OF SAVE TRANSMITTER PARAMS   *****************************************************/
/*********************************************************************************************************************************/

/*********************************************************************************************************************************/
/******************************************  SAVE ALL PARAMS   *******************************************************************/
/*********************************************************************************************************************************/

void SaveAllParameters()
{
    CRUMB(CRUMB_SAVE);
    if (LinkChangedUserData)
        return; // V1B: see SaveTransmitterParameters()
    if (!ModelsFileOpen)
        OpenModelsFile();
    SaveTransmitterParameters();
    MemoryForTransmtter = SDCardAddress - 2;
    SaveOneModel(ModelNumber);
#ifdef DB_SD
    Serial.println(" ");
    Serial.print(MemoryForTransmtter);
    Serial.println(" bytes written to SD CARD FOR TX.");
    Serial.print(TXSIZE);
    Serial.println(" bytes reserved for TX.");
    Serial.print(TXSIZE - MemoryForTransmtter);
    Serial.println(" Spare bytes still for any new TX params.");
    Serial.print("Saved model: ");
    Serial.print(ModelNumber);
    Serial.print(" (");
    Serial.print(ModelName);
    Serial.println(")");
#endif // defined DB_SD
}

/*********************************************************************************************************************************/
/******************************************  END OF SAVE ALL PARAMS   ************************************************************/
/*********************************************************************************************************************************/

/*********************************************************************************************************************************/
/******************************************  SAVE MODEL PARAMS   *****************************************************************/
/*********************************************************************************************************************************/

/** MODEL Specific */
FLASHMEM void SaveOneModel(uint32_t mnum)
{
    uint32_t j;
    uint32_t i;
    bool EndOfName = false;
    FileCheckSum = 0;
    if ((mnum < 1) || (mnum > MAXMODELNUMBER))
        return; // There is no model zero!
    if (LinkChangedUserData)
        return; // V1B: see SaveTransmitterParameters()
    // ClaudeFix-8-12-2026 (SdHealth.h): A MODEL THAT WAS NOT READ IS NEVER SAVED, and nothing is written to a card that has stopped. A calibration
    // takes the pilot's model out of memory (SetDefaultValues: "Not in use", the defaults) and reads it back at Finish - nobody looked whether
    // that read had worked, and the next save (the Setup page, a switch-off whose name read "File error?") wrote the defaults into the pilot's slot.
    if (ModelNotLoaded || SdCardBad())
        return;
    if (!ModelsFileOpen)
        OpenModelsFile();
    SDCardAddress = TXSIZE;                  //  spare bytes for TX stuff
    SDCardAddress += (mnum - 1) * MODELSIZE; //  spare bytes for Model params
    if (SingleModelFlag)
        SDCardAddress = 0;
    StartLocation = SDCardAddress;
    MNoteSlotNow = SingleModelFlag ? 0 : (uint8_t)mnum; // B216 (ModelNote.h): the slot's own number, for its note's file
    ModelCrcAcc = 0xFFFFFFFF;
    ModelCrcOn = true; // B170: the content CRC, from here to the end of the extension
    ModelDefined = 42;
    SDUpdate8BITS(SDCardAddress, ModelDefined);
    ++SDCardAddress;
    for (j = 0; j < 30; ++j)
    {
        if (EndOfName)
            ModelName[j] = 0;
        SDUpdate8BITS(SDCardAddress, ModelName[j]);
        if (ModelName[j] == 0)
            EndOfName = true;
        ++SDCardAddress;
    }

    for (i = 0; i < CHANNELSUSED; ++i)
    {
        for (j = 1; j <= 4; ++j)
        {
            uint8_t five[5]; // B118: the five of old (a sampling of the curve when it has 3, 7 or 9 points), for any firmware
            CurveLegacyFive(j, i, five);
            SDUpdate8BITS(SDCardAddress, five[4]); // Max requested in degrees (180)
            ++SDCardAddress;
            SDUpdate8BITS(SDCardAddress, five[3]); // MidHi requested in degrees (135)
            ++SDCardAddress;
            SDUpdate8BITS(SDCardAddress, five[2]); // Centre requested in degrees (90)
            ++SDCardAddress;
            SDUpdate8BITS(SDCardAddress, five[1]); // MidLo requested in degrees (45)
            ++SDCardAddress;
            SDUpdate8BITS(SDCardAddress, five[0]); // Min requested in degrees (0)
            ++SDCardAddress;
        }
    }
    for (j = 0; j < MAXMIXES; ++j)
    {
        for (i = 0; i < 17; ++i)
        {
            SDUpdate8BITS(SDCardAddress, Mixes[j][i]); // Save mixes
            ++SDCardAddress;
        }
    }
    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
    {
        for (i = 0; i < CHANNELSUSED + 1; ++i)
        {
            SDUpdate8BITS(SDCardAddress, Trims[j][i]);
            ++SDCardAddress;
        }
    }
    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
    {
        for (i = 0; i < CHANNELSUSED + 1; ++i)
        {
            SDUpdate8BITS(SDCardAddress, ServoSpeed[j][i]); // Save servo speeds
            ++SDCardAddress;
        }
    }
    SDUpdate8BITS(SDCardAddress, RXCellCount);
    ++SDCardAddress;
    SDUpdate16BITS(SDCardAddress, TrimMultiplier);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, LowBattery);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, CopyTrimsToAll);
    ++SDCardAddress;
    for (i = 0; i < CHANNELSUSED; ++i)
    {
        SDUpdate8BITS(SDCardAddress, SubTrims[i]);
        ++SDCardAddress;
    }
    SDUpdate16BITS(SDCardAddress, ReversedChannelBITS);
    ++SDCardAddress;
    ++SDCardAddress;
    for (i = 0; i < 4; ++i)
    {
        SDUpdate8BITS(SDCardAddress, InputTrim[i]);
        ++SDCardAddress;
    }
    SDUpdate16BITS(SDCardAddress, RxVoltageCorrection);
    ++SDCardAddress;
    ++SDCardAddress;

    SDUpdate16BITS(SDCardAddress, BuddyControlled);
    ++SDCardAddress;
    ++SDCardAddress;

    SDUpdate8BITS(SDCardAddress, SticksMode); // save sticks mode in case of rf transfer

    SDCardAddress += 1;

    for (i = 0; i < CHANNELSUSED; ++i)
    {
        SDUpdate8BITS(SDCardAddress, InPutStick[i]);
        ++SDCardAddress;
    }

    for (i = 0; i < 4; ++i)
    {
        SDUpdate8BITS(SDCardAddress, DualRateRate[i]);
        ++SDCardAddress;
    }

    SDUpdate8BITS(SDCardAddress, BuddyHasAllSwitches);
    ++SDCardAddress;

    SDUpdateFLOAT(SDCardAddress, GearRatio);

    ++SDCardAddress;
    ++SDCardAddress;
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, ArmingChannel);
    ++SDCardAddress;

    // *********************************************************************************

    for (i = 0; i < CHANNELSUSED; ++i)
    {
        SDUpdate8BITS(SDCardAddress, FailSafeChannel[i]);
        ++SDCardAddress;
    }
    for (i = 0; i < CHANNELSUSED; ++i)
    {
        for (j = 0; j < 10; ++j)
        {
            SDUpdate8BITS(SDCardAddress, ChannelNames[i][j]);
            ++SDCardAddress;
        }
    }
    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
    {
        for (i = 0; i < CHANNELSUSED + 1; ++i)
        {
            SDUpdate8BITS(SDCardAddress, Exponential[j][i]);
            ++SDCardAddress;
        }
    }

    for (j = 0; j < BANKS_IN_FILE + 1; ++j)
    {
        for (i = 0; i < CHANNELSUSED + 1; ++i)
        {
            SDUpdate8BITS(SDCardAddress, InterpolationTypes[j][i]);
            ++SDCardAddress;
        }
    }

    for (j = 0; j < BYTESPERMACRO; ++j)
    {
        for (i = 0; i < MAXMACROS; ++i)
        {
            SDUpdate8BITS(SDCardAddress, MacrosBuffer[i][j]);
            ++SDCardAddress;
        }
    }
    for (i = 0; i < 8; ++i)
    {
        SDUpdate8BITS(SDCardAddress, ModelsMacUnionSaved.Val8[i]);
        ++SDCardAddress;
    }

    SDUpdate8BITS(SDCardAddress, UseMotorKill);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, MotorChannelZero);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, MotorChannel);
    if (MotorChannel > 15)
        MotorChannel = 15;
    ++SDCardAddress;
    ++SDCardAddress; // Spare byte

    SDUpdate16BITS(SDCardAddress, SFV);
    ++SDCardAddress;
    ++SDCardAddress;

    SDUpdate8BITS(SDCardAddress, Drate2);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, Drate3);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, Drate1);
    ++SDCardAddress;

    for (int i = 0; i < 8; ++i)
    {
        SDUpdate8BITS(SDCardAddress, DualRateChannels[i]);
        ++SDCardAddress;
    }

    SDUpdate16BITS(SDCardAddress, Max_Safe_Amps);
    ++SDCardAddress;
    ++SDCardAddress;

    for (i = 0; i < 4; ++i)
    {
        SDUpdate8BITS(SDCardAddress, BanksInUse[i]);
        ++SDCardAddress;
    }

    for (i = 0; i < 12; ++i)
    {
        // 12 Spare bytes was 16
        ++SDCardAddress;
    }
    CheckServoType();
    SDUpdate16BITS(SDCardAddress, ServoCentrePulse[0]);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate16BITS(SDCardAddress, ServoFrequency[0]);
    ++SDCardAddress;
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, TimerDownwards);
    ++SDCardAddress;
    SDUpdate16BITS(SDCardAddress, TimerStartTime);
    ++SDCardAddress;
    ++SDCardAddress;
    //  SDUpdate8BITS(SDCardAddress, StabilisedBank);
    ++SDCardAddress; // spare
                     //  SDUpdate8BITS(SDCardAddress, LevelledBank);
    ++SDCardAddress; // spare
    ++SDCardAddress; // spare
    for (i = 0; i < 16; ++i)
    {
        SDUpdate8BITS(SDCardAddress, ChannelOutPut[i]);
        ++SDCardAddress;
    }
    for (int i = 0; i < 11; ++i)
    {
        SDUpdate16BITS(SDCardAddress, ServoFrequency[i]);
        ++SDCardAddress;
        ++SDCardAddress;
        SDUpdate16BITS(SDCardAddress, ServoCentrePulse[i]);
        ++SDCardAddress;
        ++SDCardAddress;
    }

    for (j = 0; j < 4; ++j)
    {
        for (i = 0; i < MAX_PID_WORDS + 5; ++i)
        {
            SDUpdate16BITS(SDCardAddress, Saved_PID_Values[i][j]);
            ++SDCardAddress;
            ++SDCardAddress;
        }
        for (i = 0; i < MAX_RATES_BYTES; ++i)
        {
            SDUpdate8BITS(SDCardAddress, Saved_Rate_Values[i][j]);
            ++SDCardAddress;
        }
        for (i = 0; i < MAX_RATES_ADVANCED_BYTES; ++i)
        {
            SDUpdate8BITS(SDCardAddress, Saved_Rate_Advanced_Values[i][j]);
            ++SDCardAddress;
        }
        for (i = 0; i < MAX_PIDS_ADVANCED_BYTES; ++i)
        {
            SDUpdate8BITS(SDCardAddress, Saved_PID_Advanced_Values[i][j]);
            ++SDCardAddress;
        }
    }

    for (i = 0; i < 8; ++i)
    {
        SDUpdate8BITS(SDCardAddress, ModelImageFileName[i]);
        ++SDCardAddress;
    }
    SDUpdate8BITS(SDCardAddress, LinkRatesToBanks);
    ++SDCardAddress;
    SDUpdate8BITS(SDCardAddress, RfFlagToSave(mnum)); // B209: this session's answer for the next time (1Definitions.h ARMRULE)
    ++SDCardAddress;

    // Governor profile saved values — 17 bytes x 4 banks = 68 bytes
    for (uint32_t jj = 0; jj < 4; ++jj)
        for (uint32_t ii = 0; ii < GOV_PROFILE_PAYLOAD_SIZE; ++ii)
        {
            SDUpdate8BITS(SDCardAddress, Saved_GOV_Profiles_Values[ii][jj]);
            ++SDCardAddress;
        }

    // Governor global config values — 42 bytes, no bank dimension
    for (uint32_t ii = 0; ii < GOV_CONFIG_PAYLOAD_SIZE; ++ii)
    {
        SDUpdate8BITS(SDCardAddress, Saved_GOV_Config_Values[ii]);
        ++SDCardAddress;
    }

    SaveCheckSum32(); // Save the Model parametres checksm
    SaveModelExtension(); // B113: after the sequence, outside its checksum

    // ********************** Add more

    OneModelMemory = SDCardAddress - StartLocation;
#ifdef DB_SD
    Serial.print("Saved model: ");
    Serial.println(ModelName);
    Serial.println(" ");
    Serial.print(OneModelMemory);
    Serial.println(" bytes used per model.");
    Serial.print(MODELSIZE - OneModelMemory);
    Serial.println(" spare bytes per model.");
    Serial.print(MODELSIZE);
    Serial.println(" bytes reserved per model.)");
    Serial.print("Write Model ");
    Serial.print(ModelNumber);
    Serial.print(" Checksum: ");
    Serial.println(FileCheckSum);
    Serial.println(" ");
#endif // defined DB_SD

#ifdef DB_CHECKSUM
    Serial.print("Write Model: ");
    Serial.print(ModelName);
    Serial.print(" Checksum: ");
    Serial.println(FileCheckSum);
    Serial.println(" ");
#endif

    CloseModelsFile();
    SdCardBad(); // ClaudeFix-8-12-2026: a write the card did not take shows at the close: known at once
}

/*********************************************************************************************************************************/
/******************************************  END OF SAVE MODEL PARAMS   **********************************************************/
/*********************************************************************************************************************************/

#endif