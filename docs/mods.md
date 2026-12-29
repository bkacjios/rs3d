# Mods

A mod is a folder in `mods`, beside the game's `DATA` folder. The game loads every one it finds there; nothing has to be switched on.
Its files go by the names they have in the game's data (the editor's asset browser shows them):

```
mods\my_mod\data\imp_stuff\tiefighter_HMT   replaces the game's file imp_stuff/tiefighter_HMT
mods\my_mod\data\my_mod\ship_HMT            the game has no such file: it is added under this name
```

`data` is the group of the files, `data` or `data2`. Upper and lower case do not matter.

- To switch a mod off, put `_` in front of its folder's name, or take it out of `mods`.
- Where two mods have the same file, the one whose folder comes first in the alphabet wins. `rogue_re.log` says which files were taken
  and which were not.
- `-mod <name>` loads only that mod, also one with `_` in front; `-nomods` loads none.
- The editor saves into `mods\editor`, so the game shows what was saved there. The editor itself uses only the mod it edits.
- A whole archive (`DATA.HDR` and `DATA.DAT` in the mod's folder, File > Export archive in the editor) stands for all of the game's data.
  It is used with `-mod <name>` only.

An added file does nothing by itself: something has to ask for it by its name, as a `ship.ini` does for its model.

## A ship

A file `ship.ini` in the mod's folder makes a new ship to fly. [`mods/tie_advanced`](../mods/tie_advanced/ship.ini) is one to start from.
One mod has one ship, and there can be 16 of them. A ship flies as the TIE Interceptor does, with its own numbers. What the file does
not say is as with the TIE Fighter; only `name`, `package` and `model` have to be there. A `;` begins a comment.

`rogue_re.log` tells which lines were wrong, and why a ship was left out.

| Section | Setting | What it is |
|---|---|---|
| `[ship]` | `name` | shown in the hangar, up to 23 letters |
| | `package` | the model's two files without `_HMT` and `_HOB`, `imp_stuff/tieadvanced` for `data\imp_stuff\tieadvanced_HMT` |
| | `model` | the model's name in the package: up to 15 small letters, digits and `_`, no digit at the end, and none that a model of the game has |
| | `code` | the passcode that unlocks it. For now only `YOURFATHER` is known; with another or none the ship is always there |
| | `missions` | it goes where this one may: `xwing`, `ywing`, `awing`, `vwing`, `tie`, `naboo` |
| | `cutscene_like` | the model of the game whose sound and shadow it has in the cutscenes, `tie_bomber` |
| `[flight]` | `shields` | 1 to 5000; the TIE Fighter has 75, the Y-wing 350 |
| | `turn` | how nimble it is, 1.45 for the TIE Fighter |
| | `speed_min`, `speed_cruise`, `speed_max` | 0.5 to 15; the TIE Fighter has 2.25, 3.0 and 4.125 |
| | `brake`, `accelerate` | how fast it gets slower and faster, 0.2 and 0.4 |
| | `burst` | speed of a burst on the special button, 0 none; the TIE Advanced has 6.0 |
| | `camera`, `camera_pull` | how far behind the camera is, and how much speed (less is more) takes it back: 0.375 and 1.875 |
| `[guns]` | `laser` | `green` or `red` |
| | `damage` | times that of a normal laser |
| | `delay_single`, `delay_both` | seconds between shots, the guns in turn and together |
| `[special]` | `weapon` | `none`, `bombs`, `missiles`, `seeker_missiles`, `torpedoes`, `seeker_torpedoes`, `cluster_missiles`, `seeker_cluster_missiles` |
| | `ammo` | how many, up to 99 |
| `[sound]` | `engine` | whose: `xwing`, `ywing`, `awing`, `vwing`, `speeder`, `falcon`, `tie`, `t16`, `naboo` |
| | `deeper` | `yes`: the engine and the lasers sound lower |
| `[shadow]` | `shape`, `width`, `length` | on the ground: `tie`, `flyer`, `round` or `tie_bomber`, and its size |
| `[hangar]` | `place` | where it stands. For now there is `interceptor_right` only; ships that share it are looked through with left and right |
| | `height`, `scale` | of the model there, 27.04 and 0.175; a larger height is lower, the floor is at about 29 |
| | `shadow` | width and length of its shadow on the floor |
| | `lines` | what is said about it, up to 4 numbers of lines in `mods\hangar_speech.bin` ([Extracting](extracting.md)) |
| `[icon]` | `file` | the blueprint icon, a `.tga` of 64 x 80 pixels in 16 greys, white lines on a clear ground |
| | `level_size`, `shield_size` | its width and height on the level select and at the shield, 1 is the size of the original's |

The model needs these points: two `a_b` for the guns, `scnd` for missiles and torpedoes, `zb` for bombs, and two `trl` for the streaks
of a burst. There is no exporter yet; `tools/tie_advanced.py` shows how the TIE Advanced's files are written from Blender.

Give away only what you made yourself. The game's own files, also changed ones, are copyrighted.
