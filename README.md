# Rogue Squadron 3D decompilation

Readable C source for *Star Wars: Rogue Squadron 3D* (PC, v1.0 CD, 1999), built
incrementally: decompiled functions live in `rogue_re.dll`, which is loaded into the
**original** game EXE and redirects the original functions to the new code
(the re3 / OpenRCT2 approach). Code not yet decompiled keeps running from the EXE.
The game is playable at every step, and each rewritten function can be checked
against the original by switching its hook off.

Version: this is the code of the official update 1.2 (EXE sha256 90c94640..., PE timestamp 1999-06-28). The CD EXE used
here is the same file; GOG and Steam are the same build with two small patches (`RE_GOG`). `RE_V10` selects the code of the first release. What changed
between the releases: `docs/versions.md`.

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
  `tools/insane/diff/run_libs.sh`. Run it with `tools/run_game.sh --standalone`.
- `-DRE_V10=ON`: the code of the first release, 1.0, where it differs from 1.2 (`#ifdef RE_V10`). Default: OFF. The
  addresses and the game's data still come from the 1.2 EXE, so this cannot hook a 1.0 EXE, and differences that are only
  in the data stay as in 1.2. List: `docs/versions.md`, "The `RE_V10` build".
- `-DRE_GOG=ON`: the two patches of the GOG/Steam EXE: no CD check, and no heap damage in the menus after a won mission.
- `-DRE_FIXES=ON`: crash fixes (`#ifdef RE_FIXES ... #else <original> #endif`): that same menu fix, and safer variants where
  the original crashes, reads uninitialised stack or needs the setjmp/longjmp trick. It leaves the CD check on. List:
  `docs/deviations.md`.

  `RE_GOG` and `RE_FIXES` default to ON for the standalone EXE and OFF for the hook DLL (= the original behaviour). The three
  switches are independent: a plain 1.0 is `-DRE_V10=ON -DRE_GOG=OFF -DRE_FIXES=OFF`.
- `-DCMAKE_C_FLAGS=-DRE_ORIGINAL_CAMERA`: the original chase camera without the frame-rate fix (`src/main/camera.c`); the fix is the default.

## Layout

```
decomp/
  CMakeLists.txt          builds build/rogue_re.dll (+ build/wshot.exe)
  cmake/                  i686-w64-mingw32 toolchain file
  src/re/                 hook runtime: DllMain, JMP patcher, log; hook.h is the hook API
                          (RE_HOOK, RE_FUNC, RE_GLOBAL, RE_ARRAY)
  src/<dir>/<file>.c      decompiled game code, one file per original source file
                          (dirs from the assert paths: main, frontend, craft, ...)
  src/<dir>/<file>.h      headers sit next to the code they belong to; included by their
                          path from src/, e.g. #include "craft/craft.h"
  types/                  shared C types (also applied to Ghidra)
  annotations/            per-area Ghidra names/prototypes (tools/apply.sh)
  tools/
    setup_wine.sh         builds the Wine runtime (prefix, game copy, fake CD)
    rogue.reg             registry the game needs (imported by setup_wine.sh)
    wine_virtual_desktop.reg  forces an 800x600 Wine virtual desktop
    patch_exe.py          adds the rogue_re.dll import to the EXE
    run_game.sh           launches original or hooked game, logs, screenshots
    wshot/                in-Wine screenshot tool
    apply.sh              Ghidra annotate + re-export
```

Outside the repo (never committed): `../work/wineprefix`, `../work/game` (writable
install copy, `C:\Rogue`), `../work/cd` (read-only CD mirror, `D:`), `../work/logs`.

## Build

Needs `i686-w64-mingw32-gcc/g++`, CMake, Ninja (or make), `python3` with `pefile`.

```sh
cmake -S decomp -B decomp/build -G Ninja      # toolchain file is picked up automatically
cmake --build decomp/build
```

Output: `decomp/build/rogue_re.dll` (statically linked; imports only system DLLs).

## Run

```sh
decomp/tools/setup_wine.sh                    # once; idempotent
decomp/tools/run_game.sh                      # hooked game (copies build/rogue_re.dll, patches EXE if needed)
decomp/tools/run_game.sh --original           # unmodified EXE (work/game/original.exe)
decomp/tools/run_game.sh --timeout 100 --shot 90   # unattended: kill after 100 s, screenshot at 90 s
RE_DISABLE=HighScores_Load decomp/tools/run_game.sh   # run with one hook off (original code)
RE_DISABLE=all decomp/tools/run_game.sh
```

The game always runs inside a Wine virtual desktop (800x600), never fullscreen on the
host display. Each run writes `work/logs/<date>-<mode>.*`:

| File | Content |
|---|---|
| `.wine.log` | Wine stderr (`WINEDEBUG=-all` unless you set it) |
| `.game.log` | the game's own debug log (enabled by env `ROGUE_ENABLE_LOGFILE`) |
| `.re.log` | rogue_re.dll: hooks installed, messages from `re::Log` |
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
- The original function must be at least 5 bytes long (see `size` in
  `analysis/ghidra/export/game/functions.tsv`), and nothing may jump into its first 5 bytes.
- The game has its own static MSVC CRT. Never mix its `FILE*`, heap blocks or `errno` with
  ours: call the game's `fopen`/`malloc`/... through `RE_FUNC` when the data crosses the
  boundary. Pure functions (`strcpy`, `strrchr`, math) can use our CRT.
- Keep the observable behavior, including quirks; note them in a comment.
- Returning structs by value differs between MSVC and GCC: use pointers.

## Adding a decompiled function

1. Pick a function in `analysis/ghidra/export/game/decomp/<prefix>/<addr>.c`; check its
   callers/callees in `callgraph.tsv` and size in `functions.tsv`.
2. Put it in `src/<module path>.c`, module path from
   `analysis/notes/funcmap.tsv` (mark the file assignment provisional if guessed).
   CMake globs every `src/**/*.c` into the DLL, so every file there must compile.
   Work in progress that does not compile yet: name it `*.wip.c`, or exclude locally
   with `cmake -B build -DRE_EXCLUDE_REGEX='\.wip\.c(pp)?$|/src/Libs/'`.
   A file may define real (DLL-side) globals only for state that no original code
   touches; anything the EXE still reads or writes must be `RE_GLOBAL` by address.
3. Write it as readable C (gnu23): names from the annotations, types from `types/`, callees via
   `RE_FUNC` until they are decompiled, globals via `RE_GLOBAL`/`RE_ARRAY`.
4. Register it: `RE_HOOK(0xADDRESS, Name);`
5. Build, run hooked, check `.re.log` shows the hook, compare the game against
   `--original` (logs, screenshots, written files) and against `RE_DISABLE=Name`.

## Progress

Game functions decompiled to C (with an `RE_HOOK`), per area of the game.
The total is the game's own code; the vendor CRT, zlib and libjpeg are not counted.
Updated by the pre-commit hook on every commit (`tools/progress.py`; enable once per clone with
`git config core.hooksPath tools/githooks`).

| Area | Name | Decompiled | Functions | % |
|---|---|---|---|---|
| Platform and boot: gsys layer, input, main loop | platform | 368 | 368 | 100.0% |
| Renderer: DirectDraw/Direct3D/Glide, render effects | renderer | 407 | 407 | 100.0% |
| Game objects, craft flight, weapons, AI, camera | simulation | 602 | 602 | 100.0% |
| Missions: level scripts, object handlers | missions | 620 | 620 | 100.0% |
| Audio: MusyX music, DirectSound, voice | audio | 572 | 572 | 100.0% |
| Front end: menus, pilot profiles, briefings | frontend | 383 | 383 | 100.0% |
| INSANE engine runtime: data bundles, files, scripts, video | insane | 510 | 510 | 100.0% |
| Fett: PC shell UI, GUI windows, image readers | fett | 839 | 839 | 100.0% |
| **Total** | | **4301** | **4301** | **100.0%** |
