# Level editor

`-DRE_EDITOR=ON` (with `RE_MODERN_RENDERER` and `RE_ENHANCEMENTS`) adds the level editor to the standalone EXE, the native
Linux program and the AppImage. On Linux `src/linux/window.c` hands it SDL's events as window messages. Start it
with `-editor [level]` (0..19, see `docs/missions.md`), optionally `-mod <name>`. Without `-editor` the game is unchanged.
With `-DRE_EDITOR_START=ON` as well the program is the editor: it starts in it without `-editor`, and `-game` starts the game.

The game goes straight into the level and holds it still (edit mode). The editor draws its windows with Dear ImGui over bgfx
(`src/editor/edui_bgfx.cpp`). The game's own picture fills the middle of the window.

- Hierarchy: the records of `level/lv_N/dat` (actors, points, paths, areas, zones). Right-click a record to focus, duplicate
  or delete it. Double-click it to focus.
- Inspector: name, position, rotation, scale (areas: size, zones: radius), model, the spawn condition (game flag, counter,
  minimum), the other strings, and every raw field as hex and float.
- Scene: hold the right mouse button to look; with it held, W/A/S/D move, Q/E go down/up, Shift is faster and the wheel sets
  the speed. The middle mouse button pans; the wheel alone moves forward. Click to select. The gizmo moves (W), turns (E) and
  scales (R). F focuses the selection; Del, Ctrl+D, Ctrl+Z/Y and Ctrl+S work as usual.
- Add: copies of what the level already has, placed on the ground in the middle of the picture: every model of its plain
  world objects, and one of each type.
- Play (F5): writes the level to `mods\_editor_play` and runs the mission from it. Stop (F5) or the end of the mission comes
  back to edit mode with the edits still in place.

- Project (bottom): every file of the game's archive, as Unity's Project window shows a project's (`src/editor/asset_ui.cpp`).
  A folder tree on the left, the folder's assets as tiles on the right, a search over everything, and a tile size slider. A
  model package (`_HOB` with its `_HMT`) is a folder of its models and textures, and the samples of `sound/samp_SND` are in
  `sound/samples`. Selecting an asset shows it in the Inspector, with a preview at its bottom:
  - models: turned with the mouse (drag turns, wheel zooms, double-click resets), with their textures, and whether the level
    has loaded them;
  - textures and picture lists (explosions, sprites, HUD pictures), the lists animated;
  - backdrops (`backdrop/`): the menus' JPEGs (decoded with stb_image) and the raw pictures the cutscenes and credits cut
    into tiles (`Cutscene_CreateBackdrop`'s format, through the texture decoder), with thumbnails;
  - sounds: Play / Stop, loop, waveform with the loop marked (raw samples, not through the game's MusyX macros). Loop can
    be switched off while it plays: the pass playing is the last;
  - speech (`speech`): its 545 entries with their subtitles from `voice_TXT`, a search over them, and the selected one
    decoded by the game's own GSM decoder (`musyx/gsm.c`, through `src/editor/editor_audio.c`) to play, with its waveform;
  - songs (`*_SNG`): Play / Stop through the game's MusyX sequencer, with the instruments of the song group in `proj_SND`
    whose MIDI setups name the song (pushed when the level has not pushed it). The preview's tracks have a volume group of
    their own, so it is heard while edit mode keeps the level's music silent. Songs play only while a level is open, and
    the files the game has no song id for (`c2l5_spc01`) do not play;
  - whatever plays stops when the Inspector stops showing its asset (another asset or a record selected, the Animator);
  - Targa pictures of mods (`icon.tga`), with thumbnails, and text files (`.lua`, `.ini`, `.txt`, `.md`, `.json`, `.cfg`) with line numbers and,
    for Lua and ini files, colours. Copy takes the whole text, Read again reads the file anew;
  - sound files of mods (`.wav`): Play / Stop and the waveform, as the game reads them, or why it cannot;
  - text tables, decoded; anything else as hex;
  - animation clips (the walkers' `_walk`, `_start`, `_stop`, `_die` files, `src/hal/asys.c`): played on their model with
    play / pause, loop, a timeline to scrub and the length of a run (the game sets it from the walker's speed). The clip's
    nodes are listed with their keys. A model with clips lists them in the Inspector, and the one chosen plays in its
    preview. The pose is made as the game's `asys_Sample` / `asys_Apply` make it, its slerp included.
- The Inspector's Model field shows the model's thumbnail. Click it to show the model in the Project window; double-click
  it to select the model; click the circle to choose another from a picker; or drop a model on it from the Project window.
  Only models the level has loaded can be given to an actor (the game looks them up among loaded models only). The others
  are shown dimmed.
- The Animator edits a clip. It is a screen of its own: the Editor and Animator tabs in the middle of the menu bar switch
  between it and the level's windows, and each keeps its state (the clip's unsaved edits too). "Edit in the Animator" in
  the Inspector (on a clip, or on a model playing one of its clips) opens it on that clip; it also takes the clip playing
  in the Inspector, or one chosen from its list. Top to bottom:
  - the clip's model alone in a preview the width of the screen, playing the edited clip with the selected node drawn
    brighter (drag: turn, wheel: zoom, double-click or Reset view: back to the start). Grid X, Y and Z switch on a grid
    plane each: Y is the floor under the rest pose, X and Z stand through the model's origin. The lines through the origin
    take their axis's colour (X red, Y green, Z blue). Axes shows the scene view's axes gizmo in the top right corner,
    turned as the view is; click an arm to look along it (Y: straight down). Drag the
    bar under the preview to share the height with the dopesheet.
  - play / pause, loop, how long one run takes, and the time.
  - a dopesheet: a row per node (named and indented as in the model) with its keys as diamonds, a ruler in seconds and a
    red playhead. Click the ruler or empty space to move the playhead. Click a key to select it; Ctrl+click adds it to the
    selection. Drag to move the selected keys. Double-click empty space to add a key there, and Del deletes the selected
    keys. Right-click a row for the same commands.
  - Add key: keys at the playhead on the selected node, or on every node when none is selected. A new key holds the
    values the node had there, so the motion does not change until you edit it.
  - the selected key's time, position, rotation (as angles; kept as the game's quaternion), scale and pivot. A channel that
    has one value for all of a node's keys gets a value per key when one is changed.
  - Undo / Redo (Ctrl+Z / Ctrl+Y), Save (Ctrl+S) into `mods\<mod>\data\<clip>`, Revert, and
    "Use the game's", which deletes the mod's copy. A node's first key stays at time 0, because the game reads it first.
    A clip the game could not play (keys out of order, arrays of the wrong length) is not saved.
  The game plays the saved clip from the next level start. Only the clips each walker type already plays can be changed;
  a model without clips needs game code to be animated.
- The Hangar tab shows the hangar where the ships are chosen, with the game's ships and those of all mods (`src/editor/hangar_ui.cpp`,
  `hangar_scene.cpp`). Which spot a ship gets, its height, scale and shadow, and whether its `ship.ini` is right come from the game's own
  code (`src/craft/mod_ships.c` and the end of `src/frontend/select_craft.c`, through `hangar_info.c`). The picture is
  made by the game's renderer, as the hangar of the game is (`hangar_gpu.c`), so it follows the settings of the Lighting and Display menus. Where
  that cannot draw it (the original renderers, no room left for the materials beside the level's) it is made on the CPU, without those.
  - Left: the mods' ships, the game's ships and the free spots. A mod whose ship the game would leave out is red, and says why.
  - The view: the game's camera going from ship to ship as in the game (`<` `>` or the arrow keys: the next to the left and right), or a free one
    (drag: round, right button: look, middle: move, wheel: nearer; From above). Click a ship or spot to choose it.
  - Take off plays the ship's way out with the game's cameras. With the free camera on you see the game's fly along.
  - Play (F5) shows only the hangar, as it is in the game: left and right, up at the Falcon and down again go from ship to ship, up and down
    go through those that share a spot, a click goes to a ship. Enter, or a click on the ship in front, lets it take off. Space plays
    what a mod has to say about its ship (`hangar/*.wav`, [Mods](mods.md#sounds)). When it is out, or
    with Esc, everything is back at the beginning. Drag to look round; the next key goes on from the game's camera. Esc or F5 ends it.
  - Drawn over it, each with its box: the camera's way and what it looks at, the ways out, the spots with the room they have, names, and
    where the camera stands at the take-offs. The mission sets the planet outside and the side on which ships leave.
  - Right: the settings of the ship. What you change is shown at once; Save (Ctrl+S) writes it into `ship.ini` with your comments kept, and
    Revert goes back. A grey name is a setting that the file does not have; right-click a white one to take it out. "Draw one from the
    model" makes the blueprint icon. "Open the folder" is for the sounds of its description; those that are there can be played.
  - A ship with a script ([Mods](mods.md#scripts)) moves as it says. "Reload script" reads `ship.lua` again. What it prints
    and what is wrong with it is in the Console.
  - Reload mods reads the folders again, after an export from Blender.
- The Console (`src/editor/console.cpp`) has every line of `rogue_re.log` since the start, with warnings and errors marked: what the scripts of
  mods print, why one is off and in which line, what is wrong with a `ship.ini`, files that could not be read or written. It is a tab beside
  Project, and a panel at the bottom of the Hangar and Animation tabs. The status bar shows the last problem and how many there are; a click
  there opens and closes it, and so do its x and View > Console. Collapse shows equal lines once, the three numbers hide a kind, a click shows a long line whole, and a
  double-click on one about a mod goes to its ship in the hangar.
- Packages: right-click a model, a package or a mod's folder in the Project window ([Mods](mods.md), Packages).
- The editor follows Windows' display scale (and the monitor's, when the window moves). It always starts in a window.

`src/editor/asset_db.cpp` reads the archive and decodes the assets with the C++ standard library and SDL3 audio only, so it
builds on Linux as well. The rest of the editor's shell is still Windows-only. `tests/editor/t_assets.cpp` decodes every
package, picture list, sample and clip, writes every clip back byte for byte (and again after adding and deleting a key),
and writes contact sheets of model previews, textures and clip poses. `RE_EDITOR_SELFTEST=3` walks
through the asset panels and edits, saves and removes a copy of `atat_walk` in the Animator.

In edit mode nothing spawns or moves, there is no HUD, no speech and no subtitles. The camera is the editor's own:
`editor_AfterCamera` writes it into the active game camera.

## Files and mods

`src/re/mods.c` lets mods replace the game's data and add to it without changing `DATA\OUT\DATA.HDR` / `DATA.DAT` ([Mods](mods.md)):

- Loose files: `mods\<mod>\<group>\<path>`, e.g. `mods\editor\data\level\lv_0\dat`. When a group is registered, every file that
  exists there replaces the file of the same path (`gsys_RegisterResource` patches the directory entry; the load and get-data
  jobs then read the loose file). A file of another path is added (`mods_FindAdded`).
- A whole archive: `mods\<mod>\DATA.HDR` and `DATA.DAT` are read instead of the game's when the game starts with `-mod <mod>`.
  File > Export archive in the editor writes one: the game's archive with the mod's loose files in it.

Save (Ctrl+S) writes `mods\<mod>\data\level\lv_N\dat`. The default mod is `editor`.

## The actor file

`src/editor/level_dat.c` reads and writes `level/lv_N/dat`. Its header comment describes the format. Every record is kept
as its fixed bytes plus the pieces that its pointer fields reach, so unknown fields survive. On writing, the ids (+4), sizes
(+8) and the name table are made again. `tests/editor/t_level_dat.c` checks it against all 20 levels: each one is written
back byte for byte, including after renaming every record and renaming it back.

## Not yet

These are not done yet: terrain, lights, fog and sky (`hmp`, `LevelParams` in the EXE), mission scripts (a trigger graph is
planned), and importing new models (the Blender add-on writes them into a mod, [Making a ship in Blender](ship_modelling.md)). File >
Export archive leaves out the files that a mod adds. The hangar's own level (`frontend/hangar`) can be looked at on the Hangar screen, not
edited. The light on the ships there and their shadows are only roughly the game's.
