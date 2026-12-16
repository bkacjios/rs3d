#!/bin/bash
# t_hwd: the sal / ds functions hw.c calls are linked to the original code in the mapped EXE by address.
D=$(cd "$(dirname "$0")/../.." && pwd)
S=$(grep -hoE 'RE_HOOK\(0x[0-9A-Fa-f]+, *(sal|ds_)[A-Za-z_]+\)' "$D"/src/musyx/sal.c "$D"/src/musyx/ds.c | sed -E 's/RE_HOOK\((0x[0-9A-Fa-f]+), *([A-Za-z_]+)\)/-Wl,--defsym,\2=\1/')
EXTRA_CFLAGS="$EXTRA_CFLAGS -no-pie -fno-pic -I$D/tests/audio/stub $(echo $S)" "$D/tests/insane/runh.sh" audio/t_hwd "$@"
