#!/bin/bash
# Every hand-written test against the original EXE, JOBS at once (4), about four minutes: tests/all.sh [pattern]
#   tests/all.sh fett       only the tests with "fett" in their name
# Not here: tests/functions (every function on random state), tests/screens (the game itself), and the tests that need
# files or options of their own (tests/insane/run_libs.sh and run.sh, tests/renderer/run_bgfx_shaders.sh).
cd "$(dirname "$0")/.." || exit 1
one() {
    s=$SECONDS; o=$(mktemp)
    if [ "$2" = obj ]; then find ../work/extracted -name '*_HOB' | sort | bash tests/simulation/run.sh t_obj > "$o" 2>&1; else bash $2 > "$o" 2>&1 < /dev/null; fi
    c=$?; if [ $c = 0 ]; then echo "ok   $1 ($((SECONDS - s)) s)"; else echo "BAD  $1 (exit $c)"; tail -n 12 "$o" | cut -c1-200; fi
    rm -f "$o"; [ $c = 0 ]
}
export -f one
{
    for t in missions fett platform renderer simulation; do
        for f in tests/$t/t_*.c; do n=$(basename "$f" .c); [ $n = t_obj ] && echo "simulation/t_obj|obj" || echo "$t/$n|tests/$t/run.sh $n"; done
    done
    for n in t_dir t_jpeg t_koelsch t_sprite t_text; do echo "insane/$n|tests/insane/runh.sh $n"; done
    echo "frontend/t_jpeg|tests/frontend/run.sh t_jpeg 4"
    echo "frontend/t_jpeg_native|tests/frontend/run_native.sh t_jpeg 4"
    echo "frontend/t_fonts|tests/frontend/run_fonts.sh"
    echo "audio/t_hwd|tests/audio/run_hwd.sh"
    echo "scripts|tests/scripts/run.sh"
} | grep -- "${1:-.}" | xargs -P"${JOBS:-4}" -d'\n' -I{} bash -c 'IFS="|" read -r n c <<< "{}"; one "$n" "$c"'
