// The menus' text fields (pilot names, the passcode) through the S30's on-screen keyboard: the console has no other.
#ifdef RE_S30
#include "s30/s30_keyboard.h"   // from pocketgo-s30-cfw, utils/s30-keyboard.h

static int s_result;

// text: the field's buffer (500 bytes, field.s), its new text on return if the player typed one.
void keyboard_AskField(char* text, int max, int passcode)
{
    char typed[64];
    snprintf(typed, sizeof typed, "%s", passcode ? "" : text);   // the empty passcode box holds dashes
    if (max > (int)sizeof typed - 1)
        max = (int)sizeof typed - 1;
    const int r = s30_keyboard(passcode ? "Passcode" : "Pilot name", typed, 1, max, passcode);
    s_result = r == S30_KB_OK ? 1 : r == S30_KB_CANCEL ? 2 : 0;
    if (s_result == 1)
        strcpy(text, typed);
}

int keyboard_FieldResult(void) { return s_result; }
#endif
