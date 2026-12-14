// ********************** ChooseImage.h ***********************************************
// This file contains the functions to Choose the model image
// ******************************************************************************

#include <Arduino.h>
#include "1Definitions.h"
#include <SPI.h>
#include "LdrcLink.h" // LDRC_IMAGE_WORD: the screen's chooser answers (V1B, B21)

#ifndef CHOOSEIMAGE_H
#define CHOOSEIMAGE_H
// *********************************************************************************************************************************/
FLASHMEM char *GetModelImageFileName(char *fname)
{
    const int row = ChosenFileRow("MMems"); // (10 Nov 2026: was GetValue straight as the row - 65535 on a missed reply)
    if (row < 0)
        return fname; // (the picture's name stays as it was)
    FileNumberInView = row;
    for (int i = 0; i < 12; ++i)
    {
        fname[i] = TheFilesList[FileNumberInView][i];
        if (TheFilesList[FileNumberInView][i + 1] == '.')
        {
            fname[i + 1] = 0;
            break;
        }
    }
    return fname;
}

// *************************************************************************************************************************/

FLASHMEM void ImageScrollStop() // finger lifted from the screen, so stop scrolling and show the currently selected image
{
    DisplayModelImage();        // show the currently selected image
    for (int i = 0; i < 5; ++i) // display the image repeatedly for a second as it's often slow to respond.
    {
        DelayWithDog(100);                         // delay for a 0.1 second while kicking the dog and checking for power off button
        GetModelImageFileName(ModelImageFileName); // get the currently selected image file name
        DisplayModelImage();                       // show the currently selected image
    }
}

// *************************************************************************************************************************/
FLASHMEM uint16_t GetThisImageNumber()
{
    char temp[30];
    for (int j = 0; j < 89; ++j)
    {
        for (int i = 0; i < 12; ++i)
        {
            temp[i] = TheFilesList[j][i];
            if (TheFilesList[j][i + 1] == '.')
            {
                temp[i + 1] = 0;
                break;
            }
        }
        if (strcmp(temp, ModelImageFileName) == 0)
            return j;
    }
    return 0;
}

// *************************************************************************************************************************/
// B216 (Malcolm, 13 Dec 2026: "when selecting a new photo, OK returns to the wrong screen"): THE CHOOSER GOES BACK TO THE PAGE IT WAS OPENED FROM.
// A tap on the picture of the Models page opens it too (function 44), and its end always drew Model options. (Called again while its own page
// shows - main.cpp, the page asked for afresh - the answer stays as it was.)
// (TEST 56: the page it was opened from is kept, not only "from the Models page": the front page's picture opens it too, and went to Model options.
//  Each opening and each end leaves a line in the log, with the page's number.)
// (The same day: the page is kept on the stack every page's opener is kept on now - ViewReturn.h - and no longer in a variable of this file's.)
FLASHMEM void StartChooseImage()
{
    if (CurrentView != CHOOSEIMAGEVIEW)
    {
        ViewCallPush(CHOOSEIMAGEVIEW, CurrentView);
        char l[64];
        snprintf(l, sizeof(l), "Picture chooser opened from page %u B216", (unsigned)CurrentView);
        LogText(l, strlen(l), true);
    }
    if (CurrentView == RXSETUPVIEW1)
    { // B23: what was typed on Model options goes with us (EndChooseImage draws the page afresh)
        ReadRXOptionsView();
        SaveOneModel(ModelNumber);
    }
    // V1B (B22): the screen's own chooser (screen 1.5.0 and later) covers this page from its very first frame and shows
    // the pictures on ITS card, so this transmitter no longer lists /Images on its own card nor scrolls a list. It says
    // FIRST whose picture is being chosen and which picture the model has now, so that first frame is right, and then
    // shows the page. (Malcolm, 10-03: the old page flashed up before the new one: "erased from our memory".)
    CheckModelImageFileName(); // asks the screen whether the picture is there: before the page, not after
    char cmd[64];
    snprintf(cmd, sizeof(cmd), "ImageView.exp0.path=\"sd0/images/%s.jpg\"", ModelImageFileName);
    SendCommand(cmd);
    SendText((char *)"ImageView.t0", ModelName);
    SendCommand((char *)"page ImageView");
    CurrentView = CHOOSEIMAGEVIEW;
}
// *********************************************************************************************************************************/
FLASHMEM void EndChooseImage()
{
    SaveOneModel(ModelNumber);
    const uint8_t caller = (CurrentView == CHOOSEIMAGEVIEW) ? ViewCallPop(CHOOSEIMAGEVIEW, RXSETUPVIEW1) : (uint8_t)RXSETUPVIEW1; // only as the chooser's own end
    char l[64];
    snprintf(l, sizeof(l), "Picture chooser ends (page %u): back to page %u B216", (unsigned)CurrentView, (unsigned)caller);
    LogText(l, strlen(l), true);
    if ((caller == MODELSVIEW || caller == FRONTVIEW) && ViewReturnTo(caller))
        return; // (the Models page as after a new name: the page's own return to itself. Not opened - a connected model, and "Open Models anyway?"
                //  answered No: Model options, as before)
    RXOptionsViewStart();
}
// *********************************************************************************************************************************/
// V1B (screen 1.5.0, B21): the screen covers this page with its own chooser (thumbnails of the pictures on ITS card,
// and photos sent from a phone) and answers as the pilot presses OK or Cancel: "LDRCIMG <name>", or "LDRCIMG" alone
// (keep the picture). The pictures live on the screen's card only: no copy on this card is needed any more. The name
// is kept as before (8 characters, ModelImageFileName), and the model saved as the page's own OK button does.
FLASHMEM void ChooseImageFromScreen(const char *text)
{
    const char *p = strstr(text, LDRC_IMAGE_WORD);
    if (!p || CurrentView != CHOOSEIMAGEVIEW) // only as the answer to this page: a late repeat finds another page, and is ignored
        return;
    p += strlen(LDRC_IMAGE_WORD);
    while (*p == ' ')
        ++p;
    char name[sizeof(ModelImageFileName)];
    size_t n = 0;
    while (n < sizeof(name) - 1 && ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '_' || *p == '-'))
        name[n++] = *p++;
    name[n] = 0;
    if (strchr(text, '\xFF'))
        n = 0; // B211 (the twelfth review): a reply's end stands in the same read - a late answer glued behind the word ("LDRCIMG Yak" and "pMark 2":
               // the name read "YakpMark"), and nothing says where the name ends: as "LDRCIMG" alone, the picture is kept (he chooses again)
    if (n > 0)
        strcpy(ModelImageFileName, name);
    EndChooseImage();
}

#endif
