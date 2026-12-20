#define PACEMAKER 2                           // (SOLO RATE) 2 ms = 500 Hz. MINIMUM ms between sent packets of data. These brief pauses allow the receiver to poll its i2c Sensor hub, and TX to ShowComms();
#define PACEMAKER_BUDDY 4                     // (BUDDY RATE) 4 ms = 250 Hz. MINIMUM ms between sent packets of data. These brief pauses allow the receiver to poll its i2c Sensor hub, and TX to ShowComms();
#define CHANNELSUSED 16                       // 16 channels in use
#define COMPRESSEDWORDS 20                    // these are all bigger than needed
#define MAXMODELNUMBER 91                     //
#define DATARATE RF24_250KBPS   // RF24_250KBPS or RF24_1MBPS or RF24_2MBPS
#define FASTDATARATE RF24_2MBPS // (WAS RF24_1MBPS) 2 MBPS = RF24_2MBPS; 1 MBPS = RF24_1MBPS >> THIS IS FOR BUDDY ONLY <<
#define QUIETCHANNEL 5          // This was found to be the least busy channel in the 2.4GHz band in my house
#define STOPLISTENINGDELAY 100  // seems close to ideal <<<<< *********
#define SELECTTARGETDELAY 100
#define NORMAL 0              // Normal = transmit as usual                 (SEND DATA!)
#define CALIBRATELIMITS 1     // Calibrate limits                           (SEND NO DATA)
#define CENTRESTICKS 2        // Calibrate Centres                          (SEND NO DATA)
#define SCANWAVEBAND 3        // Scan waveband                              (SEND NO DATA)
#define SENDNOTHING 4         // Transmission off                           (SEND NO DATA)
#define PONGMODE 5            // Play Pong                                  (SEND NO DATA)
#define LISTENMODE 6          // Listen only - for wireless buddy boxing    (SEND NO DATA)
#define SAVE_RF_SETTINGS 7    // Save RF settings from RX                   (SEND DATA!)
#define RESTORE_RF_SETTINGS 8 // Restore RF settings to RX                  (SEND DATA!)
#define FRONTVIEW 0
#define BUDDYVIEW 22
#define REDLED 2 // COLOURED LEDS' PIN NUMBERS ...
#define GREENLED 3
#define BLUELED 4
#define BUDDYMSG 22
#define MASTERMSG 23
#define WHAHWHAHMSG 25
#define MMFOUND 28
#define NOTFOUND 75 // or 30 !! :-)
#define BUDDYMASTERON 99  // Buddy Master on sound
#define BUDDYPUPILON 100  // Buddy Pupil on sound
#define EXTRABUDDIES 101  // Extra Buddies found sound
#define NUDGE_MSG 103     // buddy is in nudge mode.
#define BUDDY_OFF 0   // Master has control
#define BUDDY_NUDGE 1 // Master can Nudge but buddy has mostly control.
#define BUDDY_ON 2    // Buddy has control
#define MINMICROS 500
#define MAXMICROS 2500
#define HALFMICROSRANGE (MAXMICROS - MINMICROS) / 2
