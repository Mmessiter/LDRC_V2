void DelayWithDog(uint32_t HowLong)
{ // Implements delay() while kicking the dog (very cruelly) and checking for power-off button and sending data to RX.
    CRUMB(CRUMB_DELAY);
    uint32_t ThisMoment = millis();
    if (InsideDelayWithDog)
        return; // Guard against possible recursivity which would be disastrous
    InsideDelayWithDog = true;
    while ((millis() - ThisMoment) < HowLong)
    {
        KickTheDog();
        CheckPowerOffButton();
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: a model set to ELRS is sent its sticks through every wait, heard or not (ElrsCrsf.h: nothing sent depends on what is heard)
        if (((ModelMatched && BoundFlag) || ElrsFlies()) && !ModelMemoryBusy)
#else
        if (ModelMatched && BoundFlag && !ModelMemoryBusy) // (B211: not from a memory that is being read into - 1Definitions.h, at ModelMemoryBusy)
#endif
        {
            GetNewChannelValues(); // these might have changed while we were waiting
            FixMotorChannel();     // ensure motor channel is off if that's needed
            SendData();            // send new data to RX
        }
    }
    InsideDelayWithDog = false;
}

void swap(uint8_t *a, uint8_t *b)
{ // Just swap over two bytes, a & b :-)
    uint8_t c;
    c = *a;
    *a = *b;
    *b = c;
}
