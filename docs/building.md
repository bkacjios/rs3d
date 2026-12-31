# Building

You need your own copy of the game: the build takes the game's data from your original EXE (1.2, CD, GOG or Steam). The
repository holds no original game data, and nothing a build makes from your copy may be published. The one kind of build that holds
none either is [below](#a-build-without-the-originals-data).

## Windows EXE (cross-compiled)

Needs `i686-w64-mingw32-gcc`, CMake, Ninja (or make) and `python3` with `pefile`.

```sh
git submodule update --init
cmake -S . -B build-exe -G Ninja -DRE_STANDALONE=ON -DRE_ORIGINAL_EXE=<your ROGUE SQUADRON.EXE>
cmake --build build-exe                                   # -> build-exe/Rogue Squadron RE.exe
```

Put the EXE in the game's folder and start it. Without `RE_STANDALONE` the build makes the hook DLL instead
(`build/rogue_re.dll`), which is loaded into the original EXE: see [Running](running.md) and [Hooking](hooking.md).

### 64-bit

The version with SDL, with `x86_64-w64-mingw32-gcc`:

```sh
cmake -S . -B build-exe64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/x86_64-w64-mingw32.cmake -DRE_STANDALONE=ON -DRE_SDL=ON
cmake --build build-exe64    # -> build-exe64/Rogue Squadron RE x64.exe
```

It plays as the 32-bit EXE does and compiles the game as the 64-bit Linux build does (`cmake/options64.cmake`). Tested with
Direct3D 11 so far. Glide would need a 64-bit `glide2x.dll`. The hook DLL and the EXE without SDL are 32-bit only.

## Native Linux

A 32-bit Linux program without Wine, over SDL3 (`src/linux/` stands in for the Windows functions). It has the OpenGL and
Vulkan renderers only. Force feedback is SDL's rumble. Needs a 32-bit capable gcc and the 32-bit X11, Wayland, OpenGL,
Vulkan and sound libraries.

```sh
git submodule update --init
cmake -S . -B build-linux -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/i686-linux.cmake
cmake --build build-linux                                 # -> build-linux/rogue_squadron_re
cd <the game's folder> && <repo>/build-linux/rogue_squadron_re    # or name the folder in RE_GAME_DIR
It starts borderless over the whole screen or as chosen on the video page, with `RE_WINDOWED=1` in a window; Alt+Enter or F11 switches. `-v vulkan` or `-v opengl` picks the renderer.
What the Windows version keeps in the registry is in `rogue_re.ini` in the game's folder.

### 64-bit

The same program for 64 bits, with the ordinary 64-bit gcc and libraries (`-DRE_COMPILER=clang` for clang):

```sh
cmake -S . -B build-linux64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/x86_64-linux.cmake
cmake --build build-linux64    # -> build-linux64/rogue_squadron_re
```

Every structure and variable of the game has ordinary pointers of 8 bytes there, and the program and its memory can be at any address.
Two things keep an address in 32 bits, and each has its own conversion:

- script values: the scripts' `long` has 4 bytes, in their arrays, in saved data and in the functions that they call.
  `Clami_ValueOfPointer` and `Clami_PointerOfValue` (`src/Libs/insane/source/clami/value.h`) convert. The table of the functions that
  scripts can call says which arguments and results are addresses (`ClamiFunction.pointerArgs`, `formatArg`)
- pointers in the original's own data: `tools/make_image.py` writes the distance from the start of the data, and `RE_IMAGE_PTR` makes
  a pointer of it

Rules for new code:

- structures have ordinary pointers and `RE_LAYOUT32(type, size)` in place of `RE_LAYOUT`: the size is checked in 32-bit builds
  only, where the hook DLL shares the structure with the original code
- every access is by field, never by offset, and allocations, copies and clears use `sizeof`
- a variable of the original that several files use has its name in `src/re/globals.h`, and only there. One that a single file uses is
  named in that file. The code uses the name, not `RE_GLOBAL` with an address
- constant tables are in the C source, not read from the original's data
- a variable that holds pointers is not in the original's data any more: `RE_VAR` declares it and `RE_VAR_DEF` makes it
  (`src/re/hook.h`). It is a C variable in the standalone builds and has the original's address in the hook DLL. No
  `RE_GLOBAL`, `RE_ARRAY` or `RE_ADDR` may reach into it; `tools/make_image.py` stops the build if one does. Variables without
  pointers can stay where they are
- a table with starting values is made with `RE_VAR_DATA`: the values follow the name, as in C, and the hook DLL leaves them out.
  An array has its length in its type (`RE_VAR(0x..., LevelFuncs[20], g_LevelFuncs)`), so the length must be right: look for the
  next variable, for block clears that cover several, and for code that reads before the start
- a function that the original calls through its import slot is called with `RE_IMPORT`
- such a variable has one name and one type in all files. A file that reads it as something else uses a view, for example
  `#define g_svcText_slots RE_VIEW(void**, g_svcText)`; a view as an integer does not compile where pointers have 8 bytes
- a field of a structure is no variable of its own: before moving one, look for code that reaches it from the structure's start
- what the EXE has in such a variable is read as a file format, with 32-bit fields where it has pointers (`RE_IMAGE`,
  `RE_IMAGE_PTR`; `LoadFontRecords` in `fonts.c`)
- a file whose structures have offsets for pointers is patched in place in 32-bit builds, as the original does it. Other builds make
  the structures from the file, which stays as it is: `Hob_Build` in `src/main/object.c` does it for models. What has no pointers
  (polygons, vertices, names) is used where it is in the file
- the records of a level file have offsets from their own start, so they stay as they are in the file. `Level_Build` in
  `src/world/l3d.c` makes only the tables; a field of a record that the original patches is a `RecordRef`, read with `Record_At`
- the original's own tables with names are read with `RE_IMAGE`, their names with `RE_IMAGE_PTR` (test the word for 0 first)
- look for other structures with the same layout before changing one: the compiler does not see them behind a `void*` or a
  `u8 unk[0x4c]`. The blocks of `ObjMemPage` grow with the pointers, as what is in them does
- a floating-point expression of several operations says `(double)` where the x87's precision shows in the result

`tests/frontend/run_native.sh t_jpeg` compiles that file with the plain compiler of the machine, and compares its
pictures with what the original code makes. `tests/frontend/run_fonts.sh` does the same for random calls of the font and layer
functions, and also runs our code in place of the original's in 32 bits.

`tools/same_code.py OLD_SRC BUILD_DIR` compares a change of notation with the source before it: it compiles both as the hook DLL
is compiled and lists the functions whose machine code differs. There should be none, or only ones with a known reason.

### Mac with an Apple chip

Not yet played on a Mac: GitHub's machines compile it, start it without the game's data and pack it as an app (`.github/workflows/release.yml`, `tools/macos/make_app.py`). On the Mac, with Apple's Command Line Tools
(`xcode-select --install`), CMake, Ninja and `python3 -m pip install pefile`:

```sh
cmake -S . -B build-macos -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm64-macos.cmake -DRE_ORIGINAL_EXE=<path>
cmake --build build-macos                                 # -> build-macos/rogue_squadron_re
```

It is the 64-bit Linux build with `src/linux` for the system's functions (`#ifdef __APPLE__`), and draws with Metal
(`tools/shaderc/build.sh metal` makes its shaders, `build.sh es` those of Android's OpenGL ES). `-DRE_ORIGINAL_EXE=none` compiles it without the game's data, which shows
whether everything fits together; that program does not run. What Apple's ARM convention needs of the source:

- a function with `...` is declared and called with `...` everywhere, also through function pointers: its other arguments go
  on the stack
- a function with more than eight arguments has the same types in all its declarations: the ninth and later are packed

### AppImage, for the Steam Deck

```sh
cmake -S . -B build-appimage64 -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/x86_64-linux.cmake -DRE_APPIMAGE=ON
cmake --build build-appimage64                            # -> build-appimage64/Rogue_Squadron_3D-x86_64.AppImage
cmake -S . -B build-appimage -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/i686-linux.cmake -DRE_APPIMAGE=ON
cmake --build build-appimage                              # 32 bits: build-appimage/Rogue_Squadron_3D-i686.AppImage
```

One file with the game's data from `RE_APPIMAGE_GAME_DIR` (default: the folder of `RE_ORIGINAL_EXE`), so never publish it. With
`-DRE_APPIMAGE_GAME_DIR=` the data stays out and the AppImage looks for it in its own folder. Needs `mksquashfs`; downloads the AppImage runtime. It runs with glibc 2.39 (SteamOS 3.6) and later and uses the system's graphics,
sound and X11 libraries, the 32-bit ones for the i686 version. Settings and saves are in `~/.local/share/rogue-squadron-re`.

## A build without the original's data

`-DRE_ORIGINAL_EXE=none` (on Windows only with `RE_SDL`) needs no original to build, and the program has none of its data:

```sh
cmake -S . -B build-public-appimage -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/x86_64-linux.cmake -DRE_APPIMAGE=ON \
    -DRE_ORIGINAL_EXE=none -DRE_APPIMAGE_GAME_DIR=
cmake --build build-public-appimage     # -> build-public-appimage/Rogue_Squadron_3D-x86_64.AppImage
cmake -S . -B build-public-exe -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/x86_64-w64-mingw32.cmake -DRE_STANDALONE=ON -DRE_SDL=ON \
    -DRE_ORIGINAL_EXE=none
cmake --build build-public-exe          # -> build-public-exe/Rogue Squadron RE x64.exe
```

When it starts it looks for the game (`src/sdl/find_game.c`): in `RE_GAME_DIR`, next to the program, in the current folder, where it
was the last time, where the original's or GOG's installer put it (on Linux in Wine's folders, also those of Lutris, Heroic and
Bottles), and in every library folder of Steam. If it is nowhere, the player chooses the folder. It reads `.rdata` and `.data` from
the `ROGUE SQUADRON.EXE` there and checks them: 1.2 from the CD with the update, GOG or Steam.

On Windows the game runs and saves in that folder. On Linux it plays in `~/.local/share/rogue-squadron-re` with links to the data and
leaves the installed game as it is; with `RE_GAME_DIR` it runs in that folder itself.

`tools/image_layout.txt` says where the pointers in the data are (addresses only). For 32 bits use the 32-bit toolchain files.
`tests/find_game/run.py [wine] [32]` tests the search;
`tools/check_public.py ORIGINAL.exe PROGRAM` looks for bytes of the original in the finished program.

### Releases

`.github/workflows/release.yml` makes the downloads on GitHub: the prerelease "nightly" with each change on `main`, and a release of its
own for a tag such as `v1.0`. `tools/check_release.py` stops one with anything of the game in it: it compares every place of the
programs with `tools/game_hashes.bin`, short hashes of samples of the original's files. `tools/licenses.py` collects the licenses of
the libraries for `LICENSES.txt`. The icon is `tools/icon/rs3d.svg`, and `android.svg` for the app; after a change `tools/own_icon.py --make`
makes `rs3d.ico`, `tools/macos/make_app.py --icon` `rs3d.icns`, and `rsvg-convert -w 432` `android.png`.

## Android

An app for 64-bit ARM phones and tablets with Android 9 or newer. It draws with Vulkan 1.1, or with OpenGL ES 3.0 where that is missing or chosen on the video page. Without OpenGL ES 3.2 or its blending per picture there are no sun shadows and no ambient occlusion. It is a build without the original's data. It takes the SDK from `ANDROID_HOME` or `~/Android/Sdk`, with an NDK, the build-tools
and a platform installed (Android Studio's SDK Manager has all three), and a JDK; no Gradle.

```sh
cmake -S . -B build-android -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm64-android.cmake -DRE_ORIGINAL_EXE=none
cmake --build build-android             # -> build-android/Rogue_Squadron_3D-arm64-v8a.apk
adb install -r build-android/Rogue_Squadron_3D-arm64-v8a.apk
```

`-DRE_ANDROID_GAME=FOLDER` packs the game from that folder into the app, so that nothing has to be chosen at its first start, as on a VR
headset, where Android's own windows may not be seen. Only for one's own devices: never give that file to anyone.

`-DRE_ANDROID_ABI=x86_64` builds it for the emulator, `-DRE_ANDROID_ICON=icon.png` gives it another icon. It is signed with the debug
key of Android's tools; a release has its own (`tools/android/make_apk.py`), so it cannot replace a build with the debug key: uninstall that first. At the first start the app takes the game from Steam if it is installed on the same device (SteamOS, `tests/android/steam.sh`); otherwise it asks for it: its folder, or an image of the CD (`.iso`, or the `.bin` of a
`.bin`/`.cue` pair) with version 1.2, and copies the files into its own storage. `tests/android/disc.sh IMAGE.iso` compares the app's
reader of such images with `bsdtar`.

## Nintendo 3DS

For a New 3DS with custom firmware. Needs devkitPro with devkitARM and libctru, `rsvg-convert`, and `makerom`
([Project_CTR](https://github.com/3DSGuy/Project_CTR)) for the `.cia`.

```sh
cmake -S . -B build-3ds -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/armv6-3ds.cmake -DRE_ORIGINAL_EXE=none -DMAKEROM=<makerom>
cmake --build build-3ds                 # -> build-3ds/rogue_squadron.cia
```

Copy `BUNDLE.000` to `BUNDLE.003`, `DATA` and `ROGUE SQUADRON.EXE` to `3ds/rogue_squadron` on the SD card; built with the EXE's path
in place of `none`, it is not needed there. It draws with [CitroGX](https://github.com/EstebanPdN/CitroGX), which the build changes with
`tools/3ds/citrogx-stereo.patch` for a picture for each eye. `-DRE_3DS=ON` with `cmake/i686-linux.cmake` runs the same renderer on a
computer, with `RE_3DS_SHOTS=FOLDER` for pictures and `RE_3DS_SLIDER=1` for 3D. `-DRE_3DS_DEBUG=ON` opens port 5555 in the game for
`tools/3ds/debug.py` (logs, screenshots, updates), without a password: only for one's own console.

## Build options

| Option | Default | What it does |
|---|---|---|
| `RE_STANDALONE` | OFF | build `Rogue Squadron RE.exe`, which runs without the original EXE, instead of the hook DLL |
| `RE_GOG` | standalone ON | the two patches of the GOG/Steam EXE: no CD check, no heap damage in the menus after a won mission |
| `RE_FIXES` | standalone ON | crash fixes; see [Differences from the original](deviations.md) |
| `RE_ENHANCEMENTS` | standalone ON | things the original never did: menus at the chosen resolution, windowed mode, wide screen and more |
| `RE_MODERN_RENDERER` | OFF | Direct3D 11/12, OpenGL and Vulkan over bgfx, with their own video settings (standalone only) |
| `RE_SDL` | OFF | SDL3 in place of the old Windows interfaces, settings in an INI file (standalone only) |
| `RE_EMBED_DATA` | OFF | the game's data inside the EXE: one file that is the whole game |
| `RE_EDITOR` | OFF | the [level editor](editor.md) |
| `RE_EDITOR_START` | OFF | with `RE_EDITOR`: the program starts in the editor, without `-editor` |
| `RE_V10` | OFF | the code of the first release, 1.0, where it differs from 1.2; see [Versions](versions.md) |
| `RE_N64` | OFF | the Nintendo 64 release's game code where it differs from the PC; see [Nintendo 64](n64.md) |

The switches are independent. With the hook DLL the first three default to OFF, which is the original behaviour; a plain
1.0 is `-DRE_V10=ON -DRE_GOG=OFF -DRE_FIXES=OFF -DRE_ENHANCEMENTS=OFF`.

### Details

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
- `-DRE_SCRIPTS=OFF`: leaves out the Lua scripts of mods ([Mods](mods.md#scripts)) and LuaJIT with them; ships that have one still fly, without
  what it does. On by default in standalone builds with `RE_ENHANCEMENTS`. LuaJIT is a submodule and built from source without its machine code
  compiler (`third_party/luajit.cmake`); `third_party/patches/luajit-barebones.patch` takes out what reads files.
- `-DRE_MODERN_RENDERER=ON` (standalone only, default OFF, in progress): a third video driver beside Glide and Direct3D 6, on
  bgfx (`src/bgfx_glue/`). It adds Direct3D 11, Direct3D 12, OpenGL and Vulkan to the video devices; start the game with
  `-v d3d11`, `-v d3d12`, `-v opengl` or `-v vulkan` to choose one, or pick it on the video page of the options, which also
  gets antialiasing, texture filtering, lighting, ambient occlusion (SSAO, HBAO, GTAO), fog by the distance from the eye,
  Wide screen, Full terrain, Full models and the choice of window, borderless or full screen. The audio page gets a master volume. Tests: `tests/renderer/run_bgfx_shaders.sh <build dir>`, and
  `tests/renderer/run_es_shaders.sh` for Android's OpenGL ES, on this computer and without a window.
  To see how the ray-traced lighting works, set `RE_RT_DEBUG` before starting the game: `1` colours the 3D picture by how
  it is lit (red terrain, green painted by its artist, blue the game's lights), `2` leaves the terrain out, `3` shows what
  darkens it (blue sun shadow, yellow turned from the sun) without the blur, `4` the darkness of shadows and ambient
  occlusion alone. The shadows the ground casts are worked out once for each level's sun (`modern_shade.c`), a
  few rows in each frame; until they are done, each pixel walks over the heights toward the sun. `RE_RT_STATS=1` writes the cost to
  `rogue_re.log` every second. Test, against that walk on every level: `tests/renderer/t_shade.cpp`. The kinds of lighting at 3840 x 2160, timed on the
  graphics card: `modern_driver.exe d3d11 bench`.
- `-DRE_SDL=ON` (standalone with `RE_MODERN_RENDERER`, which it turns on; default OFF, in progress): SDL3 in place of the old
  Windows interfaces, sharing code with the native Linux build (`src/sdl/`). So far: the settings are in `rogue_re.ini` in the
  game's folder in place of the registry (the first start copies what the registry has), and the game reads `DATA` from its own
  folder if it is there, so it needs no installation. Window, input and sound still use Windows directly. Force feedback is
  SDL's rumble on pads and joysticks, so it needs no `IFORCE2.dll`. Without a choice on the video page or `-v` it starts with
  a modern renderer, Direct3D 11 (on Linux Vulkan); if none of them works, the next start uses Direct3D 6.
- `-DRE_EMBED_DATA=ON` (standalone on Windows; default OFF): the game's data (`BUNDLE.nnn` and `DATA` from
  `RE_EMBED_GAME_DIR`, default the folder of `RE_ORIGINAL_EXE`) go into the EXE, which is then all there is to the game. The
  first start unpacks them to `%LOCALAPPDATA%\Rogue Squadron RE`, and the game runs there: saves and `rogue_re.ini` are kept
  there too. One file with the game's data, so never publish it. Virus scanners tend to distrust it, as it is a program that writes
  80 MB out of itself; the installer below does without that.

## Windows installer

```sh
cmake --build build-exe --target installer     # -> build-exe/Rogue Squadron RE Setup.exe
```

Needs NSIS 3 (`makensis`; in MSYS2 `mingw-w64-x86_64-nsis`) when CMake configures, and not `RE_EMBED_DATA`. The script is
`tools/installer/rogue_re.nsi`. Setup holds the EXE but none of the game's data files: it finds the player's installed copy
(Steam, GOG or CD) or asks for its folder, and copies the data from there. For another computer of yours without the game, put the game's `ROGUE`
folder next to the setup: it looks there first. It installs for one user without administrator
rights, by default to `%LOCALAPPDATA%\Programs\Rogue Squadron RE`, and takes over the pilots and settings of an
`RE_EMBED_DATA` build. Uninstalling keeps pilots and settings. Unattended:
`setup.exe /S [/GAME=<the game's folder>] [/D=<where to>]`. The EXE still contains data of the original EXE, so what is said
above about publishing holds for the installer too.

