# Game versions and what changed

This source is the 1.2 code. The later releases (GOG, Steam) are the same build with two small patches, which are part of
the build option `RE_FIXES`; there is no separate build per release.

| release | EXE | sha256 | `DATA.DAT` |
|---|---|---|---|
| 1.0, first CD (mastered 1998-11-15) | 2,415,616 bytes, file date 1998-11-13 | not available to us | 31,577,904 bytes |
| update 1.0.1 | not available to us | - | - |
| update 1.2 (`rogueupd12.exe`) | PE timestamp 1999-06-28, "Version 1.000 (US_Build 59)" | `90c94640...` | 31,762,480 bytes |
| the CD used here (a later pressing, mastered 1999-09-22, volume `ROGUE_1_000`, "1.3" in Redump) | the same file as update 1.2 | `90c94640...` | 31,670,192 bytes |
| GOG (`setup_sw_rogue_squadron3d_2.0.0.3.exe`, labelled 1.3) | 1.2 + two patches | `07647096...` | the same file as that CD |
| Steam | GOG EXE wrapped in SteamStub | `6ca7ddac...` | not checked |

The update and the later CD still call themselves "Version 1.000", so use the hash to tell them apart. A file called
`rogueupd121.exe` is the same file as `rogueupd12.exe`, not a 1.2.1.

## Telling the CDs apart

Both are labelled `ROGUE_1_000`. Hashes of the English discs, from [Redump](http://redump.org/) (raw 2352-byte sectors) and
for the 2048-byte ISO images:

| disc | Redump | raw image SHA-1 | ISO size | ISO SHA-1 |
|---|---|---|---|---|
| 1.0 (1998-11-15) | [9411](http://redump.org/disc/9411/) | `f3fcc7dc144e12724d74a9ed52a5bf34788f34ba` | 85,391,360 | `7782a7fcff613331038ccb6ca32bdf8f92cf92ec` |
| the CD used here (1999-09-22) | [107404](http://redump.org/disc/107404/) | `d91a1ff28caf269129d6034f2a19b663b1a5bce3` | 86,286,336 | `3a353948e8dae60555e11ea15391ea3942faf250` |

The 1.0 facts on this page come from the disc's directory listing and these databases; we have not had its files.

## 1.0 -> 1.2

From the update's own notes (`Update12.txt`). Without an earlier EXE the code changes cannot be listed, and the source has
no `#ifdef` for them.

- The Naboo Starfighter was added. It can be used after completing a level with that level's default craft.
- Graphical corruption on 3dfx Voodoo 3 and Banshee cards was fixed.

From the directory listings: the later CD also has a new `BUNDLE.002` (525,546 bytes, 1999-06-23) and the resource group
`data2` in `DATA.DAT`; the EXE grew by 77,312 bytes.

## `DATA.DAT`: update 1.2 against the later CD

No difference in content. The update's file is the CD's file with its last 92,288 bytes, the resource group `data2`,
a second time at the end. `DATA.HDR` is the same and points to the first copy, so the second one is never used. The
1.0 file is exactly that much shorter than the CD's, and its `DATA.HDR` has two entries instead of three, so the updater
probably appends `data2` to a 1.0 file without checking whether it is already there.

## 1.2 -> GOG

Eight bytes of the EXE in two places. The data files are those of the later CD. Both are in `RE_FIXES`.

| function | address (file offset) | 1.2 | GOG | effect |
|---|---|---|---|---|
| `CD_VerifyDisc` (`src/pc/cd_verify.c`) | 0x4EC47E (0xEB87E) | `mov al,[0x60DB0C]` | `mov [0x60DB0C],al` | `eax` stays 0: the CD check is skipped |
| `d3d_LockFrameBuffer` (`src/dx_glue/d3d.c`) | 0x57C489 (0x17B889) | `movsx eax,word [0x73A50C]` | `mov eax,0; nop; nop` | no row offset in the locked frame buffer |

The second one is a real bug fix. The menus draw all 480 rows, so with the offset they write up to 70 rows past the end of
the surface when they come back after a won mission. That damages the heap and can crash the game.

## GOG -> Steam

`.rdata`, `.data`, `.rsrc` and `.reloc` are identical. `.text` is encrypted on disk and decrypted at start by SteamStub
(section `.bind`), after the DLLs are loaded. The hook DLL therefore waits until 0x401000 holds the expected code before it
installs the hooks (`src/re/dllmain.c`).

## Which EXE the builds accept

- Hook DLL: any of the four (PE timestamp 0x3777F753).
- Standalone EXE: any of them as the source of the data; the result is the same.
