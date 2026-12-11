# Tests

This folder contains the programs that verify Peddle. They are built by CMake
(`cmake -B build && cmake --build build`) and by the Xcode project (targets
`unit`, `unitnetlist` and `RandomPerfect6502`). `ctest` runs the automated ones.

| Folder | Programs | What it checks |
|--------|----------|----------------|
| `Unit/` | `unit` | All unit tests in one [doctest](https://github.com/doctest/doctest) executable. They check the API against fixed expectations: power-up, hard and soft reset (`Reset`), the execution functions, clock phases (`phi1()`, `phi2()`), cycle budgets, the RDY line, the JAM halt and the instruction metadata (`Execution`), IRQ, NMI, BRK, RTI and interrupt hijacking, including the NMI that is held low across later interrupts (`Interrupts`), the processor port of the 6510 and the address bus of the 6507 (`Models`), format strings, styles and labels (`Disassembler`), breakpoints, watchpoints, soft stops and the instruction log (`Debugger`), snapshots, checksums and `copyState()` (`Serialization`), and `didChangePC()` (`Notify`). The test CPU (`TestCPU.h`) records every bus access and delegate call. The tests compile Peddle with `PEDDLE_EMULATE_JAM` and `PEDDLE_NOTIFY_PC` enabled. The executable doesn't link the netlist. |
| `UnitNetlist/` | `unitnetlist` | Unit tests against perfect6502, using doctest like `unit` (it shares `main.cpp` and `doctest.h`). Test suite `NMI`: deterministic NMI scenarios. NMI pulses of 1, 2 and 4 cycles (and a line held low) are swept across an IRQ sequence, a BRK sequence and another NMI sequence, and the NMI line is held low across later IRQs (a serviced NMI must not trigger again). Every bus address is compared. Each scenario runs twice: once with Peddle's lines changed between two cycles, like the netlist pins, and once with the lines changed in the first clock phase of the previous cycle via `phi1()`, which is how VirtualC64 drives them. Both variants must match the netlist. On a mismatch, the first three differing scenarios are printed with both bus traces. |
| `Random/` | `randomperfect6502` | Runs random programs on Peddle and on [perfect6502](https://github.com/mist64/perfect6502), a transistor-level simulation of the NMOS 6502 that is based on the netlist of the [Visual 6502](http://www.visual6502.org) project. Both CPUs start with the reset sequence and run in lockstep (Peddle takes over the netlist's power-up registers). Every cycle the address bus, the direction, the data and the SYNC signal are compared. At each instruction boundary the registers A, X, Y, SP and P are compared (bits 4 and 5 of P are ignored, as they don't exist in the chip). Memory is filled with random bytes. The runner is compiled with `PEDDLE_EMULATE_JAM` enabled: when a program executes a JAM opcode, the halt state is compared for 24 cycles. Then the RES line of the netlist is pulsed, Peddle performs a soft reset, and the program continues (this checks that `softReset()` keeps the registers and the program counter). JAM opcodes are only placed in memory with `--jam`; otherwise, a program only halts when it creates one. With `--rdy`, the RDY line is pulled down at random times, for 1–8 cycles or for 40–43 cycles (like a C64 bad line). Peddle stalls without bus accesses, while the netlist repeats its read; the repeated reads are compared with the read Peddle performs when it continues. Options: `--seed <n>`, `--programs <n>`, `--instructions <n>`, `--irq` and `--nmi` (pulse the interrupt lines at random times), `--rdy`, `--jam`, `--contention`, `-v <n>`, `--help`. Runs at about 35,000 cycles per second. Interrupt hijacking (an NMI that takes over an IRQ or BRK sequence) and lost NMIs are covered by `--nmi`. |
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
- **RDY timing:** the netlist samples its RDY pin before the runner's cycle
  starts and holds the access of the previous cycle. The runner therefore
  drives the netlist's pin one cycle after Peddle's line. This is an alignment
  of the two simulations, not a difference.
- **Stalled reads:** Peddle performs no bus access while RDY stalls it. The
  netlist performs the stalled read and repeats it. Hence, Peddle doesn't
  emulate the side effects of these reads (e.g., on I/O registers).
- **IRQ ending during an RDY stall:** if RDY stalls the last cycle of an
  instruction, the netlist polls the interrupt lines in each stalled cycle,
  Peddle polls once. An IRQ that ends during the stall is lost in Peddle. This
  can't happen on a C64, where the IRQ line stays low until the CPU has
  acknowledged the interrupt. The runner doesn't release IRQ while RDY is low.
- **NMI during a stalled vector fetch:** if RDY stalls the fetch of the high
  byte of a vector, the netlist clears the NMI latch in the first stalled
  cycle and takes an NMI that arrives during the stall right after the
  sequence. Peddle clears the latch when the cycle is executed. In NMI tests,
  the runner doesn't pull RDY down in this cycle.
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
ctest --test-dir build -L unit       # only the tests with a label (unit, netlist, random, example)
```

`randomperfect6502` accepts `--help`. Its seed is fixed (`--seed 1` unless
given), so the automated runs are reproducible.

`unit` and `unitnetlist` accept the usual doctest options, e.g. `-ts="Interrupts"` runs a single
test suite, and `-ltc` lists all test cases.

To check for memory errors and undefined behavior, build with the sanitizers
(Clang or GCC, not MSVC). The CI runs all tests this way:

```
cmake -B build-san -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPEDDLE_SANITIZE=address,undefined
cmake --build build-san -j8
ctest --test-dir build-san
```

## License

Peddle itself, including the test sources in this folder, is published under
the MIT License.

The netlist of perfect6502 (`ThirdParty/perfect6502/netlist_6502.h`) is
published under the terms of the
[Creative Commons Attribution-NonCommercial-ShareAlike 3.0](http://creativecommons.org/licenses/by-nc-sa/3.0/)
license (original author: Greg James, source: www.visual6502.org). The other
perfect6502 files are MIT licensed (see `ThirdParty/perfect6502/LICENSE`).

As a consequence, the `randomperfect6502` and `unitnetlist` executables,
which link the netlist, may only be used and distributed for non-commercial
purposes. The `unit` executable doesn't link the netlist. doctest
(`Unit/doctest.h`) is MIT licensed. This
restriction affects the test tool only. The Peddle library doesn't depend on
anything in this folder.
