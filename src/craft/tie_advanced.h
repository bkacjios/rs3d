// The TIE Advanced's model (tie_advanced.c), which the game does not have: Model_LoadPackage takes it for this package.
#pragma once
#include "gsys/base.h"

#define TIE_ADVANCED_PACKAGE "imp_stuff/tieadvanced"
#define TIE_ADVANCED_MODEL "tie_advanced"

extern const u8 g_tieAdvancedHmt[], g_tieAdvancedHob[];     // materials and models, as the archive has other packages'
extern const u32 g_tieAdvancedHmtSize, g_tieAdvancedHobSize;
