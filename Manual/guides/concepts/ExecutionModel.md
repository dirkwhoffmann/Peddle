# The Execution Model

This article explains how Peddle executes instructions and how it is synchronized with the rest of an emulated computer.

## Microinstructions

The 6502 accesses the bus in every clock cycle. Peddle emulates this behavior by splitting each instruction into microinstructions, one per cycle. Each microinstruction performs the bus access of its cycle and the internal operations that belong to it. The CPU stores the microinstruction of the next cycle in an internal variable. When a cycle is executed, the CPU runs this microinstruction, which in turn selects the microinstruction of the following cycle.

The first cycle of every instruction is the fetch cycle. It reads the opcode and selects the first microinstruction of the instruction. The last microinstruction ends the instruction and selects the fetch cycle again. In between, the CPU is in the middle of an instruction. `inFetchPhase()` tells whether the next cycle is a fetch cycle, i.e., whether the CPU is at an instruction boundary.

For example, `LDA $1234,X` takes four cycles, or five if the indexed address crosses a page boundary:

| Cycle | Bus access |
|:-----:|:-----------|
| 1 | Fetch the opcode |
| 2 | Fetch the low byte of the address |
| 3 | Fetch the high byte of the address |
| 4 | Read from the address. If the page is crossed, the high byte is still wrong, and the read is a dummy read. |
| (5) | Read from the corrected address |

The interrupt sequences and the reset sequence are implemented the same way. When the CPU detects an interrupt at the end of an instruction, it replaces the next fetch cycle with the first cycle of the interrupt sequence.

## The Clock

The CPU counts the elapsed cycles in a clock, which is read with `getClock()` and changed with `setClock()`. A hard reset doesn't change the clock. `clearState()` sets it to 0.

The clock advances at the beginning of each cycle. Hence, all actions in a cycle, including the delegates called during the cycle, see the number of the current cycle.

## Running Cycles

`executeCycle()` emulates a single cycle in three steps:

```c++
clock++;    // Advance the clock
phi1();     // First clock phase (delegate)
phi2();     // Second clock phase (the CPU)
```

The 6502 is driven by a two-phase clock. In the first phase (φ1), the CPU prepares the bus access. In the second phase (φ2), the access takes place. In many computers, other chips use the first phase to access the bus themselves. The video chip of the C64, for example, reads graphics data in φ1 and decides whether it needs to stop the CPU.

`phi1()` is a delegate that lets the application emulate the first phase. It is called before the CPU accesses the bus. Changes it makes to the RDY line apply to the current cycle, and changes to the interrupt lines are seen with the same delay as on the real chip (see [Driving the Interrupt and RDY Lines](/guides/howto/HowToDriveTheLines)).

`phi2()` runs the CPU's part of the cycle, i.e., the next microinstruction. Peddle doesn't split the bus access into two halves: the whole access takes place in `phi2()`.

Applications that already have a main loop that runs the other components can bypass `executeCycle()` and call `phi2()` directly. They advance the clock themselves, run the first clock phase, and call `phi2()`:

```c++
cpu.setClock(cpu.getClock() + 1);
vic.executeOneCycle();     // First clock phase
cpu.phi2();                // Second clock phase
```

VirtualC64 works this way. `phi1()` is not called in this case.

## Running Instructions

The functions that run complete instructions are built on `executeCycle()`:

- `execute()` runs a cycle and then continues until the next fetch cycle is reached. If it is called at an instruction boundary, it runs one complete instruction. If it is called in the middle of an instruction, it completes it. While the CPU is halted by a JAM opcode, it runs a single cycle.
- `finishInstruction()` runs cycles until the next fetch cycle is reached. At an instruction boundary, it does nothing.
- `execute(cycles)` and `executeUntil(cycle)` call `execute()` until the clock has reached the target. They stop at instruction boundaries only, so they may overshoot by a few cycles.

Since all these functions call `executeCycle()`, `phi1()` is called for every cycle. Applications that don't need cycle-exact interaction with other components use these functions and ignore `phi1()`.

## Model-Specific Functions

The behavior of the CPU depends on the model, e.g. whether the processor port exists or how many address lines there are. The execution functions dispatch on the model in every call. Each of them has a template variant that takes the model as a template argument and saves the dispatch:

```c++
cpu.phi2<CPUModel::MOS_6510>();
```

The template variants are instantiated for all four models. Use them in the inner loop of your emulator if the model is known at compile time.

## Instruction Boundaries and the Debugger

When an instruction ends, the CPU performs some housekeeping: it updates `getPC0()` to the address of the next instruction, records the finished instruction in the log buffer if logging is enabled, and checks for breakpoints and soft stops. Breakpoints are therefore reported before the instruction at the breakpoint is fetched, and an emulation loop that stops on a breakpoint stops at an instruction boundary.
