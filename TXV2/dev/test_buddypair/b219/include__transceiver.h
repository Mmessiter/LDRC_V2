FLASHMEM void ConfigureRadio()
{

    Radio1.setPALevel(RF24_PA_MAX, true);
    Radio1.setDataRate(DATARATE);
    Radio1.enableAckPayload();
    Radio1.openWritingPipe(DefaultPipe);
    Radio1.setRetries(RetryCount, RetryWait);
    Radio1.stopListening();
    delayMicroseconds(STOPLISTENINGDELAY);
    Radio1.enableDynamicPayloads();
    Radio1.setAddressWidth(5);
    Radio1.setCRCLength(RF24_CRC_16); //
    GapSum = 0;
}

FASTRUN uint8_t EncodeTheChangedChannels()
{
    const uint8_t Smallest_Change = 4;           // Very tiny changes in channel values are ignored. That's most likely only noise...
    const uint8_t MaximumChannelsPerPacket = 8;  // Not more that 8 channels will be sent in one packet
    uint8_t NumberOfChangedChannels = 0;         // Number of channels that have changed or timed out since last packet
    static uint32_t LastSendTime[CHANNELSUSED] = // Place to store the last moment when we sent each packet
        {
            0, 0, 0, 0,
            0, 0, 0, 0,
            0, 0, 0, 0,
            0, 0, 0, 0};
    const uint8_t Channel_Priority[CHANNELSUSED] = // At the current 200 Hz packet rate, the first 6 channels are repeated at >=20Hz even if unchanged.
        {                                          // first 6 channels (Ail/Ele/Col/Rud)+2 more, have the highest priority
         50, 50, 50, 50,
         50, 50, 150, 150,
         150, 150, 150, 150,
         150, 150, 150, 150};

    if (ParametersToBeSentPointer && !ParamPause) // If we are sending parameters, don't send any channels.
        return 0;

    uint32_t RightNow = millis();                           // Carpe diem
    DataTosend.ChannelBitMask ^= DataTosend.ChannelBitMask; // Clear the ChannelBitMask 16 BIT WORD (1 bit per channel)
    for (uint8_t i = 0; i < CHANNELSUSED; ++i)              // Check for changed channels and load them into the rawdatabuffer
    {
        if ((abs(SendBuffer[i] - PreviousBuffer[i]) >= Smallest_Change) || (RightNow - LastSendTime[i] >= Channel_Priority[i])) // Check if the channel has changed significantly (ClaudeFix-2-7-2026 subtraction form: wrap-safe at the 49.7-day millis() rollover)
        {
            RawDataBuffer[NumberOfChangedChannels] = SendBuffer[i];  // Load a changed channel into the rawdatabuffer.
            PreviousBuffer[i] = SendBuffer[i];                       // Save the current value as the previous value so that we can detect changes.
            LastSendTime[i] = RightNow;                              // Save the time we sent this channel
            DataTosend.ChannelBitMask |= (1 << i);                   // Set the current bit in the ChannelBitMask word.
            ++NumberOfChangedChannels;                               // Increment the number of channel changes (rawdatabuffer index pointer).
            if (NumberOfChangedChannels >= MaximumChannelsPerPacket) // If we have reached the maximum number of channels to send
                break;                                               // Stop checking for more changes
        }
    }
    return NumberOfChangedChannels; // Return the number of channels that have changed or timed out
}

FASTRUN void SendData()
{
    CRUMB(CRUMB_SENDDATA);
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY: a model set to ELRS flies on the module alone (ElrsCrsf.h); LDRC's radio says nothing for it
    if (ElrsLink())
        return;
#endif

    if ((millis() - LastPacketSentTime) < FHSS_data::PaceMaker)
        return;
    if (SendNoData || ReceiverUpdateQuiet || SafetyHold) // (B194: a Rotorflight model with its safety off is not connected - Motor_sign.h)
    { // Silent on purpose (the motor-switch rule, or V1B's receiver update - RxUpdate.h). The clock of the last packet
      // moves all the same: ManageTransmitter() stands aside whenever a packet is "due", and with this clock frozen it
      // stood aside for ever - no switches read, no power button, no clock, and nothing that could end the silence
      // (the bench, 30-9-2026: the transmitter alive but deaf, the receiver off).
        LastPacketSentTime = millis();
        PerfSilent(); // (a silence on purpose is no late packet)
        return;
    }
    PerfNoteSend(); // B15: the gap since the last packet, and what took the time (Perf.h)

    // Look(SendBuffer[0]);

    uint8_t NumberOfChangedChannels = 0;
    static uint8_t ByteCountToTransmit = 2;

    FixArmingChannel();

    Connected = false; // Assume failure until an ACK is received.
    FlushFifos();      // This flush avoids a lockup that happens when the FIFO gets full.
    LastPacketSentTime = millis();
    if (ParametersToBeSentPointer && !ParamPause)
    {
        NumberOfChangedChannels = GetExtraParameters();
        --ParametersToBeSentPointer;
        if (!ParametersToBeSentPointer)
            ParamPause = true; // Pause sending parameters until next time
    }
    else
    {
        NumberOfChangedChannels = EncodeTheChangedChannels(); // Returns the number of channels that have changed, as well as loading the raw data buffer with the changed channels.
    }
    if (NumberOfChangedChannels)
    {                                                                      // Any channels changed? Or parameters to send?
        ByteCountToTransmit = ((float)NumberOfChangedChannels * 1.5f) + 4; // 1.5 is the compression ratio. 2 is the number of extra bytes for flags - plus 1 word because int rounds downwards.
        uint8_t SizeOfUnCompressedData = (ByteCountToTransmit / 1.5);
        Compress(DataTosend.CompressedData, RawDataBuffer, SizeOfUnCompressedData); // Compress the raw data buffer into the compressed data buffer (reduces it to 75% of original size)
    }
    else
    {
        ByteCountToTransmit = 2;
        NewCompressNeeded = false; // No channels changed nor any params to send, so just send the flag
    }

    if (BuddyMasterOnWireless)
        SendSpecialPacket(); // Talk to the buddy pupil if we are a master also 200 x per second
    ++TotalPacketsAttempted;
    if (Radio1.write(&DataTosend, ByteCountToTransmit))
    {
        SuccessfulPacket();
    }
    else
    {
        FailedPacket();
    } // Send the data packet complete with ChannelBitMask and compressed data
#ifdef DB_PACKETDATA
    ShowPacketData(ByteCountToTransmit, NumberOfChangedChannels); // Just for debugging
#endif
}

FASTRUN void Compress(uint16_t *compressed_buf, uint16_t *uncompressed_buf, uint8_t uncompressed_size)
{
    if (!NewCompressNeeded)
        return;

    NewCompressNeeded = false;

    uint8_t p = 0;
    uint8_t compressed_size = (uncompressed_size * 3) / 4;

    for (uint8_t i = 0; i < compressed_size; i += 3)
    {
        uint16_t u0 = uncompressed_buf[p++];
        uint16_t u1 = uncompressed_buf[p++];
        uint16_t u2 = uncompressed_buf[p++];
        uint16_t u3 = uncompressed_buf[p++];

        compressed_buf[i] = (u0 << 4) | (u1 >> 8);
        compressed_buf[i + 1] = (u1 << 8) | (u2 >> 4);
        compressed_buf[i + 2] = (u2 << 12) | u3;
    }
}

void Decompress(uint16_t *uncompressed_buf, uint16_t *compressed_buf, uint8_t uncompressed_size)
{
    uint8_t p = 0;
    uint8_t compressed_size = (uncompressed_size * 3) / 4;

    for (uint8_t i = 0; i < compressed_size; i += 3)
    {
        uint16_t w0 = compressed_buf[i];
        uint16_t w1 = compressed_buf[i + 1];
        uint16_t w2 = compressed_buf[i + 2];

        uncompressed_buf[p++] = w0 >> 4;
        uncompressed_buf[p++] = ((w0 & 0x0F) << 8) | (w1 >> 8);
        uncompressed_buf[p++] = ((w1 & 0xFF) << 4) | (w2 >> 12);
        uncompressed_buf[p++] = w2 & 0x0FFF;
    }
}

void FlushFifos()
{
    Radio1.flush_tx(); // This avoids a lockup that happens when the FIFO gets full.
    Radio1.flush_rx();
    delayMicroseconds(STOPLISTENINGDELAY);
}

void TryToConnect() // first connect before binding
{
    CRUMB(CRUMB_CONNECT);
    static uint8_t ReconnectionIndex = 0;

    if (!DontChangePipeAddress)
        TryOtherPipe();
    ++ReconnectionIndex;
    if (ReconnectionIndex >= 3)
    {
        ReconnectionIndex = 0;
    }
    NextChannel = FHSS_data::Used_Recovery_Channels[ReconnectionIndex];
    HopToNextChannel();
}

FASTRUN void TryOtherPipe()
{
    if (BoundFlag == true)
    {
        BoundFlag = false;
        SetThePipe(DefaultPipe);
        UsingDefaultPipeAddress = true;
    }
    else
    {
        BoundFlag = true; //  ... but not modelmatched yet
        if (!BuddyPupilOnWireless)
        {
            SetThePipe(TeensyMACAddPipe);
            UsingDefaultPipeAddress = false;
        }
        else
        {
            SetThePipe(BuddyMACAddPipe);
        }
    }
}

void TryToReconnect() /* This function attempt to reconnect by very fast pings. And it has speeded up reconnection a lot.
                         It will attempt up to nine times and then revert to the main loop method in order that
                         other functions are also serviced. This ONLY AFTER BINDING */
{
    CRUMB(CRUMB_RECONNECT);
    uint8_t Iterations = 0;
    uint16_t Ping = 0;
    const uint8_t max_iterations = 6;
    uint8_t ReconnectionIndex = 0;
    // Look("Trying to reconnect...");
    if (!DontChangePipeAddress)
        TryOtherPipe();
    while (Iterations <= max_iterations)
    {
        ++ReconnectionIndex;
        if (ReconnectionIndex >= 3)
        {
            ReconnectionIndex = 0;
            KickTheDog();
        }
        NextChannel = FHSS_data::Used_Recovery_Channels[ReconnectionIndex];
        HopToNextChannel();
        ++Iterations;
        if (Radio1.write(&Ping, 2))
        {
            SuccessfulPacket();
            return;
        }
    }
}

void SetThePipe(uint64_t WhichPipe)
{
    Radio1.openWritingPipe(WhichPipe);
    delayMicroseconds(STOPLISTENINGDELAY);
    Radio1.stopListening();
    delayMicroseconds(STOPLISTENINGDELAY); // allow things to happen
                                           // DisplayPipe(WhichPipe);
}

FASTRUN void HopToNextChannel()
{
    static uint16_t hopcount = 0;
    Radio1.stopListening();                // Transmit only
    delayMicroseconds(STOPLISTENINGDELAY); // very very short delay!
    Radio1.setChannel(NextChannel);        // Hop !
    delayMicroseconds(STOPLISTENINGDELAY); // very very short delay!
    CurrentChannel = NextChannel;          // save it for later
    ++hopcount;
    LastHopTime = millis();

#ifdef DB_FHSS
    if (BoundFlag && Connected && ModelMatched)
    {
        float Freq = 2.4;
        static uint32_t hoptime = 0;
        static uint16_t HopsPerSec = 0;
        Look1("  Hops per second: ");
        Serial.print(HopsPerSec);

        if ((millis() - hoptime) >= 1000)
        {
            hoptime = millis();
            HopsPerSec = hopcount;
            hopcount = 0;
        }
        Look1("  Next frequency: ");
        Freq += float(NextChannel) / 1000;
        Serial.print(Freq, 3);
        Look1(" Ghz");
        Look1("  RX transceiver number: ");
        Look1(ThisRadio);
        Look1(" Packets per hop: ");
        Look(PacketNumber);
        PStartTime = millis();
        PacketNumber = 0;
    }
#endif
}
