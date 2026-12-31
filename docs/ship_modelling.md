# Making a ship in Blender

[`tools/blender/rs3d_ship.py`](../tools/blender/rs3d_ship.py) is an add-on that writes a ship from Blender into the game's `mods` folder, ready
to fly. It is for Blender 4.2 and later, tried with 5.3. What a mod can set besides the model is in [Mods](mods.md).

1. In Blender: Edit > Preferences > Add-ons > Install from Disk, choose `rs3d_ship.py`, and switch it on.
2. Model the ship. It flies towards **+Y**, up is **+Z**, and it turns about the origin of the scene. An X-wing is about 38 units long, a
   TIE Fighter's cockpit nearly 6 wide; the export has a scale as well.
3. Add > Rogue Squadron 3D ship points, and move the points to their places.
4. File > Export > Rogue Squadron 3D ship. Open the game's `mods` folder and type the mod's name, as `my_ship`: up to 15 small letters, digits
   and `_`, no digit at the end.
5. Start the game. The ship stands in the hangar, and can be chosen on the missions where the TIE Interceptor may go. `mods\my_ship\ship.ini` has its name,
   guns, speed and the rest: change it there. Exporting again leaves that file as it is.

If something cannot be exported, Blender says what, and nothing is written. If the ship is not in the hangar, `rogue_re.log` says why.

## The model

Everything visible is exported, with its modifiers (Mirror, Bevel and so on); what is switched off for renders is not. Objects from
geometry nodes or collection instances have to be made real first (Object > Apply > Make Instances Real).

- **Faces**: the game's own ships have some hundreds. A few thousand work but may run slower; above some 20,000 the export stops.
- Only the front of a face shows. If parts are missing in the game, turn their normals outwards (Mesh > Normals > Recalculate Outside). A
  material with `two_sided` in its name shows from both sides.
- **Materials**: each gets one picture, the one that leads to Base Color, or else its plain colour. Other nodes are not exported; bake them
  into a picture. There can be 32.
- **Pictures** are made powers of two, 16 to 256 pixels on a side, with 256 colours. The game's ships look best with small, rather grey ones.
  Where the picture is clear, the ship has a hole; half clear does not exist.
- A material with **emission** is not shaded, for engines and lamps.

## The light

The game does not light its ships: the light is painted on the corners of the faces. The export does that, from above and ahead, a little
blue as on the game's TIEs. "Darken corners" also darkens what other parts cover; it needs small faces to look good.

To paint it yourself, give the mesh a colour attribute called `light`. Middle grey (0.5) leaves the picture as it is, white makes it twice as
bright.

## Points

They are empties with these names; `.L`, `.R` or `.001` after them do not matter. One that is missing is placed by the size of the ship.

| Name | How many | What for |
|---|---|---|
| `gun` | 2, or 1 and the other is its mirror image | where the lasers leave |
| `missile` | 1 or 2 | where missiles and torpedoes leave |
| `bomb` | 1 or 2 | where bombs drop |
| `streak` | 2, or 1 as with `gun` | the streaks of a burst of speed, at the ends of the wings |
| `engine` | 2, or 1 as with `gun` | the middle of the engines |

Where the ship can be hit is one box around it. For a closer fit make cubes called `box` (`box.001` and so on, up to 16); they are not drawn.

## Without the window

```
blender -b my_ship.blend -P tools/blender/rs3d_ship.py -- --mods "<game>\mods" --mod my_ship [--name "MY SHIP"] [--scale 1] [--dark-corners]
```
