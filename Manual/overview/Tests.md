# Tests

Peddle is verified by unit tests and by comparisons with [perfect6502](https://github.com/mist64/perfect6502), a transistor-level simulation of the NMOS 6502 that is based on the netlist of the [Visual 6502](http://www.visual6502.org) project. All test programs are in the `Tests/` folder. They are built together with Peddle (see [Installation](/overview/Installation)) and run by CTest:

```bash
ctest --test-dir build              # all tests
ctest --test-dir build -L unit      # only the tests with a label (unit, netlist, random, example)
```

## Unit Tests

The unit tests (`Tests/Unit`) check the API against fixed expectations. They use the [doctest](https://github.com/doctest/doctest) framework and are compiled into a single executable, `unit`. The tests are organized in suites:

| Suite | What it checks |
|:------|:---------------|
| `Reset` | Power-up state, hard reset and soft reset, including the bus accesses of the reset sequence |
| `Execution` | The execution functions, the clock phases, cycle budgets, the RDY line, the JAM halt, instruction metadata |
| `Interrupts` | IRQ, NMI, BRK and RTI, the I flag, interrupt hijacking |
| `Models` | The processor port of the 6510 and the 13-bit address bus of the 6507 |
| `Disassembler` | Format strings, styles and labels |
| `Debugger` | Breakpoints, watchpoints, soft stops and the instruction log |
| `Serialization` | Snapshots, checksums and `copyState()` |
| `Notify` | The `didChangePC()` delegate |

The executable accepts the usual doctest options:

```bash
./build/Tests/Unit/unit -ts="Interrupts"    # run a single suite
./build/Tests/Unit/unit -ltc                # list all test cases
```

## Netlist Tests

The netlist tests (`Tests/UnitNetlist`) are unit tests, too, but compare Peddle with perfect6502 instead of fixed expectations. The executable `unitnetlist` contains the suite `NMI`, which sweeps NMI pulses of different lengths across IRQ and BRK sequences and across another NMI sequence, and holds the NMI line low across later IRQs. Both CPUs run in lockstep, and the address bus is compared in every cycle. Each scenario runs twice: once with the lines changed between two cycles, and once with the lines changed in the first clock phase of a cycle, which is how VirtualC64 drives them.

## Random Tests

The random test runner `randomperfect6502` (`Tests/Random`) runs random programs on Peddle and on perfect6502 in lockstep. Every cycle, the address bus, the bus direction, the data bus and the SYNC signal are compared. At each instruction boundary, the registers are compared. Options add random interrupts, RDY stalls and JAM opcodes:

```bash
./build/Tests/Random/randomperfect6502 --programs 200 --irq -v 1
./build/Tests/Random/randomperfect6502 --help
```

CTest runs the runner in several modes with a fixed seed.

`Tests/README.md` describes all options and the known differences between Peddle and the netlist, e.g. the side effects of the reads that the real CPU repeats while RDY is low.

## License

Peddle and the test sources are published under the MIT License. The netlist of perfect6502 is licensed under [CC BY-NC-SA 3.0](http://creativecommons.org/licenses/by-nc-sa/3.0/). Hence, `unitnetlist` and `randomperfect6502`, which link the netlist, may only be used for non-commercial purposes. The restriction doesn't apply to Peddle itself and to `unit`.
