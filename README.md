# Rogue Squadron 3D decompilation

Readable C source for *Star Wars: Rogue Squadron 3D* (PC, 1998, update 1.2). **All 4,301 of the game's own functions are
decompiled**, each checked against the original, and the source builds into a game you can play: on Windows, natively on
Linux, and on the Steam Deck.

You need your own copy of the game. The repository holds no game data, and the builds take it from your copy.

**[Downloads](https://github.com/bkacjios/rs3d/releases)** for Windows, Linux with the Steam Deck, Android, the New Nintendo 3DS, and Macs with an Apple chip (not yet played on one): they have no game data in
them either and look for your copy when they start. "Nightly" is the newest state of the source.

**[Documentation in the wiki](https://github.com/bkacjios/rs3d/wiki)**: building, running, passcodes, the level editor, the
Nintendo 64 version and how the engine works.

## What you get

- **The original game**, behaving as it did, quirks included. Every place where a build can differ is listed in
  [Differences from the original](docs/deviations.md).
- **Fixes** for the original's crashes, and no CD check (`RE_FIXES`, `RE_GOG`).
- **Enhancements**: any resolution and wide screen, menus at full resolution, window or borderless full screen, low audio
  latency (`RE_ENHANCEMENTS`), and gamepads laid out like the N64 version.
- **Modern renderers**: Direct3D 11 and 12, OpenGL and Vulkan, with antialiasing, texture filtering, ambient occlusion,
  better lighting and fog (`RE_MODERN_RENDERER`).
- **Native Linux** and a one-file **AppImage** for the Steam Deck.
- An **Android** app, with controls on the screen or a gamepad.
- **New Nintendo 3DS**, in 3D.
- **A level editor** with a model animator, and playback of the game's sounds, songs, voice lines and pictures.
- **Other versions in the same source**: the first release, 1.0 (`RE_V10`), and the Nintendo 64 release's game code where it
  differs (`RE_N64`).

## Quick start

```sh
git submodule update --init
cmake -S . -B build-exe -G Ninja -DRE_STANDALONE=ON -DRE_ORIGINAL_EXE=<your ROGUE SQUADRON.EXE>
cmake --build build-exe        # -> build-exe/Rogue Squadron RE.exe: copy it into the game's folder and start it
```

Needs `i686-w64-mingw32-gcc`, CMake, Ninja and `python3` with `pefile`. Linux, the AppImage and every build option:
[Building](docs/building.md). Starting it, controls and switches: [Running](docs/running.md).

Never publish such a build: it contains the game's data. Built with `RE_ORIGINAL_EXE=none` the program holds nothing from the
original EXE and finds the player's own copy when it starts:
[A build without the original's data](docs/building.md#a-build-without-the-originals-data).

## How it was made

The hook build, `rogue_re.dll`, is loaded into the original EXE and sends each original function to its C version. Every
function can be switched back to the original to compare, and differential tests run original and C code from the same
state and compare the results, calls and memory. See [Hooking](docs/hooking.md).

| Part of the game | Functions |
|---|---|
| Platform and boot: gsys layer, input, main loop | 368 |
| Renderer: DirectDraw/Direct3D/Glide, render effects | 407 |
| Game objects, craft flight, weapons, AI, camera | 602 |
| Missions: level scripts, object handlers | 620 |
| Audio: MusyX music, DirectSound, voice | 572 |
| Front end: menus, pilot profiles, briefings | 383 |
| INSANE engine runtime: data bundles, files, scripts, video | 510 |
| Fett: PC shell UI, GUI windows, image readers | 839 |
| **Total** | **4,301** |

Not counted: the libraries in the EXE. The C runtime is replaced, and zlib and libjpeg are their original releases with the
game's changes as patches.
`IFORCE2.dll`, Immersion's force feedback library, is a separate file and not decompiled.

## Documentation

| | |
|---|---|
| Using it | [Building](docs/building.md) · [Running](docs/running.md) · [Extracting the data](docs/extracting.md) · [Level editor](docs/editor.md) · [Mods](docs/mods.md) · [Passcodes](docs/passcodes.md) |
| Versions | [PC versions](docs/versions.md) · [Nintendo 64](docs/n64.md) · [Differences from the original](docs/deviations.md) |
| Developing | [Hooking, tools and tests](docs/hooking.md) |
| The engine | [Simulation](docs/sim.md) · [Objects](docs/objects.md) · [Missions](docs/missions.md) · [Front end](docs/frontend.md) · [Renderer (HAL)](docs/hal.md) · [Audio](docs/audio.md) · [Movies (SMUSH)](docs/smush.md) · [Fett shell](docs/fett.md) · [INSANE core](docs/insane_core.md) · [INSANE files](docs/insane_file.md) · [INSANE scripts](docs/insane_script.md) · [Archive formats](docs/formats.md) |
