#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4c0100 --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol)' --kinds Model_LoadPackage=spii:v \
  --thunks thunks_alm.inc > specs_alm.inc && echo '{0x0059e470, "crt_sprintf", '"'c'"', 0, 0, "ssi", '"'i'"', '"'O'"', (void*)alm_sprintf}, {0,"Assert",0,0,0,"",0,0,0},' >> specs_alm.inc
