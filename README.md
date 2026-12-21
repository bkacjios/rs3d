# Rogue Squadron 3D decompilation

Readable C source for *Star Wars: Rogue Squadron 3D* (PC, 1998). All of the game's own functions (4,301) are decompiled.
The source builds in two ways:

- `rogue_re.dll`, loaded into the **original** EXE, where it redirects every original function to the new code. Each
  function can be switched off to compare it with the original.
- `Rogue Squadron RE.exe`, a standalone EXE that needs no hooking (`-DRE_STANDALONE=ON`). It runs the game
  (menus and missions played). The data itself still comes
  from your own copy of the original EXE at build time; moving it into C is the current work.

You need your own copy of the game. The repository holds no original game data.

The code is that of the official update 1.2 (EXE sha256 `90c94640...`, PE timestamp 1999-06-28). GOG and Steam use the same
build with two small patches. `docs/versions.md` lists what changed between the releases, `docs/deviations.md` every place
where this code can behave differently from the original.

## Build options

- `-DRE_STANDALONE=ON`: build `Rogue Squadron RE.exe`, which runs without the original EXE, instead of the hook DLL.
  `tools/make_image.py` makes an object file of the game's data from your original EXE (`-DRE_ORIGINAL_EXE=<path>`, default
  `../work/game/original.exe`; needs Python with `pefile`), and the linker places it like any other; the code reaches it
  with `RE_GLOBAL`, `RE_ARRAY` and `RE_ADDR` only. To check that no original address is left, build with
  `-DRE_IMAGE_BASE=0x10000000` and run `tools/check_image.py` on its `rogue_re.exe`. The result contains copyrighted data: never publish it. The
  libraries the game was linked with are replaced (`src/re/libs.c`): the compiler's C library, with the parts of the
  MSVC 5 debug CRT that the game can notice rewritten in `src/re/libs_crt.h`, and the original releases of zlib 1.0.9
  and libjpeg 6b (submodules in `third_party/`, so run `git submodule update --init` first) with INSANE's changes applied
  from `third_party/patches/` at configure time (needs `patch`). Checked against the EXE's own library code with
  `tests/insane/run_libs.sh`. Run it with `tools/run_game.sh --standalone`.
- `-DRE_V10=ON`: the code of the first release, 1.0, where it differs from 1.2 (`#ifdef RE_V10`). Default: OFF. The
  addresses and the game's data still come from the 1.2 EXE, so this cannot hook a 1.0 EXE, and differences that are only
  in the data stay as in 1.2. List: `docs/versions.md`, "The `RE_V10` build".
- `-DRE_N64=ON`: the game code of the Nintendo 64 release (USA 1.0) where it differs from the PC (`#ifdef RE_N64`).
  Standalone only. Default: OFF. It still uses the PC's data and platform code, so only the game's behaviour changes. List:
  `docs/n64.md`, "The `RE_N64` build".
- `-DRE_GOG=ON`: the two patches of the GOG/Steam EXE: no CD check, and no heap damage in the menus after a won mission.
- `-DRE_FIXES=ON`: crash fixes (`#ifdef RE_FIXES ... #else <original> #endif`): that same menu fix, and safer variants where
  the original crashes, reads uninitialised stack or needs the setjmp/longjmp trick. It leaves the CD check on. List:
  `docs/deviations.md`.

- `-DRE_ENHANCEMENTS=ON`: things the original never did. So far: the menus use the resolution chosen in the options
  (`src/dx_glue/menu_scale.c`; the original shows them in 640x480), the game goes on without the focus, and Alt+Enter or F11 switches
  between a window and a borderless full screen (`src/dx_glue/windowed.c`; start in a window with `RE_WINDOWED=1`). The mouse is
  captured only during missions. The options
  list the resolutions that the system reports and apply them at once, wide ones show more to the sides in missions, and sound is
  queued 100 ms ahead instead of 680.
- `-DRE_MODERN_RENDERER=ON` (standalone only, default OFF, in progress): a third video driver beside Glide and Direct3D 6, on
  bgfx (`src/bgfx_glue/`). It adds Direct3D 11, Direct3D 12, OpenGL and Vulkan to the video devices; start the game with
  `-v d3d11`, `-v d3d12`, `-v opengl` or `-v vulkan` to choose one, or pick it on the video page of the options, which also
  gets antialiasing, texture filtering, lighting, ambient occlusion (SSAO, HBAO, GTAO), fog by the distance from the eye,
  Wide screen, Full terrain, Full models and the choice of window, borderless or full screen. The audio page gets a master volume. Test: `tests/renderer/run_bgfx_shaders.sh <build dir>`.
  To see how the ray-traced lighting works, set `RE_RT_DEBUG` before starting the game: `1` colours the 3D picture by how
  it is lit (red terrain, green painted by its artist, blue the game's lights), `2` leaves the terrain out, `3` shows what
  darkens it (blue sun shadow, yellow turned from the sun) without the blur, `4` the darkness of shadows and ambient
  occlusion alone.
- `-DRE_SDL=ON` (standalone with `RE_MODERN_RENDERER`, which it turns on; default OFF, in progress): SDL3 in place of the old
  Windows interfaces, sharing code with the native Linux build (`src/sdl/`). So far: the settings are in `rogue_re.ini` in the
  game's folder in place of the registry (the first start copies what the registry has), and the game reads `DATA` from its own
  folder if it is there, so it needs no installation. Window, input and sound still use Windows directly. Force feedback is
  SDL's rumble on pads and joysticks, so it needs no `IFORCE2.dll`.
- `-DRE_EMBED_DATA=ON` (standalone on Windows; default OFF): the game's data (`BUNDLE.nnn` and `DATA` from
  `RE_EMBED_GAME_DIR`, default the folder of `RE_ORIGINAL_EXE`) go into the EXE, which is then all there is to the game. The
  first start unpacks them to `%LOCALAPPDATA%\Rogue Squadron RE`, and the game runs there: saves and `rogue_re.ini` are kept
  there too. One file with the game's data, so never publish it.

  `RE_GOG`, `RE_FIXES` and `RE_ENHANCEMENTS` default to ON for the standalone EXE and OFF for the hook DLL (= the original behaviour). The
  switches are independent: a plain 1.0 is `-DRE_V10=ON -DRE_GOG=OFF -DRE_FIXES=OFF -DRE_ENHANCEMENTS=OFF`.

## Layout

| path | content |
|---|---|
| `src/<dir>/` | the game code, one file per original source file where its name is known; headers sit next to the code and are included by their path from `src/` |
| `src/re/` | not game code: hook runtime, data access macros (`hook.h`), library replacements and start-up of the standalone EXE, input replay |
| `third_party/` | zlib 1.0.9 and libjpeg 6b as submodules, plus INSANE's changes as patches; bgfx, bx and bimg for `RE_MODERN_RENDERER`, with a patch for exclusive full screen; SDL for the native Linux build |
| `docs/` | how the parts of the game work, file formats, versions, deviations |
| `types/`, `annotations/` | C types and the names, prototypes and comments of all functions and globals, as applied to Ghidra |
| `tests/` | differential tests: the original code against ours |
| `tools/` | see "Tools" |
| `cmake/` | toolchain file, import definitions |

The scripts expect this directory inside a project folder that also holds (never committed): `../ROGUE` (the game),
`../work/bin/rogue_game.exe` (the original EXE), `../work/game`, `../work/cd`, `../work/wineprefix`, `../work/logs` (made by
`tools/setup_wine.sh` and the runs) and `../analysis/ghidra` (the Ghidra project and its export).

## Build

Needs `i686-w64-mingw32-gcc`, CMake, Ninja (or make) and `python3` with `pefile`.

```sh
cmake -S . -B build -G Ninja                              # hook DLL; the toolchain file is picked up automatically
cmake --build build                                       # -> build/rogue_re.dll

git submodule update --init                               # standalone EXE
cmake -S . -B build-exe -G Ninja -DRE_STANDALONE=ON
cmake --build build-exe                                   # -> build-exe/Rogue Squadron RE.exe ("Rogue Squadron RE SDL.exe" with RE_SDL)
```

### Native Linux

A 32-bit Linux program without Wine, over SDL3 (`src/linux/` stands in for the Windows functions). It has the OpenGL and Vulkan
renderers only. Force feedback is SDL's rumble. Needs a 32-bit capable gcc and the 32-bit X11, Wayland, OpenGL, Vulkan and sound
libraries.

```sh
git submodule update --init
cmake -S . -B build-linux -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/i686-linux.cmake
cmake --build build-linux                                 # -> build-linux/rogue_squadron_re
cd <the game's folder> && <repo>/build-linux/rogue_squadron_re    # or name the folder in RE_GAME_DIR
```

It starts borderless over the whole screen or as chosen on the video page, with `RE_WINDOWED=1` in a window; Alt+Enter or F11 switches. `-v vulkan` or `-v opengl` picks the renderer.
What the Windows version keeps in the registry is in `rogue_re.ini` in the game's folder.

#### AppImage, for the Steam Deck

```sh
cmake -S . -B build-appimage -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/i686-linux.cmake -DRE_APPIMAGE=ON
cmake --build build-appimage                              # -> build-appimage/Rogue_Squadron_3D-x86_64.AppImage
```

One file with the game's data from `RE_APPIMAGE_GAME_DIR` (default: the folder of `RE_ORIGINAL_EXE`), so never publish it. With
`-DRE_APPIMAGE_GAME_DIR=` the data stays out and the AppImage looks for it in its own folder. Needs `mksquashfs`; downloads the AppImage runtime. It runs with glibc 2.39 (SteamOS 3.6) and later and uses the system's 32-bit graphics,
sound and X11 libraries. Settings and saves are in `~/.local/share/rogue-squadron-re`.

#### Gamepads

The default controls on the Steam Deck and other pads, after Luke's layout of the N64 version. Most can be changed on the joystick page of the options (not pause and the D-pad views); its "defaults" button brings them back.

| | in flight | | in flight |
|---|---|---|---|
| left stick | pitch and turn | right stick | look around; click: look back |
| right trigger | thrust, by how far it is pulled; snowspeeder: right air brake | left trigger | brake, likewise; snowspeeder: left air brake |
| A | boost | X | primary weapon |
| B | secondary weapon (tow cable) | Y | special (S-foils) |
| RB | hold to roll | LB | link weapons |
| D-pad up | behind | D-pad left | close behind |
| D-pad right | cockpit | Start (Menu) | pause |

In the snowspeeder a trigger pulled half way opens that air brake for a tight turn; A gives it speed. In the menus: stick or D-pad, A and Start select, B goes back. A pilot's name needs a keyboard (on the Deck Steam + X). The pad has to be there when the game starts.

## Run

```sh
tools/setup_wine.sh                    # once; idempotent
tools/run_game.sh                      # original EXE with rogue_re.dll (patches the EXE copy if needed)
tools/run_game.sh --standalone         # the standalone EXE (RE_EXE=<path>, default build-exe/)
tools/run_game.sh --original           # unmodified EXE
tools/run_game.sh --timeout 100 --shot 90      # unattended: kill after 100 s, screenshot at 90 s
tools/run_game.sh --standalone --level 2       # straight into mission 2 (RE_LEVEL; --level-intro N: its cutscene first)
tools/run_game.sh --standalone --no-intro      # no intro movie or opening logos (RE_NO_INTRO)
tools/run_game.sh --standalone --level-select  # straight to level select with the last pilot (RE_LEVEL_SELECT)
RE_DISABLE=HighScores_Load tools/run_game.sh   # one hook off (original code); RE_DISABLE=all for every hook
```

The game runs in a normal window; `--original` goes full screen, so it runs inside a Wine virtual desktop. Each run writes `work/logs/<date>-<mode>.*`:

| File | Content |
|---|---|
| `.wine.log` | Wine stderr (`WINEDEBUG=-all` unless you set it) |
| `.game.log` | the game's own debug log (enabled by env `ROGUE_ENABLE_LOGFILE`) |
| `.re.log` | rogue_re.dll: hooks installed, messages from `re_Log` |
| `.<N>s.png` | screenshots from `--shot` |

### How the runtime satisfies the game

- Registry (`tools/rogue.reg`): `Driver=D3D`, `VDEVICE=DirectDraw HAL` (wined3d's device
  name), `SoundCard=TRUE`, `CD Path=D:\`. The game is 32-bit, so under a WoW64 prefix
  the key is `HKLM\SOFTWARE\Wow6432Node\LucasArts Entertainment Company LLC\Rogue Squadron\v1.0`.
- CD check (`FUN_004ec466`, runs because the flag at 0x0060DB0C is 1): `CD Path` must be a
  CD-ROM drive (`HKLM\Software\Wine\Drives d:=cdrom`), `<CD>\Rogue\Data\bundle.000` must
  **not** open for writing (the game uses `fopen(...,"w")`, which would truncate it: the
  mirror in `work/cd` is read-only), the volume label must start `ROGUE_1_00`
  (`work/cd/.windows-label` = `ROGUE_1_000`), and `rogue\images\zScrnWipePageflip.TGA`
  (inside `DATA\BUNDLE.001`) must be 0xB00000 bytes. Game data is then read from `D:\Rogue\Data\`.
- Game log: the game appends to `<NAME>.LOG` in its cwd if env `<NAME>_ENABLE_LOGFILE` is
  set; NAME is the EXE name cut at the first space or dot (`ROGUE`, `ORIGINAL`).
- `PlayerProfiles\` must exist (installer-created) or high scores cannot be saved.

## Extract the game's data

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

## Loader: how rogue_re.dll gets in

`tools/patch_exe.py` copies `work/game/original.exe` to `work/game/ROGUE SQUADRON.EXE`
with one new section `.reimp` holding the import directory plus a descriptor for
`rogue_re.dll` (import `RE_Attach` by name). No original byte moves; only the PE
header's import directory entry, section count, image size and checksum change. The
loader maps `rogue_re.dll` before the EXE entry point; its `DllMain` checks the EXE
(base 0x400000, PE timestamp 0x3777F753) and writes the hooks.

Undo: `cp work/game/original.exe "work/game/ROGUE SQUADRON.EXE"`.

## Hook API (`src/re/hook.h`)

```cpp
#include "re/hook.h"

// Call an original function by address (typed function pointer).
RE_FUNC(0x00587A50, void, __cdecl, HAL_Log, (const char* fmt, ...));

// Original globals by address.
#define g_highScoresPath RE_GLOBAL(0x00602CE0, const char*)   // lvalue
#define g_appNameBuf     RE_ARRAY(0x006DF524, char)           // pointer

// Replace an original function: same calling convention and arguments.
bool __cdecl HighScores_Load() { ... }
RE_HOOK(0x004DBAD0, HighScores_Load);
```

At attach, each `RE_HOOK` writes `E9 rel32` (JMP) over the first 5 bytes of the original
function (`VirtualProtect` + `FlushInstructionCache`). All original callers then run the
new code. There is no trampoline: the original body of a hooked function cannot be
called; switch the hook off with `RE_DISABLE` instead to compare.

Calling conventions: `__cdecl`, `__stdcall`, `__fastcall` match MSVC. MSVC `__thiscall`
methods are written as free functions with an explicit `self` first parameter and the
GCC `__thiscall` attribute: `int __thiscall Craft_Update(Craft* self, float dt);`
(equivalent fallback: `__fastcall` with a dummy second `int edx` parameter). Ghidra often
shows MSVC CRT functions as `__thiscall` because of stray ECX use (e.g. `fwrite`); trust the
callers' stack cleanup.

Rules for replacements:
- The original function must be at least 5 bytes long, and nothing may jump into its first 5 bytes. Shorter functions are
  written out and marked `RE_NOHOOK(0xADDR, Fn)`. So are the few functions that take register arguments in the original
  (movie block decoders, old mixer): they are plain C here, called only by our own code.
- Data of the original is reached only through `RE_GLOBAL`, `RE_ARRAY` and `RE_ADDR` (a number),
  never by a plain address, because the standalone EXE places that data elsewhere.
- In the hook build the game has its own static MSVC CRT. Never mix its `FILE*`, heap blocks or `errno` with ours.
- Keep the observable behaviour, including quirks and bugs; note them in a comment. A fix goes behind `RE_FIXES` and into
  `docs/deviations.md`.
- Returning structs by value differs between MSVC and GCC: use pointers.

## Tools

| script | use |
|---|---|
| `check.sh FILES...` | builds HEAD plus the given files in all variants and compares the hooked functions with the original |
| `fn.py ADDR` | annotated disassembly of an original function |
| `audit_hooks.py`, `check_masks.py`, `partial_masks.py` | the single checks behind `check.sh` |
| `make_image.py`, `check_image.py` | the original data as a linkable object, and the check of the result |
| `patch_exe.py`, `setup_wine.sh`, `run_game.sh` | loading the DLL, Wine setup, starting the game |
| `apply.sh` | applies `types/` and `annotations/` to the Ghidra project and exports it again |
| `camfix/` | a patcher and an `IFORCE2.dll` proxy with only the camera fix, for the original game |

## Tests

Most tests map the original EXE into a 32-bit Linux process, run an original function and our C from the same state, and
compare the results, the calls and all memory. They need `gcc -m32`. The usage is at the top of each test.

```sh
tests/simulation/run.sh t_world
tests/missions/run.sh t_yacht
tests/insane/runh.sh platform/t_ctrl       # any test that uses the harness tests/fett/h.h
```

`tests/frontend_emu` runs the original and our compiled DLL in an x86 emulator instead (its README).

## Parts of the game

| part | functions |
|---|---|
| Platform and boot: gsys layer, input, main loop | 368 |
| Renderer: DirectDraw/Direct3D/Glide, render effects | 407 |
| Game objects, craft flight, weapons, AI, camera | 602 |
| Missions: level scripts, object handlers | 620 |
| Audio: MusyX music, DirectSound, voice | 572 |
| Front end: menus, pilot profiles, briefings | 383 |
| INSANE engine runtime: data bundles, files, scripts, video | 510 |
| Fett: PC shell UI, GUI windows, image readers | 839 |
| **Total** | **4301** |

Not counted: the libraries in the EXE (compiler runtime, zlib, libjpeg). `IFORCE2.dll` (Immersion's force feedback library)
is a separate file of the game and is not decompiled; the standalone EXE imports it as the original does.
