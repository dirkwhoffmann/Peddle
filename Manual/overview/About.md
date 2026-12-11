# About

Peddle is an emulator of the MOS Technology 6502 and its variants: the 6507 (Atari 2600), the 6510 (Commodore 64) and the 8502 (Commodore 128). It is compatible with macOS, Linux and Windows. The source code is written in C++ and published under the MIT license. Peddle is the CPU core of [VirtualC64](https://dirkwhoffmann.github.io/VirtualC64), a Commodore 64 emulator, where it drives the C64 and the 1541 floppy drives.

## Design Goals

Peddle was developed with three primary goals:

- **Accuracy**

  Peddle emulates the CPU cycle-exact. Every instruction is broken down into microinstructions, one per clock cycle, and each of them performs the memory access the real CPU performs in that cycle, including the dummy reads and writes. Interrupts are detected and polled at the same points as on the real chip, including the corner cases such as an NMI that takes over an IRQ or BRK sequence. All undocumented opcodes are emulated. Peddle is compared cycle by cycle with [perfect6502](https://github.com/mist64/perfect6502), a transistor-level simulation of the NMOS 6502.

- **Efficiency**

  A C64 emulator runs the CPU one cycle at a time, interleaved with the video chip, the sound chip and the CIAs. Peddle is designed for this use case. A cycle is a single call of a switch-based dispatcher, and all functions that depend on the CPU model are templates that can be called directly for a fixed model. The interface to the application can be compiled without virtual functions.

- **Portability**

  Peddle compiles with all major C++20 compilers, including Clang, GCC and MSVC. It also supports WebAssembly, making it suitable for web-based applications.

## History

Peddle started as the CPU of VirtualC64, written to emulate the C64 at the level of single clock cycles. In November 2022, the CPU was moved into a repository of its own, so that other projects can use it. Since then, it has been made independent of VirtualC64: the application connects the CPU to its memory by implementing three functions, the processor port and the clock phases are part of the API, and snapshots no longer require an external serialization framework.
