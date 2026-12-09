# Tests

This folder contains the programs that verify Peddle. They are built by CMake
(`cmake -B build && cmake --build build`). `ctest` runs the automated ones.

| Folder | Programs | What it checks |
|--------|----------|----------------|
| `Random/` | `randomperfect6502` | Runs random programs on Peddle and on [perfect6502](https://github.com/mist64/perfect6502), a transistor-level simulation of the NMOS 6502 that is based on the netlist of the [Visual 6502](http://www.visual6502.org) project. Both CPUs run in lockstep. Every cycle the address bus, the direction, the data and the SYNC signal are compared. At each instruction boundary the registers A, X, Y, SP and P are compared (bits 4 and 5 of P are ignored, as they don't exist in the chip). Memory is filled with random bytes. JAM opcodes are never placed, and a program ends when it creates one. Options: `--seed <n>`, `--programs <n>`, `--instructions <n>`, `--irq` and `--nmi` (pulse the interrupt lines at random times), `--contention`, `-v <n>`, `--help`. Runs at about 35,000 cycles per second. |
| `ThirdParty/` | (libraries) | Code from other projects that is only used by the tests. See the license notes below. |

## Known differences

- **PLA:** Peddle omits the dummy stack read in the third cycle. The runner
  tolerates this difference and counts it.
- **Contention opcodes:** perfect6502 doesn't reproduce the bus contention
  behind ANC, ALR, ARR, ANE, LXA, SBX and LAS (e.g., it runs ALR as a plain
  LSR A). These opcodes are left out unless `--contention` is given.
- **NMI during an interrupt sequence:** an NMI that arrives during BRK takes
  over the BRK in perfect6502 (vector `$FFFA`), but not in Peddle. An NMI edge
  that arrives before the end of the vector fetch is dropped by perfect6502,
  while Peddle starts a second NMI after the first handler instruction. For
  this reason, `--nmi` is not part of the automated runs.

## Running the tests

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
./build/Tests/Random/randomperfect6502 --programs 200 --irq -v 1
ctest --test-dir build
```

## License

Peddle itself, including the test sources in this folder, is published under
the MIT License.

The netlist of perfect6502 (`ThirdParty/perfect6502/netlist_6502.h`) is
published under the terms of the
[Creative Commons Attribution-NonCommercial-ShareAlike 3.0](http://creativecommons.org/licenses/by-nc-sa/3.0/)
license (original author: Greg James, source: www.visual6502.org). The other
perfect6502 files are MIT licensed (see `ThirdParty/perfect6502/LICENSE`).

As a consequence, the `randomperfect6502` executable, which links the
netlist, may only be used and distributed for non-commercial purposes. This
restriction affects the test tool only. The Peddle library doesn't depend on
anything in this folder.
