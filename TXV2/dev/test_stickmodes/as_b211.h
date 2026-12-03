// THE ROUTINES AS THEY WERE before stick modes 3 and 4 (TXV1B d4ee699 = TEST 34, the same text as the released 2.5.6 B211), word for word:
// the yardstick dev/test_stickmodes runs the new routines against in modes 1 and 2. Lifted by script on 3 Dec 2026 - never edit.

void ConfigureStickMode()
{ // This sets stick mode without moving any wires. Must be wired as for Mode 1

    if (SticksMode == 1)
    {
        AnalogueInput[0] = A0;
        AnalogueInput[1] = A1;
        AnalogueInput[2] = A2;
        AnalogueInput[3] = A3;
        AnalogueInput[4] = A6;
        AnalogueInput[5] = A7;
        AnalogueInput[6] = A8;
        AnalogueInput[7] = A9;
    }

    if (SticksMode == 2)
    {
        AnalogueInput[0] = A0;
        AnalogueInput[1] = A2;
        AnalogueInput[2] = A1;
        AnalogueInput[3] = A3;
        AnalogueInput[4] = A6;
        AnalogueInput[5] = A7;
        AnalogueInput[6] = A8;
        AnalogueInput[7] = A9;
    }
}

int AnalogueReed(uint8_t InputChannel)
{

    int value = adc->analogRead(AnalogueInput[InputChannel]); //
    if (SticksMode == 2)
    {
        if ((InputChannel == 0) || (InputChannel == 2))
        {
            value = map(value, ChannelMin[InputChannel], ChannelMax[InputChannel], ChannelMax[InputChannel], ChannelMin[InputChannel]);
        }
    }
    else
    {
        if ((InputChannel == 0) || (InputChannel == 1))
        {
            value = map(value, ChannelMin[InputChannel], ChannelMax[InputChannel], ChannelMax[InputChannel], ChannelMin[InputChannel]);
        }
    }
    return value;
}

void ResetAllTrims()
{

    if (SticksMode == 1)
    {
        TrimNumber[0] = TRIM1A; // these will change when redefined
        TrimNumber[1] = TRIM1B;
        TrimNumber[2] = TRIM2A;
        TrimNumber[3] = TRIM2B;
        TrimNumber[4] = TRIM3A;
        TrimNumber[5] = TRIM3B;
        TrimNumber[6] = TRIM4A;
        TrimNumber[7] = TRIM4B;
    }

    if (SticksMode == 2)
    {
        TrimNumber[0] = TRIM1A;
        TrimNumber[1] = TRIM1B;
        TrimNumber[4] = TRIM2A;
        TrimNumber[5] = TRIM2B;
        TrimNumber[2] = TRIM3A;
        TrimNumber[3] = TRIM3B;
        TrimNumber[6] = TRIM4A;
        TrimNumber[7] = TRIM4B;
    }
}

void SetATrimDefinition(int i)
{
    char AilDone[] = "Aileron trim: done";
    char EleDone[] = "Elevator trim: done";
    char ThrDone[] = "Throttle trim: done";
    char RudDone[] = "Rudder trim: done";

    char ail[] = "ail";
    char ele[] = "ele";
    char thr[] = "thr";
    char rud[] = "rud";

    // Aileron
    if (!TrimDefined[0])
    {
        if ((i == 0) || (i == 1))
        {
            PlaySound(BEEPCOMPLETE);
            SendText(ail, AilDone);
            TrimDefined[0] = true;
        }
        if (i == 0)
        {
            TrimNumber[0] = TRIM1A;
            TrimNumber[1] = TRIM1B;
        }
        if (i == 1)
        {
            TrimNumber[1] = TRIM1A;
            TrimNumber[0] = TRIM1B;
        }
    }

    if (SticksMode == 1)
    {
        // Elevator
        if (!TrimDefined[1])
        {
            if ((i == 2) || (i == 3))
            {
                PlaySound(BEEPCOMPLETE);
                SendText(ele, EleDone);
                TrimDefined[1] = true;
            }
            if (i == 3)
            {
                TrimNumber[2] = TRIM2A;
                TrimNumber[3] = TRIM2B;
            }
            if (i == 2)
            {
                TrimNumber[3] = TRIM2A;
                TrimNumber[2] = TRIM2B;
            }
        }

        // Throttle
        if (!TrimDefined[2])
        {
            if ((i == 4) || (i == 5))
            {
                PlaySound(BEEPCOMPLETE);
                SendText(thr, ThrDone);
                TrimDefined[2] = true;
            }
            if (i == 4)
            {
                TrimNumber[4] = TRIM3A; 
                TrimNumber[5] = TRIM3B;
            }
            if (i == 5)
            {
                TrimNumber[5] = TRIM3A;
                TrimNumber[4] = TRIM3B;
            }
        }
    }

    if (SticksMode == 2)
    {
        // Throttle
        if (!TrimDefined[1])
        {
            if ((i == 4) || (i == 5))
            {
                PlaySound(BEEPCOMPLETE);
                SendText(thr, ThrDone);
                TrimDefined[1] = true;
            }
            if (i == 5)
            {
                TrimNumber[5] = TRIM2A;
                TrimNumber[4] = TRIM2B;
            }
            if (i == 4)
            {
                TrimNumber[4] = TRIM2A;
                TrimNumber[5] = TRIM2B;
            }
        }

        // Elevator
        if (!TrimDefined[2])
        {
            if ((i == 2) || (i == 3))
            {
                PlaySound(BEEPCOMPLETE);
                SendText(ele, EleDone);
                TrimDefined[2] = true;
            }
            if (i == 3)
            {
                TrimNumber[2] = TRIM3A;
                TrimNumber[3] = TRIM3B;
            }
            if (i == 2)
            {
                TrimNumber[3] = TRIM3A;
                TrimNumber[2] = TRIM3B;
            }
        }
    }

    // Rudder
    if (!TrimDefined[3])
    {
        if ((i == 6) || (i == 7))
        {
            PlaySound(BEEPCOMPLETE);
            SendText(rud, RudDone);
            TrimDefined[3] = true;
        }
        if (i == 6)
        {
            TrimNumber[6] = TRIM4A;
            TrimNumber[7] = TRIM4B;
        }
        if (i == 7)
        {
            TrimNumber[7] = TRIM4A;
            TrimNumber[6] = TRIM4B;
        }
    }
}

int GetTrimAmount(uint8_t InputChannel)
{
    int tt = InputChannel;
    if (SticksMode == 2)
    {
        if (InputChannel == 1)
            tt = 2;
        if (InputChannel == 2)
            tt = 1;
    }
    return (Trims[Bank][tt] - 80) * TrimMultiplier;
}

void UpdateTrimView()
{
    CRUMB(CRUMB_TRIMVIEW);
    uint8_t p;
    char TrimViewChannels[4][4] = {"ch1", "ch4", "ch2", "ch3"};
    char TrimViewNumbers[4][3] = {"n1", "n4", "n2", "n3"};
    char TrimChannelNames[4][3] = {"c1", "c2", "c3", "c4"};

    if (CurrentView == FRONTVIEW || (CurrentView == TRIM_VIEW))
    {
        for (int i = 0; i < 4; ++i)
        {
            p = i;
            if (SticksMode == 2)
            {
                if (i == 1)
                    p = 2;
                if (i == 2)
                    p = 1;
            }
            uint8_t pp = InputTrim[p];
            if (LastTrim[Bank][pp] != Trims[Bank][pp])
            {
                LastTrim[Bank][pp] = Trims[Bank][pp];
                SendValue(TrimViewChannels[p], (Trims[Bank][pp]));
                SendValue(TrimViewNumbers[p], (Trims[Bank][pp] - 80));
                if (CurrentView == TRIM_VIEW)
                    SendText(TrimChannelNames[p], ChannelNames[pp]); // V1B B23: by p, as the slider and number are (by i, mode 2 put "Throttle" over the elevator trim)
            }
        }
    }
}

void MoveaTrim(uint8_t i)
{
    uint8_t Elevator = 1;
    uint8_t Throttle = 2;

    if (SticksMode == 2)
    {
        Elevator = 2;
        Throttle = 1;
    }

    switch (i)
    {
    case 0:
        IncTrim(InputTrim[0]); // Aileron
        break;
    case 1:
        DecTrim(InputTrim[0]); // Aileron
        break;
    case 2:
        IncTrim(InputTrim[Elevator]);
        break;
    case 3:
        DecTrim(InputTrim[Elevator]);
        break;
    case 4:
        DecTrim(InputTrim[Throttle]);
        break;
    case 5:
        IncTrim(InputTrim[Throttle]);
        break;
    case 6:
        IncTrim(InputTrim[3]); // Rudder
        break;
    case 7:
        DecTrim(InputTrim[3]); // Rudder
        break;
    default:
        break;
    }
    if (CopyTrimsToAll)
    {
        for (i = 0; i < 4; ++i)
        {
            const uint8_t tc = InputTrim[i] < CHANNELSUSED ? InputTrim[i] : i;  // B211: the channel this trim MOVES (Trim setup may have given it any of the sixteen: it copied
                                                                                //  channels 1 to 4 whatever the four trims moved - the other banks then flew without the trim)
            for (int fm = 1; fm <= BanksCount(); ++fm) // (B130: six banks when the model uses them)
            {
                Trims[fm][tc] = Trims[Bank][tc];
                Trims[fm][i] = Trims[Bank][i]; // (channels 1 to 4 as ever)
            }
        }
    }
}

FLASHMEM static uint8_t TrimSlotOfChannel(uint8_t c) // the trim slot that acts on channel c (0 to 15) - as GetTrimAmount(InPutStick[c]) takes it
{
    uint8_t slot = InPutStick[c];
    if (SticksMode == 2)
    {
        if (slot == 1)
            slot = 2;
        else if (slot == 2)
            slot = 1;
    }
    return slot;
}

void RudderLeftTrim() { MoveaTrim(7); }

void RudderRightTrim() { MoveaTrim(6); }

void AileronRightTrim() { MoveaTrim(0); }

void AileronLeftTrim() { MoveaTrim(1); }

void ElevatorUpTrim()
{
    uint8_t tt = 2;
    if (SticksMode == 2)
        tt = 5;
    MoveaTrim(tt);
}

void ElevatorDownTrim()
{
    uint8_t tt = 3;
    if (SticksMode == 2)
        tt = 4;
    MoveaTrim(tt);
}

void ThrottleUpTrim()
{
    uint8_t tt = 4;
    if (SticksMode == 2)
        tt = 3;
    MoveaTrim(tt);
}

void ThrottleDownTrim()
{
    uint8_t tt = 5;
    if (SticksMode == 2)
        tt = 2;
    MoveaTrim(tt);
}

static uint8_t TrimOfButton(uint8_t i) // the trim (0-3, the page's Tr1-Tr4) a trim lever's button moves: as MoveaTrim (Trims.h)
{
    const uint8_t Elevator = SticksMode == 2 ? 2 : 1, Throttle = SticksMode == 2 ? 1 : 2;
    return i < 2 ? 0 : i < 4 ? Elevator : i < 6 ? Throttle : 3;
}

static void ImportTrims()
{
    if (SavedSticksMode != SticksMode)
    { // swap over trims (elevator -  Throttle)
        for (int ba = 1; ba <= BANKS_USED; ++ba) // (B211: every bank - it was "< 5": banks 5 and 6 of a six-bank model kept their elevator trim on the throttle)
        {
            uint8_t temp = Trims[ba][1];
            Trims[ba][1] = Trims[ba][2];
            Trims[ba][2] = temp;
        }
    }
}
