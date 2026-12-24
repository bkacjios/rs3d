#!/usr/bin/env python3
"""Does the program without the original's data find the game (src/sdl/find_game.c)? Made-up home folders. There is no
screen for the program, so it cannot open a window; its messages come on stderr, and no line of them may be long.
run.py [wine] [32]    needs build-public-appimage, or with "wine" build-public-exe (32: build-public-appimage32, build-public-exe32), and
../work/game/original.exe"""
import os, re, shutil, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
WINE, BITS32 = "wine" in sys.argv[1:], "32" in sys.argv[1:]
BUILD = ROOT / (("build-public-exe" if WINE else "build-public-appimage") + "32" * BITS32)
EXE = Path(os.environ.get("RE_ORIGINAL_EXE", ROOT / "../work/game/original.exe")).resolve()
TMP = ROOT / "build-find-game" / (("wine" if WINE else "linux") + "32" * BITS32)
CRC = re.search(r"^crc (\w+)", (ROOT / "tools/image_layout.txt").read_text(), re.M)[1].lower()
FILES = "BUNDLE.000 BUNDLE.001 BUNDLE.002 BUNDLE.003 DATA/BUNDLE.000 DATA/BUNDLE.001 DATA/OUT/DATA.HDR DATA/OUT/DATA.DAT".split()
prog = TMP / ("find_game.exe" if WINE else "find_game")
bad = 0


def build():
    sdl = next(BUILD.glob("third_party/SDL/libSDL3*.a"))
    cc = ["i686-w64-mingw32-gcc" if BITS32 else "x86_64-w64-mingw32-gcc"] if WINE else ["gcc", "-m32", "-no-pie"] if BITS32 else ["gcc"]
    libs = "-lwinmm -limm32 -lole32 -loleaut32 -lversion -luuid -lsetupapi -lgdi32 -lcfgmgr32 -ladvapi32 -lshell32 -luser32".split() if WINE else ["-lm", "-ldl", "-lpthread"]
    (TMP / "image.S").write_text("".join(".weak %s\n.set %s, re_image\n" % (s, s) for s in sorted(set(
        re.findall(r"\.long ([A-Za-z_]\w*)", (BUILD / "re_image.S").read_text()))) if s != "re_image") + (BUILD / "re_image.S").read_text())
    subprocess.run([*cc, "-g", "-DRE_NO_ORIGINAL", "-D_GNU_SOURCE", "-I", ROOT / "src", "-I", ROOT / "third_party/SDL/include", ROOT / "tests/find_game/main.c",
                    ROOT / "src/sdl/find_game.c", "-x", "assembler", TMP / "image.S", "-x", "none", sdl, *libs, "-static-libgcc", "-o", prog], check=True)


def game(where, exe="ROGUE SQUADRON.EXE", lower=False, leave=None, content=None):
    where = Path(where)
    for f in FILES:
        if f == leave: continue
        p = where / (f.lower() if lower else f)
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_bytes(b"x")
    data = EXE.read_bytes() if content is None else content
    (where / (exe.lower() if lower else exe)).write_bytes(data)
    return where


def run(name, want, home, cwd=None, **env):
    global bad
    e = {k: v for k, v in os.environ.items() if k not in ("RE_GAME_DIR", "APPIMAGE", "WINEPREFIX", "XDG_DATA_HOME", "DISPLAY", "WAYLAND_DISPLAY")}
    e.update(HOME=str(home), SDL_VIDEO_DRIVER="none", WINEDEBUG="-all", **{k: str(v) for k, v in env.items()})
    r = subprocess.run((["wine"] if WINE else []) + [prog], cwd=cwd or home, env=e, capture_output=True, encoding="utf-8", errors="replace")
    line = (r.stdout.strip().splitlines() or ["?"])[-1].split("|")
    found = re.search(r"^The game's files: (.*?)\r?$", r.stderr, re.M)
    got = found[1] if found else line[1] if "RE_GAME_DIR" in env and line[0] == "found" else None
    ok = r.returncode == 0 and line[-1] == "pointers kept" and (got is None) == (want is None)
    if ok and want is not None:
        if WINE: got = subprocess.run(["wine", "winepath", "-u", got], env=e, capture_output=True, encoding="utf-8", errors="replace").stdout.strip()
        ok = os.path.realpath(got) == os.path.realpath(want) and line[2] == CRC
    if ok and want is not None and not WINE and "RE_GAME_DIR" not in env:    # plays in its own folder, with links
        own = home / ".local/share/rogue-squadron-re"
        ok = os.path.realpath(line[1].rstrip("/")) == str(own.resolve()) and all((own / f.split("/")[0]).exists() for f in FILES) and (own / "PlayerProfiles").is_dir()
    if want is None and "RE_GAME_DIR" not in env:
        text = [s for s in r.stderr.splitlines() if "unofficial version" in s or "Choose the folder" in s]
        ok = ok and len(text) == 2 and max(map(len, r.stderr.splitlines())) <= 60
    print("ok  " if ok else "BAD ", name, "" if ok else "\n     wanted %s\n     %s\n     %s" % (want, line, r.stderr.strip()))
    bad += not ok
    return ok


def steam(root, library, folder="RogueSquadron"):
    (root / "steamapps").mkdir(parents=True, exist_ok=True)
    esc = str(library if not WINE else "Z:" + str(library).replace("/", "\\")).replace("\\", "\\\\")
    (root / "steamapps/libraryfolders.vdf").write_text('"libraryfolders"\n{\n\t"0"\n\t{\n\t\t"path"\t\t"/not/there"\n\t}\n\t"1"\n\t{\n\t\t"path"\t\t"%s"\n\t\t"apps"\n\t\t{\n\t\t\t"455910"\t\t"74021353"\n\t\t}\n\t}\n}\n' % esc)
    (Path(library) / "steamapps").mkdir(parents=True, exist_ok=True)
    (Path(library) / "steamapps/appmanifest_455910.acf").write_text('"AppState"\n{\n\t"appid"\t\t"455910"\n\t"installdir"\t\t"%s"\n}\n' % folder)
    return Path(library) / "steamapps/common" / folder


def home(n):
    h = TMP / n
    h.mkdir(parents=True)
    return h


def linux():
    h = home("nothing"); run("nothing anywhere", None, h)
    h = home("steam"); g = game(steam(h / ".steam/steam", TMP / "other drive/SteamLibrary") / "ROGUE"); run("Steam, library on another drive", g, h)
    shutil.move(g.parent, g.parent.with_name("moved")); run("  the game is gone since", None, h)
    h = home("flatpak"); g = game(steam(h / ".var/app/com.valvesoftware.Steam/.local/share/Steam", TMP / "card") / "ROGUE"); run("Steam as a Flatpak", g, h)
    h = home("wine"); p = h / ".wine"; (p / "dosdevices").mkdir(parents=True); (p / "drive_c").mkdir(); (p / "dosdevices/c:").symlink_to("../drive_c")
    reg = "WINE REGISTRY Version 2\n\n[Software\\\\Other] 1\n\"Install Path\"=\"C:\\\\wrong\"\n\n[%s] 1794098630\n#time=1\n\"%s\"=\"%s\"\n"
    (p / "system.reg").write_text(reg % ("Software\\\\Wow6432Node\\\\LucasArts Entertainment Company LLC\\\\Rogue Squadron\\\\v1.0", "Install Path", "C:\\\\Games\\\\Rogue Squadron\\\\"))
    run("Wine, folder of the registry is gone", None, h)
    g = game(p / "drive_c/GAMES/rogue squadron", lower=True); run("Wine, other upper and lower case", g, h)
    h = home("lutris"); p = h / "Games/rogue"; (p / "dosdevices").mkdir(parents=True); (p / "dosdevices/c:").symlink_to("../drive_c")
    g = game(p / "drive_c/GOG Games/Star Wars"); (p / "system.reg").write_text(reg % ("Software\\\\GOG.com\\\\Games\\\\1", "path", "C:\\\\GOG Games\\\\Star Wars"))
    run("GOG in a Wine folder of Lutris", g, h)
    h = home("next"); g = game(h / "a"); run("next to the AppImage", g, h, APPIMAGE=g / "x.AppImage")
    run("  remembered", g, h)
    (h / ".local/share/rogue-squadron-re/BUNDLE.001").unlink(); (h / ".local/share/rogue-squadron-re/BUNDLE.001").write_bytes(b"mine")
    run("  a real file of the player's stays", g, h)
    if (h / ".local/share/rogue-squadron-re/BUNDLE.001").read_bytes() != b"mine": sys.exit("BAD: overwritten")
    h = home("here"); g = game(h / "g", exe="renamed.exe"); run("the current folder, EXE renamed", g, h, cwd=g)
    h = home("wrong"); g = game(h / "g", content=EXE.read_bytes().replace(b"Rogue Squadron", b"Rogue Squidron")); run("a changed EXE", None, h, cwd=g)
    game(g, content=b"MZ" + b"\xff" * 5000); run("a broken EXE", None, h, cwd=g)
    game(g, content=EXE.read_bytes()[:700000]); run("half an EXE", None, h, cwd=g)
    h = home("part"); g = game(h / "g", leave="DATA/OUT/DATA.DAT"); run("a data file is missing", None, h, cwd=g)
    h = home("set"); g = game(h / "g"); run("RE_GAME_DIR", g, h, RE_GAME_DIR=g); run("RE_GAME_DIR without the game", None, h, RE_GAME_DIR=h)


def wine():
    h = home("home"); prefix = TMP / "prefix"
    e = dict(WINEPREFIX=prefix, WINEDLLOVERRIDES="mscoree,mshtml,winemenubuilder.exe=")
    env = {**os.environ, "WINEDEBUG": "-all", **{k: str(v) for k, v in e.items()}}
    for k in ("DISPLAY", "WAYLAND_DISPLAY"): env.pop(k, None)
    subprocess.run(["wine", "wineboot", "-i"], env=env, check=True, capture_output=True)
    add = lambda key, value, text, *more: subprocess.run(["wine", "reg", "add", key, "/v", value, "/d", str(text), "/f", *more], env=env, check=True, capture_output=True)
    z = lambda p: "Z:" + str(p).replace("/", "\\")
    try:
        run("nothing anywhere", None, h, **e)
        g = game(steam(TMP / "Steam", TMP / "other drive/SteamLibrary") / "ROGUE")
        add(r"HKCU\Software\Valve\Steam", "SteamPath", z(TMP / "Steam").lower().replace("\\", "/")); run("Steam, library on another drive", g, h, **e)
        shutil.rmtree(g)
        run("  the game is gone since", None, h, **e)
        g = game(TMP / "GOG Gämes/Star Wars"); add(r"HKLM\Software\GOG.com\Games\1", "path", z(g), "/reg:32"); run("GOG, 32-bit registry, an umlaut", g, h, **e)
        k = game(TMP / "LucasArts"); (prefix / "drive_c/users" / os.environ["USER"] / "AppData/Roaming/rogue-squadron-re/game_folder.txt").unlink()
        add(r"HKLM\Software\LucasArts Entertainment Company LLC\Rogue Squadron\v1.0", "Install Path", z(k), "/reg:32"); run("the original installer's key", k, h, **e)
        run("RE_GAME_DIR", g, h, RE_GAME_DIR=z(g), **e)
    finally:
        subprocess.run(["wineserver", "-k"], env=env)


shutil.rmtree(TMP, ignore_errors=True)
TMP.mkdir(parents=True)
build()
wine() if WINE else linux()
print("%d bad" % bad)
if not bad: shutil.rmtree(TMP)
sys.exit(bool(bad))
