// Test input replay inside the game process (src/re/replay.cpp). Not game code.
#pragma once
#include "platform/input.h"

namespace re {
// True when a replay script is set (env RE_INPUT): videos are skipped then.
bool ReplayActive();
// Starts the replay thread when env RE_INPUT names a script. Called once from DllMain.
void ReplayStart();
// Adds the replayed keys/buttons to the DirectInput state gsys_PollInput just filled.
void ReplayOverlay(GsysKeyboardState* kb, GsysMouseState* mouse);
}
