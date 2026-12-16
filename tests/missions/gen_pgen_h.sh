#!/bin/bash
# specs for the direct helper test (t_pgen_h): the helpers stay original code.
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4a2b81 0x4a2c13 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp)' \
  --kinds AiSys_Create=pipFp:i --kinds Sfx_SpawnExplosionFlash=iVVUffff:v > specs_pgen_h.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_pgen_h.inc
python3 gen_stubs.py 0x4a10e0 0x4a2b81 0x4a2c13 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp)' --thunks thunks_pgen_h.inc > /dev/null 2>&1
grep -v 'PowerGen_' thunks_pgen_h.inc > thunks_pgen_h.tmp && mv thunks_pgen_h.tmp thunks_pgen_h.inc
