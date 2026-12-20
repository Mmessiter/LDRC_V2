// ***************************************** 1Definitions.h ***************************************
// NOTE: This header contains *definitions* of globals (storage), not just declarations.          *
// Project must remain only main.cpp compiled plus many .h include files.                         *
// If additional .cpp files are added they must NOT include this header, only extern declarations *
// ************************************************************************************************
// Malcolm Messiter 2020 - 2026

#ifndef Definitions_H
#define Definitions_H

#include <Arduino.h>
#include <Watchdog_t4.h>
#include <PulsePosition.h>
#include <RF24.h>
#include <SD.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_INA219.h>
#include <DS1307RTC.h>
#include <InterpolationLib.h>
#include "ADC-master/ADC.h"

// *************************************************************************************
//                   TX VERSION NUMBER   (2020 - 2026 Malcolm Messiter)                *
//**************************************************************************************

#define BUILD_ID_STR __DATE__ " " __TIME__ // EG "Aug 03 2026 13:31:06"
#define TXVERSION_MAJOR 2                  // first three *must* match RX but _EXTRA can be different
#define TXVERSION_MINOR 5
#define TXVERSION_MINIMUS 6
#define TXVERSION_EXTRA "B221 21/12/26" // V1B (the 5-inch screen): B1 = the first build that can be updated through the screen

// *************************************************************************************
//          DEBUG OPTIONS (Uncomment any of these for that bit of debug info)          *
//**************************************************************************************

// #define DB_NEXTION        // Debug NEXTION
// #define DB_SD             // Debug SD card data
// #define DB_CHECKSUM       // Debug 32BIT file checksum info
// #define DB_FHSS           // Debug real time FHSS data
// #define DB_SENSORS        // Debug Sensors
// #define DB_BIND           // Debug Binding
// #define DB_MODEL_EXCHANGE // Debug MODEL EXCHANGE (by RF link)
// #define DB_Variometer     // Debug Variometer
// #define DB_PACKETDATA     // Debug Packet Data
// #define DB_Reconnect      // Debug reconnections
// #define DB_BUILD_AGE_GAP  // Debug build age gap checking (set FAKE_BUILD_AGE_GAP to a value greater than MAX_ACCEPTABLE_AGE_GAP to see the message box)

// ************************************************************************************
//                                       General                                      *
// ************************************************************************************

#define PACEMAKER 2                           // (SOLO RATE) 2 ms = 500 Hz. MINIMUM ms between sent packets of data. These brief pauses allow the receiver to poll its i2c Sensor hub, and TX to ShowComms();
#define PACEMAKER_BUDDY 4                     // (BUDDY RATE) 4 ms = 250 Hz. MINIMUM ms between sent packets of data. These brief pauses allow the receiver to poll its i2c Sensor hub, and TX to ShowComms();
#define PACKET_HISTORY_WINDOW 200             // For success rate calculation
#define TIMEFORTXMANAGMENT 1                  // 1 is plenty. takes only 1ms or so
#define MAXRESOLUTION 4095                    // 12 BIT ADC Resolution
#define CE_PIN 7                              // for SPI to nRF24L01
#define CSN_PIN 8                             // for SPI to nRF24L01
#define BINDINGTIME 2000                      // 2 seconds to bind ?
#define CHANNELSUSED 16                       // 16 channels in use
#define UNCOMPRESSEDWORDS 20                  // these are all bigger than needed
#define COMPRESSEDWORDS 20                    // these are all bigger than needed
#define SENDBUFFERSIZE 20                     // these are all bigger than needed
#define DEFAULTPIPEADDRESS 0xB7BE3E9423LL     // Pipe address for startup - any value but MUST match RX
#define MAXMIXES 32                           // 32 mixes
#define TICKSPERMINUTE 60000                  // millis() = 60000 per minute
#define PROPOCHANNELS 8                       // Only 4 have knobs / 2 sticks (= 4 hall sensors)
#define BANKSWITCH 4                          // Default BANK switch
#define AUTOSWITCH 1                          // Default AUTO switch
#define BANKS_USED 6                          // Flight modes (AKA Banks): B130 - six (banks 5 and 6 only when the model's 'Six banks' is on)
#define KEPT_BANKS_ON_CARD 4 // B211: the model's record holds the kept Rotorflight copies (PIDs, rates ... the governor's profile) for banks 1 to 4 only - RF_Kept.h, SDcard.h
#define BANKS_IN_FILE 4                       // B130: the banks the record's checked sequence holds (NEVER widen: the file's layout and the fingerprint); 5 and 6 are in the model's banks block
#define BANK_NAMES_N 38                       // B130: BankNames / BankSounds (32 of old + 'Flight mode 5' .. 'Profile 6')
#define LOWBATTERY 42                         // Default percent for warning (User definable)
#define DEFAULTTRIMREPEATSPEED 600            //
#define INACTIVITYTIMEOUT 10 * TICKSPERMINUTE // Default time after which to switch off
#define INACTIVITYMINIMUM 05 * TICKSPERMINUTE // Inactivity timeout minimum is 5 minutes
#define INACTIVITYMAXIMUM 60 * TICKSPERMINUTE // Inactivity timeout maximum is 60 minutes (it was 30: Malcolm set 60 on 29/09/26 and got 30)
#define DS1307_ADDRESS 0x68                   // I2C address for RTC
#define MAXLINES 60                           // text to load at once for help screens
#define MAXNEXTIONCOMMANDLENGTH 1024          // Max length of NEXTION "Intelligent" command string buffer
#define DEFAULT_EXPO 50                       // = ZERO EXPO (Range is 0 - 200. Below 50 is negative Expo)
#define CHARSMAX 250                          // Max length for char arrays  (was 120)
#define MAXTEXTIN 1024 * 4                    // 4K buffer for incoming text from Nextion
#define DEFAULTLEDBRIGHTNESS 20               // LED brightness
#define DEFAULTPOWEROFFWARNING 2              // Default time to warn before cutting power
#define MAXDUALRATE 200                       //
#define MAXBUFFERSIZE 1024 * 6                //
#define MAXMODELNUMBER 91                     //
#define CRLF "\r\n"                           //
// B208 (Malcolm, 11 Nov 2026: "let's put both timeouts to 3 seconds. A gap of over 3 seconds is very unlikely and remains a
// problem. Under three seconds and recovery is immediate."): BOTH = this one and the Version 2 receiver's hold
// (OUTPUT_FAILSAFE_MS, 3000 from its 0.9.922: the last positions go on to the flight controller as live ones, which
// sees nothing of the gap). They are kept EQUAL (dev/test_linktimeout): at 2000 here, with the motor switch on, the
// box "The motor switch is ON." went up - and nothing more was sent - while the model still flew and listened.
#define RED_LED_ON_TIME 3000                  // How many ms of no connection before RED led comes on
#define LOW_VOLTAGE_TIME 10000                // How many ms to endure low voltage before announcing it. (10 seconds)
#define SHOWCOMMSDELAY 100                    // ms pauses between updated info on NEXTION
#define WARMUPDELAY 300                       // fails at 200 so must be >200 ...
#define SCREENCHANGEWAIT 20                   // allow 20ms for screen to appear
#define BATTERY_CHECK_INTERVAL 1000           // 2 seconds between battery checks
#define POWERONOFFDELAY 1000                  // Delay after power OFF before transmit stops.
#define POWERONOFFDELAY2 4000                 // Delay after power ON before Off is possible....
#define POWERBUTTONSTEADYMS 50                // B212: the power button is "pressed" only after reading down for this long (a spark of static is not a press)
#define MSP_WAIT_TIME 2500                    // Time to allow for reading MSP data from RX and FC (B79: 2.5 s over the pipe - the fresh read after a bank change took up to a second to arrive and was ignored; the Loading message goes when the set is complete)

#define GOV_PROFILE_WAIT_TIME 2500 // Profiles GOV values reading time (B79: as MSP_WAIT_TIME)
#define GOV_GLOBAL_WAIT_TIME 4000  // Global GOV values reading time
#define GOV_CONFIG_PAYLOAD_SIZE 42 // bytes [0]-[41]; we use [18]-[41]

// **************************************************************************
//                            FHSS BITS                                     *
//***************************************************************************
#define DATARATE RF24_250KBPS   // RF24_250KBPS or RF24_1MBPS or RF24_2MBPS
#define FASTDATARATE RF24_2MBPS // (WAS RF24_1MBPS) 2 MBPS = RF24_2MBPS; 1 MBPS = RF24_1MBPS >> THIS IS FOR BUDDY ONLY <<
#define QUIETCHANNEL 5          // This was found to be the least busy channel in the 2.4GHz band in my house
#define STOPLISTENINGDELAY 100  // seems close to ideal <<<<< *********
#define SELECTTARGETDELAY 100

// **************************************************************************
//           Channel curves box position and dimentions                     *
//***************************************************************************

#define BOXLEFT 35
#define BOXTOP 35
#define BOXWIDTH 395
#define BOXHEIGHT 395
#define BOXBOTTOM BOXTOP + BOXHEIGHT
#define BOXRIGHT BOXLEFT + BOXWIDTH
// B117: the stick's marker on the curve page - its column's range and height; NO_MARKER = none on the glass
#define GRAPH_MARKER_FIRST (BOXLEFT + 2)
#define GRAPH_MARKER_LAST ((BOXRIGHT - BOXLEFT) - 1)
#define GRAPH_MARKER_TOP (BOXTOP + 3)
#define GRAPH_MARKER_BOTTOM ((BOXBOTTOM - 3) - BOXTOP)
#define NO_MARKER 52735
#define CURVE_SEGMENTS_MAX 64 // (a smoothed curve is 30 segments, an exponential one 26)

// **************************************************************************
//      GOVERNOR (RF)                    *
//***************************************************************************

#define GOV_ACK_PAYLOAD_SIZE 59
#define SEND_GOV_PROFILE_RF 6
#define SEND_GOV_CONFIG_RF 5
// Governor flags bitmap helpers (must match Nexus.h on RX side)
#define GOV_FLAG_FALLBACK_PRECOMP (1u << 2)
#define GOV_FLAG_VOLTAGE_COMP (1u << 3)
#define GOV_FLAG_PID_SPOOLUP (1u << 4)
#define GOV_FLAG_DYN_MIN_THROTTLE (1u << 6)

// **************************************************************************
//                            CURRENTMODE VALUES                            *
//***************************************************************************

#define NORMAL 0              // Normal = transmit as usual                 (SEND DATA!)
#define CALIBRATELIMITS 1     // Calibrate limits                           (SEND NO DATA)
#define CENTRESTICKS 2        // Calibrate Centres                          (SEND NO DATA)
#define SCANWAVEBAND 3        // Scan waveband                              (SEND NO DATA)
#define SENDNOTHING 4         // Transmission off                           (SEND NO DATA)
#define PONGMODE 5            // Play Pong                                  (SEND NO DATA)
#define LISTENMODE 6          // Listen only - for wireless buddy boxing    (SEND NO DATA)
#define SAVE_RF_SETTINGS 7    // Save RF settings from RX                   (SEND DATA!)
#define RESTORE_RF_SETTINGS 8 // Restore RF settings to RX                  (SEND DATA!)

// **************************************************************************
//                      Colours   (UPPER or Lower case :-)                  *
// **************************************************************************
#define BLACK 0
#define BLUE 31
#define BROWN 48192
#define GREEN 2016
#define YELLOW 65504
#define RED 63488
#define GRAY 33840
#define SKYBLUE 2047
#define PURPLE 39070
#define ORANGE 64512
#define WHITE 65535

#define Black 0
#define Blue 31
#define Brown 48192
#define Green 2016
#define Yellow 65504
#define Red 63488
#define Gray 33840
#define SkyBlue 2047
#define Purple 39070
#define Orange 64512
#define White 65535
// **************************************************************************
//                      Parameters to sent to RX IDs                        *
// **************************************************************************

// When servo frequencies, servo centre points, PID values, failsafe data, QNH settings,
// PID parameters (etc.) are sent to the RX, they are sent for only 5 ms in each 100 ms period.
// This is to allow the TX and RX to exchange control data too - during the remaining 95 ms.
// It therefore takes a few seconds to send all the parameters,
// but it is necessary to allow control data to be sent too.
// Parameter transmission timing and redundancy

#define PAUSE_BEFORE_PARAMETER_SEND 3000 // ms pause before sending parameters (to allow RX to prepare)
#define PARAMETER_SEND_REPEATS 3         // was 3 Each parameter is repeated this many times (in case of packet loss)
#define PARAMETER_SEND_FREQUENCY 100     // ms between parameter send slots (was 100)
#define PARAMETER_SEND_DURATION 5        // ms duration for parameter sending (remainder used for control)
#define PARAMETER_QUEUE_MAXIMUM 250      // Maximum queued parameters allowed at once

#define GOV_PROFILE_PAYLOAD_SIZE 18
uint8_t Saved_GOV_Profiles_Values[GOV_PROFILE_PAYLOAD_SIZE][BANKS_USED]; // (B130: six banks)

// **************************************************************************
// Parameter ID definitions.
// Used to identify different types of parameters being sent to/from RX
// **************************************************************************

#define FAILSAFE_SETTINGS 1
#define QNH_SETTING 2
#define GPS_MARK_LOCATION 3
#define PID_VALUES 4
#define KALMAN_VALUES 5
#define SERVO_FREQUENCIES 6
#define SERVO_PULSE_WIDTHS 7
#define GEAR_RATIO 8                          // Gear Ratio (Motor:Rotor) for RPM calculation
#define SEND_PID_VALUES 9                     // Command to request PID values from RX
#define GET_FIRST_6_PID_VALUES 10             // Command to update first 6 PID values to RX
#define GET_SECOND_11_PID_VALUES 11           // Command to update second 6 PID values to RX
#define SEND_RATES_VALUES 12                  // Command to request RATES values from RX
#define GET_FIRST_7_RATES_VALUES 13           // Command to update first 6 RATES values to RX
#define GET_SECOND_6_RATES_VALUES 14          // Command to update second 6 RATES values to RX
#define SEND_RATES_ADVANCED_VALUES 15         // Command to request RATES values from RX
#define GET_RATES_ADVANCED_VALUES_SECOND_8 16 // Command to update second 8 RATES values to RX
#define GET_RATES_ADVANCED_VALUES_FIRST_7 17  // Command to update first 7 RATES values to RX
#define SEND_PID_ADVANCED_VALUES 18           // Command to request PID values from RX
#define GET_FIRST_9_ADVANCED_PID_VALUES 19    // Command to update first 9 Advanced PID values to RX
#define GET_SECOND_9_ADVANCED_PID_VALUES 20   // Command to update second 9 Advanced PID values to RX
#define GET_THIRD_8_ADVANCED_PID_VALUES 21    // Command to update third 8 Advanced PID values to RX ... 26 total
// #define MSP_BANK_CHANGE 22                    // Command to send current bank number to RX (for MSP Bank change)
// #define MSP_RATES_CHANGE 23                   // Command to send current rates number to RX (for MSP Rates change)
//  #define MSP_BANK_CHANGE_CONFIRMATION 24       // NOT USED NOW. Confirmation from RX that bank change was successful (for MSP Bank change confirmation) NOT YET USED
#define MSP_INHIBIT_TELEMETRY 25  // Inhibit telemetry for a short time to allow MSP data to be sent without interference from telemetry data (for MSP data transmission)
#define MSP_ENABLE_TELEMETRY 26   // ENABLE telemetry after MSP data has been sent (for MSP data transmission)
#define SEND_GOV_VALUES 27        // Command to request RFGOVERNOR values from RX
#define SEND_GOV_CONFIG_VALUES 28 // Command to request RFGOVERNOR CONFIG values from RX

#define SEND_GOV_WRITE_PROFILE1 29
#define SEND_GOV_WRITE_PROFILE2 30
#define SEND_GOV_WRITE_CONFIG1 31
#define SEND_GOV_WRITE_CONFIG2 32
#define SEND_GOV_WRITE_CONFIG3 33
#define RTC_TIME_SETTING 34 // TX's battery-backed RTC -> RX, so flights get dated with no phone (RXV2; V1 RXs ignore it)
#define RX_UPDATE_ORDER 35  // V1B: "install release maj.min.minimus" - the screen's Check for update, for the receiver (RXV2 0.9.864+; others ignore it)
#define BLUETOOTH_WANTED 36 // B44: "open your Bluetooth for my screen" while the Rotorflight menu is open: 321, 1 or 0 (RXV2 0.9.875+; others ignore it)
// Ack item 37 from RXV2: phone-true LOCAL time, so we can correct our own
// drifty DS1307 whenever any model has met a phone. Captured in the radio
// path, APPLIED in the slow loop (I2C writes must never run there).
uint32_t PhoneEpochLocal = 0;   // 0 = nothing pending
uint32_t PhoneEpochAtMs = 0;    // millis() at capture, for staleness correction
// Ack item 38 from RXV2: "pardon the next N ms" — the receiver is about to
// write a finished flight to flash (an erase stalls it ~100 ms, always on the
// ground). Gaps inside the window are excluded from ALL statistics and logged
// as excused, so the averages describe the LINK, not the housekeeping.
uint32_t GapPardonUntilMs = 0;
bool GapStartedDisarmed = false; // Rotorflight arming in use and DISARMED when the current gap began = a ground gap
bool GapStartedUnlinked = false; // B157: no link up (the LED not green) when the current gap began = not a gap in the link at all

#define PARAMETERS_MAX_ID 36 // Max types of parameters packet to send  ... might increase.

// **************************************************************************
//                               Mixes                                      *
// **************************************************************************

#define M_MIX_OUTPUTS 0 // Offsets for Mixes array ( up to 17)
#define M_Bank 1
#define M_MasterChannel 2
#define M_SlaveChannel 3
#define M_Reversed 4
#define M_Percent 5
#define M_MIX_INPUTS 6
#define M_R2 7
#define M_ONEDIRECTION 8
#define M_OFFSET 9

// **************************************************************************
//                               Screens                                    *
// **************************************************************************

#define FRONTVIEW 0
#define STICKSVIEW 1
#define GRAPHVIEW 2
#define MIXESVIEW 3
#define SCANVIEW 4
#define MODELSVIEW 5
#define CALIBRATEVIEW 6
#define TXSETUPVIEW 7
#define SUBTRIMVIEW 8
#define DATAVIEW 9
#define TRIM_VIEW 10
#define MACROS_VIEW 11
#define SWITCHES_VIEW 12
#define ONE_SWITCH_VIEW 13
#define HELP_VIEW 14
#define OPTIONS_VIEW 15
#define INPUTS_VIEW 16
#define FAILSAFE_VIEW 17
#define COLOURS_VIEW 18
#define AUDIOVIEW 19
#define FILESVIEW 20
#define REVERSEVIEW 21
#define BUDDYVIEW 22
#define LOGVIEW 23
#define TRIMDEFVIEW 24
#define OPTIONVIEW2 25
#define OPTIONVIEW3 26
#define BUDDYCHVIEW 27
#define RXSETUPVIEW1 28
#define DUALRATESVIEW 29
#define GPSVIEW 30
#define RXSETUPVIEW 31
#define BANKSNAMESVIEW 32
#define SLOWSERVOVIEW 33
#define RENAMEMODELVIEW 34
#define FILEEXCHANGEVIEW 35
#define TXMODULEVIEW 36
#define PONGVIEW 37
#define IDCHECKVIEW 38
#define BLANKVIEW 39
#define TYPEVIEW 40
#define SERVOTYPESVIEW 41
#define LOGFILESLISTVIEW 42
#define GAPSVIEW 43
#define SPLASHVIEW 44
#define PIDVIEW 45
#define RATESVIEW_RF 46
#define ROTORFLIGHTVIEW 47
#define RATESADVANCEDVIEW 48
#define PIDADVANCEDVIEW 49
#define PICKBANKVIEW1 50
#define PICKBANKVIEW2 51
#define CHOOSEIMAGEVIEW 52
#define RFBACKUP_RESTOREVIEW 53
#define RFGOVERNORVIEW_PROFILE 54
#define RFGOVERNORVIEW_GLOBAL 55
#define RESCUEVIEW 58            // B50: Rotorflight rescue, page 1 (RF_Rescue.h)
#define RESCUE2VIEW 59           // B50: ... page 2, height hold
#define SERVOVIEW 60             // B55: Rotorflight servos (RF_Servos.h)
#define RFSETUPVIEW 61           // B56: the Rotorflight settings page (RF_RotorFlight.h)
#define TRAVELVIEW 62            // B57: travel extents (RF_Travel.h)
#define TRAVEL2VIEW 63           // B57: ... the tail and the swashplate
#define FILTERVIEW 64            // B58: the gyro filters (RF_Filters.h)
#define FILTER2VIEW 65           // B61: ... the expert-mode items
#define TRAVEL3VIEW 66           // B66: the mixer's third page, the tail rotor (RF_Travel.h)
#define ADJUSTVIEW 67            // B72: the in-flight adjustments (RF_Adjust.h)
#define ADJPICKVIEW 68           // B75: its picker of settings
#define SWITCHVIEW 69            // B77: the switches (RF_Switches.h)
#define SWITCHPICKVIEW 70        // B77: its picker of actions
#define COPYBANKVIEW 71          // B78: copy a bank (RF_CopyBank.h)
#define BATTERYVIEW 72           // B88: the battery (RF_FcSetup.h)
#define BLACKBOXVIEW 73          // B88: the black box
#define BATSENSORSVIEW 75        // B90: the FC pads' sensors (RF_FcSetup.h, from the battery page)
#define TRAVEL4VIEW 76           // B98: the mixer's fourth page, the bench measure (RF_Travel.h)
#define BASICSVIEW 77            // B99: the model basics (RF_Basics.h): swashplate type, rotor direction, tail type, ESC signal and brand, poles
#define BASICS2VIEW 78           // B99: ... the gear ratios
#define PORTSVIEW 79             // B100: ... the ports (RF_Basics.h)
#define ESCCALVIEW 80            // B100: ... the ESC throttle calibration (RF_EscCal.h)
#define EASYVIEW 81              // B104: Easy tuning, the phone app's sliders (RF_Easy.h)
#define RATESTYPEVIEW 82         // B106: the Rates page's picker of rates types (RF_Rates.h)
#define RATESCURVEVIEW 83        // B107: the Rates page's curves (RF_Rates.h)
#define BEEPERVIEW 84            // B195: Beeper & name (RF_Beeper.h), 16 MB screens only
#define TOOLSVIEW 85             // B196: Guide & checks (RF_Tools.h), 16 MB screens only - the five tools' page
#define CHECKVIEW 86             // B196: Check my setup (RF_Check.h)
#define DIRVIEW 87               // B196: Direction check (RF_Direction.h)
#define CHANGESVIEW 88           // B196: What changed? (RF_Changes.h)
#define GUIDEVIEW 89             // B196: New helicopter guide (RF_Guide.h)
#define LEVELVIEW 74             // B88: calibrate the level (B90: it was CALIBRATEVIEW, the stick calibration's number 6 - redefined, so both were 74)
#define MODELIDVIEW 56

// **************************************************************************
//                          Switches' GPIOs                                 *
// **************************************************************************

#define SWITCH0 32 // EDGE SWITCHES' PIN NUMBERS ...
#define SWITCH1 31
#define SWITCH2 30
#define SWITCH3 29
#define SWITCH4 28
#define SWITCH5 27
#define SWITCH6 26
#define SWITCH7 25

// **************************************************************************
//                           TRIMS' GPIOs                                   *
// **************************************************************************

#define TRIM1A 34 // Digital trims pins
#define TRIM1B 35
#define TRIM2A 36
#define TRIM2B 37
#define TRIM3A 38
#define TRIM3B 39
#define TRIM4A 40
#define TRIM4B 41

// **************************************************************************
//                LED and Power off GPIOs                                   *
// **************************************************************************

#define REDLED 2 // COLOURED LEDS' PIN NUMBERS ...
#define GREENLED 3
#define BLUELED 4
#define POWER_OFF_PIN 5
#define BUTTON_SENSE_PIN 33

// **************************************************************************
//                                Sounds                                    *
//***************************************************************************

#define CLICKZERO 0
#define CLICKONE 1
#define ONEMINUTE 2
#define TWOMINUTES 3
#define THREEMINUTES 4
#define FOURMINUTES 5
#define FIVEMINUTES 6
#define SIXMINUTES 7
#define SEVENMINUTES 8
#define EIGHTMINUTES 9
#define NINEMINUTES 10
#define TENMINUTES 11
#define BANKONE 12
#define BANKTWO 13
#define BANKTHREE 14
#define BANKFOUR 15
#define BANKFIVE 105 // B130: the screen's clips 105-108 ("Bank five", "Bank six", "Flight mode five", "Flight mode six")
#define BANKSIX 106
#define BFM5 107
#define BFM6 108
#define BEEPMIDDLE 16
#define BEEPCOMPLETE 17
#define THEFANFARE 18
#define BATTERYISLOW 19
#define CONNECTEDMSG 20
#define DISCONNECTEDMSG 21
#define BUDDYMSG 22
#define MASTERMSG 23
#define WEAKMSG 23
#define WHAHWHAHMSG 25
#define BINDSUCCEEDED 26
#define BINDNEEDED 27
#define MMFOUND 28
#define MMMATCHED 29
#define MMNOTFOUND 30 // Model not found or 75!!
#define MOTORON 31
#define MOTOROFF 32
#define STORAGECHARGE 33
#define RATE1 34
#define RATE2 35
#define RATE3 36
#define PLSTURNOFF 37
#define AEROBATICS 38
#define AUTO 39
#define CRUISE 40
#define FLAPS 41
#define HOVER 42
#define IDLE1 43
#define IDLE2 44
#define LANDING 45
#define LAUNCH 46
#define NORMALB 47
#define SPEED 48
#define TAKEOFF 49
#define THERMAL 50
#define THRHOLD 51
#define THREEDEE 52
#define BFM1 53
#define BFM2 54
#define BFM3 55
#define BFM4 56
#define AIRBRAKES 57
#define STUNT1 58
#define STUNT2 59
#define WHEELSDOWN 60
#define WHEELSUP 61
#define TEN 62
#define NINE 63
#define EIGHT 64
#define SEVEN 65
#define SIX 66
#define FIVE 67
#define FOUR 68
#define THREE 69
#define TWO 70
#define ONE 71
#define MMSAVED 72
#define SAFEON 73
#define SAFEOFF 74
#define NOTFOUND 75 // or 30 !! :-)
#define WINDOWS1 76
#define WINDOWS2 77

#define GOINGUP1 78 // variometer sounds up...
#define GOINGUP2 79
#define GOINGUP3 80
#define GOINGUP4 81
#define GOINGUP5 82
#define GOINGUP6 83
#define GOINGUP7 84
#define GOINGUP8 85
#define GOINGUP9 86
#define GOINGUP10 87

#define GOINGDOWN1 88 // variometer sounds down...
#define GOINGDOWN2 89
#define GOINGDOWN3 90
#define GOINGDOWN4 91
#define GOINGDOWN5 92
#define GOINGDOWN6 93
#define GOINGDOWN7 94
#define GOINGDOWN8 95
#define GOINGDOWN9 96
#define GOINGDOWN10 97

#define BINDINGENABLED 98 // binding enabled sound
#define BUDDYMASTERON 99  // Buddy Master on sound
#define BUDDYPUPILON 100  // Buddy Pupil on sound
#define EXTRABUDDIES 101  // Extra Buddies found sound
#define TXNOTBOUND 102    //  TX not bound sound // not yet used
#define NUDGE_MSG 103     // buddy is in nudge mode.

// **************************************************************************
//               Three BUDDY states now possible                            *
//***************************************************************************

#define BUDDY_OFF 0   // Master has control
#define BUDDY_NUDGE 1 // Master can Nudge but buddy has mostly control.
#define BUDDY_ON 2    // Buddy has control

#define MASTER_HAS_CONTROL 0 // possible values for CurrentBuddyState
#define SLAVE_HAS_CONTROL 1
#define MASTER_CAN_NUDGE 2

// **************************************************************************
//               SDCARD MODEL MEMORY CONSTANTS                              *
//***************************************************************************

#define TXSIZE 512            // SD space reserved for transmitter (WAS  250)
#define MODELSIZE 1024 * 3    // SD space reserved for each model (2k)
#define MAXFILELEN (1024 * 4) // MAX SIZE FOR HELP AND LOG FILES (B130: a .MOD with six banks and curves is 3551 bytes: 3k was not enough)
#define MAXBACKUPFILES 95

// **************************************************************************
//                            SERVO RANGE PARAMETERS                        *
//***************************************************************************

#define MINMICROS 500
#define MAXMICROS 2500
#define HALFMICROSRANGE (MAXMICROS - MINMICROS) / 2
#define MIDMICROS MINMICROS + HALFMICROSRANGE

// **************************************************************************
//                           nRF24L01 lines on off                          *
// **************************************************************************

#define CSN_ON LOW
#define CSN_OFF HIGH
#define CE_ON HIGH
#define CE_OFF LOW

// **************************************************************************
//                            Error Codes                                *
// **************************************************************************

#define NOERROR 0
#define MODELSFILENOTFOUND 1
#define CHECKSUMERROR 2
#define MOTORISON 3

// **************************************************************************
//                            Interpolations                                *
// **************************************************************************

#define STRAIGHTLINES 0
#define SMOOTHEDCURVES 1
#define EXPONENTIALCURVES 2

// ********************* Offsets within macros' buffer ***********************

#define MACROTRIGGERCHANNEL 0 // 1 - 16. 0 means dissabled.
#define MACROSTARTTIME 1      // In ** >> 10ths << ** of a second since trigger. ( = millis() * 100 ) up to 25.4 seconds
#define MACRODURATION 2       // In ** >> 10ths << ** of a second since start    ( = millis() * 100 ) up to 25.4 seconds
#define MACROMOVECHANNEL 3    // Which channel to move.
#define MACROMOVETOPOSITION 4 // Where to put said channel for said duration. (0 - 180)
#define MACRORUNNINGNOW 5     // Running flag (BIT 0 running/not running,  BIT 1 = Timer active / inactive)

// **************************************************************************
//                              Macros                                      *
// **************************************************************************

#define MAXMACROS 8     // 8 macros enough for now?
#define BYTESPERMACRO 6 // 6 bytes each

// **************************************************************************
//                          NEXTION SERIAL CONNECTION                       *
//***************************************************************************

#define NEXTION Serial1 // NEXTION is connected to Serial1

// **************************************************************************
//                            WATCHDOG                            *
//***************************************************************************

#define WATCHDOGTIMEOUT 2500 // 2.5 Seconds before reboot (32ms -> 500 seconds)
#define KICKRATE 1000        // Kick interval (must be between WATCHDOGMAXRATE and WATCHDOGTIMEOUT)
#define WATCHDOGMAXRATE 250  // 250 ms secs between kicks is max rate allowed

//***************************************************************************
//                                     PONG                                 *
//***************************************************************************

#define PONGX1 20                                    // BOX dimentions
#define PONGX2 790                                   // BOX dimentions
#define PONGY1 60                                    // BOX dimentions (was 50)
#define PONGY2 410                                   // BOX dimentions
#define PONGGOALSIZE 180                             // Size of goal
#define PONGBALLSIZE 7                               // Size of ball
#define PONGSPEED 10                                 // Frame rate
#define PONGBALLSPEED 5                              // Ball movement per frame
#define PONGCLEAR (PONGBALLSPEED + PONGBALLSIZE) + 4 // ball clearance from box when bouncing
#define GOALTOP (PONGY1 + ((PONGY2 - PONGY1) / 2)) - (PONGGOALSIZE / 2)
#define GOALBOT (PONGY1 + ((PONGY2 - PONGY1) / 2)) + (PONGGOALSIZE / 2)
#define STARTX PONGX1 + ((PONGX2 - PONGX1) / 2) // start position of ball
#define STARTY PONGY1 + ((PONGY2 - PONGY1) / 2) + 90
#define PADDLEHEIGHT 60
#define PADDLEGAP 40
#define LEFTPADDLEX PONGX1 + PADDLEGAP
#define RIGHTPADDLEX PONGX2 - PADDLEGAP
#define EXTRAPONG 38

// **************************************************************************
//                           Screenposition                                 *
//***************************************************************************

#define SCREEN_X "tch2"
#define SCREEN_Y "tch1"

// **************************************************************************
//                               MIXES                                      *
//***************************************************************************

#define MIXINPUT 0
#define MIXOUTPUT 1
#define BANK 2
#define MASTERCHANNEL 3
#define SLAVECHANNEL 4
#define ONEDIRECTION 5
#define REVERSED 6
#define OFFSET 7
#define PERCENT 8

// **************************************************************************
//                            Function Prototypes                           *
//***************************************************************************

ADC *adc = new ADC();

void KickTheDog();
void SendCommand(char *tbox);
void ReadTheSwitchesAndTrims();
void ShowComms();
void SendCharArray(char *ch0, char *ch1, char *ch2, char *ch3, char *ch4, char *ch5, char *ch6, char *ch7, char *ch8, char *ch9, char *ch10, char *ch11, char *ch12);
char *Str(char *s, int n, int comma);
void GetNewChannelValues();
void GreenLedOn();
void StoreNewCommsGap();
FASTRUN void ParseAckPayload();
void FailedPacket();
void StartInactvityTimeout();
void TellScreen(bool evenIfUnchanged); // FlightGuard.h: the status word to the screen (B175: the band scan calls it from transceiver.h)
// V1B (FlightGuard.h): why the transmitter went off, written to the EEPROM on the way out and said at the next start
enum
{
    OFF_NONE = 0,
    OFF_BUTTON = 1,           // the power button, not connected
    OFF_BUTTON_CONNECTED = 2, // the power button, held through the countdown while connected
    OFF_IDLE = 3,             // the inactivity power-off
    OFF_RESTORE_RESTART = 4,  // a restart after the pilot's files were put back through the link
    OFF_FIRMWARE_SWAP = 5,    // a restart into new (or previous) firmware
};
void NoteWhyOff(uint8_t why);
extern uint8_t LastOffReason; // FlightGuard.h (B194: a start nobody chose never holds the link)
extern bool FlightRestart;     // FlightGuard.h (11 Nov 2026): this start is a restart IN FLIGHT - until the model is connected again
void FlightRestartCheck();     // setup(), once the clock has been checked
void FlightRestartArm();       // setup(), last, before the first packet
void FlightStampTick();        // the once-a-second round
// V1B B14: the breadcrumb - where the code is, kept on the clock's coin cell (see FlightGuard.h, part 4).
enum Crumb : uint8_t
{
    CRUMB_NONE = 0,
    CRUMB_LOOP = 1,        // the main loop, nothing special
    CRUMB_LINK = 2,        // the screen's file link (LinkMode)
    CRUMB_QUESTION = 3,    // a question waits on screen (GetYesOrNo)
    CRUMB_DELAY = 4,       // DelayWithDog
    CRUMB_LOG = 5,         // writing the log (SD)
    CRUMB_SAVE = 6,        // saving the models file (SD)
    CRUMB_CONNECT = 7,     // TryToConnect
    CRUMB_RECONNECT = 8,   // TryToReconnect
    CRUMB_EXCHANGE = 9,    // model exchange (ModelExchange.h)
    CRUMB_FWSWAP = 10,     // FwSwapAndRestart
    CRUMB_LOAD = 11,       // loading the models file (SD)
    CRUMB_SOUND = 12,      // PlaySound
    CRUMB_GETVALUE = 13,   // waiting for a value from the screen
    CRUMB_MOTORWAIT = 14,  // "The motor switch is ON. Switch it off, then press OK." (main.cpp)
    CRUMB_PARAMS = 15,     // sending parameters to the receiver
    CRUMB_RTC = 16,        // reading the clock (I2C)
    CRUMB_SDCARD = 17,     // CheckSDCard
    CRUMB_GAP = 18,        // ProcessRecentCommsGap
    CRUMB_COMMAND = 19,    // SendCommand to the screen
    CRUMB_BUTTON = 20,     // ButtonWasPressed (a command from the screen)
    CRUMB_HOUSEKEEPING = 21, // the once-a-second chores
    CRUMB_SENDDATA = 22,   // SendData
    CRUMB_RXUPDATE = 23,   // RxUpdateTick / OrderReceiverUpdate
    // B15: the jobs that run while flying, each timed (Malcolm, 1-10-2026: "measure and keep track of those delays
    // which might actually affect flying, and move them one at a time, starting with the most important ones")
    CRUMB_SERVOPOS = 24,   // ShowServoPos: the channel bars, up to 40 times a second
    CRUMB_SHOWCOMMS = 25,  // ShowComms: the front page / data page / GPS page, once a second
    CRUMB_BATTERY = 26,    // CheckBatteryStates
    CRUMB_TIME = 27,       // ReadTime: the clock on the page
    CRUMB_TRIMVIEW = 28,   // UpdateTrimView
    CRUMB_MOTORTIMER = 29, // ShowMotorTimer
    CRUMB_FRAMERATE = 30,  // GetFrameRate
    CRUMB_SCREENTIME = 31, // CheckScreenTime
    CRUMB_TELLSCREEN = 32, // TellScreen + TellScreenRx (V1B status lines)
    CRUMB_SWITCHES = 33,   // ReadTheSwitchesAndTrims
    CRUMB_HWTRIMS = 34,    // CheckHardwareTrims
    CRUMB_BANK = 35,       // GetBank
    CRUMB_VARIO = 36,      // DoTheVariometer
    CRUMB_CHANNELS = 37,   // GetNewChannelValues: sticks, mixes, rates
    CRUMB_POWERBUTTON = 38,// CheckPowerOffButton
    CRUMB_MAXCURRENT = 39, // CheckMaxCurrent
    CRUMB_GETTEXT = 40,    // GetTextIn: reading what the screen sent
    CRUMB_RETURNCODE = 41, // GetReturnCode: draining the screen's replies after a command
    CRUMB_LAST = 41
};
// THE BREADCRUMB lives in RAM (CrumbNow); KickTheDog copies it to the clock's coin cell at most every 50 ms (a loop
// that hangs while kicking the dog - the kind that leaves the power button dead - copies its own crumb within 50 ms;
// one that stops kicking is bitten by the watchdog, and the reset cause says so).
volatile uint8_t CrumbNow = CRUMB_NONE;
// THE TIMING (B15): every guarded job is timed with the cycle counter, its own time apart from the jobs inside it,
// while a model is connected (that is: as in flight). PerfConnected is set by SendData.
struct PerfStat
{
    uint32_t count, maxOwn, maxAll; // cycles
    uint64_t totalOwn;
};
PerfStat PerfStats[CRUMB_LAST + 1];
bool PerfConnected = false;
uint8_t PerfDepth = 0;
uint32_t PerfStart[10], PerfChild[10];
uint8_t PerfCrumbAt[10];
uint32_t PerfWorstOwn = 0;        // since the last packet: the job that took longest by itself ...
uint8_t PerfWorstCrumb = 0, PerfWorstParent = 0;
struct CrumbGuard
{
    uint8_t was;
    bool pushed;
    CrumbGuard(uint8_t c)
    {
        was = CrumbNow;
        CrumbNow = c;
        pushed = PerfDepth < 10;
        if (pushed)
        {
            PerfCrumbAt[PerfDepth] = c;
            PerfChild[PerfDepth] = 0;
            PerfStart[PerfDepth] = ARM_DWT_CYCCNT;
            ++PerfDepth;
        }
    }
    ~CrumbGuard()
    {
        CrumbNow = was;
        if (!pushed)
            return;
        --PerfDepth;
        const uint32_t all = ARM_DWT_CYCCNT - PerfStart[PerfDepth];
        const uint32_t own = all - PerfChild[PerfDepth];
        if (PerfDepth)
            PerfChild[PerfDepth - 1] += all;
        if (!PerfConnected)
            return;
        PerfStat &st = PerfStats[PerfCrumbAt[PerfDepth]];
        ++st.count;
        st.totalOwn += own;
        if (own > st.maxOwn)
            st.maxOwn = own;
        if (all > st.maxAll)
            st.maxAll = all;
        if (own > PerfWorstOwn)
        {
            PerfWorstOwn = own;
            PerfWorstCrumb = PerfCrumbAt[PerfDepth];
            PerfWorstParent = PerfDepth ? PerfCrumbAt[PerfDepth - 1] : 0;
        }
    }
};
#define CRUMB_PASTE2(a, b) a##b
#define CRUMB_PASTE(a, b) CRUMB_PASTE2(a, b)
#define CRUMB(c) CrumbGuard CRUMB_PASTE(crumbGuard_, __LINE__)(c)
uint8_t LastCrumb = CRUMB_NONE;   // from the previous run, read at start-up
uint32_t LastCrumbUpMs = 0;
uint32_t LastCrumbView = 0;
uint32_t CrumbViewNow = 0;
// B20: the coin cell is written only when one crumb has lasted two seconds - what a hang looks like - and once for
// that crumb. B15-B19 wrote it every 50 ms, and a write to the clock's battery-backed registers holds the Teensy up
// long enough for its serial port to drop bytes: a third of the screen's file-link frames were lost and had to be
// sent again (2-10-2026: the firmware of an update took two minutes to send instead of seven seconds).
uint32_t SnvsWriteCycles = 0;   // what one breadcrumb (three registers) costs, measured at start-up (FlightGuard.h)
inline void CrumbKick() // from KickTheDog
{
    static uint8_t seen = 0xFF, copied = 0xFF;
    static uint32_t since = 0;
    const uint32_t now = millis();
    const uint8_t c = CrumbNow;
    if (c != seen)
    {
        seen = c;
        since = now;
        return;
    }
    if (c == copied || (now - since) < 2000)
        return;
    copied = c;
    SNVS_LPGPR0 = c;
    SNVS_LPGPR1 = now;          // when (two seconds into it)
    SNVS_LPGPR2 = CrumbViewNow; // the page showing
}
inline void CrumbClear() // a clean power-off: nothing hung
{
    SNVS_LPGPR0 = CRUMB_NONE;
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (TEST 31 and 32, 1 Dec 2026): "the module's power is on" (ElrsCrsf.h: the note a restart reads - two words of memory the start does not clear) ends with a clean power-off: memory can keep its charge for seconds
    void ElrsPowerNoteClear(); // (ElrsCrsf.h, which stands behind this file)
    ElrsPowerNoteClear();
#endif
}
inline void CrumbView(uint32_t view) { CrumbViewNow = view; } // once a second
void PerfNoteSend();        // Perf.h: a packet is about to go
void PerfSilent();          // Perf.h: silent on purpose - the next gap is not a late packet
void PerfWriteReport(bool keepCopy); // Perf.h: /PERF.TXT, when the file link opens and at power-off (then a dated copy in /PERF too)
const char *PerfHelloText();
void ShowServoPos();
void ZeroDataScreen();
void ZeroGapStats();                          // B155: the comms gaps alone (main.cpp)
void RedLedOn();
int InStrng(char *text1, char *text2);
void ReadCheckSum32();
void ResetTransmitterSettings();
void TryToReconnect();
void FlushFifos();
FLASHMEM void SetDS1307ToCompilerTime();
void ClockMessageTick();                     // B63: main.cpp
void CentreNoteTick();                       // B126: main.cpp - a Rotorflight model's cyclic and tail outputs at stick centre, bank by bank, once on the front page
void CentreNote(char *out, size_t n);        // B126: main.cpp - the note itself ("" when all is well)
void DoTrimsAndSubtrims();                   // (main.cpp, after CentreNote: B126 calls them)
void RerouteOutputs();
bool CentreNotePending = false;              // B126: set at power-up and when a model is chosen
bool SixBanks = false;                       // B130: this model uses banks 5 and 6 (Model options); the 'Bank 4 & Motor' switch's middle and near positions then pick 4, 5 or 6 by the 'Banks 1 2 3' switch
uint8_t BanksCount();                        // B130: Switches.h - 6 when SixBanks, else 4
uint8_t BankOf123();                         // B130: Switches.h - the 'Banks 1 2 3' switch's bank (1 when none)
void BanksCopy(uint8_t from, uint8_t to);    // B130: SDcard.h - one bank's trims, speeds, expo, curve types and curves into another
void SixBanksSet(bool on);                   // B130: SDcard.h - Model options: on, banks 5 and 6 from their file if it is there, else copies of bank 4
bool BanksFileRead(uint8_t slot, uint8_t *blk, int n);        // B130: SDFiles.h - /banks56/<slot>.b56
bool BanksFileWrite(uint8_t slot, const uint8_t *blk, int n);
int GetOtherValue(char *nbox);
void CheckInvisiblePoint();
void GotoFrontView();
void CheckDualRatesValues();
void UpdateLED();
void CheckMotorOff();
bool GetButtonPress();
void CheckPowerOffButton();
bool PowerButtonSteadilyDown();
void LoadFileSelector();
void LoadModelSelector();
void PlaySound(uint16_t TheSound);
uint8_t CheckPipeNibbles(uint8_t b);
void InitRadio(uint64_t Pipe);
void SetThePipe(uint64_t WhichPipe);
void DoScanInit();
void DoScanEnd();
void HopToNextChannel();
void ScanAllChannels(bool cls);
void SendData();
void DrawFhssBox();
void SendText(char *tbox, char *NewWord); // needed a prototype or two here!
void RestoreBrightness();
void ButtonWasPressed();
void CalibrateEdgeSwitches();
void DisplayCurve();
uint8_t CurveSegments(int16_t *x1, int16_t *y1, int16_t *x2, int16_t *y2); // B117
void GraphMarkerMove(uint16_t From, uint16_t To);                           // B117
void DrawLine(int x1, int y1, int x2, int y2, int c);
void DrawBox(int x1, int y1, int x2, int y2, int c);
void FillBox(int x1, int y1, int w, int h, int c);
void LogConnection();
void LogDisConnection();
void CloseLogFile();
void CloseLogWriteFile(); // B56
void MakeLogWriteName();   // B56
void MakeDatedLogName(char *Dest); // B56
void LogLongestGap();
void Force_ReDisplay();
FASTRUN void Compress(uint16_t *compressed_buf, uint16_t *uncompressed_buf, uint8_t uncompressed_size);
FASTRUN void Decompress(uint16_t *uncompressed_buf, uint16_t *compressed_buf, uint8_t uncompressed_size);
FASTRUN void BufferTeensyMACAddPipe();
void ExecuteMacro();
void LogTimer(uint32_t Mins);
FASTRUN void LogText(char *TheText, uint16_t len, bool TimeStamp);
FLASHMEM void LogScreenLine(const char *t);                           // B198: LogFiles.h - a line from the screen for this log ("LDRCLOG ...")
FLASHMEM bool ScreenDyingWords(const char *t);                        // B198: LogFiles.h - the screen's panic handler's words, kept
void Close_TX_Down();
FLASHMEM void SendWhoWord();                                          // B199: LinkMode.h - who this board is, in a word, for the screen's quiet look at power-up (no file link)
void LogGhostFrame(const char *why, const uint8_t *f, uint16_t n); // B177: LogFiles.h - a frame of the screen's that was not obeyed
void NoteStalePress(const uint8_t *f, uint16_t n);                   // B211: LogFiles.h - a press (a code, or a page button's word) not obeyed: its page had gone (Nextion.h)
void NoteNoScreenMark();                                              // B211: LogFiles.h - a page command's marker never came
void NoteTextDoubted(const char *cmd);                                // B211: LogFiles.h - a text answer that came behind a word with no end was not believed (Nextion.h)
void NotePageChangedUnderGet(const char *cmd);                        // B211: LogFiles.h - a page command went out while a box's answer was awaited
void NoteBoxOffPage(const char *cmd, bool unsaid);                    // B211: LogFiles.h - the screen was showing another page when it answered for a box (unsaid: it did not say which)
void NoteBoxesLost();                                                 // B211: LogFiles.h - a button's work asked for a box that had no answer: said (a sound, a line)
void NoteQuestionClosed(uint8_t why);                                 // B211: LogFiles.h - a question box closed as "No": another page was put up over it (0), the screen had started again (1), the screen had stopped answering (2)
extern bool QuestionClosedItself, QuestionOvertaken;                  // B211: Utilities.h - the last question was closed by this board, not answered; ... by another page put up over it
extern bool ScreenSaysPage;                                           // B211: Nextion.h - this screen answers "sendme" (every V2 screen does)
extern uint16_t ScreenPageSaidCount;                                  // B211: Nextion.h - the "sendme" answers read so far
void ScreenAskPage();                                                 // B211: Nextion.h - "sendme", and nothing waits for the answer
void ScreenOwesAnswer();                                              // B211: Nextion.h - an answer of the screen's did not come in its time: nothing is asked until it has caught up
void ScreenOwedStep();                                                // B211: Nextion.h - ... and has it caught up? (pass after pass; it never waits)
extern bool ScreenRestartSeen;                                        // B211: Nextion.h - the screen has started again and this board has not yet drawn its page afresh
extern bool ScreenAnswerOwed;                                         // B211: Nextion.h - an answer of the screen's never came in its time: nothing is asked until it has caught up
extern uint16_t ScreenMarkCount;                                      // B211: Nextion.h - the count in the last page command's markers: a page command has gone when it has changed
extern bool InsideDelayWithDog;                                       // B211: Utilities.h - DelayWithDog is flying the model: what runs now runs INSIDE a wait of some button's work
void ScreenHasRestarted();                                            // B211: main.cpp - the front page, afresh, after the screen's own restart
void LogSoundsLine(const char *what);                               // B177: LogFiles.h - what the Sounds page's OK did
void LogLinkRefused(const char *why);                               // B179: LogFiles.h - a knock for the file link answered with the link kept shut
bool LinkPageAllows();                                              // B179: FlightGuard.h - the pilot is on the front page or Transmitter setup: the link may open
bool TextInIsGenuine();                                             // B177: Nextion.h - the frame in TextIn is to be obeyed
void LogAverageFrameRate();
void ShowBank();
void UpdateModelsNameEveryWhere();
void ResetAllTrims();
void CheckTrimValues();
void ClearSuccessRate();
int CheckRange(int v, int min, int max);
void MoveaTrim(uint8_t i);
FASTRUN void LogSafety();
FASTRUN void FlushDeferredLog();              // B47: the lines kept for a quiet moment (LogFiles.h)
FASTRUN void DeferLogText(const char *text, bool stamp);
bool RxHasPipe();                             // B47: RxUpdate.h - the connected receiver can carry the Rotorflight pipe (0.9.874+)
bool PipeJoining(char *why, size_t n);        // B47: Parameters.h - the screen is still joining the receiver: wait
bool CopyBankRunning();                       // B45: RF_CopyBank.h - a copy walks the flight controller's banks: hold the bank switch
bool RfPipeBlocked(char *why, size_t n);      // B48: Parameters.h - a model is connected and the pipe is not ready: the Rotorflight pages refuse
bool RfNeedsModel(char *why, size_t n);       // B60: Parameters.h - no model: the pages without a copy on the card refuse
void PipeReplyFromScreen(const char *text);   // B50: PipeHttp.h - "ldrcrep <id> <code> <body>"
void RescuePoll();                            // B50: RF_Rescue.h - each time round the loop
void StartRescueView();
void EndRescueView();
void SaveRescue();
void RescueWasEdited();
void RescueModeTapped();
void RescueFlipTapped();
void StartRescue2View();
void EndRescue2View();
void RescueMode2Tapped();                     // B52: the mode on the height page
void RescueBankChanged();                     // B54: the bank switch moved on a rescue page
void ServoPoll();                             // B55: RF_Servos.h
void StartServoView();
void EndServoView();
void SaveServo();
void ServoWasEdited();
void ServoReverseTapped();
void ServoGeometryTapped();
void ServoPrevious();
void ServoNext();
void StartRFSettingsView();                   // B56
void EndRFSettingsView();
void TravelPoll();                            // B57: RF_Travel.h
void StartTravelView();
void EndTravelView();
void SaveTravel();
void TravelWasEdited();
void TravelAilTapped();
void TravelEleTapped();
void TravelCollTapped();
void StartTravel2View();
void EndTravel2View();
void StartTravel3View();                     // B66: the tail rotor page
void StartTravel4View();                     // B98: the bench measure page (Rotorflight's mixer override for a pitch gauge)
void BenchAxisTapped();                      // B98: Roll <-> Pitch
void BenchWasEdited();                       // B98: the angle or the gauge's reading tapped (the keypad follows)
void BenchHoldTapped();                      // B98: Hold swash / Release
void BenchSuggestTapped();                   // B98: the suggested calibration, worked out and put in the box
bool RFSettingsGather();                     // B99: the Rotorflight settings page's fields read back and the model saved (its OK, and the way to Model basics); false: a box had no answer, nothing taken
void StartBasicsView();                      // B99: Model basics (RF_Basics.h), from the settings page
void EndBasicsView();
void SaveBasics();
void BasicsSwashTapped();
void BasicsDirectionTapped();
void BasicsTailTapped();
void BasicsProtocolTapped();
void BasicsEscTapped();
void BasicsWasEdited();
void StartBasics2View();                     // B99: the gear ratios page
void EndBasics2View();
void BasicsPoll();
void StartBasics3View();                     // B100: the ports page
void EndBasics3View();
void BasicsPort1Tapped();
void BasicsPort2Tapped();
void BasicsPort3Tapped();
void BasicsPort4Tapped();
void BasicsPort5Tapped();
void BasicsPort6Tapped();
void StartEscCalView();                      // B100: the ESC throttle calibration page (RF_EscCal.h)
void EndEscCalView();
void EscCalTapped();
void EscCalStop();
void EscCalPoll();
void StartBackupView();                      // B70: RF_Backup.h
void EndBackupView();
void BackupNow();
void RestoreAll();
void WriteEdits();
void DiscardEdits();
void BackupRun();
void BakOfferEdits();
void TravelYawTapped();
void FilterPoll();                            // B58: RF_Filters.h
void EasyPoll();                              // B104: RF_Easy.h - Easy tuning
void StartEasyView();
void EndEasyView();
void SaveEasy();
void EasyStartMoved();
void EasyAgilityMoved();
void EasyStickFeelMoved();
void EasyCyclicMoved();
void EasyTailMoved();
void EasySpoolTapped();
void EasyBankChanged();                       // B104: the bank or the rates bank changed on the Easy tuning page
bool RfHomeNotRead = false;                   // B211: RF_SaveNow.h RfLeaveNotRead - the page going back to the guide could not be read: its step is not ticked (RF_Tools.h)
bool RfPageJobRuns();                         // B211: main.cpp - the Rotorflight page showing is reading or saving: Help and the screen saver wait
bool RfPageWatchRuns();                       // B211 (the nineteenth review): main.cpp - ... or is WATCHING a job of the flight controller's own (an erase): the screen saver waits, Help does not
bool RescueHoldsBanks();                      // B211: RF_Rescue.h - the Rescue page's save runs: the bank switch held (Switches.h)
bool EasyHoldsBanks();                        // B104: its banks are being read, written or walked: the bank switch held
void StartFilterView();
void EndFilterView();
void SaveFilters();
void FilterWasEdited();
void FilterLpf1Tapped();
void FilterLpf2Tapped();
void FilterPresetTapped();
void FilterLpf1EnableTapped();               // B61: the configurator's Enables, Next / Previous
void FilterRpmEnableTapped();
void FilterDynNotchEnableTapped();
void StartFilter2View();
void EndFilter2View();
void FilterLpf2EnableTapped();
void FilterDynCutoffTapped();
void FilterNotch1Tapped();
void FilterNotch2Tapped();
void AdjustPoll();                            // B72: RF_Adjust.h, the adjustments' MSP state machine (shown on the Switches and knobs page, B140)
void SaveAdjustments();
void AdjustWasEdited();
void AdjustChannelNext();
void AdjustChannelPrev();
void AdjustKindTapped();
void AdjustBankTapped();
void AdjustRemove();
void AdjustBarMoved();                        // B74: the bar touched
void SwitchPoll();                            // B77: RF_Switches.h, the switches' MSP state machine
void SaveSwitchActions();
void SwitchChannelTapped();
void SwitchRemove();
void SwitchBarMoved();
void JobsPoll();                              // B140: RF_Jobs.h, the Switches and knobs page over both
void StartJobsView();
void EndJobsView();
void SaveJobs();
void JobsWasEdited();
void JobsSettingTapped();
void JobsChannelTapped();
void JobsKindTapped();
void JobsBankTapped();
void JobsPrevious();
void JobsNext();
void JobsAdd();
void JobsRemove();
void JobsBarMoved();
void JobsPickOk();
void JobsPickCancel();
void JobsPageBack();
void CopyBankPoll();                          // B78: RF_CopyBank.h
void StartCopyBankView();
void EndCopyBankView();
void CopyBankNow();
void CopyBankFromTapped();
void CopyBankToTapped();
void CopyBankFlightTapped();
void CopyBankRatesTapped();
void CopyBankGovTapped();
void CopyBankHsTapped();
void CopyBankAdjTapped();
void BatteryPoll();                           // B88: RF_FcSetup.h
void BeeperPoll();                            // B195: RF_Beeper.h
void StartBeeperView(); void EndBeeperView(); void SaveBeeper(); void BeeperWasEdited();   // B195: codes 232-235
// B196: Guide & checks, 16 MB screens (RF_Tools.h, RF_Check.h, RF_Direction.h, RF_Changes.h, RF_Guide.h, RF_Undo.h): codes 236-260
void StartToolsView(); void EndToolsView(); void ToolsGuide(); void ToolsCheck(); void ToolsDirection(); void ToolsChanges(); void ToolsUndo();
void CheckFixTapped(); void CheckAgain(); void EndCheckView(); void CheckPrev(); void CheckNext();
void DirStartTapped(); void DirTurnTapped(); void EndDirView();
void ChangesPutBack(); void ChangesAgain(); void EndChangesView(); void ChangesPrev(); void ChangesNext();
void GuideStepTapped(); void GuideNextTapped(); void GuidePageTapped(); void GuideRestart(); void EndGuideView();
void ToolsPoll();                              // B196: the tools' pages, every pass
bool RfHomeBack();                             // B196: RotorFlightStart's first look: back to the guide or the check a page was opened from
void RfFromSettings();                         // B216: RF_Tools.h - Calibrate or First-time basics opens from the Settings page: its OK goes back there
void UndoPreSave(uint8_t fn, int bank, void (*then)(), const char *page);   // B196: RF_Undo.h - a word save's block read first, for Undo (16 MB screens)
void RfToolsRedraw(); void RfBackHome(); void RfOpenFrom(uint8_t from, uint8_t id);   // B196: RF_Tools.h - the tools' pages and the way back
void CheckShowAgain(bool again); void GuideShowAgain(bool tick); void GuideStart(); void CheckStart(); void DirStart();
void Start_RF_Governor(); void Start_Gov_Global(); void StartBeeperView();
bool UndoPreBusy();
void UndoNewVisit();
void StartBatteryView();
void EndBatteryView();
void SaveBattery();
void BatteryWasEdited();
void BatteryVoltageSourceTapped();
void BatteryCurrentSourceTapped();
void BatterySensorsView();   // B90: the FC pads' sensors on a page of their own (75)
void BatterySensorsBack();
void BlackboxPoll();
void StartBlackboxView();
void EndBlackboxView();
void SaveBlackbox();
void BlackboxWasEdited();
void BlackboxModeTapped();
void BlackboxDeviceTapped();
void BlackboxRateTapped();
void BlackboxRollTapped();
void BlackboxErase();
void CalibratePoll();
void StartCalibrateView();
void EndCalibrateView();
void CalibrateNow();
void SaveLevelTrims();
void CalibrateWasEdited();
void ArmTick();
void ArmingWhy();
void StartModelSetup();
bool GetConfirmation(char *goback, char *Prompt);
void GotoModelsView();
void GotoModelsViewAsked(); // B211: the screen's Models button - refused while the model may fly (MenuOptions.h)
bool CheckModelName();
int AnalogueReed(uint8_t InputChannel);
void DelayWithDog(uint32_t HowLong);
void RfGatherStart(); // B187
void SaveTransmitterParameters();
void PlayPong();
void StartPong();
FASTRUN void ButtonWasPressed();
bool GetButtonPress();
void EndSend();
void ReadTheRTC();
void swap(uint8_t *a, uint8_t *b);
void SaveOneModel(uint32_t mnum);
bool ReadOneModel(uint32_t Mnum);
void SaveAllParameters();
void BindNow();
FASTRUN uint32_t GetIntFromAckPayload(); // This one uses a uint32_t int
uint32_t getvalue(char *nbox);
uint32_t GetValue(char *nbox);
uint32_t GetSysValue(const char *name); // B171: a system variable (tch2 ...) by its bare name
bool ScreenIsBig(); // B195: a 16 MB screen (FULL build): the newer Rotorflight settings are shown only there
void SendValue(char *nbox, int value);
void LogTotalLostPackets();
void LogTotalGoodPackets();
void LogOverallSuccessRate();
void ClearText();
void BuildDirectory();
void ShowFileNumber();
void MsgBox(char *goback, char *Prompt);
void ShowRemoteID();
FLASHMEM void CloseModelsFile(); // ClaudeFix-8-12-2026: in flash, with the byte routines of the models file (SDcard.h: they wait for the card - the fast memory is not for them)
void ShortishDelay();
void ShortDelay();
void BlueLedOn();
void NormaliseTheRadio();
void ConfigureRadio();
uint16_t MakeTwobytes(bool *f);
void SendSpecialPacket();
void GetSpecialPacket();
void StartBuddyListen();
void RationaliseBuddy();
void ShowConnectionQuality();
void GetSlaveChannelValuesWireless();
void GetTeensyMacAddress();
FASTRUN void LogThisGap();
void GetRXVersionNumber();
void GetRXVersionNumber();
void CompareModelsIDs();
void OpenModelsFile();
FLASHMEM uint8_t SDRead8BITS(int p_address); // ClaudeFix-8-12-2026: these seven in flash (the attribute stands here: their definitions' first lines are as they were)
FLASHMEM short int SDRead16BITS(int p_address);
FLASHMEM void SDUpdate16BITS(int p_address, short int p_value);
void UpdateButtonLabels();
FLASHMEM void SDUpdate32BITS(int p_address, uint32_t p_value);
FLASHMEM void SDUpdate8BITS(int p_address, uint8_t p_value);
FLASHMEM uint32_t SDRead32BITS(int p_address);
void CheckSavedTrimValues();
void CheckMacrosBuffer();
void FixMotorChannel();
void SendInitialSetupParams();
void AddParameterstoQueue(uint8_t ID);
void SetDefaultValues(bool Calibrating = false); // B16: the calibration branch only when a calibration starts
FASTRUN void LogThisRX();
void CompareVersionNumbers();
void PopulateFrontView();
void PopulateDataView();
void PopulateGPSView();
void CheckScreenTime();
void CheckBatteryStates();
void ShowCurrentRate();
void ShowAMS();
void ShowTrimToAll();
FASTRUN bool CheckTXVolts();
FASTRUN bool CheckRXVolts();
bool MayBeAddZero(uint8_t nn);
void SendText1(char *tbox, char *NewWord);
void ForceDataRedisplay();
void TrimsToSubtrim();
#define SUBTRIM_WORD_BYTES 22 // B211: the Sub-trim page's word of a touch - "StEDIT", the channel, the number as it stood, what the touch made of it, and that again
#define SUBTRIM_DONE_BYTES 14 //        ... and its "done": "StEDIT" and the number of this board's click of the page's part "rs", twice (Nextion.h knows it for no press)
void SubTrimWord(const uint8_t *w, uint16_t n, bool framed); // B211: Trims.h - the Sub-trim page's "StEDIT" has been served: its burst, its bytes, how it came
void SubTrimPoll();                                          //        ... the main loop: a word of the page's was not kept for want of room - the page written out again
void BankListenPoll();                       // B211: main.cpp - "Listen" on the Bank names page, from the main loop
void SubTrimPageOut(bool fresh = true);      //        ... main.cpp UpdateButtonLabels: the page as the model has it - the sixteen boxes, then the page's own part "rs" clicked (its slider).
                                             //        fresh: the page was put up, or ANOTHER MODEL read under it - nothing is taken from it until it has said this writing-out done
void SubTrimPageBack();                      //        ... this board has put the page up again without its Start (Help's way back, the screen saver's)
void SubTrimWordLetGo(const uint8_t *f, uint16_t n, bool framed); // B211: Trims.h - a frame this board lets go unserved (Nextion.h): a touch of the Sub-trim page's owes that page its writing-out
bool TextMustBeNumber(const char *box, char *text);                  // B211: Nextion.h - A NUMBER FIELD'S TEXT THAT IS NO NUMBER IS NO ANSWER
static bool BoxesHaveNoPage();                                       // B211: Nextion.h - the screen cannot be asked (it owes an answer, it has started again, a question waits ...)
void LogBuddyChange();
void SetUpTargetForBuddy();
FASTRUN uint16_t ReadThreePositionSwitch(uint8_t l); // This returns the input only
void UpdateSpeedScreen();
void SetNewDualRate();
void CheckSelectedRatesMode();
void GetCurveDots(uint16_t OutputChannel, uint16_t TheRate); // This for the Dual Rates function
void CheckDualRatesValues();
void ReadDualRatesValues();
void DisplayDualRateValues();
void PopulateMacrosView();
bool GetBackupFilename(char *goback, char *tt1, char *MMname, char *heading, char *pprompt);
void FixFileName();
bool WriteBackup(); // B21: true when the file was written
void ShowFileErrorMsg(); // (main.cpp: the page's "file error" sign flashed three times)
void GetYesOrNo(uint16_t asked = 0);
uint16_t GetText(char *TextBoxName, char *TheText, uint16_t maxlen);  // ClaudeFix-2-7-2026
void StoreModelID();
void ResetMotorTimer();
void SpeedTest();
void StartLogFilesListScreen();
void EndLogFilesListScreen();
void LoadNewLogFile();
void DeleteThisLogFile();
void DeleteAllLogFiles(); // B190: the Log files page's Delete all
void SortDirectory();
void ClearFilesList();
FASTRUN void LogModelMatched();
FASTRUN void LogModelFound();
FASTRUN void LogModelNotFound();
void LogFrontPageReason(const char *why, const char *brief, const char *more = nullptr); // B172: the front page came up by itself - which way, and the page it left (LogFiles.h; brief: 17 letters for the kept line)
FLASHMEM void KeepScreenNote(const char *line, bool reason);                              // B211: LogFiles.h - a line about the screen kept for a quiet moment, within its budget
void LogRestartCause();                   // B172: this board restarted by the watchdog or a fault - said at the next start (FlightGuard.h)
void SendHelp();
bool HelpNameFrom(char *name);        // B160: Nextion.h - the help text's name after the Help button's word, completed if the word was cut
bool HelpNameWhole(const char *name); // B160: NAME.TXT
FASTRUN void MakeTextFileName();
void GetCommandbytes(uint8_t *C, uint8_t *C1);
void TestTheCommandByte(uint8_t C, uint8_t C1);
void LogRXVoltsPerCell();
void LogTXVoltsPerCell();
void LogStopFlyingMsg();
void LogNewRateInUse();
void LogTotalRXSwaps();
void LogTimeSinceBoot();
void LogConnectedDuration();
void LogTouched();
void RefreshDualRatesNew();
void CheckDualRatesScreen(uint32_t RightNow);
int GetIntFromTextIn(uint8_t offset);
void ShowLogFileNew(uint16_t LinesCounter);
uint16_t ReadAFewLines();
void LogVIEWNew();
File OpenTextFileForReading();
void StartLogFileView();
FLASHMEM void NoteModelFileKey(int model, const char *name); // B216: main.cpp - a memory's backup file name, noted as the Models page lists it
FLASHMEM void RestoreFileIntoModel(char *Prompt);                  // B216: main.cpp - "< Restore <": the question, and the chosen file into the memory in use
void LogDetailToggle(); // B216: LogFilesDisplay.h - the log page's "Show all" / "Show less"
extern bool TextInWasStashed;          // B163: Nextion.h - TextIn came from PendingEvent
void NoteLogOpener(const char *what); // B163: LogFiles.h - today's log asked for by a frame: which, from which page, as the log's own last line
void LogTotalRXGoodPackets();
void LogTotalRXGoodPackets();
void LogTotalPacketsAttempted();
void DelaySimple(uint32_t ms);
uint8_t GetSwitchPosition(uint8_t Sw_Number);
bool AnyJobOnFrontSwitch();                   // B32: a job is assigned to one of switches 5-8
bool InputIsSwitch(uint8_t InputDevice);      // B33: input device 0-15 (InPutStick's numbering) is served by a switch
bool InputUnused(uint8_t InputDevice);        // B38: a front input (4-7) whose switch is marked Not used (B40: or has another job), and no other switch serves it
bool FrontSwitchHasOtherJob(uint8_t n);       // B40: switch 5-8 has a job other than its own channel
bool FrontSwitchIsDefault(uint8_t n);         // B38: switch 5-8 with no job: its channel's input (the default marking)
void ReadFrontSwitches();                     // B32: the four analogue readings, once a frame
void ShowSwitchPositions();                   // B32: "up / mid / down" beside each switch on the Switches page
void ShowInputMovement();                     // B202: the Inputs and outputs page: the channel rows whose input just moved, in yellow
FASTRUN void ParseTelemetryItem();            // B41: the telemetry switch (an ack's, or the pipe's)
void TelemetryFromPipe(const char *list);     // B41: "ldrctel 25:AABBCCDD ..." from the screen
bool RfParamOverPipe(uint8_t id);             // B41: this parameter ID goes by the pipe when it is ready
void SendParameterByPipe(uint8_t id);         // B41: as words, to the screen
void PipeFlush();                             // B71: the words waiting, in the queue's order (last in, first out)
bool RfLive();                                // B71: live values - the flight controller's or the backup file's - not the model file's copies
void RfPipeBack();                            // B80: the pipe is back: a page left unread reads its block
void FcBankTick();                            // B82: the flight controller's bank beside the transmitter's
void BankSyncTick();                          // B143: BankSync.h - the bank count told to the receiver over the pipe, and the warning when its selector differs
extern bool PipeReadRefused;
void PipeOn();                                // B41: ask the screen to join the model's receiver
void PipeOff();
void PipeTick();                              // B44: renew the ask to the receiver while the menu is open; B49: the join begins on Model setup
bool PipePageShowing();                       // B49: Model setup and the Rotorflight pages
bool SafetyIsDefined();                       // FlightGuard.h (B191: the Rotorflight menu's gate too)
bool SafetyIsOff();
extern bool SafetyOffWarning;  // B192: Motor_sign.h - the front page box says SAFETY IS OFF!! (a fresh connection with the safety off)
void SafetyOffAtConnect();
void SafetyOffWarningTick();
extern bool SafetyHold; // B194: a Rotorflight model with its safety off is not connected (SendData sends nothing)
void SafetyHoldUpdate();
#ifdef ELRS_TEST // ELRS, TEST BUILDS ONLY (ElrsCrsf.h has it all; these are the names the other files use, each inside its own #ifdef ELRS_TEST)
bool ElrsModel = false; // this model's receiver is an ExpressLRS one, flown through the module (Model options; kept in the model's record: SDcard.h)
#define ELRS_MODEL_FLAG 2 // ... as bit 1 of its six-banks header's flags byte (bit 0 is "six banks")
uint8_t ElrsModelId = 0; // (x19) this model's NUMBER for the ELRS module, 0 to 62 ("model id": the module keeps its settings once for each, and a receiver can be told to obey one only) ...
uint16_t ElrsSeqLen = 0; // (AMS for ELRS, 24 Nov 2026) where a models.dat record's extension begins, as the last read of a slot measured it (SDcard.h ElrsSlotPeek; 0: not yet)
bool ElrsSlotPeek(uint32_t mnum, bool *isElrs, uint8_t *number);
void ElrsAmsPoll();      // (AMS for ELRS models: ElrsCrsf.h) the look that loads the memory a receiver said is its own - the main loop's chores only, never a wait
#define ELRS_MODEL_ID_SHIFT 2 // ... as bits 2 to 7 of the same byte (an ELRS model only; 0 as it was before there were numbers)
#define ELRS_MODEL_ID_MAX 62  // (63 is not offered: ElrsCrsf.h, THE MODEL'S NUMBER)
uint8_t ElrsStampNumber();    // (x19) for the stamp of a model that is flying (FlightGuard.h): the link's model number plus one, 0 with no ELRS link
extern uint8_t FlightRestartElrsId; // ... and as the stamp said it, at a restart in flight
bool ElrsCarries();     // the module is this model's link just now, and LDRC's radio says nothing
bool ElrsBuddyFresh();  // ... but asks the wireless buddy's pupil - and the pupil's channels are trusted enough to be flown
void ElrsBuddyGot(uint16_t mask); // ... these of the pupil's channels have just come
void ConvertBuddyPipeTo64BITS(); // (main.cpp: the pupil's listening address from the address of the transmitter that last sent it a model)
void PupilBegins();     // (BuddyWireless.h: a transmitter made a pupil on the Buddy page begins as setup has it)
void ElrsPupilTitle();  // ... a warning's red title of this driver's is put back on a pupil's front page (18 Dec 2026)
bool ElrsMayBePupil();  // ... may this transmitter be made a pupil now? (not while its own ELRS model may fly)
void GetBuddyData();
bool BuddyRadioBusy = false; // a model file is being sent or received on LDRC's radio: an ELRS model's pupil is not asked meanwhile
struct BuddyRadioHeld { bool was; BuddyRadioHeld() : was(BuddyRadioBusy) { BuddyRadioBusy = true; } ~BuddyRadioHeld() { BuddyRadioBusy = was; } };
uint64_t ElrsBuddyMark(uint64_t savedId);    // the model id the pupil is sent for a model set to ELRS: marked, never 0 ...
bool ElrsBuddyIsMarked(uint64_t sentId);     // ... is it such a one? ...
uint64_t ElrsBuddyBare(uint64_t sentId);     // ... and the stored id in it (0: the memory has none)
bool ElrsLowPowerShown(); // (x16) the front page's red box says "POWER 25mW": the safety is off on a range-check power
bool ElrsFlies();       // ... and a wait may fly the model through it (not before setup() is over)
bool ElrsModelThere(); // ... and a model is on the module's link now (connected: heard, or silent and not yet given up)
void ElrsSetupOver();   // setup()'s last line
void ElrsPowerEarly();  // setup(), once the model in memory is known: the module's power for a model set to ELRS
bool ElrsModuleCarries(); // the ELRS module has said the switch mode that carries channel 5 (for the stamp of a model that is flying, FlightGuard.h)
extern bool FlightRestartElrsCarried; // FlightGuard.h: this start is a restart in flight, and the stamp says so
bool ElrsLink();        // SendData's part for such a model (true: the module has the link)
uint16_t ElrsQuality(); // the front page's quality bar for it: the module's own figure
uint16_t ElrsPacketsGot(); // (TEST 33) ... and its "packets per second": the packets the receiver got (the module's rate x that figure / 100)
bool ElrsPacketsKnown();   // (TEST 34) ... known only while the model is heard: GetFrameRate's average leaves a silent second out
void ElrsOptionShow();  // Model options: its switch shown and set ...
void ElrsOptionSet(uint32_t v);  // ... and taken (its box's answer)
#define ELRSVIEW 90     // the page "ELRS settings" (the module's own settings: ElrsCrsf.h) ...
#define ELRSPICKVIEW 91 // ... and its picker of one setting's choices
void StartElrsView(); void EndElrsView(); void ElrsRow0Tapped(); void ElrsRow1Tapped(); void ElrsRow2Tapped(); void ElrsRow3Tapped(); void ElrsPickOk(); void ElrsPickCancel();   // codes 261-268
void ElrsRow4Tapped(); void ElrsRow5Tapped();   // (x19) codes 269, 270: "Only this number" (model match) and "This model's number"
void ElrsRow6Tapped();                          // (x20) code 271: "Rotorflight dongle" - find it, then pair it
void ElrsWifiTapped();                          // (16 Dec 2026) code 273: "Module WiFi" - the question, with its warning
void ElrsWifiEndTapped();                       // (17 Dec 2026) code 274: the red page's "End WiFi now"
bool ElrsWifiStands();                          // the module runs its own WiFi: the screen stays lit (Utilities.h CheckScreenTime)
void ElrsWifiQuestion();                        // ... its question, and the one to start: said again when the screen wakes
void ElrsViewBack();                            // the page drawn again: behind Help, and when the screen wakes
bool PipeCan();                                 // (x20) Parameters.h: the connected model can carry the Rotorflight pipe - an LDRC receiver that says so, or an ELRS model whose dongle is paired
bool PipeDonglePaired();                        // (x20) ... the model in memory has a dongle paired (its stored ID carries the pairing's mark)
bool PipeRested();                              // (x20) ... the screen has had its time since it was last told to let a bridge go
bool PipeStale();                               // (x20) ... the pipe that is up was asked for another model
bool ElrsDongleLooking();                       // (x20) ElrsCrsf.h: the page's look for a dongle is in hand (the bridge joined is not yet anybody's)
void ElrsFlightSecond();   // (7 Dec 2026) the end-of-flight summary's figures, looked at once a second (ElrsCrsf.h)
void ElrsPowerOffSay();    // (TEST 85) the power button with a model still called connected: the hearing's line for the log (ElrsCrsf.h)
void ElrsFlightOver();     // (TEST 50) ... and the connection over: the flag down, the volts per cell emptied (RedLedOn)
bool ElrsSummaryTake();    // ... true once: the connection ending now was an ELRS model's - its summary is ELRS's (LogFiles.h LogDisConnection)
// (7 Dec 2026) the ELRS end-of-flight summary's lines (ElrsCrsf.h ElrsSummaryText; LogFiles.h writes them) - the same five here and in ElrsCrsf.h (a macro said twice the same is allowed)
#define ELRS_SUM_RECEIVER 0
#define ELRS_SUM_PACKETS 1
#define ELRS_SUM_QUALITY 2
#define ELRS_SUM_POWER 3
#define ELRS_SUM_VOLTS 4
bool ElrsSummaryText(uint8_t which, char *buf, size_t room); // ... one of its lines as text (false: nothing true to say); LogFiles.h writes it
bool ElrsDataViewBuild();  // x5: the Telemetry page's nine boxes for an ELRS model (true: built - LDRC's lines are skipped)
void ElrsDataViewUnhide(); // x5: ... for an LDRC model, a box hidden for an ELRS model shown again
void ElrsDataViewClear();  // x5: ... its Clear
#endif
bool ReceiverUpdateBusy(); // RxUpdate.h
void NoteConnectionLost();
bool RadiosMustBeOff();                       // FlightGuard.h: safety off (or, with no safety, motor on)
bool LogMustWait();                           // B211: FlightGuard.h - ... or, with no safety switch, a model connected: a line for the log is kept for a quiet moment
bool ModelSeemsArmed(char *why, size_t n);    // B45: Parameters.h - the Rotorflight pages' refusal, with its reason
void ShowPipeState();                         // B42: "By Bluetooth" / "By radio link" on the Rotorflight menu
FASTRUN void LogAverageGap();
void ReadChannelSwitches9to12();
int GetExtraParameters();
void ShowSendingParameters();
FLASHMEM float SDReadFLOAT(int p_address);
FLASHMEM void SDUpdateFLOAT(int p_address, float p_value);
void GetBank();
void LogRPM(uint32_t RPM);
void SuccessfulPacket();
void StartGapsView();
void PopulateGapsView();
void ProcessRecentCommsGap();
void InitializeCommsGapScreen();
void SimplePing();
void TryToConnect();
void ShowMismatchMsg();
void StartPIDView();
void ShowPIDBank();
void Display2PIDValues(uint8_t i);
void HidePIDMsg();
void ShowRatesLocalBank(); // B211: RF_Rates.h - the page as the kept copy has it (its keep routine, above it in the file, puts the page back so when it refuses)
void HideRATESMsg();
void SendColour(char *but, int Colour);
void SendEditedPIDs();
void PIDs_Were_edited();
void EndPIDView();
void StartRFRatesView();
void EndRFRatesView();
void RatesWereEdited();
void SendEditedRates();
void RatesTypeTapped();     // B106: the Rates page's type tapped (its picker, RatesTypeView)
void RatesTypePickOk();
void RatesTypePickCancel();
void RatesCurvesTapped();   // B107: the Rates page's "Curves ..." (page 83, RatesCurveView)
void RatesCurvesOk();
void RatesCurvesPageBack();
void MaxRangeWideTapped();   // B113: the Channels page's "Max range:" 500 to 2500 (main.cpp)
void MaxRangeNarrowTapped(); // B113: ... 945 to 2055
void MaxRangeShow();
void ReadModelExtension();   // B113: SDcard.h
void SaveModelExtension();
uint8_t CurveN(uint8_t ch);                                               // B118: a channel's curve points (Utilities.h)
uint8_t CurveStorePos(uint8_t n, uint8_t k);                              // B121: the store (Utilities.h)
void CurveStoreSync(uint8_t b, uint8_t ch);
void CurveStoreClear(uint8_t b, uint8_t ch);
uint8_t CurveMid(uint8_t n);
uint16_t CurveX(uint8_t in, uint8_t k, uint8_t n);
void CurveLegacyFive(uint8_t b, uint8_t ch, uint8_t *five);
void CurveSetStraight(uint8_t b, uint8_t ch, uint8_t lo, uint8_t hi);
void CurvePointsChosen(uint8_t n);                                        // B118: main.cpp
void CurvePoints3Tapped();
void CurvePoints5Tapped();
void CurvePoints7Tapped();
void CurvePoints9Tapped();
void CurveResetTapped();                                                  // B135: the curve page's Reset and Flat (main.cpp)
void CurveFlatTapped();
void TuningFromNext();                                                    // B182: RF_Backup.h - the Backup page's "Tuning from ..." and "Copy tuning"
void CopyTuning();
void GovGlobalDefaults();                                                 // B183: RF_Governor_Global.h / RF_Governor_Profile.h - the Defaults buttons
void GovProfileDefaults();
void ScreenWarmup();                                                      // B184: main.cpp - the colours, the volume, the background picture: at power-on and after the screen's restart
void CurveLayoutShow();
bool CurveDotShown(uint8_t k);
void RatesCurvePoll();
void DisplayRatesValues(uint8_t startIndex, uint8_t stopIndex);
void ReadRatesBytesFromAckPayload(uint8_t n, uint8_t m);
void RatesMsg(const char *msg, uint16_t Colour);
void ShowRatesBank();
void RotorFlightStart();
void RXOptionsViewStart();
uint8_t SourceOfOutput(uint8_t out); // B31: main.cpp - the channel routed to an output (the Reverse page, the Sticks page, Adjustments)
void ReadRXOptionsView(); // B23: the Model options page's values into memory, staying on the page
void RotorFlightEnd();
void StartRatesAdvancedView();
void StartPIDAdvancedView();
void SendForegroundColour(const char *label, uint16_t colour);
// B153: a save read back and compared with what was sent (RF_Verify.h)
enum { VK_NONE = 0, VK_RATES, VK_RATES_ADV, VK_PID, VK_PID_ADV, VK_GOV, VK_GOV_CFG };   // (B165: VK_GOV_CFG = the governor's global page, bytes 18-41)
#define RF_SAVE_HOLD_FLOOR_MS 1500 // B211 (e101): the bank switch is held this long behind every bank page's save that is read back, whatever came back (the trigger word lands 0.3-0.75 s after Save)
#define RF_VERIFY_WAIT_MS 4000 // the read-back's window: the receiver writes first (its read, write, check, save), then answers
#define RF_VERIFY_GOVCFG_WAIT_MS 8000 // B165: the governor's global settings - the receiver writes, saves and RESTARTS the flight controller, then answers from its verified copy
void ShowGOVConfigMsg(const char *msg, uint16_t Colour);
void HideGOVConfigMsgQuiet();
void GovCfgAskValues();
bool RfVerifyArm(uint8_t kind, void (*ask)());
bool RfVerifyPending();    // a read-back whose read is open (B211, e99e: asked every 50 ms - a save left behind that has had its time is let go there)
bool RfSaveHoldsBank();    // B211 (e101): a bank page's save holds the bank switch itself (Switches.h): 1.5 s always, then until what was sent has come back, 4 s at most
bool RfVerifyFollows();    // B211 (e99e): ... and it is a bank page's: the motor switch does not stop that read (Motor_sign.h)
int RfVerifySet();
bool RfVerifyEnd(uint8_t kind);
void RfVerifyTick();
void RfCutNote(const char *page);
void RatesAdvancedMsg(const char *msg, uint16_t Colour);
void PIDAdvancedMsg(const char *msg, uint16_t Colour);
void GOVS_P_Were_Edited();
void Display_Advanced_Rates_Values(uint8_t n, uint8_t m);
void Hide_Advanced_Rates_Msg();
void ForegroundColourAdvancedRates(uint16_t Colour);
void RatesAdvancedWereEdited();
void EndRatesAdvancedView();
void SendEditedRatesAdvanced();
void HidePID_Advanced_Msg();
void Hide_msg_if_needed();
void Display_PID_Advanced_Values(uint8_t n, uint8_t m);
void PIDsAdvancedWereEdited();
void SendEditedPID_Advanced();
void EndPIDsAdvancedView();
void PIDMsg(const char *msg, uint16_t Colour);
void SaveRFParameters();
void RestoreRFParameters();
void Save_SOME_RF_Parameters();
void Restore_SOME_RF_Parameters();
void SoundBank();
void ShowRFBank();
void ShowRFRate();
void Start_RESTORE();
void Cancel_RESTORE();
void Start_SAVE();
void Cancel_SAVE();
void DisplayBoostPidValues();
void ChooseBackGround();
void Save_BackGround();
void StartTXSetupView();
bool CheckFileExists(char *fl);
void CheckModelImageFileName();
bool NextionFileExistsOnSD(const char *filename, bool verbose = false);
int NextionFileExistsOnSD3(const char *filename);
void ShowModelImage();
FASTRUN void OpenLogFileW();
uint32_t GetFileSize(char *filename);
void WriteEntireBuffer();
FASTRUN void DeleteLogFile();
void ShowFreeSpaceEtc();
void MakeLogFolder(); // (5 Dec 2026: /log made at switch-on when the card has none)
void TidyLogFolder();
void CheckTheClock();
void TimeFromScreen(const char *digits);
extern bool ClockRecovered, ClockDead, ClockHalted;
void DeleteMODfile(int p);
void AddPath(char *filename);
void StartChooseImage();
void EndChooseImage();
void ChooseImageFromScreen(const char *text);
void ImageScrollStop();
void GetAllInputs();
void CalculateAllOutputs();
void ReduceLimits();
void CalibrateSticks();
void ChannelCentres();
uint32_t GetBuildDaysSince2020();
void ShowSafetyIsOn();
void ShowSafetyIsOff();
FASTRUN void DisplayCurveAndServoPos();
bool ReadSpeedsScreen(uint8_t bk, bool FromPage = false); // B37: FromPage = the list of edited boxes is fetched from the page (a bank switch before OK). B211: false - a box had no answer, nothing taken
void ShowRatesAdvancedBank();
void ShowPIDAdvancedBank();
void LinkRatesToBanksChanged();
void DisplayModelImage();
void BankHasChanged();
void FixArmingChannel();
void DisplayGovValues(uint8_t n, uint8_t m);
void HideGOVMsg();
void ShowGOVMsg(const char *msg, uint16_t Colour);
void ShowGOVBank();
void LoadGovWritePayload();
void Start_RF_Backup_Restore();
void DisplayGovConfigValues(uint8_t n, uint8_t m);
void HideGOVConfigMsg();
void Gov_Global_Were_Edited();
bool AllGlobalConfigBytesReceived();
void AddWords();
void BuildValue(char *nbox, int value);
void ShowMotor();
void SetBrightness(uint8_t B);
void ShowBindingIsEnabled();
// **************************************************************************
//                            GLOBAL DATA                                   *
//***************************************************************************

RF24 Radio1(CE_PIN, CSN_PIN);

/************************************************************************************************************/
/************************************************************************************************************/
// // For numeric types (int, float, double, etc.)
template <typename T>
void Look(const T &value, int format)
{
    Serial.println(value, format);
}

template <typename T>
void Look1(const T &value, int format)
{
    Serial.print(value, format);
}

// Fallback for types where a format doesn't apply (e.g., String, const char*)
template <typename T>
void Look(const T &value)
{
    Serial.println(value);
}

template <typename T>
void Look1(const T &value)
{
    Serial.print(value);
}

// ******************************************************************************************************************************************************************

WDT_T4<WDT3> TeensyWatchDog;
WDT_timings_t WatchDogConfig;
uint8_t Mixes[MAXMIXES + 1][17];                       // 17 possible elements per mix. NOTHING to do with channels count!!!
int Trims[BANKS_USED + 1][CHANNELSUSED + 1];           // Trims to store
uint8_t Exponential[BANKS_USED + 1][CHANNELSUSED + 1]; // Exponential
uint8_t InterpolationTypes[BANKS_USED + 1][CHANNELSUSED + 1];
uint8_t LastMixNumber = 1;
uint8_t MixNumber = 0;
uint8_t CurrentView = FRONTVIEW;
uint8_t SavedCurrentView = FRONTVIEW;
bool FrontReasonLogged = false;  // B177: LogFrontPageReason wrote its line - GotoFrontView writes none then
#define SCREEN_CMD_RING 3
char LastScreenCmds[SCREEN_CMD_RING][20];   // B178: the screen's last three commands as the dispatcher read them, newest first (for the front page's line)
uint32_t LastScreenCmdMs[SCREEN_CMD_RING];
bool LastScreenCmdFramed[SCREEN_CMD_RING];  // ... and whether each came framed (Nextion.h)
uint64_t DefaultPipe = DEFAULTPIPEADDRESS;      //          Default Radio pipe address
uint64_t TeensyMACAddPipe = DEFAULTPIPEADDRESS; //          New Radio pipe address for binding will come from MAC address
uint64_t BuddyMACAddPipe = DEFAULTPIPEADDRESS;  //          Buddy pipe address
char TextIn[MAXTEXTIN + 2];                     //          Spare space
uint16_t PacketsPerSecond = 0;
uint8_t PacketsHistoryBuffer[PACKET_HISTORY_WINDOW + 1]; // Here we record some history
uint32_t TotalLostPackets = 0;
uint32_t TotalGoodPackets = 0;
uint16_t PacketNumber = 0;
uint8_t GPSMarkHere = 0;
uint16_t TrimRepeatSpeed = 600;
char na[] = "";

uint8_t ServoSpeed[BANKS_USED + 1][CHANNELSUSED + 1]; //    Speed of servo movement
uint16_t CurrentPosition[SENDBUFFERSIZE + 1];         //    Position from which a slow servo started (0 = not started yet)
uint16_t SendBuffer[SENDBUFFERSIZE + 1];              //    Data to send to rx (16 words)
uint16_t BuddyBuffer[SENDBUFFERSIZE + 1];             //    Data from wireless buddy (16 words)
uint16_t ShownBuffer[SENDBUFFERSIZE + 1];             //    Data shown before
uint16_t RawDataBuffer[SENDBUFFERSIZE + 1];           //    Data as actually sent
uint16_t InputsBuffer[CHANNELSUSED + 1];              //    Data from pots
uint16_t LastBuffer[CHANNELSUSED + 1];                //    Used to spot any change
uint16_t PreMixBuffer[CHANNELSUSED + 1];              //    Data collected from sticks
// B118 (Malcolm, 17 Oct 2026: "allow the user to choose 3 points, 5 points, 7 points, or 9 points"). A channel's curve has
// CurvePointCount[ch] points (3, 5, 7 or 9; 5 as ever, the same in every bank): CurvePoint[bank][ch][k] is the k-th point's
// height in degrees (0 .. 180 = the bottom .. the top of the model's max range) at stick position k/(count-1). The file
// keeps the five of old - the ends, the quarters and the centre, as a sampling of the curve for a firmware before B118 -
// and, after the record's checksum, the count and every point (SDcard.h ReadModelExtension / SaveModelExtension).
#define CURVE_POINTS_MAX 9
uint8_t CurvePointCount[CHANNELSUSED + 1];            //    3, 5, 7 or 9 points (B118)
uint8_t CurvePoint[BANKS_USED + 1][CHANNELSUSED + 1][CURVE_POINTS_MAX]; // the points, in degrees (B118; banks 1 .. 4; B130: 5 and 6 too)
// B121 (Malcolm, 17 Oct 2026: a curve set with several points, changed to another count and back, "has lost their values ...
// I wonder if it might be possible to store them?"). Every point keeps its height: the store holds, per bank and channel, the
// 13 stick positions a curve of any count can have - the eighths (0 .. 8: the ends, the quarters and the centre among them)
// and the sixths of seven points (9 .. 12: 1/6, 1/3, 2/3, 5/6) - 255 where never set. CurvePoint (the count's own points) is
// a view of it: an edit goes into the store (CurveStoreSync); a change of count takes the stored heights and places only
// the never-set ones on the curve as it is (CurveResample). The file keeps the store (SDcard.h, block 0x5A 0xC6).
#define CURVE_STORE_MAX 13
#define CURVE_UNSET 255
uint8_t CurveStore[BANKS_USED + 1][CHANNELSUSED + 1][CURVE_STORE_MAX];
uint8_t SubTrims[CHANNELSUSED + 1];                   //    Subtrims
uint8_t SubTrimToEdit = 1;
uint32_t LastPacketSentTime = 0;
uint8_t Bank = 1;
void SendOtherValue(char *nbox, int value);
// User defined bank names zone
// ************************************** 0                  1                 2                  3                4          5           6           7          8                9        10          11       12        13             14            15          16          17      18        19           20         21     22           23         24         25          26           27        ***
char BankNames[BANK_NAMES_N][14] = {{"Flight mode 1"},
                          {"Flight mode 2"},
                          {"Flight mode 3"},
                          {"Flight mode 4"},
                          {"Bank 1"},
                          {"Bank 2"},
                          {"Bank 3"},
                          {"Bank 4"},
                          {"Aerobatics"},
                          {"Auto"},
                          {"Cruise"},
                          {"Flaps"},
                          {"Hover"},
                          {"Idle up 1"},
                          {"Idle up 2"},
                          {"Landing"},
                          {"Launch"},
                          {"Normal"},
                          {"Speed"},
                          {"Take off"},
                          {"Thermal"},
                          {"Hold"},
                          {"3D"},
                          {"Brakes"},
                          {"Stunt 1"},
                          {"Stunt 2"},
                          {"Gear down"}, // V1B B23: the screen's list and BankSounds have Gear down at 26, Gear up at 27
                          {"Gear up"},
                          {"Profile 1"},
                          {"Profile 2"},
                          {"Profile 3"},
                          {"Profile 4"},
                          {"Flight mode 5"}, // B130: 32 .. 37, for banks 5 and 6 (the screen's list has them in the same order)
                          {"Flight mode 6"},
                          {"Bank 5"},
                          {"Bank 6"},
                          {"Profile 5"},
                          {"Profile 6"}};
uint8_t BankSounds[BANK_NAMES_N] = {
    BFM1,       // "Flight mode 1"
    BFM2,       // "Flight mode 2"
    BFM3,       // "Flight mode 3"
    BFM4,       // "Flight mode 4"
    BANKONE,    // "Bank 1"
    BANKTWO,    // "Bank 2"
    BANKTHREE,  // "Bank 3"
    BANKFOUR,   // "Bank 4"
    AEROBATICS, // "Aerobatics"
    AUTO,       // "Auto"
    CRUISE,     // "Cruise"
    FLAPS,      // "Flaps"
    HOVER,      // "Hover"
    IDLE1,      // "Idle up 1"
    IDLE2,      // "Idle up 2"
    LANDING,    // "Landing"
    LAUNCH,     // "Launch"
    NORMALB,    // "Normal"
    SPEED,      // "Speed"
    TAKEOFF,    // "Take off"
    THERMAL,    // "Thermal"
    THRHOLD,    // "Hold"
    THREEDEE,   // "3D"
    AIRBRAKES,  // "Brakes"
    STUNT1,     // "Stunt 1"
    STUNT2,     // "Stunt 2"
    WHEELSDOWN, // "Gear down"
    WHEELSUP,   // "Gear up"
    BANKONE,    // "Bank 1"
    BANKTWO,    // "Bank 2"
    BANKTHREE,  // "Bank 3"
    BANKFOUR,   // "Bank 4"
    BFM5,       // "Flight mode 5" (B130)
    BFM6,       // "Flight mode 6"
    BANKFIVE,   // "Bank 5"
    BANKSIX,    // "Bank 6"
    BANKFIVE,   // "Profile 5"
    BANKSIX};   // "Profile 6"
uint8_t BanksInUse[BANKS_USED] = {0, 1, 2, 3, 32, 33}; // (B130: 5 and 6 live in the model's banks block)
uint8_t PreviousBank = 1;
bool BankSoundHeld = false;                   // B147: the next BankHasChanged redraws without the bank's sound (set where PreviousBank is forced)
// ************************************
char ChannelNames[CHANNELSUSED][11] = {{"Aileron"}, {"Elevator"}, {"Throttle"}, {"Rudder"}, {"Gear"}, {"AUX1"}, {"AUX2"}, {"AUX3"}, {"AUX4"}, {"AUX5"}, {"AUX6"}, {"AUX7"}, {"AUX8"}, {"AUX9"}, {"AUX10"}, {"AUX11"}};
uint8_t DualRateInUse = 1;
uint8_t PreviousDualRateInUse = 1;
uint16_t PreviousBuffer[SENDBUFFERSIZE + 1]; //     Used to spot any change
uint16_t ChannelMax[CHANNELSUSED + 1];       //    output of pots at max
uint16_t ChannelMidHi[CHANNELSUSED + 1];     //    output of pots at MidHi
uint16_t ChannelCentre[CHANNELSUSED + 1];    //    output of pots at Centre
uint16_t ChannelMidLow[CHANNELSUSED + 1];    //    output of pots at MidLow
uint16_t ChannelMin[CHANNELSUSED + 1];       //    output of pots at min
uint16_t ChanneltoSet = 0;
bool Connected = false;
File LogFileNumber;
bool LogFileOpen = false;
char LogWriteName[40] = ""; // B56: the LOGGER's own file (today's date); TextFileName is the viewer's (a chosen log, or a help text)
File LogWriteFile;
bool LogWriteOpen = false;
uint16_t BuddyControlled = 0; // Flags
bool BuddyHasAllSwitches = true;
double xPoints[CURVE_POINTS_MAX]; // (B118: up to nine)
double yPoints[CURVE_POINTS_MAX];
double xPoint = 0;
double yPoint = 0;
uint16_t ClickX;
uint16_t ClickY;
uint8_t SticksMode = 2;
uint8_t SavedSticksMode = 2;
// STICK MODES 1 TO 4 (Malcolm, 3 Dec 2026: Christoph in Germany flies mode 4 - "We support only one and two ... I wonder if we can add stick mode
// three and four. because there will be others I imagine who want this"). The board is wired ONE way (as for mode 1), and the four gimbal AXES have
// fixed places: axis 0 = the right stick's left-right (pin A0), 1 = the left stick's up-down (A1), 2 = the right stick's up-down (A2), 3 = the left
// stick's left-right (A3). Inputs 1 to 4 (0 to 3 here) are always aileron, elevator, throttle, rudder; the stick mode says which AXIS each is read from:
//     mode 1: aileron 0, elevator 1, throttle 2, rudder 3         mode 2: the two up-down axes change places (elevator 2, throttle 1)
//     mode 3: mode 1 with the two left-right axes changed over    mode 4: mode 2 with them changed over (aileron 3, rudder 0)
// What belongs to the AXIS goes with it: its pin, its sense (axes 0 and 1 read backwards: one gimbal is upside down - AnalogueReed), its trim lever
// (lever 1 to 4 = axis 0 to 3) and the place its trim is kept (Trims[bank][axis] while "Trim out" is as it comes). Modes 1 and 2 are, to the last
// number, what they were; a value that is not 2, 3 or 4 is mode 1, as it always was. (No table: nothing in RAM1.)
static inline bool SticksUpDownSwapped() { return SticksMode == 2 || SticksMode == 4; }
static inline bool SticksLeftRightSwapped() { return SticksMode == 3 || SticksMode == 4; }
static inline uint8_t StickAxis(uint8_t input) // the axis (0 to 3) input 0 to 3 is read from - and, the same sum, the input an axis feeds; any other number is itself
{
    if (input > 3)
        return input;
    if (input == 1 || input == 2)
        return SticksUpDownSwapped() ? 3 - input : input;
    return SticksLeftRightSwapped() ? 3 - input : input;
}
static_assert(TRIM1B == TRIM1A + 1 && TRIM2A == TRIM1A + 2 && TRIM2B == TRIM1A + 3 && TRIM3A == TRIM1A + 4 && TRIM3B == TRIM1A + 5 && TRIM4A == TRIM1A + 6 && TRIM4B == TRIM1A + 7,
              "the eight trim pins are in a row: ResetAllTrims (Trims.h) counts on it");
uint16_t AnalogueInput[PROPOCHANNELS] = {A0, A1, A2, A3, A6, A7, A8, A9};                 // default definition of first 8 PROPO Channels inputs // must fix the order for mode 2
uint8_t TrimNumber[8] = {TRIM1A, TRIM1B, TRIM2A, TRIM2B, TRIM3A, TRIM3B, TRIM4A, TRIM4B}; // These too can get swapped over later
uint8_t CurrentMode = NORMAL;
uint32_t MotorStartTime = 0;
uint32_t LastSeconds = 0;
uint32_t Secs = 0;
uint32_t MotorOnSeconds = 0;
uint32_t PausedSecs = 0;
uint32_t Mins = 0;
uint32_t Hours = 0;
uint32_t ModelNumber = 1;
uint32_t PreviousModelNumber = 1;
uint8_t ModelDefined = 0;
uint16_t MemoryForTransmtter = 0;                                                                          // SD space for transmitter
uint16_t OneModelMemory = 0;                                                                               // SD space for every model
uint32_t SDCardAddress = 0;                                                                                // Address on SD card (offset from zero)
uint8_t SwitchNumber[8] = {SWITCH0, SWITCH1, SWITCH2, SWITCH3, SWITCH4, SWITCH5, SWITCH6, SWITCH7};        // These can get swapped over later
uint8_t DefaultSwitchNumber[8] = {SWITCH0, SWITCH1, SWITCH2, SWITCH3, SWITCH4, SWITCH5, SWITCH6, SWITCH7}; // Default values
bool DefiningTrims = false;
bool TrimDefined[4] = {true, true, true, true};
char ModelName[40] = "Untitled";
uint16_t ScreenTimeout = 120; // Screen has two minute timeout by default
int LastLinePosition = 0;
uint8_t RXCellCount = 2;
bool JustHoppedFlag = true;
bool LostContactFlag = true;
uint32_t RecentPacketsLost = 0;

// *********************************** RX GPS ***************************************
float GPS_RX_Latitude = 0;
float GPS_RX_Longitude = 0;
float GPS_RX_Altitude = 0;
float GPS_RX_ANGLE = 0;
bool GPS_RX_FIX = 0;
uint8_t GPS_RX_Satellites = 0;
float GPS_RX_Speed = 0;
float GPS_RX_MaxSpeed = 0;
uint8_t GPS_RX_Hours = 0;
uint8_t GPS_RX_Mins = 0;
uint8_t GPS_RX_SECS = 0;
uint8_t GPS_RX_DAY = 0;
uint8_t GPS_RX_MONTH = 0;
uint8_t GPS_RX_YEAR = 0;
float GPS_RX_Maxaltitude = 0;
float GPS_RX_GroundAltitude = 0;
float GPS_RX_DistanceTo = 0;
float GPS_RX_CourseTo = 0;
float GPS_RX_MaxDistance = 0;
float RXModelVolts = 0;
float RXModelAltitude = 0;
float RXModelAltitudeBMP280 = 0;
float RXMAXModelAltitude = 0;
float GroundModelAltitude = 0;
float RXTemperature = 0;
float MaxAlt = 0;
char ModelTempRX[11] = {'0', 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0};
char ModelAltitude[31] = {'0', 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0};
char Maxaltitude[31] = {'0', 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0};
char ReceiverVersionNumber[20];
char TransmitterVersionNumber[20];
char ModelVolts[11] = {'0', 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0};
float RXVoltsPerCell = 0;
float TXVoltsTotal = 0;
File ModelsFileNumber;
Adafruit_INA219 ina219;
char SingleModelFile[40];
bool SingleModelFlag = false;
bool ModelsFileOpen = false;
extern bool LinkChangedUserData; // V1B (LinkMode.h): a file of the pilot's was replaced through the file link; nothing is saved until the restart
bool USE_INA219 = false;
bool BoundFlag = false;
bool Switch[8];
bool TrimSwitch[8];
uint8_t BankSwitch = BANKSWITCH;
uint8_t Autoswitch = Autoswitch;
uint8_t SafetySwitch = 0;
uint8_t BuddySwitch = 0;
uint8_t DualRatesSwitch = 0;

// **************************************************************************
//                Top switch Channel numbers                                   *
// **************************************************************************

// B33 (Malcolm, 5 Oct 2026: "Can we make that 5 to 16, I wonder? That would be complete!"): a switch can be the input of
// any channel from 5 to 16, not only 9 to 12. TopChannelSwitch[d] is the switch (1-8, 0 none) that is input device d + 4,
// i.e. channel d + 5: index 0 = channel 5 ... index 11 = channel 16. A switch on inputs 5-8 takes the place of the front
// switch or knob there. Channels 9-12 keep their four bytes of the transmitter block (Ch9_SW..Ch12_SW), the other eight
// live in the block's extension (TX_EXT_ADDR + 2 ..).
#define Ch9_SW 4
#define Ch10_SW 5
#define Ch11_SW 6
#define Ch12_SW 7
#define SWITCH_INPUTS 12 // input devices 5-16 (indices 4-15 of InPutStick's numbering) that a switch can be

uint8_t TopChannelSwitch[SWITCH_INPUTS] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
uint8_t TopChannelSwitchValue[SWITCH_INPUTS] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

// B32 (Malcolm, 5 Oct 2026: "Ideally, it should be possible to designate any of these eight to any of those functions"):
// EIGHT switches, not four. 1-4 are the top edge's (digital, two contacts each); 5-8 are the front four (the analogue inputs
// of channels 5-8, A6-A9, read as three positions from their calibration). Every job (Safety, Buddy, Banks, Bank 4 & Motor,
// Rates, Channel 9-12) goes through GetSwitchPosition(), which answers for all eight. Reversed flags for 5-8 live outside
// the transmitter block's checksummed sequence (TX_EXT_ADDR), so a models.dat written before B32 still loads.
bool SwitchReversed[8] = {false, false, false, false, false, false, false, false};
#define TX_EXT_ADDR 500                   // B32-B35: near the end of the TX block (TXSIZE 512, the sequence ends near 276): 500-501 two marker bytes, 502 switches 5-8 reversed (bits 0-3), 503-510 the switches of inputs 5-8 and 13-16
#define TX_EXT_MAGIC 0x5A
#define TX_EXT_MAGIC2 0xC3
#define TX_EXT_MAGIC3 0xC5 // B118: the curves' count and points followed the max range's bytes (read as a fallback)
#define TX_EXT_MAGIC4 0xC6 // B121: the curves' count and store (every point's height) follow the max range's bytes
#define TX_EXT_MAGIC9 0xC9 // B170: the mark - the record's content CRC, and the CRC it had when last backed up or restored (SDcard.h)
uint16_t FrontSwitchRaw[4] = {0, 0, 0, 0}; // B32: the front switches' readings, taken once a frame (only when a job uses one, or their page shows)
// B38 (Malcolm: a front switch's default marking should be its channel, "If anyone actually does select not used ... they
// should do nothing at all"): bits 0-3 = switches 5-8 marked Not used: the input of that channel sits at its centre. With
// no job and this bit clear, a front switch IS its channel's input, and the pages say "Channel 5" (to 8). Kept at
// TX_EXT_ADDR + 11.
uint8_t FrontSwitchUnused = 0;
// B41 (Malcolm, 6 Oct 2026: the Rotorflight editing "should go via Bluetooth rather than the current method"): the screen's
// Bluetooth pipe to the receiver. The screen says "ldrcpipe=<n>" (0 off, 1 joining, 2 ready, 3 failed); while it is ready,
// the Rotorflight parameter packets (IDs 9-21, 27-33) go to the screen as words ("ldrctx id,w1..w11") instead of the radio
// link, and the block being read comes back as "ldrctel ..." items into the same telemetry parser. Everything else - the
// pages, the values, the save and restore - is as it was. With no pipe, the radio link carries them as it always has.
uint8_t PipeState = 0;
bool PipeWanted = false;      // B44: the Rotorflight menu is open: the receiver is asked (parameter 36) to open its Bluetooth for the screen
uint32_t PipeAskedMs = 0;     // ... and asked again every few seconds while it stays open (PipeTick)
uint8_t FrontSwitchPos[4] = {0, 0, 0, 0};  // B32: their last positions (hysteresis: a reading near a threshold does not flicker)

uint32_t StartLocation = 0; // (B217: it was 16 bits wide, and a record's place in models.dat is more from slot 23 on - SDcard.h BanksSlotOld)
bool ValueSent = false;
uint8_t SwitchEditNumber = 0; // number of switch being edited
uint32_t ShowServoTimer = 0;
bool LastFourOnly = false;
uint8_t InPutStick[17] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};    // User defined stick inputs
uint8_t ChannelOutPut[17] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}; // User defined channel outputs
uint8_t InputTrim[4] = {0, 1, 2, 3};                                                // User defined trim inputs
uint8_t ExportedFileCounter = 0;
char TheFilesList[150][24];
uint16_t FileNumberInView = 0;
bool FileError = false;
uint32_t RangeTestStart = 0;
uint16_t RecentGoodPacketsCount = 0;
uint8_t SaveBank = 0;
bool FailSafeChannel[CHANNELSUSED + 1];
bool SaveFailSafeNow = false;
uint32_t FailSafeTimer;
uint16_t LogLineNumber = 0;
struct CD
{
    uint16_t ChannelBitMask = 0;
    uint16_t CompressedData[COMPRESSEDWORDS + 12]; // Much Bigger than needed for safety
};
CD DataTosend;

struct CD2
{
    uint16_t ID = 0;
    uint16_t word[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
};
CD2 Parameters;
uint8_t SizeOfParameters = sizeof(Parameters);

struct CD_buddy
{
    uint16_t ChannelBitMask = 0;
    uint16_t CompressedData[20]; // 40 bytes ... far too big
};
uint16_t RawDataIn[21]; //  21 x 16 BIT words

CD_buddy DataReceived;

uint16_t SizeOfDataTosend = sizeof(DataTosend);
uint8_t SizeOfCompressedData = sizeof(DataTosend.CompressedData);

uint32_t Inactivity_Timeout = INACTIVITYTIMEOUT;
uint32_t Inactivity_Start = 0;
tmElements_t tm;
char TxName[40] = "Unknown";
uint32_t LastTimeRead = 0;
uint32_t LastScanButtonCheck = 0;

uint32_t LastShowTime = 0;
uint8_t MacAddress[8] = {0, 0, 0, 0, 0, 0, 0, 0};
uint8_t MasterMacAddress[8] = {0, 0, 0, 0, 0, 0, 0, 0};
uint8_t BuddyMacAddress[8] = {0, 0, 0, 0, 0, 0, 0, 0};
uint8_t ErrorState = 0;
uint16_t XtouchPlace = 0; // Clicked X
uint16_t YtouchPlace = 0; // Clicked Y

// changing these four valiables controls LED blink and speed

bool LedIsBlinking = false;
float BlinkHertz = 6;

bool LedWasGreen = false;
bool LedWasRed = false;
char ThisRadio[6] = "0 ";
uint8_t LastRadio = 0;
uint8_t NextChannel = 0;
bool WirelessBuddy = false;
bool BuddyPupilOnWireless = false;
bool WasBuddyPupilOnWireless = false;
bool BuddyMasterOnWireless = false;
uint8_t CurrentBuddyState = 0;
float Qnh = 1009; // pressure at sea level here
uint16_t LastModelLoaded = 0;
uint16_t LastFileInView = 0;
uint8_t MinimumGap = 75;
int RecentStartLine = 0; // we need the signed version
char RecentTextFile[30];
bool LogRXSwaps = false;
bool ThereIsMoreToSee = false;
bool UseLog = false;
uint8_t Gsecond;   // = tm.Second; // 0-59
uint8_t Gminute;   // = tm.Minute; // 0-59
uint8_t Ghour;     // = tm.Hour;   // 0-23
uint8_t GweekDay;  // = tm.Wday;   // 1-7
uint8_t GmonthDay; // = tm.Day;    // 1-31
uint8_t Gmonth;    // = tm.Month;  // 1-12
uint8_t Gyear;     // = tm.Year;   // 0-99
bool GPSTimeSynched = false;
short int DeltaGMT = 0;

uint16_t TrimMultiplier = 5; // By how much to multiply trim
uint8_t DateFix = 0;
uint16_t BackGroundColour = 214;
uint16_t ForeGroundColour = White;
uint16_t HighlightColour = Yellow;
uint16_t SpecialColour = Red;
bool Reconnected = false;
uint8_t LowBattery = LOWBATTERY;
uint16_t SbusRepeats = 0;
bool RXVoltsDetected = false;
uint16_t RadioSwaps = 0;
uint16_t RX1TotalTime = 0;
uint16_t RX2TotalTime = 0;
uint16_t RX3TotalTime = 0;
uint8_t AudioVolume = 50;
uint32_t WarningTimer = 0;
uint32_t ScreenTimeTimer = 0;
bool ScreenIsOff = false;
uint8_t Brightness = 100;
bool UseVariometer = false;
bool PlayFanfare = true;
bool TrimClicks = true;
bool SpeakingClock = true;
bool ClockSpoken = false;
bool ClockSpoken1 = false;
bool AnnounceBanks = true;
bool AnnounceConnected = true;
bool CopyTrimsToAll = true;
uint16_t ReversedChannelBITS = 0; // 16 BIT for 16 Channels
uint16_t SavedLineX = 12345;
uint8_t ReConnectChannel = 0;

bool ShowVPC = false;
short int TxVoltageCorrection = 0;
short int RxVoltageCorrection = 0;
uint16_t ServoCentrePulse[11] = {1500, 1500, 1500, 1500, 1500, 1500, 1500, 1500}; // 11 channels for servo centre pulse
uint16_t ServoFrequency[11] = {50, 50, 50, 50, 50, 50, 50, 50, 50, 50, 50};       // 11 channels for servo frequency
uint8_t LEDBrightness = DEFAULTLEDBRIGHTNESS;                                     // 0-255
uint8_t PowerOffWarningSeconds = 2;
uint8_t ConnectionAssessSeconds = 1;
uint32_t PreviousPowerOffTimer = 0;
bool ModelIdentified = false;
extern uint32_t MacHalfSeen[2];   // B73: transceiver.h - the ID's halves as last heard, taken only when heard twice the same
extern uint8_t MacHalfStable;
bool ModelMatched = false;
bool ModelMatchFailed = false;
bool AutoModelSelect = true;
uint32_t TrimTimer = 0;
uint32_t LastPassivePacketTime = 0;

union uMacReceived
{
    uint64_t Val64 = 0;
    uint32_t Val32[2];
    uint8_t Val8[8]; // Model's Mac address just obtained from model
} ModelsMacUnion;

union uMacStored
{
    uint64_t Val64 = 0;
    uint32_t Val32[2];
    uint8_t Val8[8]; // Model's Mac address that had been saved on disk
} ModelsMacUnionSaved;
bool MotorEnabled = false;
bool SendNoData = false;
// B211 (the eleventh review, 15 Nov 2026; released code had it): THE MODEL IN THIS BOARD'S MEMORY IS NOT THE PILOT'S JUST NOW - one is being read from
// the card (SDcard.h ReadOneModel holds this for as long as it reads). A wait that flies the model (Utilities.h DelayWithDog: the sticks read, the
// channels worked out from the model in memory, a packet sent) flies nothing while this is set: ReadOneModel itself waits when the models file is
// not open - 100 ms behind each opening (SDFiles.h OpenModelsFile), and 300 ms between the two tries when the first one failed: half a second at
// most - with the model before it still in memory (another slot's, where a list of all the models is being made), its mixes already set aside.
// The receiver holds what it had for that time. Counted, not set: a hold inside a hold ends with the outer one.
// (The twelfth review: and THE POWER BUTTON IS NOT LOOKED AT while this is set - its first press saves "the model": main.cpp CheckPowerOffButton.)
uint8_t ModelMemoryBusy = 0;
struct ModelMemoryHold
{
    ModelMemoryHold() { ++ModelMemoryBusy; }
    ~ModelMemoryHold() { --ModelMemoryBusy; }
};
bool ReceiverUpdateQuiet = false; // V1B: the transmitter is silent on purpose while the receiver updates itself (RxUpdate.h)
uint8_t RxUpdWantMaj = 0, RxUpdWantMin = 0; // V1B: the receiver release ordered (parameter 35, RxUpdate.h)
uint16_t RxUpdWantMinimus = 0;
void RxHeardRelease(uint32_t code);   // RxUpdate.h: ack item 39
void RxHeardUpdateWord(uint32_t word); // RxUpdate.h: ack item 40
bool MotorWasEnabled = false;
uint8_t MotorChannel = 2;
uint8_t MotorChannelZero = 30;
uint8_t MaxRangeNarrow = 0; // B113: this model's max range - 0: 500 to 2500, 1: 945 to 2055 (kept right after its record's checksum: SDcard.h ReadModelExtension; B114)
#define RANGE_NARROW_LO 945     // B113: the narrow max range, even about 1500 (+- 555)
#define RANGE_NARROW_HI 2055
bool UseMotorKill = true;
bool SafetyON = false;
uint8_t BuddyState = BUDDY_OFF; // three possible states now. BUDDY_OFF, BUDDY_NUDGE, BUDDY_ON
bool SafetyWasOn = false;
u_int8_t WarningSound = BATTERYISLOW;
float StopFlyingVoltsPerCell = 0;
uint16_t SFV = 0; // =StopFlyingVoltsPerCell * 100
bool NewCompressNeeded = true;
uint32_t FileCheckSum = 0;
bool DoingCheckSm = false;
// B170 (Malcolm, 2 Nov 2026: a model "edited since then but not backed up yet ... displayed in another colour, say orange, in
// order to warn the user"): a model's CONTENT CRC is made as its record is written - every byte of the checked sequence as
// SDUpdate* writes it (ModelCrcByte, SDcard.h), then the extension's content in one canonical form (SaveModelExtension) - and
// kept after the record, with the CRC the content had when the model was last backed up or restored: the mark, 0x5A 0xC9.
// The two differing = changed since its backup: the Models page shows the name in orange (LoadModelSelector, screen 1.11.157).
bool ModelCrcOn = false;           // SaveOneModel is writing: fold the bytes
uint32_t ModelCrcAcc = 0xFFFFFFFF; // the CRC-32 being made
uint32_t ModelContentCrc = 0;      // the model in memory: its record's content CRC as last saved or read
uint32_t ModelBackupCrc = 0;       // ... the content CRC when it was last backed up or restored (0: never)
uint32_t ModelBackupEpoch = 0;     // ... when that was (seconds since 1970; 0 unknown)
uint32_t ModelEditedEpoch = 0;     // B212: when the model's content last CHANGED (this clock's seconds since 1970; 0 not known) - SDcard.h, at MODEL_EDITED_LEN
bool MarkBackedUp = false;         // the save in hand IS a backup or a restore: the mark follows the content
bool RecursedAlready = false;
bool TXLiPo = false;
uint8_t CurrentPoint = 1;
bool UseDualRates = false;
uint8_t Drate1 = 100;
uint8_t Drate2 = 75;
uint8_t Drate3 = 50;

uint8_t DualRateChannels[8] = {1, 2, 4, 0, 0, 0, 0, 0};
uint8_t DualRateRate[BANKS_USED + 1]; // (the Rates page: bank N uses rate X; B130: six)
uint8_t DualRateValue = 100;
uint16_t CurveDots[CURVE_POINTS_MAX]; // the points of the channel being worked out, with its rate (GetCurveDots)
uint8_t CurveDotsN = 5;               // B118: how many of them
char Confirmed[2];
char NewFileBuffer[MAXFILELEN];
uint16_t NewFileBufferPointer = 0;
bool TimerDownwards = false;
uint16_t TimerStartTime = 5 * 60;
bool TimesUp = false;
uint8_t CountDownIndex = 0;
uint8_t MacrosBuffer[MAXMACROS][BYTESPERMACRO]; // macros' buffer
uint32_t MacroStartTime[MAXMACROS];
uint32_t MacroStopTime[MAXMACROS];
uint8_t PreviousMacroNumber = 1;
bool UseMacros = false;
uint8_t ScanSensitivity = 42;
uint8_t CurrentChannel = 0;
uint8_t PupilIsAlive = 0;
uint8_t MasterIsAlive = 0;
bool VersionsCompared = false;
uint32_t LedGreenMoment = 0;
bool ReconnectingNow = true;
uint32_t LastHopTime = 0; //  Time of last hop
uint16_t ParametersToBeSent[PARAMETER_QUEUE_MAXIMUM + 1];
uint8_t ParametersToBeSentPointer = 0;
bool UsingDefaultPipeAddress = true;
bool DontChangePipeAddress = false;
bool LastAutoModelSelect = false;
bool LastCopyTrimsToAll = false;
uint8_t OldRate = 0;
bool ForceVoltDisplay = false;
float MaxRateOfClimb = 0;
uint16_t LastConnectionQuality = 0;
uint8_t RadioNumber = 0;

bool VersionMismatch = false;

char ParaNames[28][30] = {
    "FailSafe positions", // 1
    "QNH",                // 2
    "Mark Location",      // 3
    "PID Values",         // 4
    "Kalman Values",      // 5
    "Servo Frequencies",  // 6
    "Servo Pulse Widths", // 7
    "Gear Ratio",         // 8
    "READ PIDs",          // 9
    "SET PIDs 1-6",       // 10
    "SET PIDs 7-12",      // 11
    "READ RATES",         // 12
    "SET 6 RATES",        // 13
    "SET 7 RATES",        // 14
    "READ ADV RATES",     // 15
    "SET 8 ADV RATES",    // 16
    "SET 7 ADV RATES",    // 17
    "READ ADV PIDs",      // 18
    "SET 9 ADV PIDs",     // 19
    "SET 9* ADV PIDs",    // 20
    "SET 8  ADV PIDs",    // 21
    "Bank Change",        // 22
    "Rates Change",       // 23
    "NOT USED",           // 24
    "INHIBIT TELEMETRY",  // 25
    "ENABLE TELEMETRY",   // 26

};
uint16_t ScreenData[50];
uint16_t AverageFrameRate = 0;
uint64_t TotalFrameRate = 0;
uint32_t FrameRateCounter = 0;
char TextFileName[40];
char MOD[10];
char Mfiles[10];
int LastTrim[BANKS_USED + 1][CHANNELSUSED + 1]; // (B211, the thirteenth review: it was [5][17], from the days of four banks - and is indexed by the bank. In bank 5 or 6
                                                //  UpdateTrimView and BankHasChanged wrote past its end: over the moment the link came up, and into the screen's receive buffer)
char RXOptionsView[] = "page RXOptionsView";
char pFhssView[] = "page FhssView";
char pDataView[] = "page DataView";
char pSwitchesView[] = "page SwitchesView";
char pInputsView[] = "page InputsView";
char pOptionsViewS[] = "page OptionsView";
char pMixesView[] = "page MixesView";
char pTypeView[] = "page TypeView";
char pFailSafe[] = "page FailSafeView";
char pModelsView[] = "page ModelsView";
char pRXSetupView[] = "page RXSetupView";
char pModelsIDView[] = "page IDsStartView";
char pCalibrateView[] = "page CalibrateView";
char pSubTrimView[] = "page SubTrimView";
char pAudioView[] = "page AudioView";
char pColoursView[] = "page BackGroundView";
char pSticksView[] = "page SticksView";
char pGraphView[] = "page GraphView";
char pTXSetupView[] = "page TXSetupView";
char pBuddyChView[] = "page BuddyChView";
char pBuddyView[] = "page BuddyView";
char pOptionView2[] = "page OptionView2";
char pFrontView[] = "page FrontView";
char pPongView[] = "page PongView";
char pTXModule[] = "page TXModuleView";
char pTrimDefView[] = "page TrimDefView";
char pTrimView[] = "page TrimView";
char pLogView[] = "page LogView";
char pGPSView[] = "page GPSView";
char pPopupView[] = "page PopupView";
char pBlankView[] = "page BlankView";
char pGapsView[] = "page GapsView";
char pSplashView[] = "page SplashView";
char pRXSetup1[] = "page RXOptionsView";

int Previous_Current_Y = 0; // for scrolling log file
int Max_Y = 666;
uint32_t NextionReturn = 0;
bool ReadingaFile = false;
bool FirstGPSfix = true;
uint32_t RXSuccessfulPackets = 0;
uint32_t TotalPacketsAttempted = 0;
float RateOfClimb = 0;
char NextionCommand[MAXNEXTIONCOMMANDLENGTH];
char WarnNow[] = "vis Warning,1";
char WarnOff[] = "vis Warning,0";
bool BatteryWarningShown = false; // V1B B24: the front page's Warning box says "Battery LOW" (the ESC temperature waits)
uint32_t PowerCountdownShownAt = 0; // V1B B24: when "TURN OFF?! n" was last written into StillConnected (the current waits while the power button is held)
char Warning[] = "Warning";
bool ButtonUpSinceBoot = false;   // B95: the power button has been let go at least once since switch-on; until then a press cannot switch off (a hold from switch-on enables binding, however long)
uint32_t VolumeRestoreAt = 0;     // B95: when the pilot's volume comes back after the binding announcement (0 = nothing to put back)
uint32_t CurrentWarningShownAt = 0; // B02: when "Current too high!" went into the front page's Warning box (0 = not showing)
bool SD_Card_Exists = false;
char err_MotorOn[] = " MOTOR IS ON! ";
uint8_t VariometerBank = 3;
uint16_t VariometerThreshold = 400; // 400 fpm
uint16_t VariometerSpacing = 125;   // 125 fpm
bool Variometer_InitDone = false;
bool BindingEnabled = false; // This is used to enable binding
uint8_t Connect_MMmsg = 0;
uint8_t Buddy_Low_Position = 0;
uint8_t Buddy_Mid_Position = 1;
uint8_t Buddy_Hi_Position = 2;

bool ParamPause = true;
bool First_RPM_Data = true;
uint32_t RotorRPM = 0;
uint32_t Max_RotorRPM = 0;
char Max_Rotor_RPM[10];

uint32_t GapSum = 0;
uint32_t GapLongest = 0;
uint32_t GapShortest = 1000;
uint32_t GapStart = 0;
uint32_t ThisGap = 0;
uint32_t GapAverage = 0;
uint32_t GapCount = 0;
uint32_t GapsNotCountedSafety = 0; // B168: gaps left out of the statistics because they began with the safety on (a Rotorflight model with an arming channel): said on the Gaps page
uint32_t GapsNotCountedSaving = 0; // B168: ... because the V2 receiver was saving flight data

uint32_t GapSets[11] = {0};
uint8_t GapPercentages[11] = {0};
const uint16_t GapThesholds[11] = {0, 4, 8, 10, 12, 15, 25, 50, 100, 250, 500};
uint32_t MaxBin = 100;
uint32_t PrevGapSets[11] = {0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff};
float Battery_Amps = 0;
float Max_Battery_Amps = 0;
float Battery_mAh = 0;
uint8_t Receiver_type = 0;
char Rx_type[7][30] = {"Unknown", "TRX:1 PWM:8", "TRX:2 PWM:8", "TRX:2 PWM:11","TRX:1 V2","TRX:2 V2","TRX:3 V2"};
float ESC_Temp = 0;
float Max_ESC_Temp = 0;
char ESC_Temperature[10];
char MAX_ESC_Temperature[10];
char PID_Labels[17][4] = {"n0", "n1", "n2", "n3", "n4", "n5", "n6", "n7", "n8", "n9", "n10", "n11", "n12", "n13", "n14", "n15", "n16"};
bool PIDS_Were_Edited = false;
bool GOVS_PROFILE_Were_Edited = false;
bool PIDS_Advanced_Were_Edited = false;
bool GOVS_GLOBAL_Were_Edited = false;
bool Rates_Were_Edited = false;
bool Rates_Advanced_Were_Edited = false;
float GearRatio = 10.3;
uint8_t ArmingChannel = 0;
uint32_t TXBuildAge;
uint32_t RXBuildAge;
bool AgeGapChecked = false;
bool BankCheckIsNeeded = false;

bool BlockBankChanges = false; // used to block bank changes when Param go to or from Nexus
uint8_t ScreenEventArg = 0;    // B105: the top byte of the screen's last 24-bit code word (a slider's place; 0: none sent)
bool RfLeaveAfterSave = false; // B102: OK's "Save now?" - the page closes once its save has worked (Utilities.h RfSaveFirst)
int RfLeaveView = -1;
void (*RfLeaveFn)() = nullptr;
bool GetSaveOrDiscard(char *goback, char *Prompt);
void RfSavedThenLeave(int view);
bool RfSaveFirst(const char *page, const char *what, void (*save)(), void (*leave)(), bool *edited);
bool RfLeaveNotRead(char *msg); // B211: RF_SaveNow.h - a page whose READ failed is left (its box first)
void BankCheck(bool rates, int want, void (*then)(), const char *page); // B102: PipeHttp.h
uint8_t BackGroundSelection = 1;
char SearchFile[80]; // used for searching files on SD card after adding path to filename

#define MAX_PID_WORDS 12            // 24 bytes
#define MAX_RATES_BYTES 13          // 13 bytes
#define MAX_RATES_ADVANCED_BYTES 15 // 15 bytes
#define MAX_PIDS_ADVANCED_BYTES 26  // 26 bytes (Total = 78 bytes)

char RatesWindows[MAX_RATES_BYTES][5] = {"t10", "tn0", "tn1", "tn2", "tn3", "tn4", "tn5", "tn6", "tn7", "tn8", "tn9", "tn10", "tn11"};
bool LinkRatesToBanks = false;

// **********************************************************************************************************************************
// **********************************  Area & namespace for FHSS data ************************************************************
// **********************************************************************************************************************************

namespace FHSS_data
{
    uint8_t Used_Recovery_Channels[3] = {15, 71, 82}; // channels 15, 71, 82 are used for recovery

    uint8_t FHSS_Channels[83] = {51, 28, 24, 61, 64, 55, 66, 19, 76, 21, 59, 67, 15, 71, 82, 32, 49, 69, 13, 2, 34, 47, 20, 16, 72, // UK array
                                 35, 57, 45, 29, 75, 3, 41, 62, 11, 9, 77, 37, 8, 31, 36, 18, 17, 50, 78, 73, 30, 79, 6, 23, 40,
                                 54, 12, 80, 53, 22, 1, 74, 39, 58, 63, 70, 52, 42, 25, 43, 26, 14, 38, 48, 68, 33, 27, 60, 44, 46,
                                 56, 7, 81, 5, 65, 4, 10, 0};

    uint8_t *FHSSRecoveryPointer = Used_Recovery_Channels;
    uint8_t *FHSSChPointer = FHSS_Channels; // pointer for channels array
    uint8_t NextChannelNumber = 0;
    uint8_t PaceMaker = PACEMAKER; // now signed variables are used

} // namespace FHSS_data

/* ************************************* AckPayload structure ******************************************************

 * This first byte "Ack_Payload_byte[0]" defines what all the other bytes mean, AND ...
 * the highest BIT of Ack_Payload_byte[0] means ** HOP TO NEXT CHANNEL A.S.A.P. (IF ON) **
 * the lower 7 BITs then define the meaning of the remainder of the ackpayload bytes
 */
#define PAYLOADSIZE 6
struct Payload
{
    uint8_t Ack_Payload_byte[PAYLOADSIZE];
};
Payload AckPayload;

struct spd // Special Packet Data for Wireless Buddy functions
{
    uint8_t Command[2];
    uint64_t ModelID;
    uint8_t MasterPaceMaker;
    uint8_t Channel = QUIETCHANNEL;
};
spd SpecialPacketData; // longer version
bool MasterIsInControl = true;
bool NeedToRecover = false;
uint8_t ChannelSentLastTime = 0; // The old channel number
uint8_t Index = 82;

uint16_t PID_Values[MAX_PID_WORDS];
uint16_t PID_Boost_Values[3];
uint16_t PID_HSI_Offset_Values[2];
uint8_t Rate_Values[MAX_RATES_BYTES];
uint8_t Rate_Advanced_Values[MAX_RATES_ADVANCED_BYTES];
uint8_t PID_Advanced_Values[MAX_PIDS_ADVANCED_BYTES];

uint16_t Saved_PID_Values[MAX_PID_WORDS + 5][BANKS_USED]; // (B130: six banks)
uint8_t Saved_Rate_Values[MAX_RATES_BYTES][BANKS_USED];
uint8_t Saved_Rate_Advanced_Values[MAX_RATES_ADVANCED_BYTES][BANKS_USED];
uint8_t Saved_PID_Advanced_Values[MAX_PIDS_ADVANCED_BYTES][BANKS_USED];

uint16_t PID_Send_Duration = 0;
uint16_t PID_Advanced_Send_Duration = 0;
uint16_t RATES_Send_Duration = 0;
uint16_t Rates_Advanced_Send_Duration = 0;

uint32_t PID_Start_Time = 0;

uint32_t GOV_Start_Time = 0;
uint32_t GOV_Global_Start_Time = 0;
uint32_t GOV_Send_Duration = 0;
uint32_t GOV_Config_Send_Duration = 0;

uint32_t PID_Advanced_Start_Time = 0;
uint32_t RATES_Advanced_Start_Time = 0;
uint32_t RATES_Start_Time = 0;
bool Reading_PIDS_Now = false;
bool Reading_PIDS_Advanced_Now = false;
bool Reading_RATES_Now = false;
bool Reading_RATES_Advanced_Now = false;
bool Reading_GOV_Now = false;
bool Reading_GOV_Config_Now = false;
// B211 (the eighteenth and nineteenth reviews): A PAGE'S READ IS OVER WHEN ANOTHER PAGE'S READ BEGINS. Each of the six pages keeps its flag up for
// its whole window (2.5 s; Governor global 4 s) so that a second telling of its block still lands, and transceiver.h BlockItemSeen gives a set to
// the FIRST flag in its chain (PIDs, PID +, Governor global, Governor, then Rates and Dynamics): a flag left up took the NEXT page's set -
// Governor global, OK, Rates inside four seconds: the Rates numbers came, right, and every edit was refused, for good on that visit (and so the
// Governor page behind Governor global, in the released firmware). EACH PAGE, AS IT ASKS FOR ITS OWN BLOCK, PUTS THE OTHERS' FLAGS DOWN - there,
// and nowhere else: the bank switch's block that a read holds (BlockBankChanges) is freed by the END of a flag that is UP (its set come, its
// window over: the page's Hide routine), so a flag may only be put down where another read takes the block over. (The nineteenth review: put
// down at the MENU, nothing freed the block - the bank switch dead for five seconds and more.)
inline void RfOtherReadsOver() { Reading_PIDS_Now = Reading_PIDS_Advanced_Now = Reading_RATES_Now = Reading_RATES_Advanced_Now = Reading_GOV_Now = Reading_GOV_Config_Now = false; }
bool PIDS_Loaded = false;    // B40: the PIDs page's set came whole (or the model file's copy shows): edits may be saved
bool GOV_Loaded = false;     // B41: the same for the Governor (bank) page
bool RATES_Loaded = false, RATES_ADV_Loaded = false, PIDS_ADV_Loaded = false; // B211 (released code had it): the same for the Rates, Advanced rates and Advanced PIDs
                             // pages. They had no such rule: a read that ended with nothing, or a part, left Save open on the numbers of the set BEFORE - another
                             // rate's, another bank's - under the new one's name; one edit and Save sent those into the flight controller.
bool RfValueWasCut = false;  // B07: a typed Rotorflight value was too big for its byte and was cut (RF_Rates.h RfByteOf)
char NextionMissedBox[12] = {0};   // B187: the first box a save gathering found unanswered
bool NextionMissedNoNumber = false; // B211: ... and it DID answer - with a text that is no number (Nextion.h TextMustBeNumber): what is said of it says so
bool NextionSettledOk = false;     // B187: RfGatherStart heard the screen answer "sendme"
bool NextionTextMissed = false;     // B152: a GetText the screen never answered - a page gathering its boxes for a save must stop (RfFieldsMissed)
uint32_t BoxesLost = 0;             // B211: the page boxes asked for that had NO ANSWER - counted, never cleared (Nextion.h, NO ANSWER IS NOT A NUMBER)
uint32_t BoxesLostAtWork = 0;       // ... and that count as the button's work now in hand began (Utilities.h CheckForNextionButtonPress; Nextion.h WorkLostABox)
extern uint8_t ModalWaits;          // (Utilities.h: the questions that wait for an answer)
char BoxLostName[24] = {0};         // ... and the last of them
bool BoxLostNoNumber = false;       // ... which answered with a text that is no number (Nextion.h TextMustBeNumber; LogFiles.h NoteBoxesLost says so)
uint32_t NextionReplyWaitMs = 100;  // B152: how long CollectReply waits for the screen - 400 ms round a get (GetText, getvalue), 100 otherwise
bool HelpTookRead = false;   // B19: Help was tapped while a Rotorflight page was still reading - or (B211, e101b) while a bank page's save held the bank switch: read again on return
uint16_t BlockSeen = 0;   // B79: the items of the block being read that have come (transceiver.h BlockItemSeen); cleared when a block is asked for
bool BlockShown = false;  // B81: the set came whole and the Loading message went (once per ask)
uint32_t FcBankAskAt = 0, FcBankAskAt2 = 0;   // B82: when to ask the flight controller which bank it is on (PipeHttp.h FcBankTick)

uint8_t GovWritePayload[GOV_ACK_PAYLOAD_SIZE] = {0};
uint8_t GovAckPayload[GOV_ACK_PAYLOAD_SIZE] = {0};
uint8_t Saved_GOV_Config_Values[GOV_CONFIG_PAYLOAD_SIZE] = {0};

char Rate_Types[7][16] = {"0 - NONE", "1 - BETAFLIGHT", "2 - RACEFLIGHT", "3 - KISS", "4 - ACTUAL", "5 - QUICKRATES", "6 - ROTORFLIGHT"};   // (15 Oct: the phone app's Rates type words)

const float FactorTableRF2_2[13] = {1, 10, 10, .01, 10, 10, .01, 10, 10, .01, .25, .25, .01}; // Factors for RATES in RF V2.2 (0th element not used)
const float FactorTableRF2_3[13] = {1, 5, 1, 1, 5, 1, 1, 5, 1, 1, .125, 1, 1};                // Factors for RATES in RF V2.3 (0th element not used)

uint8_t RotorFlight_V = 0;           // 0 = NO RF, 1 = RF v2.2, 2 = RF v2.3
float RotorFlight_Version = 0;       // none, V2.2, V2.3 for display only
float RFVersions[3] = {0, 2.2, 2.3}; // for display only

// ARMRULE-BEGIN (dev/test_armrule)
// B209 (Malcolm, 11 Nov 2026): "When Rotorflight is NOT detected, and was not detected at last connection (if not yet
// connected) arming channel should be entirely ignored. No gaps should be ignored - the arming channel is never forced high
// or low. And any other arming channel functions are not needed."
// So EVERYTHING about the arming channel asks ArmingManaged(): the safety driving it (FixArmingChannel), gaps begun with
// the safety on left out of the count (CheckGap), "Model is armed" (ModelSeemsArmed), not connecting with the safety off
// (SafetyHoldUpdate), "ARMING ON!!" in the red box, the calibration notes leaving it out. It is true when the receiver has
// said Rotorflight in this session, or said it at the last connection (the model file's flag, as loaded) - until then a
// model is "not yet connected". Within a session it never goes from true to false: a receiver whose flight controller has
// not answered IT says 0 (B46), and a Rotorflight heli must not lose its arming in the middle of a session - or in the air.
// What the file keeps for the NEXT time is this session's answer (RfRecordValue): Rotorflight if it was said; none after
// RF_NONE_AFTER_S seconds connected hearing only "none"; otherwise what the file held. The power-off countdown saves it.
bool RfSaidThisSession = false;            // the receiver said Rotorflight (1 or 2) since this model was chosen
uint8_t RfSaidValue = 0;                   // ... and which (the last it said)
uint8_t RfAtStart = 0;                     // the file's flag when the session began: "detected at the last connection"
uint8_t RfInFile = 0;                      // what the file holds now (as read, or as last written)
uint16_t RfNoneSecs = 0;                   // seconds connected this session with answers heard and none of them Rotorflight
uint8_t RfAnswers = 0;                     // item-31 answers heard this session (stops at 255)
uint32_t RfSessionModel = 0xFFFFFFFF;      // the model the session is about (none at power-up)
const uint16_t RF_NONE_AFTER_S = 30;
bool ArmingManaged() { return RotorFlight_V && ArmingChannel >= 1 && ArmingChannel <= CHANNELSUSED; }
uint8_t RfRecordValue()
{
    if (RfSaidThisSession)
        return RfSaidValue;
    if (RfAnswers && RfNoneSecs >= RF_NONE_AFTER_S)
        return 0;
    return RfInFile;
}
// ReadOneModel, with the flag it read. The CURRENT model's first read begins its session; a re-read of the same model
// (after a calibration, a buddy session, a search through the models) keeps what this session knows. Another model read
// for a moment (lists, copies) is its own data, as before.
uint8_t RfFlagAfterRead(uint32_t mnum, uint8_t fromFile)
{
    if (fromFile > 2)
        fromFile = 0;
    if (mnum != ModelNumber)
        return fromFile;
    if (RfSessionModel != mnum)
    {
        RfSessionModel = mnum;
        RfSaidThisSession = false;
        RfSaidValue = 0;
        RfAtStart = fromFile;
        RfNoneSecs = 0;
        RfAnswers = 0;
        RfInFile = fromFile;
        return fromFile;
    }
    RfInFile = fromFile;
    return RfSaidThisSession ? RfSaidValue : RfAtStart;
}
// SaveOneModel: the byte to write for model mnum (the session's answer for the current model, else what RAM holds).
uint8_t RfFlagToSave(uint32_t mnum)
{
    if (mnum != ModelNumber || RfSessionModel != mnum)
        return RotorFlight_V;
    RfInFile = RfRecordValue();
    return RfInFile;
}
void RfAnswer(uint8_t v) // the receiver's item 31, already range-checked
{
    if (RfAnswers < 255)
        ++RfAnswers;
    if (v)
    {
        RfSaidThisSession = true;
        RfSaidValue = v;
    }
}
void RfRecordTick(bool connected) // once a second
{
    if (connected && RfAnswers && !RfSaidThisSession && RfNoneSecs < 65535)
        ++RfNoneSecs;
}
// ARMRULE-END

// RFMAP-BEGIN (dev/test_jobs)
// B210 (11 Nov 2026, readying arming on channel 5 for ExpressLRS): Rotorflight's CHANNEL MAP - MSP 64, 8 bytes: the
// receiver channel (0-based) feeding roll, pitch, yaw, collective, throttle, AUX1, AUX2, AUX3; past those eight a channel
// is itself. AUX1 is channel 6 only by DEFAULT: with the arm switch on channel 5 (map AECR1T23) it is channel 5, and the
// Switches and knobs page and Check my setup counted "AUX n = channel n + 5" - naming, moving and checking the wrong
// channel (the throttle's, for the arm switch). Read with the switches (RF_Switches.h) and by the check (RF_Check.h);
// none read, or not a whole one (the eight channels 0-7, each once): the default.
uint8_t RfMap[8];
uint8_t RfMapLen = 0;
bool RfMapTake(const uint8_t *b, int n)
{
    RfMapLen = 0;
    if (!b || n < 8)
        return false;
    uint8_t seen = 0;
    for (int f = 0; f < 8; ++f)
    {
        if (b[f] > 7 || (seen & (1u << b[f])))
            return false;
        seen |= (uint8_t)(1u << b[f]);
    }
    memcpy(RfMap, b, 8);
    RfMapLen = 8;
    return true;
}
int RfAuxCh(int aux) // AUX index (0 = AUX1) -> channel 1..16; 0 = none of ours
{
    if (aux < 0)
        return 0;
    const int f = 5 + aux;
    const int raw = (f < RfMapLen) ? RfMap[f] : f;
    return raw < CHANNELSUSED ? raw + 1 : 0;
}
int RfChAux(int ch) // channel 1..16 -> AUX index; -1 = a stick, the throttle, or none
{
    for (int a = 0; a < CHANNELSUSED - 5; ++a)
        if (RfAuxCh(a) == ch)
            return a;
    return -1;
}
// RFMAP-END

char ModelImageFileName[9];
bool Armed = false;
bool Wait_for_Advanced_Rates_to_Be_Sent_Too = false;
uint16_t Max_Safe_Amps = 0;
bool Force_Early_Sound = false;
// *********************************************** END OF GLOBAL DATA ***************************************************************

#endif
