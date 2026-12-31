# Extracting the game's data

```sh
tools/extract/extract.sh ../ROGUE/ROGUE ../export          # the folder with BUNDLE.000 and DATA/, then the output folder
tools/extract/extract.sh ../ROGUE/ROGUE ../export --fbx    # the models as .fbx too (needs Blender)
```

Needs CMake, a C++20 compiler, `python3` with `numpy` and `Pillow`, `libgsm` and an `ffmpeg` that decodes `sanm`.

| Output | Content | Made by |
|---|---|---|
| `archives/` | the files of every `BUNDLE.00x` and of `DATA.DAT`, with a manifest each | `rsarc/` |
| `models_glb/`, `textures/`, `texture_animations/` | models with rig and walking clips, textures, animated textures | `models.py` |
| `sounds/`, `speech/` | samples; voice lines named after their subtitles | `sounds.py` |
| `sounds/launcher/`, `videos/` | the menus' sounds and animated backgrounds (`.snm` original, `.mkv` lossless, `.mp4`) | `menu.py` |
| `models_fbx/` | with `--fbx` | `to_fbx.py` |

`build-rsarc/rsarc pack <dir> <file>` makes an archive again from an extracted folder; unchanged, it is identical to the original.
The output is copyrighted game data: never publish it.

## Hangar descriptions from Rogue Leader and Rebel Strike

```sh
python3 tools/extract/leader_speech.py "Rogue Leader.iso" ../ROGUE/ROGUE     # .iso, .gcm or .gcz; then the folder with BUNDLE.000
python3 tools/extract/leader_speech.py "Rogue Leader.iso" ../ROGUE/ROGUE "Rebel Strike.iso"       # the TIE Bomber too; needs ffmpeg or Blender
```

Takes the descriptions of the Naboo Starfighter, the TIE Fighter, the TIE Advanced and Slave I from your own disc (GameCube, USA),
and that of the TIE Bomber from Rebel Strike if you give that disc as well (its sound is Ogg Vorbis, which ffmpeg or Blender decodes), makes
them sound like this game's lines and writes them as `.wav` files into the mods of these ships (`mods/slave1/hangar/1.wav`), and those of the
Naboo Starfighter into `mods/naboo_speech/speech` ([Mods](mods.md), Sounds). The hangar then plays them on the space bar, as it does the others.
A `mods/hangar_speech.bin` of an earlier version is not read any more and can be deleted.
This too is copyrighted: never publish it.
