# Configuration Options

Peddle is configured at compile time. All options are defined in `Peddle/PeddleConfig.h`. Each option is guarded by `#ifndef`, so it can also be set from the build system without editing the file:

```cmake
target_compile_definitions(peddle PUBLIC PEDDLE_NOTIFY_PC=true)
```

## Overview

| Option | Default | Purpose |
|:-------|:--------|:--------|
| `PEDDLE_NAMESPACE` | `peddle` | Name of the namespace |
| `PEDDLE_EMULATE_IDLE_ACCESSES` | `true` | Performs the dummy reads of the real CPU |
| `PEDDLE_ENABLE_WATCHPOINTS` | `true` | Checks for watchpoints on each memory access |
| `PEDDLE_EMULATE_JAM` | `true` | Halts the CPU on a JAM opcode |
| `PEDDLE_VIRTUAL_API` | `true` | Declares the interface functions as virtual |
| `PEDDLE_SIMPLE_MEMORY_API` | `true` | Synthesizes the internal memory functions from `read()` and `write()` |
| `PEDDLE_NOTIFY_PC` | `false` | Calls `didChangePC()` when the program counter is loaded |

## Options

- `PEDDLE_NAMESPACE`

  The name of the namespace that contains all of Peddle. Give each copy a namespace of its own to link several copies (e.g., different versions or differently configured ones) into the same program.

- `PEDDLE_EMULATE_IDLE_ACCESSES`

  The 6502 accesses the bus in every cycle, even if it is busy with an internal operation. The result of such an idle access is discarded, but the access itself can have side effects, e.g., when it reads an I/O register that is cleared on read. If enabled, Peddle performs these accesses by calling `read()`. If disabled, they are skipped.

  Enable to improve accuracy, disable to gain speed.

- `PEDDLE_ENABLE_WATCHPOINTS`

  If enabled, the CPU checks each memory access for watchpoints and calls `didReachWatchpoint()` when one hits. The check is skipped while no watchpoint is set, but it still costs a test of a flag per access. If disabled, watchpoints have no effect.

  Enable to support watchpoints, disable to gain speed.

- `PEDDLE_EMULATE_JAM`

  The undocumented JAM opcodes (e.g., $02) freeze a real 6502. After two transitional cycles, the CPU reads address $FFFF in every cycle and ignores interrupts until it is reset. If enabled, Peddle emulates this behavior: `isHalted()` returns true, `execute()` runs a single cycle per call, and only `hardReset()` or `softReset()` bring the CPU back to life. If disabled, Peddle calls `didHaltCPU()` and continues with the next instruction, leaving it to the application to stop the emulation. `didHaltCPU()` is called in both cases.

  Enable to improve accuracy, disable to let the application handle JAM.

- `PEDDLE_VIRTUAL_API`

  The CPU calls functions of the application to access memory and to report events (see [Using the Delegation System](/guides/howto/HowToUseDelegates)). If enabled, these functions are virtual, and the application overrides them in a subclass. If disabled, they are ordinary member functions of `Peddle` that the application has to define itself, including the optional ones. This avoids the cost of virtual function calls. See [Compiling without Virtual Functions](/guides/concepts/Configurations).

  Enable to adhere to the standard OOP paradigm, disable to gain speed.

- `PEDDLE_SIMPLE_MEMORY_API`

  Internally, the CPU uses separate functions for ordinary, zero-page and stack accesses and for idle reads. If enabled, Peddle synthesizes them from `read()` and `write()`. They handle the processor port, the address mask of the 6507 and watchpoints. If disabled, the application implements these functions itself, e.g., to give zero-page and stack accesses a fast path. See [Compiling without Virtual Functions](/guides/concepts/Configurations).

  Enable to simplify usage, disable to gain speed.

- `PEDDLE_NOTIFY_PC`

  If enabled, the CPU calls `didChangePC()` whenever the program counter is loaded with a new value: by `JMP`, `JSR`, `RTS`, `RTI`, a taken branch, an interrupt, `BRK`, the reset sequence and `jump()`. The function is not called when the program counter is incremented. A typical use is a profiler or a tool that records the control flow.

  Enable to track the control flow, disable to gain speed.
