# Benchmark

These programs produce the figures in the
[Benchmark section](../README.md#benchmark) of the main README. Run the commands
from the root of the repository.

## libc8 speed

```bash
cmake -S . -B build/bench -DTOOLS=OFF -DSDL2=OFF
cmake --build build/bench
cc -O2 -std=c99 -D_POSIX_C_SOURCE=200809L -Isrc bench/bench.c build/bench/src/libc8.a -o build/bench/bench
build/bench/bench
```

For the Release figures, add `-DCMAKE_BUILD_TYPE=Release` to the first command.
Leave `-DTEST=ON` off, because its coverage instrumentation slows the library.

## Octo

Node.js is required. Octo is not included, so download its interpreter core at the
revision that was measured:

```bash
curl -fL -o build/emulator.js https://raw.githubusercontent.com/JohnEarnest/Octo/76f816c8e36891478e1caf5209d85a95d16a38dc/js/emulator.js
node bench/octo_run.js build/emulator.js
```

This needs the test suite submodule (`git submodule update --init`). For each
test ROM it prints whether Octo's final screen matches the one in
`test/data/suite`. In the two runs that expect display wait, CHIP-8 and legacy
SUPER-CHIP quirks, rows 11 to 14 differ because it is not emulated. For the beep
ROM it prints the number of beeps instead. It then prints Octo's speed, in
millions of instructions per second.
