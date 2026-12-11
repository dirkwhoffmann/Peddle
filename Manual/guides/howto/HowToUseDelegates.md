# Using the Delegation System

The CPU communicates with your application by calling member functions that your CPU class overrides. Some of them are mandatory (the memory access functions), the others are optional. This guide describes the optional delegates. They do nothing by default.

All delegates are declared in `PeddleInterface.h`. If `PEDDLE_VIRTUAL_API` is enabled (the default), they are virtual and you override the ones you need. Otherwise, you define all of them yourself (see [Compiling without Virtual Functions](/guides/concepts/Configurations)).

## Overview

| Delegate | Called... |
|:---------|:----------|
| `phi1()` | ...at the beginning of each cycle, before the CPU accesses the bus. |
| `didResetCPU()` | ...after the reset sequence has read the reset vector. |
| `didHaltCPU()` | ...when the CPU executes a JAM opcode. |
| `willInterrupt(source)` | ...when an interrupt sequence or a `BRK` instruction starts. |
| `didJumpToVector(vector, addr)` | ...after an interrupt sequence or a `BRK` instruction has read its vector. |
| `didChangePC(addr)` | ...when the program counter is loaded with a new value. Only if `PEDDLE_NOTIFY_PC` is enabled. |
| `didReachBreakpoint(addr)` | ...when a breakpoint hits. See [Using the Debugger](/guides/howto/HowToUseTheDebugger). |
| `didReachWatchpoint(addr)` | ...when a watchpoint hits. |
| `didReachSoftstop(addr)` | ...when a soft stop hits. |
| `didLogInstruction(entry)` | ...when an instruction has been logged. |

The processor port functions (`readPort()`, `writePort()`, ...) are described in [Using the Processor Port](/guides/howto/HowToUseTheProcessorPort).

## Clock Phases

`phi1()` is called by `executeCycle()` after the clock has been advanced and before the CPU executes its part of the cycle. It emulates what other components do in the first half of the cycle. In a C64, this is where the video chip accesses the bus and changes the RDY line:

```c++
void phi1() override {

    vic.executeOneCycle();   // May pull down or release RDY
}
```

`execute()` and the other functions that run complete instructions call `executeCycle()` internally, so `phi1()` is called for every cycle. Applications that call `phi2()` directly don't get this call. They emulate the first clock phase themselves (see [The Execution Model](/guides/concepts/ExecutionModel)).

## Reset and Halt

`didResetCPU()` is called at the end of the reset sequence, after the program counter has been loaded from the reset vector. The next cycle fetches the first opcode. The delegate is called for `hardReset()` and for `softReset()`.

`didHaltCPU()` is called when the CPU executes one of the twelve JAM opcodes (e.g., $02). A real 6502 freezes until it is reset. If `PEDDLE_EMULATE_JAM` is enabled, Peddle freezes, too, and `isHalted()` returns true. A debugger typically uses this delegate to stop the emulation and tell the user what happened.

## Interrupts

`willInterrupt()` is called when an interrupt sequence starts. The argument tells what triggered it: `IntSource::IRQ`, `IntSource::NMI` or `IntSource::BRK`. For IRQ and NMI, the function is called in the first cycle of the sequence. For `BRK`, it is called in the second cycle, after the opcode has been fetched.

`didJumpToVector()` is called after the sequence has read the vector. It receives the address of the vector ($FFFE for IRQ and `BRK`, $FFFA for NMI) and the address of the handler:

```c++
void willInterrupt(IntSource source) override {

    if (source == IntSource::NMI) cartridge.nmiWillTrigger();
}

void didJumpToVector(u16 vector, u16 addr) override {

    if (vector == 0xFFFA) cartridge.nmiDidTrigger();
}
```

The two functions don't always report the same interrupt. If an NMI occurs while an IRQ or `BRK` sequence is running, it can take over the sequence: the CPU pushes the return address and the status register for the IRQ, but then reads the NMI vector. In this case, `willInterrupt()` reports `IRQ` or `BRK`, and `didJumpToVector()` reports $FFFA. If you need to know which handler is executed, use `didJumpToVector()`. [Interrupts](/guides/concepts/Interrupts) explains when this happens.

## Control Flow

If `PEDDLE_NOTIFY_PC` is enabled, `didChangePC()` is called whenever the program counter is loaded with a new value: by `JMP`, `JSR`, `RTS`, `RTI`, a taken branch, an interrupt, `BRK`, the reset sequence and `jump()`. It is not called when the program counter is incremented. The option is disabled by default, because the call costs time even if the delegate does nothing.

```c++
void didChangePC(u16 addr) override {

    profiler.count(addr);
}
```

## Calling the CPU from a Delegate

The delegates are called in the middle of a cycle. It is safe to change the interrupt lines and the RDY line from within a delegate, e.g. to acknowledge an interrupt in `read()`. Don't call the execution functions (`execute()`, `executeCycle()`, `phi2()`, ...) or the reset functions from a delegate. To stop the emulation, set a flag in the delegate and leave your emulation loop when the current instruction or cycle has been completed.
