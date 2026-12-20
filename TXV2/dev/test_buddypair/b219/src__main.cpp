void ClearMostParameters()
{ // called from RED LED ON
    RXVoltsDetected = false;
    LedGreenMoment = 0;
    ModelsMacUnion.Val64 = 0;
    MacHalfSeen[0] = MacHalfSeen[1] = 0; MacHalfStable = 0;   // B73: the ID's halves are collected afresh
    LedWasGreen = false;
    ModelIdentified = false;
    ModelMatched = false;
    BoundFlag = false;
    LastShowTime = 0;
    TotalGoodPackets = 0;
    RecentGoodPacketsCount = 0;
    DontChangePipeAddress = false;
    UsingDefaultPipeAddress = true;
    VersionsCompared = false;
    LogLineNumber = 0;
    RXSuccessfulPackets = 0;
    TotalLostPackets += RecentPacketsLost;   // B155: the packets that failed in the two seconds before the model was given up are LOST packets: banked, not wiped
    RecentPacketsLost = 0;                   // (and nothing is counted while the model is gone: FailedPacket counts only with the green LED)
    TotalPacketsAttempted = 0;

    if (CurrentView == FRONTVIEW)
    {
        SendCommand((char *)"vis ams,1");
    }

    strcpy(TextFileName, "");
    for (int i = 0; i < CHANNELSUSED; ++i)
    {
        PreviousBuffer[i] = 0;
        SendBuffer[i] = 0;
        BuddyBuffer[i] = 0;
        ShownBuffer[i] = 0;
        RawDataBuffer[i] = 0;
        LastBuffer[i] = 0;
        PreMixBuffer[i] = 0;
    }
}

void BlueLedOn()
{
    LedWasGreen = false;
    LedWasRed = false;
    analogWrite(REDLED, 0);
    analogWrite(GREENLED, 0);
    analogWrite(BLUELED, GetLEDBrightness()); // Brightness is a function of maybe blinking
}

FASTRUN void GetNewChannelValues()
{
    CRUMB(CRUMB_CHANNELS);
    if (!NewCompressNeeded)
    {
        NewCompressNeeded = true;
        GetAllInputs();        // Get all user inputs from sticks, pots and switches
        MixInputs();           // Mixes InputsBuffer[] and returns results in InputsBuffer[] (All 16 channels)
        CalculateAllOutputs(); // Calculate all outputs
        SlowAnyServos();       // Some servos may need to be slowed down for flaps etc.
        MixOutputs();          // If needed, Mixes PremixBuffer and returns it in SendBuffer.
        DoTrimsAndSubtrims();  // Add trims to output after mixing.
        RerouteOutputs();      // This function might re-route outputs to user-defined channels.
        ServoReverse();        // This function reverses servos if needed.
    }
}

void WarnUserIfBuddyBoxIsOn() // This function warns the user if the buddy box is on
{
    if (BuddyPupilOnWireless)
    {
        DelayWithDog(4000);
        Force_Early_Sound = true; // Force sound to play
        PlaySound(BUDDYPUPILON);
        DelayWithDog(1500);                     // allow sound to finish
        FHSS_data::PaceMaker = PACEMAKER_BUDDY; // only 200Hz
    }
    if (BuddyMasterOnWireless)
    {
        DelayWithDog(4000);
        Force_Early_Sound = true; // Force sound to play
        PlaySound(BUDDYMASTERON);
        DelayWithDog(1500);                     // allow sound to finish
        FHSS_data::PaceMaker = PACEMAKER_BUDDY; // only 200Hz
    }
}

void RationaliseBuddy()
{
    PupilIsAlive = 0;
    MasterIsAlive = 0;
    CurrentMode = NORMAL;
    WirelessBuddy = true;

    if (!BuddyPupilOnWireless && !BuddyMasterOnWireless)
        WirelessBuddy = false;

    if (WasBuddyPupilOnWireless && !BuddyPupilOnWireless)
    {                     // Pupil has just gone off buddy mode
        ConfigureRadio(); // Very like InitRadio but without Radio1.begin() !
        WasBuddyPupilOnWireless = false;
        DontChangePipeAddress = false;
    }

    if (BuddyPupilOnWireless)
    {
        CurrentMode = LISTENMODE; // set the mode to listen only
        ModelMatched = false;
        BoundFlag = false;
        Connected = false;
        StartBuddyListen();
    }
    if (BuddyMasterOnWireless)
    {
        FHSS_data::PaceMaker = PACEMAKER_BUDDY;
        LinkRatesToBanks = true;
    }
}

void FixMotorChannel()
{
    if (MotorChannel > 15)
        return; // ClaudeFix-2-7-2026 never index SendBuffer OOB, whatever state the config is in
    if (MotorEnabled || BindingEnabled)
        return;
    if (BuddyPupilOnWireless)
    { // (11 Nov 2026, Malcolm: "If buddy has all switches then buddy should be able to stop motor.") A pupil holding all the
      // switches forces its motor channel low with ITS motor switch off (or its safety on): the master passes the pupil's
      // channels on and, with 'Buddy has all switches', forces nothing of them (BuddyWireless.h GetTheChannelData). Before, a
      // pupil never forced it - nobody's motor switch stopped the motor while the pupil flew. A pupil without the switches is
      // told the master's, and the master forces it, as before.
        if (BuddyHasAllSwitches)
            SendBuffer[MotorChannel] = IntoHigherRes(MotorChannelZero);
        return;
    }
    if (!BuddyState)
        SendBuffer[MotorChannel] = IntoHigherRes(MotorChannelZero); // If safety is on, throttle will be zero whatever was shown.
}

void FixArmingChannel()
{
    uint16_t ArmValue[2] = {667, 2233}; // these are the values at the arming switch would give
    // ArmingChannel is range-checked here: it starts life as 0 (and an old or
    // garbled model file can hand back anything), and SendBuffer[0 - 1] wrote
    // 667/2233 into whatever global the linker happened to place just before
    // SendBuffer — EVERY loop pass. Out-of-range now means "do nothing".
    // B209: never forced high or low unless Rotorflight was found - this session, or at the last connection (ArmingManaged)
    if (ArmingManaged() && !BindingEnabled && !BuddyPupilOnWireless)
        SendBuffer[ArmingChannel - 1] = ArmValue[(uint8_t)Armed]; // If safety is on, arming is off UNLESS BINDING!!
}

FASTRUN void loop()
{
    FwTrialTick();         // V1B: firmware on trial is accepted once it has run for 30 seconds
#ifdef LDRC_TEST_FALL_OVER
    if (millis() > 8000)   // TEST BUILDS ONLY (-DLDRC_TEST_FALL_OVER): a firmware that falls over, to prove that the previous one comes back
    {
        static const char mark[] = "LDRC TEST BUILD: falls over"; // B211 (the fourteenth review): the words dev/release_v1b.py knows this build by, and refuses
                                                                  // to publish (TEST_BUILD_MARKS) - it had none, and a package of it left in dev/out was "the release"
        volatile const char *keep = mark;                         // (read below, so that the words are in the image)
        for (;;)
        {
            if (!*keep)
                break;
        }
    }
#endif
    ManageTransmitter();   // Do the needed chores ... (if there's time)
    GetNewChannelValues(); // Load SendBuffer with new servo positions very frequently

    if (CurrentMode == NORMAL)
    {
        if (UseMacros)
            ExecuteMacro(); // Modify channels if macro is running
        GetBuddyData();     // Only if master
        FixMotorChannel();  // Maybe force motor low BEFORE Binding data is added
        FixArmingChannel(); // Be sure to show correct arming channel value if using RotorFlight options
        ShowServoPos();     // Show servo positions to user
        ShowSwitchPositions(); // B32: the Switches page's up / mid / down (nothing unless that page shows)
        ShowInputMovement();   // B202: the Inputs and outputs page's moved input, in yellow (nothing unless that page shows)
        if (BindingEnabled && !BoundFlag)
            SendBindingPipe(); // Only if binding and not bound yet - override low throttle setting
    }

    switch (CurrentMode)
    {
    case NORMAL:    // 0
        SendData(); // local TX
        break;
    case CALIBRATELIMITS: // 1
        CalibrateSticks();
        break;
    case CENTRESTICKS: // 2
        ChannelCentres();
        CalibrationSwitchesSeen(); // ClaudeFix-8-12-2026 (Switches.h): which switches were seen at an end
        break;
    case SCANWAVEBAND: // 3
        ScanAllChannels(false);
        break;
    case SENDNOTHING: // 4
        break;
    case PONGMODE: // 5
        PlayPong();
        break;
    case LISTENMODE: // 6 for wireless buddy
        DoWirelessBuddyListen();
        break;
    case SAVE_RF_SETTINGS: // 7 B70: a backup or a restore over the pipe (RF_Backup.h), the link kept going
    case RESTORE_RF_SETTINGS: // 8
        BackupRun();
        SendData();
        break;
    default:
        break;
    }
} // end loop()
