#!/usr/bin/env bash
# Launch Rogue Squadron 3D under Wine.
#
#   tools/run_game.sh [--original] [--desktop WxH] [--timeout SEC] [--shot SEC] [-- args...]
#
#   Default (hooked): a plain game window on the real display, no Wine virtual desktop. RE_WINDOWED=1
#                  (rogue_re.dll, src/dx_glue/windowed.c): DDSCL_NORMAL, no display-mode change.
#   --original     run work/game/original.exe (unmodified) instead of the
#                  patched "ROGUE SQUADRON.EXE" that loads rogue_re.dll. It goes exclusive full screen,
#                  so it always runs inside a Wine virtual desktop.
#   --standalone   run the standalone EXE (RE_STANDALONE build; RE_EXE=<path>, default build-exe/, "Rogue Squadron RE.exe"
#                  or with RE_SDL "Rogue Squadron RE SDL.exe") the same way.
#   --desktop WxH  run inside a Wine virtual desktop of that size (full-screen mode, as the original).
#   --timeout SEC  kill the game after SEC seconds (for unattended tests)
#   --shot SEC[,SEC...]  at each time (seconds after start), save a screenshot to work/logs/<run>.<SEC>s.png.
#                  Hooked: rogue_re.dll writes its own frame (RE_SHOT, src/dx_glue/windowed.c), no desktop.
#                  --original/--desktop: build/wshot.exe grabs the virtual desktop. ImageMagick `magick` converts.
#   --input SCRIPT replay an input script inside the game (env RE_INPUT, src/re/replay.c;
#                  syntax at the top of that file). Hooked mode only. Log lines "replay:" in .re.log
#   --level N      straight into mission N (1..19) past the front end (env RE_LEVEL, main/GameLoop.c; RE_ENHANCEMENTS)
#   --level-intro N  the same, with the mission's cutscene first (RE_LEVEL_INTRO=1)
#   --no-intro     no intro movie and opening logos (env RE_NO_INTRO)
#   --level-select straight to level select with the last pilot (env RE_LEVEL_SELECT)
#   --fresh-profiles  before the run, reset work/game/PlayerProfiles to the pristine copy
#                  (work/PlayerProfiles.pristine, saved on first use); known start state
#
# Logs (work/logs/<run>.*):  .wine.log  Wine stderr (WINEDEBUG quiet unless set)
#                            .game.log  the game's own log (ROGUE.LOG / ORIGINAL.LOG)
#                            .re.log    rogue_re.dll hook log (hooked runs)
set -uo pipefail
# One game run at a time: all runs share work/game and work/wineprefix.
exec 8>"$(cd "$(dirname "$0")/../.." && pwd)"/work/game.lock
flock 8
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="$ROOT/work"
GAME="$WORK/game"
export WINEPREFIX="$WORK/wineprefix"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-mscoree,mshtml=}"

EXE="ROGUE SQUADRON.EXE"; MODE=hooked; DESKTOP="800x600"; TIMEOUT=0; SHOT=0; INPUT=""; FRESH=0; USEDESK=0
while [ $# -gt 0 ]; do
    case "$1" in
        --original) EXE="original.exe"; MODE=original ;;
        --standalone) EXE="Rogue Squadron RE.exe"; MODE=standalone ;;
        --windowed) ;;   # the default; kept for old command lines
        --desktop)  DESKTOP="$2"; USEDESK=1; shift ;;
        --timeout)  TIMEOUT="$2"; shift ;;
        --shot)     SHOT="$2"; shift ;;
        --input)    INPUT="$(realpath "$2")"; shift ;;
        --level)    export RE_LEVEL="$2"; unset RE_LEVEL_INTRO; shift ;;
        --level-intro) export RE_LEVEL="$2" RE_LEVEL_INTRO=1; shift ;;
        --no-intro) export RE_NO_INTRO=1 ;;
        --level-select) export RE_LEVEL_SELECT=1 ;;
        --fresh-profiles) FRESH=1 ;;
        --) shift; break ;;
        *) echo "unknown option $1" >&2; exit 2 ;;
    esac
    shift
done

[ -f "$WINEPREFIX/system.reg" ] || { echo "run tools/setup_wine.sh first" >&2; exit 1; }
# The unmodified EXE goes exclusive full screen, and screenshots grab the desktop: those need one.
[ "$MODE" = original ] && USEDESK=1
if [ "$MODE" = hooked ]; then
    DLL="${RE_DLL:-$ROOT/decomp/build/rogue_re.dll}"   # RE_DLL: run a pinned DLL copy
    [ -f "$DLL" ] && cp "$DLL" "$GAME/rogue_re.dll"
    [ -f "$GAME/rogue_re.dll" ] || { echo "no rogue_re.dll: build decomp first" >&2; exit 1; }
    # Unpatched (identical to original.exe)? Add the rogue_re.dll import.
    if cmp -s "$GAME/original.exe" "$GAME/$EXE"; then
        python3 "$ROOT/decomp/tools/patch_exe.py" || exit 1
    fi
fi
if [ "$MODE" = standalone ]; then
    SRC="${RE_EXE:-$ROOT/decomp/build-exe/$EXE}"
    [ -n "${RE_EXE:-}" ] || [ -f "$SRC" ] || SRC="$ROOT/decomp/build-exe/Rogue Squadron RE SDL.exe"   # an RE_SDL build
    [ -f "$SRC" ] && cp "$SRC" "$GAME/$EXE"
    [ -f "$GAME/$EXE" ] || { echo "no $EXE: build decomp with -DRE_STANDALONE=ON first" >&2; exit 1; }
fi

if [ "$FRESH" = 1 ]; then
    PRISTINE="$WORK/PlayerProfiles.pristine"
    [ -d "$PRISTINE" ] || cp -a "$GAME/PlayerProfiles" "$PRISTINE"
    rm -rf "$GAME/PlayerProfiles" && cp -a "$PRISTINE" "$GAME/PlayerProfiles"
fi
mkdir -p "$WORK/logs"
RUN="$(date +%Y%m%d-%H%M%S)-$MODE"
LOG="$WORK/logs/$RUN"
# The game appends its debug log to <NAME>.LOG in cwd when the environment
# variable <NAME>_ENABLE_LOGFILE is set (getenv in FUN_00588200). NAME is the
# exe basename from the command line, cut at the first '.' or ' ', upper-cased.
# (<NAME>_ENABLE_LOG would also open an on-screen console: not used.)
GLOG="$( [ $MODE = original ] && echo ORIGINAL || echo ROGUE )"
export "${GLOG}_ENABLE_LOGFILE=1"
rm -f "$GAME/$GLOG.LOG" "$GAME/rogue_re.log"

cd "$GAME"   # the game resolves all data paths relative to cwd
if [ -n "$INPUT" ]; then
    [ "$MODE" != original ] || { echo "--input needs the hooked EXE (the replayer is in rogue_re.dll)" >&2; exit 2; }
    export RE_INPUT="$(winepath -w "$INPUT")"
fi
if [ "$USEDESK" = 0 ]; then
    export RE_WINDOWED=1
    [ "$SHOT" != 0 ] && export RE_SHOT="$SHOT" RE_SHOT_PATH="$(winepath -w "$LOG")"
    wine "C:\\Rogue\\$EXE" "$@" >"$LOG.wine.log" 2>&1 &
else
    wine explorer "/desktop=Rogue,$DESKTOP" "C:\\Rogue\\$EXE" "$@" >"$LOG.wine.log" 2>&1 &
fi
PID=$!
echo "run $RUN (pid $PID), logs in $LOG.*"

if [ "$SHOT" != 0 ] && [ "$USEDESK" = 1 ]; then
    # wshot.exe (tools/wshot) runs on the same Wine desktop and grabs it.
    ( prev=0
      for t in ${SHOT//,/ }; do
          sleep $((t - prev)); prev=$t
          wine explorer "/desktop=Rogue,$DESKTOP" "$(winepath -w "$ROOT/decomp/build/wshot.exe")" \
              "$(winepath -w "$LOG.${t}s.bmp")" >/dev/null 2>&1
          # explorer returns before wshot has written the file
          for _ in 1 2 3 4 5 6 7 8 9 10; do [ -s "$LOG.${t}s.bmp" ] && break; sleep 1; done; sleep 1
          [ -f "$LOG.${t}s.bmp" ] && magick "$LOG.${t}s.bmp" "$LOG.${t}s.png" && rm -f "$LOG.${t}s.bmp" \
              && echo "screenshot: $LOG.${t}s.png"
      done ) &
fi
if [ "$TIMEOUT" -gt 0 ]; then
    ( sleep "$TIMEOUT"; WINEPREFIX="$WINEPREFIX" wineserver -k ) &
    KILLER=$!
fi
wait $PID; RC=$?
for b in "$LOG".*s.bmp; do   # RE_SHOT frames from rogue_re.dll
    [ -f "$b" ] && magick "$b" "${b%.bmp}.png" && rm -f "$b" && echo "screenshot: ${b%.bmp}.png"
done
WINEPREFIX="$WINEPREFIX" wineserver -w
[ -n "${KILLER:-}" ] && kill "$KILLER" 2>/dev/null
wait 2>/dev/null
[ -f "$GAME/$GLOG.LOG" ]     && cp "$GAME/$GLOG.LOG" "$LOG.game.log"
[ -f "$GAME/rogue_re.log" ]  && cp "$GAME/rogue_re.log" "$LOG.re.log"
echo "exit $RC"
exit $RC
