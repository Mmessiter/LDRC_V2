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

FASTRUN void ReadFrontSwitches()
{
    for (uint8_t k = 0; k < 4; ++k)
        FrontSwitchRaw[k] = adc->analogRead(AnalogueInput[4 + k]);
}
