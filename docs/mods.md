# Mods

A mod is a folder in `mods`, beside the game's `DATA` folder. The game loads every one it finds there; nothing has to be switched on.
Its files go by the names they have in the game's data (the editor's asset browser shows them):

```
mods\my_mod\data\imp_stuff\tiefighter_HMT   replaces the game's file imp_stuff/tiefighter_HMT
mods\my_mod\data\my_mod\ship_HMT            the game has no such file: it is added under this name
```

`data` is the group of the files, `data` or `data2`. Upper and lower case do not matter.

- The box "Mods" on the general page of the options leads to a list of them, with a check box for each: without the check mark a mod
  stays off, from the next start of the game on (`ModsOff` in `rogue_re.ini`). The list also says what is wrong with a mod, or the
  passcode of its ship; `rogue_re.log` has all of it.
- A folder with `_` in front of its name is left alone, and is not in the list.
- Where two mods have the same file, the one whose folder comes first in the alphabet wins. `rogue_re.log` says which files were taken
  and which were not.
- `-mod <name>` loads only that mod, also one that is off or has `_` in front; `-nomods` loads none.
- The editor saves into `mods\editor`, so the game shows what was saved there. The editor itself uses only the mod it edits.
- A whole archive (`DATA.HDR` and `DATA.DAT` in the mod's folder, File > Export archive in the editor) stands for all of the game's data.
  It is used with `-mod <name>` only.

An added file does nothing by itself: something has to ask for it by its name, as a `ship.ini` does for its model.

## A ship

A file `ship.ini` in the mod's folder makes a new ship to fly. [`mods/tie_advanced`](../mods/tie_advanced/ship.ini) is one to start from.
The Blender add-on writes the first one for a new ship ([Making a ship in Blender](ship_modelling.md)).
One mod has one ship, and there can be 16 of them. A ship flies as the TIE Interceptor does, with its own numbers. What the file does
not say is as with the TIE Fighter; only `name`, `package` and `model` have to be there. A `;` begins a comment.

The mods page of the options says why a ship was left out, `rogue_re.log` also which lines were wrong.

| Section | Setting | What it is |
|---|---|---|
| `[ship]` | `name` | shown in the hangar, up to 23 letters; shown in capitals |
| | `package` | the model's two files without `_HMT` and `_HOB`, `imp_stuff/tieadvanced` for `data\imp_stuff\tieadvanced_HMT` |
| | `model` | the model's name in the package: up to 15 small letters, digits and `_`, no digit at the end, and none that a model of the game has |
| | `code` | the passcode that unlocks it, a word of your own: up to 10 letters A to Z and spaces. Without one the ship is always there. Ships with the same code are unlocked together; one of the game's codes ([Passcodes](passcodes.md)) does both |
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
| `[hangar]` | `spot` | where it stands, see below. Without one it gets a free spot that it fits |
| | `height`, `scale` | of the model there. A larger height is lower, the floor is at about 29.3; without one it is as high above the floor as the TIEs. 0.175 is the scale of the game's ships |
| | `shadow` | width and length of its shadow on the floor |
| | `lines` | what is said about it, up to 4 numbers of lines in `mods\hangar_speech.bin` ([Extracting](extracting.md)) |
| `[icon]` | `file` | the blueprint icon, a `.tga` of 64 x 80 pixels in 16 greys, white lines on a clear ground |
| | `shield_file` | another picture of the same kind for the shield; without it `file` is used there too |
| | `level_size`, `shield_size` | its width and height on the level select and at the shield, 1 is the size of the original's |

### Spots in the hangar

Ships that name the same spot share it: down and up go through them, and the name shows which one it is (`X-WING 1/2`). The game's own
ship comes first. At the TIEs behind the Falcon, left and right go between the three spots, up through the ships of one, and down leads
back. At the Falcon only down goes through its ships, as up leads to the TIEs.

| Spot | Where | Reach |
|---|---|---|
| `xwing`, `awing`, `ywing`, `vwing`, `speeder`, `naboo` | with the game's ship of that name | 4.5, 4.0, 4.6, 4.0, 4.0, 4.2 |
| `falcon` | with the Falcon | 9.5 |
| `interceptor` | behind the Falcon, with the TIE Interceptor | 2.3 |
| `interceptor_left`, `interceptor_right` | beside it; the TIE Fighter and the TIE Advanced are there | 2.6, 3.0 |
| `bomber`, `cloud_car`, `slave1` | with the ship of that name, which is there with its passcode | 3.6, 3.6, 5.6 |
| `left_corner` | free: beside the X-wing, by the wall on the left | 4.3 |
| `left_bay` | free: by the left wall, between the Naboo Starfighter and the V-wing | 4.0 |
| `left_wall` | free: in the back on the left, behind the TIE Bomber | 3.6 |
| `right_bay` | free: by the right wall, behind the snowspeeder | 3.2 |
| `right_wall` | free: farther back on the right | 3.0 |
| `centre` | free: in the middle, in front of the Falcon | 5.5 |
| `left_doors`, `right_doors` | free: in the corners by the doors | 3.0 |
| `doors` | free: in front of the doors, between the X-wing and the A-wing | 3.2 |

The reach is what fits: from the middle of the ship to its farthest side, times `scale` (the X-wing's is about 2.7). A larger ship is
shown smaller there. The camera passes over free spots that no ship is at.

### Passcodes

The code is typed on the passcode page like the others and is saved with the pilot, by its text: `PlayerProfiles\Player_NN.codes`, one
a line. While a mod is away its code stays in that file. A code that starts something in the game (`CHICKEN`, `CREDITS`) cannot be used.

### The model

The model needs these points: two `a_b` for the guns, `scnd` for missiles and torpedoes, `zb` for bombs, and two `trl` for the streaks
of a burst. A Blender add-on writes it with all of them: [Making a ship in Blender](ship_modelling.md).

Give away only what you made yourself. The game's own files, also changed ones, are copyrighted.
