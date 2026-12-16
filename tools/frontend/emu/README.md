Instruction-level equivalence checker (capstone x86 emulator) for ported functions: runs the original
function from original.exe and the compiled replacement from rogue_re.dll on identical random state, then
compares the call log (stubbed callees, args) and all writes to 0x5e8000..0x800000. Usage: see t_*.py;
`EQV_DLL=~/.cache/rs-check/frontend/build-off/rogue_re.dll python3 t_bu.py`. Float-arg thiscall callees annotated as
fastcall are fixed up in eqv.py (FIXCONV); DEREF masks stack pointers in logged args.
