// Test input replay inside the game process (src/re/replay.c). Not game code.
#pragma once
#include "platform/input.h"
// True when a replay script is set (env RE_INPUT): videos are skipped then.
bool re_ReplayActive(void);
// Starts the replay thread when env RE_INPUT names a script. Called once from DllMain.
void ReplayStart(void);
// Adds the replayed keys/buttons to the DirectInput state gsys_PollInput just filled.
void re_ReplayOverlay(GsysKeyboardState* kb, GsysMouseState* mouse);
