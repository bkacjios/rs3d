# Opens every screen and every mission

```sh
tests/screens/run.sh             # everything, about 2 minutes
tests/screens/run.sh screens     # the front end: hangar, title menu pages, results, credits, ...
tests/screens/run.sh missions    # the 19 missions
```

For the 64-bit Linux build. It needs gdb and a game folder with a pilot (`GAME`, normally `../work/game`), which is not changed:
every run has its own copy in `build-screens`. The windows are small and silent, 8 at a time (`JOBS`).

Each screen of the front end is opened directly (`screens.txt`: the state of `Frontend_Run`, its argument, the mission), so none
depends on finding the way there. "ok" means that the screen was reached and still ran when the time was over; otherwise the
backtrace follows. It does not look at the picture or listen to the sound, and no mission is played to its end.

With a build that has AddressSanitizer, wrong memory accesses that do not crash are listed too:

```sh
cmake -S . -B build-asan -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/x86_64-linux.cmake \
    "-DCMAKE_C_FLAGS=-fsanitize=address -fsanitize-recover=address -fno-omit-frame-pointer -O1" -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address
cmake --build build-asan
BIN=build-asan/rogue_squadron_re tests/screens/run.sh
```

Known there: `Bitmap_PackRow565` reads two pixels for one and `Laser_Create` copies a body from a frame, as the original does; the extra
bytes are not used. The Fett shell stops, because the scripts' addresses (`clami/value.c`) have no room for the way
AddressSanitizer spreads the memory.
