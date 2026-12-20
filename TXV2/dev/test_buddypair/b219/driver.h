static bool ElrsSafetyFlies()
{
    const uint32_t now = millis();
    if (SafetyIsOff() || MotorEnabled)
    {
        ElrsAirSeen = true;
        ElrsGroundSeen = false;
        return true;
    }
    if (!ElrsAirSeen)
        return false;
    if (!ElrsGroundSeen)
    {
        ElrsGroundSeen = true;
        ElrsGroundMs = now; // the first look that saw the ground
    }
    if (ElrsCrsf::groundStood((uint32_t)(now - ElrsGroundMs)))
        ElrsAirSeen = false;
    return ElrsAirSeen;
}

static bool ElrsMayFly()
{
    if (SafetyIsDefined())
        return ElrsSafetyFlies();
    return MotorEnabled || (ElrsState.green && ElrsState.motorEverOn);
}

static bool ElrsLdrcFlies()
{
    if (ElrsOn)
        return ElrsLdrcHeld = false; // (the module has the link: LDRC's radio says nothing, and has no model)
    const uint32_t now = millis();
    const bool connected = BoundFlag && ModelMatched;
    if (connected)
        ElrsLdrcSeenMs = now;
    ElrsLdrcHeld = ElrsCrsf::ldrcHolds(ElrsLdrcHeld, connected, SafetyIsDefined(), ElrsSafetyFlies() /* x13: let go when the ground has STOOD */, MotorEnabled, (uint32_t)(now - ElrsLdrcSeenMs));
    return ElrsLdrcHeld;
}

bool ElrsCarries() { return ElrsOn || (ElrsModel && !ElrsLdrcFlies()); }
bool ElrsFlies() { return ElrsSetupDone && ElrsCarries(); }




FASTRUN bool ElrsLink()
{
    if (ME) tr("ElrsLink");   // (the pair: does a pupil come here?)
    if (!ElrsSetupDone)
    {   // NOT BEFORE setup() IS OVER (ElrsSetupOver, its last line). Setup's waits call this (DelayWithDog flies an ELRS model
        // through every wait), and until then the motor switch and the arming are at their power-on "off" - the switches are
        // read, and after a restart IN FLIGHT taken as they stand (FlightRestartArm), in setup's last lines - and the sticks'
        // converter is not started. A model that was flying had every frame "motor off, disarmed" for the length of setup
        // (the fifth review, 14 Nov 2026). LDRC says nothing either: the model is the module's from the first pass.
        if (!ElrsModel || ElrsLdrcHeld) // (B215, S2: ... unless this start is a restart in flight of an LDRC model - ElrsPowerEarly: LDRC's radio as it always was)
            return false;
        NewCompressNeeded = false;
        return true;
    }
    const uint32_t now = millis();
    if (ElrsTitleOurs)
        ElrsTitleLook(now); // (x21, B1: a warning's red title is put back once the front page shows again - link or no link)
    if (ElrsModel != ElrsWantLast)
    {
        ElrsWantLast = ElrsModel;
        ElrsWantSinceMs = now;
    }
    if (!ElrsBusy && ElrsCrsf::linkMayChange(ElrsModel, ElrsOn, (uint32_t)(now - ElrsWantSinceMs) >= ElrsCrsf::MODEL_SETTLE_MS, ElrsMayFly(), ElrsLdrcFlies())) // (x7: not ended while it may fly; x11: not begun while an LDRC model may)
    {
        ElrsBusy = true; // (RedLedOn in either may wait for the motor switch: its waits come back here, and find the change already in hand)
        if (ElrsModel)
            ElrsBegin();
        else
            ElrsEnd();
        ElrsBusy = false;
        NewCompressNeeded = false; // (RedLedOn has just emptied the channels: they are worked out afresh before anything is copied or sent)
        return true;               // nothing more on either radio in this pass
    }
    if (!ElrsOn)
    {
        if (!ElrsModel || ElrsLdrcFlies())
            return false; // an LDRC model - or (x11) one that is connected and may fly, whatever was read into memory behind it: SendData goes on as it always has
        // A model set to ELRS whose link has not begun yet (its setting has not stood MODEL_SETTLE_MS): LDRC'S RADIO SAYS
        // NOTHING MEANWHILE. (The yellow, 14 Nov 2026: in that tenth of a second at switch-on the heli's own LDRC
        // receiver, in the same model, answered - "Model memory matched", a connection, and at once "Disconnected" as
        // the module took over. Malcolm: "I heard model memory matched! That's pretty impressive, I think, if it's
        // true". It was LDRC's match, not the module's.)
        NewCompressNeeded = false; // (the channels go on being worked out, as in every pass of an ELRS model)
        return true;
    }
    // (the pair: the copy, with nothing of the module's in it)
    if (NewCompressNeeded && (CurrentMode == NORMAL || CurrentMode == SAVE_RF_SETTINGS || CurrentMode == RESTORE_RF_SETTINGS))
    {
        FixMotorChannel(); FixArmingChannel(); tr("COPY to the module %d %d %d", SendBuffer[0], SendBuffer[1], SendBuffer[2]); NewCompressNeeded = false; ElrsCopyMs = now;
        
    }
    return true;
}
static void ElrsEnd() { tr("ELRS END: pin 10 low"); ElrsOn = false; H->pin10(ME, false);
}
static void ElrsOnSet(bool v) { ElrsOn = v; } static bool ElrsIsOn() { return ElrsOn; } static void ElrsSetupIsOver() { ElrsSetupDone = true; }
