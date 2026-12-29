# Differences from the original

The code aims to do exactly what the 1999 game did. Where it does not, it is listed here. Most changes sit behind a build
switch ([Building](building.md), "Build options"):

- `RE_FIXES`: bug fixes.
- `RE_GOG`: the two patches of the GOG/Steam release.
- `RE_ENHANCEMENTS`: new features.
- `RE_MODERN_RENDERER`: the new video driver and its options.

The standalone EXE has all four on. The hook DLL has them off, so it plays like the original. `RE_V10` is not a difference
but the older release 1.0: see `docs/versions.md`. Nor is `RE_N64`, the Nintendo 64 release's game code: see `docs/n64.md`.

## Bug fixes (`RE_FIXES`, `RE_GOG`)

| bug in the original | fix | switch |
|---|---|---|
| Menus write past the end of the screen after a won mission; the game can crash (`d3d_LockFrameBuffer`) | write in the right place | `RE_FIXES` or `RE_GOG` |
| A busy frame writes matrices past the end of the 24 KB frame matrix pool and damages the heap; the game crashes later, often somewhere unrelated (`hal_DrawNodeList`, `hal_RenderView`). Wide screens make it likelier: more of the scene is drawn | pools of 384 KB, checked: what does not fit is left out of the frame, logged once | `RE_FIXES` |
| A very wide screen or field of view makes the visible-cell grid wider than its 64 (`RE_ENHANCEMENTS`: 128) columns and rows; nothing checks, and the grid is written past its end (`World_CullCells`) | the view's far corners stay within half a grid of the eye: only the farthest edge cells are left out | `RE_FIXES` |
| Freeing a dynamic light that got no map nodes, while the node pool is still empty, writes node 0xffff, far past the pool (`DLight_FreeNodes`) | not written | `RE_FIXES` |
| The water sample buffers hold one block per shore cell, but off-map copies of edge tiles take blocks too; nothing checks the end (`Water_DrawTile`) | past the end, a spare block (waves on those tiles may be off) | `RE_FIXES` |
| `hal_RenderView` adds to the solid list without the check every other caller makes: a full list is written one past its end | the same assert as the others | `RE_FIXES` |
| Asks for the CD (`CD_VerifyDisc`) | no CD check | `RE_GOG` |
| A long install folder overflows an 80-byte path, as GOG's default folder does (`CD_VerifyDisc`) | 128 bytes | `RE_FIXES` |
| The car cheat `KOELSCH` cannot be typed: the box fills with `-`, the code wants `_` (`Cheat_FindCode`) | `KOELSCH---` works | `RE_FIXES` |
| Pausing takes the sun out of the level for good: ships lose its light (`Hud_Draw` empties the world view's lights) | the sun stays | `RE_FIXES` |
| Typed characters can get lost (`KbdMod_TranslateKey`) | they are not | `RE_FIXES` |
| Above 30 fps the chase camera falls behind the craft and rolls faster (`src/main/camera.c`) | same as at 30 fps at any frame rate, also when the frames are uneven | `RE_FIXES` |
| The timer jumps around with `setjmp`/`longjmp`, once into a buffer that was never saved (`Timer_DispatchDeferred`) | plain code without jumps | `RE_FIXES` |
| Closing the quit question with "No" leaves it on the screen until the mouse passes over it (Fett screens repaint only marked areas) | the area is repainted, with the border drawn around it | `RE_FIXES` |
| Closing a yes/no box moves the mouse pointer onto another button; on the pilot screen, CREATE | the pointer stays | `RE_FIXES` |
| The pilot screen points at START but keys, stick and the quit box carry on from CREATE | they carry on from START (CREATE with no pilots) | `RE_FIXES` |
| A box that closes (quit, remove a pilot, choose a key) puts the pointer on the button that keys or stick used last, not the one clicked | it goes back to the button that opened the box | `RE_FIXES` |
| The lock between the mixer and the threads that start sounds counts for all threads together: two at once get in, and on several processors the count can go wrong for good (`hwDisableIrq`) | the count belongs to one thread | `RE_FIXES` |
| Some values are read before they are set, so they hold leftover garbage. Most of these cases never happen in play; where they do, the original can crash | set to 0 or empty | `RE_FIXES` |

The functions in that last row: `FettGui_SetLocationDialog`, `FettMapNode_Refresh`, `Intro_Run`, `Script_Compile`,
`Script_CallFunction`, `code_load`, `variable_getval`, `Clami_EvalOperator`, `ParseCommandLine_GetAppDescriptor`
(sound card), `Secondary_Fire` (homing missile message), `Hud_ReticlePoints`, and the half-filled materials in
`Bridge_LoadCraftIcons`, `Hangar_LoadShadows`, `Cutscene_UpdateMissiles` and `Glow_LoadTexture`.

## Different in every build

- **Random seed** (`Insane_Random`): the original adds a leftover stack value that cannot be reproduced. Here it is fixed.
- **Leftover values that are never used** get a fixed value instead of garbage, for example in `MemDebug_Realloc`,
  `Rle_GetByte`, `AnimFrame` init, `FettAnim_Draw`, `Game_GetSetting`, the World Devastator and the clippers. The game behaves
  the same.
- **A script error past column 103** (`Script_ReportError`): the original writes the `^` under the error beyond its line buffer,
  over its own return address, and can crash. Here that write is left out. The game's own scripts have no such error.
- **Dead code** that the original compiled but could never run is written out as normal code. No effect in the game.

## New features (`RE_ENHANCEMENTS`)

| feature | original | now |
|---|---|---|
| Menu resolution | menus are always 640x480 | menus use the chosen resolution (not with Glide) |
| Resolutions | 640x480 up to 1280x1024 | everything the monitor offers; the passcode `USEDAFORCE` adds the small ones on the next visit to the video page |
| Wide screens | stretched 4:3 picture | missions, level select and hangar show more at the sides; the HUD keeps its shape; menus get black bars. "Wide screen" on the video page (with `RE_MODERN_RENDERER`) turns it off for the original's stretched 4:3, from the next mission |
| Pause menu and subtitles | text shrinks at high resolutions | text grows with the screen |
| HUD lives and ammo digits | shrink at high resolutions | grow with the screen's height |
| Naboo Starfighter | never shown on the level select | shown, with its own icon |
| Hangar speech on the key for it (space) | none for the Naboo Starfighter | descriptions of it, the TIE Fighter, the TIE Advanced, Slave I and the TIE Bomber when their sounds are in the mods' folders, where `tools/extract/leader_speech.py` puts them from your own Rogue Leader disc (the TIE Bomber's: Rebel Strike) ([Extracting](extracting.md)) |
| Voice lines | only those of `data/speech` | a mod can replace any with a `.wav` file, and bring the description of its ship ([Mods](mods.md), Sounds) |
| Changing resolution | applies after leaving the page | applies at once |
| Resolution at the start | 640x480 until a pilot is read | the last pilot's from the first picture on |
| Sound delay | 340 ms (680 ms on NT) | 100 ms |
| Many sounds at once | the last values of sounds that are cut off add up and fade within half a second, and the sum is cut off at the limit: a loud, distorted burst | those values fade within 20 ms; a limiter turns the sum down smoothly. Sound that stays in range only comes 3 ms later |
| Losing focus | game and sound pause | game keeps running, input is ignored |
| Display | exclusive full screen | borderless or window; Alt+Enter or F11 switches; Alt+F4 quits. `RE_WINDOWED=1` starts in a window, `RE_WINDOWED=0` gives the original |
| Mouse | always captured; menu cursor adds up movements | captured only in missions; menu cursor follows the system cursor |
| Window icon | Windows default | the game's own icon |
| Frame rate | many things speed up above 30 fps (craft bobbing, throttle, shots, missiles, debris, shadows, demos...) | they run at 30 fps speed at any frame rate; demos keep the original steps |
| Level of detail | hills and models switch to simpler shapes a short way off, and change shape as they come nearer | the same by default; the video page's check boxes "Full terrain" and "Full models" draw them at full detail at any distance; with Full terrain the terrain's pool of vertex normals then holds all 25 of every cached tile (the game's: 10, so far tiles had to stay coarse), as many as its 16-bit numbers allow |
| Shot probe droids | the shadow turns, shrinks and flips on the ground as the droid tumbles | the shadow keeps the droid's heading from when it was hit |
| Joysticks with `RE_SDL` on Windows | DirectInput only, misses Steam Input pads | SDL |
| Force feedback with `RE_SDL` | Immersion's effects on a DirectInput force feedback stick (`IFORCE2.dll`) | rumble on pads and joysticks through SDL, a strength and length per effect; the joystick in use, not always the first |
| Gyro | none | steers by tilting the pad or the phone, off by default ([Running](running.md#gyro)); `RE_SDL` only |
| VR | none | `-vr`: missions, mission select, the hangar and the cutscenes are drawn once for each eye of an OpenXR headset, with the camera moved by the head (`src/vr`); the black wipe is an even fade there; off by default ([Running](running.md#vr)); 64-bit Windows and Linux, and the Android app on a headset |
| Gamepad controls | set up like a flight stick | a layout for Xbox-style pads (table in [Running](running.md)); half-pulled triggers are extra buttons |
| Aiming at flyers | the crosshairs only | with the passcode `BULLSEYE` and the crosshairs on, a red diamond fades in around the moving enemy flyer nearest the line of fire once it is close (`LEAD_SEEN`), and a small white ring where to aim so that the lasers meet it (it looks ahead on the path that the flyer follows), red when they would hit; `LeadMarker` = 0 in `rogue_re.ini` turns it off. Where the original does not turn a laser to a target, one fired within 3.5 degrees of that point turns 40% of the way to it, less up to 7, a little at random, as the X-wing's do (`Lead_Aim`); the original helps only up to 8 to 18 units, for flyers that go straight on, and not the TIE Interceptor seen from outside. Not in the demos; `AimAssist` = 0 turns it off |
| Look back on a joystick or pad | the view stays behind | only while the button is held, then back to the view before |
| Gamepad in menus | stick only, up goes down in 3D menus, no Start | D-pad and Start work, up is up |
| Quick taps in menus | taps within 350 ms are lost | every tap counts; holding repeats every 350 ms |
| First move on a settings page | goes the wrong way (from AUDIO, right went to VIDEO) | goes the right way (to KEYBOARD) |
| Joystick page | "BUTTON 3", "X AXIS" | the pad's own names: A, B, LB, D-PAD UP... |
| Looking around with an axis | only works right and down; camera springs back left and up | works both ways |
| Closing the window in menus | game keeps running in the background | game quits |
| Master volume | none | on the audio page and the pause menu |
| Sound device | the first one that works | picked on the audio page ("AudioDevice", by name), from the next start; the native Linux build lists SDL's devices |
| Joystick or pad | the launcher's "JoystickGUID", else the first | picked on the joystick page at once ("Pad" and "PadNumber", by name, since SDL's numbers change between starts) |
| Added ships close to the ground | - | the spray, its sound and the push out of the ground go by the hull of the TIE Fighter, TIE Bomber, TIE Advanced, cloud car and Slave I (`Craft_HullBelow`), as they hang lower than the original's ships, for which its centre is enough |
| Up at the Falcon in the hangar | once the camera stands still | about 2.5 s sooner; pressed on the way there, it counts as soon as the camera is close |
| Slave I (`mods/slave1`) | does not exist | with the passcode `BOBAFETT` a ship on the pad in the middle of the hangar (between the Naboo Starfighter and the V-wing when going through the ships), to be chosen on the levels where the Naboo Starfighter may be flown; it does not need the starfighter to be unlocked. It shares the fighter's craft number (8), guns and cockpit (`base = naboo`), flies like the TIE Advanced, a little slower and heavier, has the V-wing's six cluster missiles, the engine sound of the Imperial shuttle and the TIEs' lines when hit, without the R2. Its `ship.lua` turns the wings with the stick, burns the engines, moves the outside cameras and lays it on its back in the hangar. `assets/slave1/export.py` makes the model's files from the Blender file. The pilot's pictures are stand-ins there; the game takes the X-wing's |
| Scripts | none | a mod's ship can have a `ship.lua` that moves its parts, engines and cameras, in a Lua of its own without a way to files or programs ([Mods](mods.md#scripts), `src/craft/ship_script.c`; `RE_SCRIPTS`) |

## New video driver (`RE_MODERN_RENDERER`)

| feature | original | now |
|---|---|---|
| Video page | resolution, brightness, gamma, V-Sync | also renderer (Direct3D 11/12, OpenGL, Vulkan), display mode, antialiasing, texture filter, lighting, ambient occlusion, and the check boxes Reflections (with highlights, relief and bare metal worked out from the ships' textures), Distance fog, Wide screen, Full terrain and Full models. The right column is wider and grouped under the titles Display and Graphics; brightness and gamma move down to make room |
| Full screen | — | a third display mode that changes the monitor's resolution; true exclusive with Direct3D 11 and 12 |
| Window size | — | resizable, remembered |
| See-through texture edges | colored outline when smoothed (red around people in the hangar) | clean edges |
| Lighting | on the CPU; light from explosions and lasers is worked out once per normal, so neighbouring corners get the same | "original" keeps that; "per vertex" and "per pixel" light every corner or pixel on the GPU, smoother |
| Shadows | round or craft-shaped patches on the ground under ships, walkers and troopers | lighting "dynamic" and "ray traced": per pixel, plus real sun shadows from every solid object onto everything, in place of the patches. "Dynamic" takes the models' shadows from a shadow map, which is faster; "ray traced" sends a ray per pixel, sharp at any distance |
| Reflections | none | "Reflections" on the video page, off by default, with lighting "per pixel", "dynamic" or "ray traced": the level's sky and ground mirrored in craft and vehicles (a gradient of the colours drawn, not a picture) and highlights of the lights. The craft the player flies have normals and the game's lights; the models of `imp_stuff` and `pl_crafts` with painted-in light have neither: each face is flat, and only the sun of the shadows glints ("dynamic", "ray traced"). What is metal is guessed from the texture: grey shines, colours much less, black not. Terrain, scenery and see-through parts stay as they were (`shine` in `game_fs.sh`, `modern_NotePackage`) |
| Saved passcodes | five of them; the rest last until the game is quit | all but those that start something (`CHICKEN`, the credits, `FLOHEAD`, the team picture), until taken off the list (Shift+Delete, or X on a pad, which asks first) |
| Tougher enemies | - | the passcode `EVENODDS`: enemy TIEs and AT-STs have at least the shields that the player has in one (`Actor_Toughen`) |
| Ambient occlusion | none | "AO" on the video page, with any lighting: SSAO, HBAO or GTAO darken creases, corners and the ground under things, worked out on the screen from how far each pixel is (`fs_post.sc`) and blurred with the sun shadows. Off by default. Replaces the ray-traced "ray traced + AO" lighting, which was too slow; a saved "ray traced + AO" becomes "ray traced" with GTAO |
| Gamma | the video page's gamma slider only with a Direct3D 6 driver that can set a gamma ramp, (i/255)^(1/gamma): already brighter at the default 1.3 | also with the modern renderers, applied as the picture goes into the window; the default 1.3 leaves the picture as it was, and the slider brightens or darkens from there (picture^(1.3/gamma)). A pilot saved without gamma (-1) gets the default 1.3 where it can now be set |
| Fog | by the depth (Direct3D 6's fog): the same over a plane across the view, so turning the view uncovers at the edges of the picture what was in the fog straight ahead | "Distance fog" on the video page: by the distance from the eye, per pixel, so it does not change as the view turns. Off (the default) keeps the depth. The sky and 2D keep theirs, and so do the opening logos, which fade into the fog on purpose |
| Bomb sight | stays up until a bomb drops or the ship is upside down | the fire mode button (left bumper on a pad) puts it away as well; on the TIE Bomber also the other one of its two bomb buttons. The original looks down only from the cockpit; the views from behind the Y-wing and the TIE Bomber now turn half way down to where the bomb would land, not in VR (`Camera_BombLook`) |
| Ships to fly | the TIE Interceptor stands alone behind the Falcon | with the passcode `EYEBALL` also the TIE Fighter and with `YOURFATHER` the TIE Advanced (left and right at the interceptor; pressed while the camera is still on its way from the Falcon, it flies straight to that one, and down flies straight back from any of them), with `CLOUDCITY` the cloud car (between the snowspeeder and the A-wing), with `BOMBSAWAY` the TIE Bomber (between the V-wing and the Y-wing). Unlocked, they and the interceptor stand there on every mission (the original leaves the interceptor out where it cannot be chosen); the bomber can be chosen on those where the Y-wing can be, the others where the interceptor may go. Each is a mod ([Mods](mods.md)): `mods/tie_fighter`, `mods/tie_bomber`, `mods/cloud_car` and `mods/tie_advanced`; without its folder a ship is not there. The TIE Advanced has a model of this project (`tools/tie_advanced.py`). Its engine sounds five and its lasers three semitones lower than the other TIEs'. Its special button gives it the V-wing's burst of speed (6 s at 6.0, then 6 s no faster than its cruise). The cloud car has the engine sound of the game's own cloud cars and the X-wing's laser sounds. The Falcon can be looked at, to get to the TIEs behind it, before it is unlocked. Each has an icon of its own on the level select and for the shield (`icon.tga`). The bomber drops bombs with the secondary weapon or the special button (`src/craft/tie_variants.h`) |
| Ships that share a place in the hangar | - | ships of mods can stand at nine more places, or share one with another ship, the game's too: down and up go through them ([Mods](mods.md#spots-in-the-hangar)) |
| Mods page of the options | - | "Mods" on the general page: every folder in `mods` with a check box, and what is wrong with it ([Mods](mods.md)). It is the audio page with other contents (`src/pc/mods_page.c`), no file of the game |
| Hangar shadows | craft-shaped patches on the floor; the hangar has no lights | lighting "dynamic" or "ray traced": a light from above of our own, the crafts' real shadows on the floor in place of the patches |
| Clipping 3D polygons | done on the CPU; colors along a cut edge rounded to whole steps | done on the GPU; a polygon through the near plane is cut at a slightly different spot. 2D and sky stay as before |
| Close to the camera | what is nearer than 0.117 units is cut away. The depth of a polygon goes in a straight line from corner to corner on the screen, so inside one that reaches from the camera into the distance it is wrong, and things behind can show through | cut at a quarter of that (0.03) in the world's views, not in the cockpit's own, which hides parts of itself that way. The depth is right all over a polygon |

Settings are stored in `HKEY_CURRENT_USER\Software\Rogue Squadron RE` (or `rogue_re.ini` with `RE_SDL`), for all pilots.

## C library in the standalone EXE (`src/re/libs.c`)

Math, sorting, zlib, libjpeg and GIF decoding match the original bit for bit (`tests/insane/t_libs.c`). The rest:

| what | original | standalone |
|---|---|---|
| Heap checks | guard bytes checked when freed | written, not checked |
| `printf` | 3-digit exponents, `%n` works | system's version; the game uses neither |
| Math errors | sets `errno` | does not; the game never reads it |
| `atoi` past 32 bits | wraps around | stops at the limit |
