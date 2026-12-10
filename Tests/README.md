# Tests

This folder contains the programs that verify Peddle. They are built by CMake
(`cmake -B build && cmake --build build`) and by the Xcode project (target
`RandomPerfect6502`). `ctest` runs the automated ones.

| Folder | Programs | What it checks |
|--------|----------|----------------|
| `Random/` | `randomperfect6502` | Runs random programs on Peddle and on [perfect6502](https://github.com/mist64/perfect6502), a transistor-level simulation of the NMOS 6502 that is based on the netlist of the [Visual 6502](http://www.visual6502.org) project. Both CPUs start with the reset sequence and run in lockstep (Peddle takes over the netlist's power-up registers). Every cycle the address bus, the direction, the data and the SYNC signal are compared. At each instruction boundary the registers A, X, Y, SP and P are compared (bits 4 and 5 of P are ignored, as they don't exist in the chip). Memory is filled with random bytes. The runner is compiled with `PEDDLE_EMULATE_JAM` enabled: when a program executes a JAM opcode, the halt state is compared for 24 cycles. Then the RES line of the netlist is pulsed, Peddle performs a soft reset, and the program continues (this checks that `softReset()` keeps the registers and the program counter). JAM opcodes are only placed in memory with `--jam`; otherwise, a program only halts when it creates one. Options: `--seed <n>`, `--programs <n>`, `--instructions <n>`, `--irq` and `--nmi` (pulse the interrupt lines at random times), `--jam`, `--contention`, `-v <n>`, `--help`. Runs at about 35,000 cycles per second. Interrupt hijacking (an NMI that takes over an IRQ or BRK sequence) and lost NMIs are covered by `--nmi`. |
| `ThirdParty/` | (libraries) | Code from other projects that is only used by the tests. See the license notes below. |

## Known differences

- **Contention opcodes:** perfect6502 doesn't reproduce the bus contention
  behind ANC, ALR, ARR, ANE, LXA, SBX and LAS (e.g., it runs ALR as a plain
  LSR A). These opcodes are left out unless `--contention` is given.
- **NMI right after an IRQ or BRK sequence:** both sequences clear a pending
  NMI while fetching the vector. The NMI is triggered anyway if the line is
  still low afterwards. perfect6502 checks the line one cycle later than
  Peddle, so an NMI pulse that ends right after the `$FFFF` read is lost in
  perfect6502, but not in Peddle. Such short pulses can't occur on a C64. The
  runner keeps the line low for one more cycle in this situation and counts
  it as a known difference. The same applies to the reset sequence, so pulses
  ending right after the `$FFFC` or `$FFFD` read are treated the same way.
- **Reset while halted on JAM `$B2`:** when perfect6502 leaves the halt state
  of this opcode, it loads X with a value from the data bus (and sets N and Z
  accordingly). Peddle doesn't emulate this side effect. The runner ends the
  program at this point and counts it as a known difference.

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
