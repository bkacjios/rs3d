#!/bin/bash
# one.sh STATE ARG LEVEL SECONDS KEYS: one screen of the front end; STATE "mission": straight into mission LEVEL. Used by run.sh.
name=$1-$2-$3; dir=$OUT/$name; rm -rf "$dir"; mkdir -p "$dir"
# its own game folder: links to the data, copies of what the game writes
for f in "$GAME"/*; do
    case ${f##*/} in
    PlayerProfiles) cp -r "$f" "$dir/" ;;
    *.ini) cp "$f" "$dir/" ;;
    *.LOG|*.log|*.exe|*.EXE|*.dll|*.DLL) ;;
    *) ln -s "$(realpath "$f")" "$dir/" ;;
    esac
done
sed -i -E 's/^(Antialiasing|Filtering|Lighting) = .*/\1 = 4 00 00 00 00/; s/^(Picture|Window)Width = .*/\1Width = 4 80 02 00 00/
s/^(Picture|Window)Height = .*/\1Height = 4 e0 01 00 00/; s/^Display = .*/Display = 4 00 00 00 00/' "$dir/rogue_re.ini"
cd "$dir" || exit 1
export SDL_AUDIO_DRIVER=dummy RE_WINDOWED=1 ASAN_OPTIONS=halt_on_error=0:detect_leaks=0:log_path=$dir/asan
G=(gdb -q -batch -ex 'set debuginfod enabled off' -ex 'handle SIGUSR1 SIGUSR2 SIGPIPE nostop noprint')
if [ "$1" = mission ]; then
    export RE_LEVEL=$3
    G+=(-ex 'dprintf World_Load,"REACHED mission\n"' -ex run)
else
    export RE_LEVEL_SELECT=1; [ "$5" = none ] || export RE_INPUT=$HERE/$5
    G+=(-ex 'tbreak *Frontend_Run' -ex run -ex "set \$rsi=$1" -ex "set \$rdx=$2" -ex "set var ((GameInfo*)\$rdi)->level=$3")
    for f in Hangar_LoadShadows:hangar World_Load:mission Title_Run:title Tally_Run:results Scroller_Run:text Credits_Run:credits \
             Ending_Run:ending Intro_Run:intro Frontend_SelectLevel:level-select FettMain_FruteLoop:shell; do
        G+=(-ex "dprintf ${f%:*},\"REACHED ${f#*:}\\n\"")
    done
    G+=(-ex continue)
fi
timeout -k 3 "$4" "${G[@]}" -ex 'bt 12' "$BIN" > run.log 2>&1
code=$?
reached=$(grep -aoE '^REACHED .*' run.log | uniq | cut -d' ' -f2- | tr '\n' ' ')
if [ $code = 124 ] && [ -n "$reached" ]; then echo "ok   $name: $reached"
else echo "BAD  $name (exit $code): $reached"; grep -aE 'received signal|^#[0-9]|ssert|exited' run.log | cut -c1-200 | sed 's/^/     /'; fi
