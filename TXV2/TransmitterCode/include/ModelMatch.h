// This file is used to compare the model ID with the saved model ID. If the model ID is not found, it will NOT display a warning message.

#include <Arduino.h>
#include "1Definitions.h"
#ifndef MODEL_MATCH_H
#define MODEL_MATCH_H

//****************************************************************************************/

#define MACS_MATCHED (ModelsMacUnion.Val64 == ModelsMacUnionSaved.Val64)

#ifdef ELRS_TEST
// AN LDRC RECEIVER WHOSE ID NO LDRC MEMORY HOLDS IS NOT CONNECTED UNDER A MEMORY SET TO ELRS, and its ID is not stored in one (3 Dec 2026; see A MEMORY
// SET TO ELRS IS NO LDRC RECEIVER'S MEMORY, below). Said with the "not found" sound - and a box, when the model cannot be flying (a box holds the
// switches: with no safety switch that is "the motor switch is off"). As the pilot's "No" to the question: no match, not bound, and no further try
// until a model is chosen (ModelMatchFailed). Never for a model that may be in the air (TakeBack, below). (A receiver that HAS a memory of its own
// is found by the search and flown under it, as ever.)
static bool ElrsLdrcFlies(); // (ElrsCrsf.h: an LDRC model has been connected and may still be flying)
bool ElrsLookRefused();      // (ElrsCrsf.h, 20 Dec 2026: the look for an LDRC model heard this receiver - refused there, without a box)
FLASHMEM __attribute__((noinline)) static void LdrcRefusedUnderElrsMemory() // (20 Dec 2026: noinline - built into CompareModelsIDs it stood in the fast memory, and its new question with it)
{
    if (ElrsLookRefused())
        return; // (20 Dec 2026: heard by the look for an LDRC model - ElrsCrsf.h: no box, one sound and one line for that ID, and the look is over. Asked here, in flash: RAM1 has no room to give)
    PlaySound(NOTFOUND);
    ModelMatchFailed = true;
    ModelMatched = false;
    BoundFlag = false;
    if (!RadiosMustBeOff())
    {
        char box[100]; // (the words from flash: RAM1 has no room to give)
        snprintf(box, sizeof(box), PSTR("This model memory is set to ELRS.\r\nThe LDRC receiver that answered\r\nis NOT connected."));
        MsgBox(pFrontView, box);
    }
    CurrentView = 254;
    GotoFrontView();
}
#endif
void CompareModelsIDs()
{
    /*
    This function prevents flying (and most likely, crashing) a model while a wrong model memory is accidentally still loaded.
    The saved MAC address of the model's Teensy 4.0 is compared with the one just received from the model - during binding.
    If the two match, the match is announced and the 'ModelMatched' flag is set to true.
    If it doesn't match, then all the locally stored models are rapidly searched in the hope of finding the one that does match.
    If a match is found, that model memory is loaded and the model's name is displayed. The find is also announced.
    If no match is found, the previously loaded model is used and a 'Model not found' warning message is announced.
    (This is needed for new models that have not had their IDs saved yet.)
    This function also saves the pilot from having always to select the correct model manually, which can get tedious and is also error prone.
    5-byte MAC addresses give 2^40 (≈1.1 trillion) unique combinations, making false matches vanishingly unlikely.
    */
    uint8_t SavedModelNumber = ModelNumber;
#ifdef ELRS_TEST
    // A MEMORY SET TO ELRS IS NO LDRC RECEIVER'S MEMORY (3 Dec 2026, the review of the driver for a release; priority one). This search loaded
    // whichever memory held the receiver's ID - one set to ELRS too (a model given an ELRS receiver, its old LDRC receiver now in another model; or
    // "ELRS receiver" ticked by mistake) - and called it connected: flown by LDRC under a memory the module would take the link from at the next
    // "ground", LDRC silent from then on. Now such a memory is passed over, here and in the search. If no other memory holds the ID the pilot is
    // asked as for any ID not found - and told which memory keeps it, and that it is set to ELRS. Nothing is connected until he has answered.
    char ElrsKeeper[sizeof(ModelName)] = ""; // the first memory set to ELRS that holds this ID ("" = none)
    // ... BUT A MODEL THAT MAY BE IN THE AIR IS TAKEN BACK AS EVER (the review of this cure, the same day): LDRC's radio speaks under a memory set to
    // ELRS only while an LDRC model has been connected and may still be flying (ElrsLdrcFlies: kept through a fade) - and then this routine is the
    // way back to it. Passing a memory over, asking, refusing: none of it while that holds - the routine is then, case for case, what it always was,
    // and the module takes no link before the ground (the door). The new rule is for a model that connects FRESH.
    bool TakeBack = false;
#endif

    if (ModelMatched || BuddyPupilOnWireless || ModelMatchFailed)
        return; //  Don't do this if any of these are ON

    if (!AutoModelSelect)
    {
#ifdef ELRS_TEST
        // (3 Dec 2026: ALSO under a memory set to ELRS, as ever. LDRC's radio speaks under such a memory only while an LDRC model may be flying -
        //  ElrsLink - and a model in the air is taken back whatever the memory says: control first.)
#endif
        BindNow();
        return; //  If AutoModelSelect is OFF, just bind with the current model
    }

    if (!ModelIdentified) //  We have both bits of Model ID?
        return;

#ifdef ELRS_TEST
    TakeBack = ElrsLdrcFlies();
    if (!TakeBack && MACS_MATCHED && ElrsModel)
        strlcpy(ElrsKeeper, ModelName, sizeof(ElrsKeeper)); // the memory now loaded: set to ELRS - not this receiver's (the search below passes it over too)
    else
#endif
    if (MACS_MATCHED) //  Is it a match for current model?
    {
        Connect_MMmsg = MMMATCHED; // Set the message to be played later
        ModelMatched = true;       //  It's a match so start flying!
        if (UseLog)
            LogModelMatched();
        BindNow();
        return;
    }

#ifdef ELRS_TEST
    if (!MACS_MATCHED || ElrsModel) // (with the ID and the flag both, only a fresh connection comes this far: a model taken back has returned above)
#else
    if (!MACS_MATCHED)
#endif
    {
        for (ModelNumber = 1; ModelNumber < MAXMODELNUMBER; ++ModelNumber) //  Try to match the ID with a saved one
        {
            ModelMatched = false; //  Reset the flag
            ReadOneModel(ModelNumber);
#ifdef ELRS_TEST
            if (!TakeBack && MACS_MATCHED && ElrsModel)
            {
                if (!ElrsKeeper[0])
                    strlcpy(ElrsKeeper, ModelName, sizeof(ElrsKeeper));
                continue; // (set to ELRS: passed over - another memory may hold the ID too)
            }
#endif
            if (MACS_MATCHED) //  Is it a match for any of the saved models?
            {
                ModelMatched = true; //  Found it!
                break;               //  No need to search further
            }
        }
        if (ModelMatched)
        {                                 //  Found it!
            UpdateModelsNameEveryWhere(); //  Use it everywhere.
            if (AnnounceConnected)
            {
                Connect_MMmsg = MMFOUND; // Set the message to be played later
                if (UseLog)
                    LogModelFound();
            }
            SaveAllParameters(); //  Save it
            BindNow();
            return;
        }
        else
        {
            ModelNumber = SavedModelNumber; // Was not found. So use the one that had been loaded. It might be a new model! Every model was new once!
            ReadOneModel(ModelNumber);
            if (UseLog)
                LogModelNotFound();
            Connect_MMmsg = NOTFOUND; // Set the message to be played later
        }
    }
#ifdef ELRS_TEST
    if (!TakeBack && ElrsModel)
    {
        LdrcRefusedUnderElrsMemory(); // (no LDRC memory holds the ID, and the memory in use is set to ELRS: this ID is not stored in it, nothing is bound)
        return;
    }
#endif
#ifdef ELRS_TEST
    char msg[170] = "AMS is on and model's ID was not found!\r\nSave this ID for '"; // (room for the longer question below)
#else
    char msg[100] = "AMS is on and model's ID was not found!\r\nSave this ID for '";
#endif
    strcat(msg, ModelName);
    strcat(msg, "' now ?");
#ifdef ELRS_TEST
    if (ElrsKeeper[0]) // (the box: 180 characters, about 40 across)
        snprintf(msg, sizeof(msg), PSTR("This model's ID is kept by\r\n'%.24s',\r\na memory set to ELRS: not used.\r\nSave this ID for\r\n'%.24s' now ?"), ElrsKeeper, ModelName);
#endif
    PlaySound(NOTFOUND); // Play the 'not found' sound to alert the pilot to the situation and prompt for action.
    if (GetConfirmation (pFrontView, msg)){
        ModelsMacUnionSaved.Val64 = ModelsMacUnion.Val64;
        SaveOneModel(ModelNumber);
        Connect_MMmsg = BINDSUCCEEDED;
        BindNow();
        CurrentView = 254;
        GotoFrontView();
    }
    else
    {
        ModelMatchFailed = true;
        ModelMatched = false;
        BoundFlag = false;
        CurrentView = 254;
        GotoFrontView();
    }
}
#endif