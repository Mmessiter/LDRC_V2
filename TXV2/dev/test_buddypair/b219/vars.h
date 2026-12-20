static bool ElrsOn = false;      // the module is this model's link: this driver runs, and LDRC's radio says nothing
static bool ElrsAirSeen = false;    // the safety has been seen off (or the motor switch on) and the ground has not stood since
static bool ElrsGroundSeen = false; // ... and since then it has been seen on, without a break, from ElrsGroundMs
static uint32_t ElrsGroundMs = 0;
static bool ElrsLdrcHeld = false;      // an LDRC model has been connected and may still be flying
static uint32_t ElrsLdrcSeenMs = 0;    // when LDRC last had a model (while held)
static bool ElrsSetupDone = false;
