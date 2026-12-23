# Automatic test of every function

`tests/functions/run.sh` runs each function we replaced twice from the same random state, once as the original machine code and
once as our C, and compares what they did. No test has to be written for a function: a new `RE_HOOK` is picked up by itself.

It needs the original EXE (`ORIGINAL_EXE`, default `../work/game/original.exe`), `gcc -m32`, the MinGW compiler, and the Python
modules `pefile`, `capstone` and `pyelftools`. A full run takes a few minutes. `BUILD` and `JOBS` choose the build
directory (`build-fn`) and the number of processes.

```sh
tests/functions/run.sh                      # everything
tests/functions/run.sh -v 489961 4e566e     # two functions, every difference and the blocks that were not reached
```

The exit code is 1 when a function differs that `known.txt` does not name. "ok" there means looked at and harmless, with the
reason; "open" means not explained yet. A fixed function has to leave the list.

## How it works

- `table.py` lists the functions, their arguments and return types (debug information of our DLL), calling conventions, basic
  blocks and imports.
- `runner.c` is a 32-bit Linux process with the original EXE and our hook DLL at their addresses. The DLL is built without
  fixes, enhancements and inlining. Every function runs in a child process, 40 times, on 12 different fillings of the
  variables and of an area that the pointer arguments point to.
- Calls to other functions are logged with their arguments. In even runs they return made-up values, in odd runs the
  original callee does its work for both sides.
- Compared: the calls and their arguments, the return value, the popped bytes and all memory that was written.
- When they differ, the original runs again with other junk in its registers and stack. What differs between those two runs
  is undefined in the original and does not count.
- A difference counts only when it is there again in a second run of the same case.

## What it does not show

- It tests the 32-bit code only. The 64-bit build needs its own checks.
- Random state often fails an early check, so the rest of a function never runs. The first line of the result says how many
  basic blocks were reached; `-v` lists the missed ones of a function.
- Rounding is accepted, and so is a function that differs in fewer than one run in eight ("differ rarely").
- Graphics, sound and Windows are replaced by stubs.
