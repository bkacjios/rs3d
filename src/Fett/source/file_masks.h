// Fett/source/file_masks.h: the file mask tables given to the file dialog of the GUI service. The layout is
// DlgFileFilter of window/dialog.h with room for 20 patterns; the dialog writes the chosen one into `selected`.
#pragma once
#include "re/hook.h"

typedef struct FettFileMasks {
    s32 selected;              // +0x00 index of the pattern in use
    s32 count;                 // +0x04
    const char *patterns[20];  // +0x08
} FettFileMasks;
_Static_assert(sizeof(void*) != 4 || (sizeof(FettFileMasks) == 0x58), "FettFileMasks is 0x58 bytes");

RE_VAR(0x00618A48, FettFileMasks, g_graphicMasks);   // filled by FettGraphic_Startup
RE_VAR(0x0062CA70, FettFileMasks, g_databaseMasks);
