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
The TIE Fighter, the TIE Bomber and the cloud car are mods too (`mods/tie_fighter`, `mods/tie_bomber`, `mods/cloud_car`), with a model that
the game already has: such a mod is only a `ship.ini` and an icon. Slave I (`mods/slave1`) also has a script. Without its folder a ship is
not there.
The Blender add-on writes the first one for a new ship ([Making a ship in Blender](ship_modelling.md)).
One mod has one ship, and there can be 16 of them. A ship flies as the TIE Interceptor does, or the Naboo Starfighter
(`base`), with its own numbers. What the file does
not say is as with the TIE Fighter; only `name`, `package` and `model` have to be there. A `;` begins a comment.

The mods page of the options says why a ship was left out, `rogue_re.log` also which lines were wrong.

| Section | Setting | What it is |
|---|---|---|
| `[ship]` | `name` | shown in the hangar, up to 23 letters; shown in capitals |
| | `package` | the model's two files without `_HMT` and `_HOB`, `imp_stuff/tieadvanced` for `data\imp_stuff\tieadvanced_HMT` |
| | `model` | the model's name in the package: up to 15 small letters, digits and `_`, no digit at the end. A new model needs a name that no model of the game has |
| | `code` | the passcode that unlocks it, a word of your own: up to 10 letters A to Z and spaces. Without one the ship is always there. Ships with the same code are unlocked together; one of the game's codes ([Passcodes](passcodes.md)) does both |
| | `missions` | it can be chosen where this one may go, and only stands in the hangar on the other missions: `xwing`, `ywing`, `awing`, `vwing`, `tie`, `naboo` |
| | `cutscene_like` | the model of the game whose sound and shadow it has in the cutscenes, `tie_bomber`; for a model of the game its own name |
| | `base` | the ship of the game that it is made of: `tie`, or `naboo` with that one's guns and cockpit. `naboo` cannot have `bombs` or a `burst` |
| | `pilot_pictures` | the names of two pictures in the model, a pilot from the front and from the side, that are only stand-ins: the game puts the X-wing's pilot there from its own data. They have to be of the same size and kind as those |
| `[flight]` | `shields` | 1 to 5000; the TIE Fighter has 75, the Y-wing 350 |
| | `turn` | how nimble it is, 1.45 for the TIE Fighter |
| | `speed_min`, `speed_cruise`, `speed_max` | 0.5 to 15; the TIE Fighter has 2.25, 3.0 and 4.125 |
| | `brake`, `accelerate` | how fast it gets slower and faster, 0.2 and 0.4 |
| | `thrust`, `drag` | how strongly it pushes forward, and how soon it stops sliding aside: 0.15 and 0.075 |
| | `burst` | speed of a burst on the special button, 0 none; the TIE Advanced has 6.0 |
| | `camera`, `camera_pull` | how far behind the camera is, and how much speed (less is more) takes it back: 0.375 and 1.875 |
| `[guns]` | `laser` | `green` or `red` |
| | `damage` | times that of a normal laser |
| | `delay_single`, `delay_both` | seconds between shots, the guns in turn and together |
| `[special]` | `weapon` | `none`, `bombs`, `missiles`, `seeker_missiles`, `torpedoes`, `seeker_torpedoes`, `cluster_missiles`, `seeker_cluster_missiles` |
| | `ammo` | how many, up to 99 |
| `[sound]` | `engine` | whose: `xwing`, `ywing`, `awing`, `vwing`, `speeder`, `falcon`, `tie`, `t16`, `naboo`, `cloud_car` or `shuttle` |
| | `deeper` | `yes`: the engine and the lasers sound lower |
| `[shadow]` | `shape`, `width`, `length` | on the ground: `tie`, `flyer`, `round` or `tie_bomber`, and its size |
| `[hangar]` | `spot` | where it stands, see below. Without one it gets a free spot that it fits |
| | `height`, `scale` | of the model there. A larger height is lower, the floor is at about 29.3; without one it is as high above the floor as the TIEs. 0.175 is the scale of the game's ships |
| | `shadow` | width and length of its shadow on the floor |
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
| `interceptor_left`, `interceptor_right` | beside it; the mods `tie_fighter` and `tie_advanced` are there | 2.6, 3.0 |
| `bomber`, `cloud_car` | between the V-wing and the Y-wing, and between the snowspeeder and the A-wing; the mods `tie_bomber` and `cloud_car` are there | 3.6, 3.6 |
| `slave1` | in the middle, between the Naboo Starfighter and the V-wing; the mod `slave1` is there | 5.6 |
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

### Seeing it without the game

The editor has a Hangar screen: the hangar with the ships of all mods at their spots, the ways of its camera, and the settings of the
`ship.ini` to change while you look at the ship ([Level editor](editor.md)). Its Play button goes through the hangar with the game's keys.

### The model

The model needs these points: two `a_b` for the guns, `scnd` for missiles and torpedoes, `zb` for bombs, and two `trl` for the streaks
of a burst. A Blender add-on writes it with all of them: [Making a ship in Blender](ship_modelling.md).

## Sounds

A mod's own sounds are ordinary `.wav` files in its folder. Nothing has to name them, where they are says what they are for:

| File | What it is |
|---|---|
| `mods\my_mod\hangar\*.wav` | said about the mod's ship in the hangar, on the key for the descriptions. Up to four, one after the other in the order of their names: `1.wav`, `2.wav` |
| `mods\my_mod\speech\12.wav` | played in place of the game's voice line 12, wherever the game says it. The editor lists the lines with their numbers and subtitles (`speech` in the Project window) and plays them. The subtitle stays |
| `mods\my_mod\speech\naboo_1.wav` to `naboo_4.wav` | said about the Naboo Starfighter in the hangar, of which the game itself says nothing |

- Any rate up to 48000 Hz, 8, 16, 24 or 32 bits, not compressed (PCM), up to 3 minutes. Stereo becomes mono. A higher rate is divided.
- They are as loud as the game's lines if they are recorded as loud; the volume of the speech in the options goes for them too.
- What is wrong with a file is told in `rogue_re.log` and on the mods page, once the game has tried to play it. The editor shows it at once,
  and plays the files: in the Project window, and in the Hangar screen, where "Open the folder" shows where to put them.
- The descriptions for the ships that come with this project are from other games. They are not here, but you can take them from your own
  discs ([Extracting](extracting.md)). A package leaves such files out.

## Scripts

What a `ship.ini` cannot say, a `ship.lua` beside it can: parts of the model that move, engines that burn, cameras of its own, another way
to stand in the hangar. [`mods/slave1/ship.lua`](../mods/slave1/ship.lua) is one to start from. The file makes a class of its ship and
returns it:

```lua
local MYSHIP = class.create("MyShip", "Ship")

function MYSHIP:MyShip()                -- the constructor: a mission or the hangar begins
	self:super()
	self.angle = 0
end

function MYSHIP:OnFly(dt)               -- in a mission, every frame; dt: seconds since the last one
	self.angle = self.angle + 90 * dt
	self:TurnPart("dish", 0, self.angle)
end

return MYSHIP
```

The game calls these, if the ship has them:

| | |
|---|---|
| `OnFly(dt)` | in a mission, every frame |
| `OnEngines(speed)` | wherever the engines are drawn but in the hangar: missions and cutscenes |
| `OnHangar(t)` | in the hangar, every frame. `t` is 0 while the ship is parked, goes up to 1 as it takes off and stays there |

And the ship can use:

| | |
|---|---|
| `GetSpeed()`, `GetSpeedRange()` | how fast it is; the slowest, the cruising and the highest speed of its `ship.ini` |
| `GetPitch()`, `GetRoll()` | the stick, -1 to 1: more than 0 lifts the nose, and is to the right |
| `GetShields()` | what is left of them, 0 to 1 |
| `TurnPart(name, pitch, yaw, roll)` | turns a part (a node of the model, by its name) by so many degrees from where it is in the model. It stays so until the next call. Up to 16 parts |
| `SetThrust(thrust)` | how far the engines burn, 0 to 1: the meshes `eng_a` (halos) and `eng_b` (flames) of the model, made of quads. A ship with a script has no other flames |
| `SetCamera(camera, spot)` | only in the constructor: moves one of the 16 outside cameras of the game, 0 to 15. `spot` is a table with any of `x`, `y`, `z`, `target_x`, `target_y`, `target_z`; -y is up |
| `GetScale()`, `GetFloor()`, `GetBottom()` | in the hangar: the size there, how far the floor is below the ship's middle, and how far down the model goes |
| `SetTilt(degrees)`, `SetTurn(degrees)` | in the hangar: on its back at 90; to the side, from the way that it flies out |
| `SetLift(distance)`, `SetHover(amount)` | in the hangar: lower by so much; 0 it stands still, 1 it sways as the other ships do |
| `SetFloorShadow(width, length)` | in the hangar: times the size of its shadow |

A script only changes how its ship looks. How it flies, its guns and its shields are up to the `ship.ini`.

It is Lua 5.1 with LuaJIT's additions to the language, and `math`, `string`, `table` and `bit`. `print` writes into `rogue_re.log`, up to 200 lines from
each beginning on.
`require` only knows `game` (what `Ship` is made of), `class` and `class.object`, which are there as `class` and `object` anyway; how classes
work is in [`assets/scripts`](../assets/scripts). A mod's script is that one file.

Every mod has a Lua of its own, so mods do not see each other. There are no functions for files, programs, the network, the clock or
compiled code, not even hidden ones, and none that run a text as code. A script may use 16 MB, and a call a million steps or so. One that
goes wrong or takes too long is switched off until the game starts again; the ship flies on without it, and the mods page and
`rogue_re.log` say what happened and in which line. The same goes for the editor, where "Reload script" on the Hangar screen reads the file
again, and the Console shows its errors and what it prints.

## Packages

A mod is given away as a `.zip` with its folder in it; who gets it unpacks that into their `mods` folder. The editor makes and reads them:

- Right-click a mod's folder, its model or its `ship.ini` in the Project window and choose "Export as mod package...", or use the button on
  the Hangar screen. The list shows what goes into it: every file of the mod, and the ship's model if that is in another mod. Files that are
  the game's own are found by what is in them and always stay out: everyone who plays has them, so a ship with one of the game's models only
  names it. Files that change one of the game's are left out unless you tick them. The package is written to `mods\_packages\<mod>.zip`.
- "Make a ship of it and export..." on any other model writes the `ship.ini` first, with an icon drawn from the model.
- File > Import mod package... unpacks one from `mods`, `mods\_packages` or a path that you type. It takes only a single mod folder, asks
  before it writes over a mod that is there, and refuses a package that would write outside of that folder or has a program in it.

Give away only what you made yourself. The game's own files, also changed ones, are copyrighted.
