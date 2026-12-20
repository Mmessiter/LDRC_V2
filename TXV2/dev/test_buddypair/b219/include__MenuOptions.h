void EndBuddyView()
{
    char BuddyM[] = "BuddyM";
    char BuddyP[] = "BuddyP";
    char cb0[] = "cb0";
    char cb1[] = "cb1";
    char cb2[] = "cb2";
    char Prompt[] = "Middle and Up both give control\r\nto the instructor (Master).\r\nKeep these switch positions?";

    {
        const uint32_t p = GetValue(BuddyP), m = GetValue(BuddyM);   // B156: a reply that never came (65535) changes nothing
        if (p != 65535)
            BuddyPupilOnWireless = p;
        if (m != 65535)
            BuddyMasterOnWireless = m;
    }
    WirelessBuddy = BuddyPupilOnWireless || BuddyMasterOnWireless;
    if (WirelessBuddy)
        FHSS_data::PaceMaker = 5; // only 200 HZ for Buddy
    else
        FHSS_data::PaceMaker = PACEMAKER; // flat out speed without buddy

    { // B18: a list closed without a choice says 255 (and a comms error 65535): the old value stays
        uint32_t v;
        v = GetValue(cb0); if (v <= 3) Buddy_Low_Position = v; // here we read what to do at each switch position
        v = GetValue(cb1); if (v <= 3) Buddy_Mid_Position = v;
        v = GetValue(cb2); if (v <= 3) Buddy_Hi_Position = v;
    }

    if (BuddyMasterOnWireless && (!Buddy_Mid_Position && !Buddy_Hi_Position))
    { // Bottom can be master but -- maybe not both top two.
        if (!GetConfirmation(pBuddyView, Prompt))
            return;
    }
    SaveAllParameters();
    UpdateModelsNameEveryWhere();
    RationaliseBuddy();
    // B216 (Malcolm, 13 Dec 2026: OK goes back to the page that called): Transmitter setup opened this page. (What the front page did for the buddy -
    // the two counts at 0, the mode, a pupil's listening begun - RationaliseBuddy has just done itself, the line above.)
    if (!ViewReturnFrom(BUDDYVIEW))
        GotoFrontView();
}
