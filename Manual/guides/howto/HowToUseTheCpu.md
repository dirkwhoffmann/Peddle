# Integrating the CPU Core

This guide shows how to integrate Peddle into an application. It builds a small computer step by step: a 6502 with RAM and a timer that raises an interrupt every 1000 cycles. The same steps apply to any emulator, from a simple trainer board to a full Commodore 64.

## Adding Peddle to Your Project

Peddle is self-contained. Everything you need is in the `Peddle/` folder. If your project uses CMake, copy the folder into the root folder of your project, add it as a subdirectory and link against the `peddle` library:

```cmake
add_subdirectory(Peddle)

add_executable(myapp main.cpp)
target_link_libraries(myapp PRIVATE peddle)
```

Linking against `peddle` also adds the folder to the include path.

With other build systems, compile the source files that are listed in `Peddle/CMakeLists.txt` and add the folder to the include path. The application only includes a single header:

```c++
#include "Peddle.h"

using namespace peddle;
```

## Choosing the Compile-Time Options

Peddle is configured at compile time in `PeddleConfig.h`. The defaults are a good choice for most applications. The options you are most likely to change are:

| Option | Default | Change it if... |
|:-------|:--------|:----------------|
| `PEDDLE_EMULATE_JAM` | `true` | ...you want to handle the JAM opcodes yourself instead of halting the CPU. |
| `PEDDLE_NOTIFY_PC` | `false` | ...you want to track the control flow, e.g. in a profiler. |
| `PEDDLE_VIRTUAL_API` | `true` | ...you want to avoid the cost of virtual function calls. |
| `PEDDLE_EMULATE_IDLE_ACCESSES` | `true` | ...the dummy reads of the CPU have no side effects in your system and you want to save time. |

Every option is guarded by `#ifndef`, so it can also be set from the build system instead of editing the file:

```cmake
target_compile_definitions(peddle PUBLIC PEDDLE_NOTIFY_PC=true)
```

[Configuration Options](/api/ConfigOptions) describes all options. In our example, we keep the defaults.

## Connecting the CPU to Memory

Peddle doesn't own any memory. Whenever the CPU needs the bus, it calls a function that your application provides. To connect the CPU to the rest of the computer, derive a class from `Peddle` and implement the three memory access functions:

```c++
class Computer;

class CPU : public Peddle {

    Computer &computer;

public:

    CPU(Computer &computer) : computer(computer) { }

protected:

    u8 read(u16 addr) override;
    void write(u16 addr, u8 val) override;
    u8 readDasm(u16 addr) const override;
    void phi1() override;
};
```

`read()` and `write()` are called for every bus access of the CPU. The CPU accesses the bus in every cycle, so `read()` is also called for the dummy reads the real CPU performs while it is busy internally. `readDasm()` is used by the disassembler and the debugger. It must not have side effects, so that looking at memory doesn't change the state of the computer, e.g. by acknowledging an interrupt.

The function `phi1()` is optional. The CPU calls it at the beginning of each cycle, before it accesses the bus. We use it below to run the timer.

On the 6510 and 8502, the addresses 0 and 1 are the registers of the processor port. Accesses to these addresses are handled by the CPU and don't reach `read()` and `write()` (see [Using the Processor Port](/guides/howto/HowToUseTheProcessorPort)). On the 6507, the address is masked to 13 bits before `read()` or `write()` is called.

## Building the Computer

The computer consists of RAM, a timer and the CPU. The timer counts the cycles and pulls down the IRQ line every 1000 cycles. Reading address $D000 acknowledges the interrupt and releases the line:

```c++
class Timer {

public:

    i64 counter = 0;
    bool interrupt = false;

    void tick() { if (++counter % 1000 == 0) interrupt = true; }
};

class Computer {

public:

    u8 ram[0x10000] = { };
    Timer timer;
    CPU cpu = CPU(*this);

    u8 read(u16 addr) {

        // Reading $D000 acknowledges the timer interrupt
        if (addr == 0xD000) { timer.interrupt = false; cpu.releaseIrqLine(1); return 0; }
        return ram[addr];
    }
    void write(u16 addr, u8 val) { ram[addr] = val; }

    void cycle() {

        timer.tick();
        if (timer.interrupt) cpu.pullDownIrqLine(1);
    }
};

u8 CPU::read(u16 addr) { return computer.read(addr); }
void CPU::write(u16 addr, u8 val) { computer.write(addr, val); }
u8 CPU::readDasm(u16 addr) const { return computer.ram[addr]; }
void CPU::phi1() { computer.cycle(); }
```

The interrupt lines can be driven by several sources. Each source is identified by a bit of the mask that is passed to `pullDownIrqLine()` and `releaseIrqLine()`. The line stays low as long as at least one source pulls it down. Our timer uses bit 0. [Driving the Interrupt and RDY Lines](/guides/howto/HowToDriveTheLines) explains the lines in detail.

## Selecting the CPU Model

A new CPU emulates a 6510. Select another model with `setModel()`:

| Model | Used in |
|:------|:--------|
| `CPUModel::MOS_6502` | PET 2001, VC 20, Atari 800, Apple II, BBC Micro, the 1541 floppy drive |
| `CPUModel::MOS_6507` | Atari 2600. 13-bit address bus, no interrupt lines. |
| `CPUModel::MOS_6510` | C64. Processor port at addresses 0 and 1. |
| `CPUModel::MOS_8502` | C128. Processor port at addresses 0 and 1. |

All models execute the same instruction set, including the undocumented opcodes, with the same timing.

## Resetting the CPU

Before the CPU can run, it has to be reset. `hardReset()` puts the CPU into its power-up state and starts the reset sequence. The sequence takes 7 cycles and loads the program counter from the reset vector at $FFFC/$FFFD:

```c++
Computer c;

// Main program at $0200: CLI; loop: INX; JMP loop
u8 prog[] = { 0x58, 0xE8, 0x4C, 0x01, 0x02 };
// IRQ handler at $0300: LDA $D000; INY; RTI
u8 irq[] = { 0xAD, 0x00, 0xD0, 0xC8, 0x40 };
for (int i = 0; i < 5; i++) { c.ram[0x200 + i] = prog[i]; c.ram[0x300 + i] = irq[i]; }

c.ram[0xFFFC] = 0x00; c.ram[0xFFFD] = 0x02;   // Reset vector
c.ram[0xFFFE] = 0x00; c.ram[0xFFFF] = 0x03;   // IRQ vector

c.cpu.setModel(CPUModel::MOS_6502);
c.cpu.hardReset();
```

`hardReset()` only starts the sequence. It is executed by the next calls of the execution functions, like an ordinary instruction. `softReset()` emulates the RES line of the chip instead: it keeps the registers and the clock and only runs the reset sequence. Use it to emulate a reset button.

## Running the CPU

Peddle offers several functions to run the CPU:

| Function | Runs... |
|:---------|:--------|
| `execute()` | ...the current instruction to its end, or the next one if the CPU is at an instruction boundary. |
| `execute(cycles)` | ...instructions for (at least) the given number of cycles. |
| `executeUntil(cycle)` | ...instructions until the clock reaches (at least) the given value. |
| `executeCycle()` | ...a single cycle. |

The functions that run complete instructions are the simplest choice if nothing else in the computer depends on the exact cycle of a memory access. They stop at instruction boundaries only, so they may run a few cycles longer than requested. All functions return or advance the clock, which can be read with `getClock()`.

Our timer has to see every cycle, so we run the CPU cycle by cycle. `executeCycle()` advances the clock, calls `phi1()` and then executes the CPU's part of the cycle:

```c++
// Run for 100,000 cycles, one cycle at a time
for (int i = 0; i < 100000; i++) c.cpu.executeCycle();

printf("Clock: %lld  X: %02X  Y: %02X\n", c.cpu.getClock(), c.cpu.getX(), c.cpu.getY());
```

The program prints `Y: 63`: the interrupt handler has been called 99 times. The 100th interrupt is requested in the last cycle and hasn't been handled yet.

Since `phi1()` runs before the CPU accesses the bus, other components can update their state for the current cycle first. This is how a C64 emulator interleaves the CPU with the video chip, which changes the RDY line in the first clock phase. If your application advances the clock and runs the other components itself, it can call `phi2()` instead of `executeCycle()`. [The Execution Model](/guides/concepts/ExecutionModel) explains the details.

## Inspecting the CPU

The registers are read and changed with `getPC()`, `getA()`, `getX()`, `getY()`, `getSP()`, `getP()` and the corresponding setters. The flags are accessed individually with `getN()`, `getV()`, `getB()`, `getD()`, `getI()`, `getZ()`, `getC()` and their setters. `getRegisters()` returns the complete register set, including the internal registers.

`getPC0()` returns the address of the instruction that is currently executed. Unlike the program counter, it doesn't change until the next instruction starts. `inFetchPhase()` tells whether the CPU is at an instruction boundary.

To print the current instruction, use the disassembler:

```c++
int len;
printf("%s\n", c.cpu.disassemble("%p: %8b %i", c.cpu.getPC0(), &len).c_str());
```

This prints `0201: E8       INX`. [Using the Disassembler](/guides/howto/HowToUseTheDisassembler) describes the format strings.

## Where to Go from Here

- [Using the Delegation System](/guides/howto/HowToUseDelegates) shows how the CPU informs your application about resets, interrupts and other events.
- [Using the Debugger](/guides/howto/HowToUseTheDebugger) adds breakpoints, watchpoints and an instruction trace.
- [Saving and Restoring Snapshots](/guides/howto/HowToSaveSnapshots) saves the state of the CPU.
