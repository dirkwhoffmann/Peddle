---
title: "Overview"
---
# Overview

The whole public API hangs off a single object of class [peddle::Peddle](/api/peddle-Peddle). The class is abstract: to use it, derive your own CPU class and connect it to your memory by implementing three memory access functions. See [Integrating the CPU Core](/guides/howto/HowToUseTheCpu) for a walk-through.

All symbols live in the namespace `peddle`. The name can be changed at compile time with the option `PEDDLE_NAMESPACE`, which makes it possible to link several copies of Peddle into one program (see the [configuration options](/api/ConfigOptions)).

## Classes

| Class | Purpose |
|:------|:--------|
| [peddle::Peddle](/api/peddle-Peddle) | The CPU: configuration, execution, interrupt lines, registers, disassembler. |
| [peddle::Debugger](/api/peddle-Debugger) | Breakpoints, watchpoints, single-stepping, instruction logging and code listings. Available as `Peddle::debugger`. |
| [peddle::Guards](/api/peddle-Guards) | Base class of [Breakpoints](/api/peddle-Breakpoints) and [Watchpoints](/api/peddle-Watchpoints). |
| [peddle::Disassembler](/api/peddle-Disassembler) | The disassembler. Used through `Peddle::disassemble()` and the debugger. |
| [peddle::ByteWriter](/api/peddle-ByteWriter), [peddle::ByteReader](/api/peddle-ByteReader) | Archives that write a snapshot into a byte buffer and read it back. See [Snapshots](/api/Snapshots). |
| [peddle::Checksummer](/api/peddle-Checksummer) | An archive that computes a checksum of the CPU state. |

## Delegates

The functions the CPU calls to communicate with your application are member functions of [peddle::Peddle](/api/peddle-Peddle). They are virtual unless `PEDDLE_VIRTUAL_API` is disabled:

- **Memory access.** `read`, `write` and `readDasm` are required.
- **Processor port.** `readPort`, `readPortDir`, `writePort`, `writePortDir` and `externalPortBits` connect the port of the 6510 and 8502 to your application. The default implementations emulate a port with nothing connected. See [Using the Processor Port](/guides/howto/HowToUseTheProcessorPort).
- **Clock phases.** `phi1` is called at the beginning of each cycle, before the CPU accesses the bus. See [The Execution Model](/guides/concepts/ExecutionModel).
- **Notifications.** `didResetCPU`, `didHaltCPU`, `willInterrupt`, `didJumpToVector` and `didChangePC` inform you about what the CPU is doing. They do nothing by default. See [Using the Delegation System](/guides/howto/HowToUseDelegates).
- **Debugger events.** `didReachBreakpoint`, `didReachWatchpoint`, `didReachSoftstop` and `didLogInstruction` report debugger events. The CPU doesn't stop on its own. See [Using the Debugger](/guides/howto/HowToUseTheDebugger).

## Types

The data types of the API are collected on a single page, [Types and Enumerations](/api/peddle). The most important ones are:

| Type | Purpose |
|:-----|:--------|
| [CPUModel](/api/enum-CPUModel) | The emulated CPU model. |
| [Registers](/api/peddle-Registers) | The register set. |
| [DasmStyle](/api/peddle-DasmStyle), [DasmNumberFormat](/api/peddle-DasmNumberFormat) | Disassembler configuration. |
| [InstrInfo](/api/peddle-InstrInfo), [AddrMode](/api/enum-AddrMode) | Description of instructions. |
| [IntSource](/api/enum-IntSource) | The source of an interrupt. |
| [RecordedInstruction](/api/peddle-RecordedInstruction) | An entry of the instruction log. |

## Conventions

| Pattern | Meaning |
|:--------|:--------|
| `getX()` / `setX(...)` | Read and change a register or a setting. |
| `xxxAt(addr)` | Variant of a function that identifies a guard by its address instead of its index. |
| `willXxx` / `didXxx` | Delegate that is called before or after an event. |
| `f<C>()` | Variant of `f()` for a fixed CPU model `C`. It saves the dispatch on the model. |
