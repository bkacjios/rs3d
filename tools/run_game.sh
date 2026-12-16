#!/usr/bin/env bash
# Launch Rogue Squadron 3D under Wine.
#
#   tools/run_game.sh [--original] [--windowed] [--desktop WxH] [--timeout SEC] [--shot SEC] [-- args...]
#
#   --original     run work/game/original.exe (unmodified) instead of the
#                  patched "ROGUE SQUADRON.EXE" that loads rogue_re.dll
#   --desktop WxH  size of the Wine virtual desktop (default 800x600). The game
#                  runs inside a virtual desktop, never on the real display (except --windowed).
#   --windowed     hooked mode only: set RE_WINDOWED=1 (rogue_re.dll, src/dx_glue/windowed.c: DDSCL_NORMAL,
#                  no display-mode change, a normal decorated window of the game resolution) and run WITHOUT
#                  a virtual desktop, as a plain window on the real display. The prefix forces a virtual
#                  desktop for every program (HKCU\Software\Wine\Explorer "Desktop", tools/setup_wine.sh),
#                  so that value is removed for the run and restored afterwards. --shot is not supported.
#   --timeout SEC  kill the game after SEC seconds (for unattended tests)
#   --shot SEC[,SEC...]  at each time (seconds after start), save a screenshot of the Wine desktop to
#                  work/logs/<run>.<SEC>s.png (build/wshot.exe + ImageMagick `magick`)
#   --input SCRIPT replay an input script inside the game (env RE_INPUT, src/re/replay.cpp;
#                  syntax at the top of that file). Hooked mode only. Log lines "replay:" in .re.log
#   --fresh-profiles  before the run, reset work/game/PlayerProfiles to the pristine copy
#                  (work/PlayerProfiles.pristine, saved on first use); known start state
#
# Logs (work/logs/<run>.*):  .wine.log  Wine stderr (WINEDEBUG quiet unless set)
#                            .game.log  the game's own log (ROGUE.LOG / ORIGINAL.LOG)
#                            .re.log    rogue_re.dll hook log (hooked runs)
set -uo pipefail
# One game run at a time: all runs share work/game and work/wineprefix.
exec 8>"$(cd "$(dirname "$0")/../.." && pwd)/work/game.lock"
flock 8
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="$ROOT/work"
GAME="$WORK/game"
export WINEPREFIX="$WORK/wineprefix"
export WINEDEBUG="${WINEDEBUG:--all}"
export WINEDLLOVERRIDES="${WINEDLLOVERRIDES:-mscoree,mshtml=}"

EXE="ROGUE SQUADRON.EXE"; MODE=hooked; DESKTOP="800x600"; TIMEOUT=0; SHOT=0; INPUT=""; FRESH=0; WINDOWED=0
while [ $# -gt 0 ]; do
    case "$1" in
        --original) EXE="original.exe"; MODE=original ;;
        --windowed) WINDOWED=1 ;;
        --desktop)  DESKTOP="$2"; shift ;;
        --timeout)  TIMEOUT="$2"; shift ;;
        --shot)     SHOT="$2"; shift ;;
        --input)    INPUT="$(realpath "$2")"; shift ;;
        --fresh-profiles) FRESH=1 ;;
        --) shift; break ;;
        *) echo "unknown option $1" >&2; exit 2 ;;
    esac
    shift
done

[ -f "$WINEPREFIX/system.reg" ] || { echo "run tools/setup_wine.sh first" >&2; exit 1; }
if [ "$WINDOWED" = 1 ]; then
    # The unmodified EXE would go exclusive full screen on the real display.
    [ "$MODE" = hooked ] || { echo "--windowed needs the hooked EXE (windowed mode is in rogue_re.dll)" >&2; exit 2; }
    [ "$SHOT" = 0 ] || { echo "--shot needs the virtual desktop; not with --windowed" >&2; exit 2; }
fi
if [ "$MODE" = hooked ]; then
    DLL="${RE_DLL:-$ROOT/decomp/build/rogue_re.dll}"   # RE_DLL: run a pinned DLL copy
    [ -f "$DLL" ] && cp "$DLL" "$GAME/rogue_re.dll"
    [ -f "$GAME/rogue_re.dll" ] || { echo "no rogue_re.dll: build decomp first" >&2; exit 1; }
    # Unpatched (identical to original.exe)? Add the rogue_re.dll import.
    if cmp -s "$GAME/original.exe" "$GAME/$EXE"; then
        python3 "$ROOT/decomp/tools/patch_exe.py" || exit 1
    fi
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
    [ "$MODE" = hooked ] || { echo "--input needs the hooked EXE (the replayer is in rogue_re.dll)" >&2; exit 2; }
    export RE_INPUT="$(winepath -w "$INPUT")"
fi
if [ "$WINDOWED" = 1 ]; then
    export RE_WINDOWED=1
    # Drop the prefix's default virtual desktop (HKCU\Software\Wine\Explorer "Desktop") for this run and put
    # it back on exit. user.reg is edited directly with Wine stopped: running `wine reg` first would start an
    # explorer that briefly shows the desktop, and the game would join it.
    UREG="$WINEPREFIX/user.reg"
    WINEPREFIX="$WINEPREFIX" wineserver -k 2>/dev/null; WINEPREFIX="$WINEPREFIX" wineserver -w 2>/dev/null   # registry is flushed to user.reg; nothing running
    OLDDESK=$(python3 "$ROOT/decomp/tools/wine_desktop.py" "$UREG" remove)
    restore_desktop() {
        [ -n "$OLDDESK" ] || return
        WINEPREFIX="$WINEPREFIX" wineserver -k 2>/dev/null; WINEPREFIX="$WINEPREFIX" wineserver -w 2>/dev/null
        python3 "$ROOT/decomp/tools/wine_desktop.py" "$UREG" restore "$OLDDESK"
    }
    trap restore_desktop EXIT
    wine "C:\\Rogue\\$EXE" "$@" >"$LOG.wine.log" 2>&1 &
else
    wine explorer "/desktop=Rogue,$DESKTOP" "C:\\Rogue\\$EXE" "$@" >"$LOG.wine.log" 2>&1 &
fi
PID=$!
echo "run $RUN (pid $PID), logs in $LOG.*"

if [ "$SHOT" != 0 ]; then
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
WINEPREFIX="$WINEPREFIX" wineserver -w
[ -n "${KILLER:-}" ] && kill "$KILLER" 2>/dev/null
wait 2>/dev/null
[ -f "$GAME/$GLOG.LOG" ]     && cp "$GAME/$GLOG.LOG" "$LOG.game.log"
[ -f "$GAME/rogue_re.log" ]  && cp "$GAME/rogue_re.log" "$LOG.re.log"
echo "exit $RC"
exit $RC
