# Level editor

`-DRE_EDITOR=ON` (Windows, with `RE_MODERN_RENDERER` and `RE_ENHANCEMENTS`) adds the level editor to the standalone EXE. Start it
with `-editor [level]` (0..19, see `docs/missions.md`), optionally `-mod <name>`. Without `-editor` the game is unchanged.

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

In edit mode nothing spawns or moves, there is no HUD, no speech and no subtitles. The camera is the editor's own:
`editor_AfterCamera` writes it into the active game camera.

## Files and mods

`src/re/mods.c` lets mods replace the game's data without changing `DATA\OUT\DATA.HDR` / `DATA.DAT`:

- Loose files: `mods\<mod>\<group>\<path>`, e.g. `mods\editor\data\level\lv_0\dat`. When a group is registered, every file that
  exists there replaces the file of the same path (`gsys_RegisterResource` patches the directory entry; the load and get-data
  jobs then read the loose file). New paths are not added.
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
planned), new models, and adding new files to a mod (only replacing existing ones).
