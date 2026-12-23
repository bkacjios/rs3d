# Search for code that works with 32-bit pointers only

```sh
tests/pointers/check.py [build-linux64]
```

Reads the 64-bit build's source through clang (about 20 seconds; clang is needed, also when gcc builds the game) and reports

- `MASK`: an address and a 32-bit mask, as in `(uintptr_t)p & ~3u`. The mask clears the upper half: write `~(uintptr_t)3`
- `WRAP`: an unsigned 32-bit index that can go below zero, as in `p[(u32)n * 2 - 1]` with n = 0. In 32 bits it wraps around to the
  element before, in 64 bits it is 4 GB further: make it signed
- `CUT`: an address converted to 32 bits

`known.txt` has the places that were looked at and are right. The exit code is 1 for any other. After looking at a new one,
`--write` adds it.
