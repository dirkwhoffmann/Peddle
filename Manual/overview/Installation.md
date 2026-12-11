# Installation

This page explains how to download and build Peddle and how to run the example program and the tests.

## Requirements

Peddle is written in C++20. It compiles with Clang, GCC and MSVC on macOS, Linux and Windows. The build is set up with CMake 3.16 or later. On macOS, the Xcode project `Peddle.xcodeproj` can be used instead.

## Obtaining

The recommended way to download Peddle is to clone the project from GitHub:

```bash
git clone https://github.com/dirkwhoffmann/Peddle.git
cd Peddle
```

Older versions are available on [Peddle's release page](https://github.com/dirkwhoffmann/Peddle/releases).

The repository is organized as follows:

| Folder | Content |
|:-------|:--------|
| `Peddle/` | The CPU core. This is the only folder you need to use Peddle in your own project. |
| `main.cpp` | A small example program. |
| `Tests/` | The tests and the test tools. |
| `Manual/` | The sources of this manual. |

## Building

Create a build directory, let CMake set up the build chain, and compile:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j8
```

This builds the CPU core as a static library (`peddle`), the example program and the test tools.

## Running the Example

The example program `main` loads a small program that computes the first ten Fibonacci numbers, disassembles it, and runs it instruction by instruction:

```bash
./build/main
```

The output starts with the disassembled program, followed by the instruction trace:

```
Test program:

0600: A2 01      LDX #01
0602: 8E 00 02   STX 0200
...

Instruction trace:

 PC  SR AC XR YR SP  NV-BDIZC
0602 34 00 01 00 FD  00110100 STX 0200         0   0   0   0   0   0   0   0   0   0
0605 34 00 01 00 FD  00110100 STX 0201         1   0   0   0   0   0   0   0   0   0
...
```

Each line shows the registers after an instruction has been executed, the next instruction, and the memory cells $0200 to $0209 that receive the Fibonacci numbers.

The source code in `main.cpp` is a good starting point for your own experiments. [Integrating the CPU Core](/guides/howto/HowToUseTheCpu) explains it step by step.

## Running the Tests

The tests are run with CTest:

```bash
ctest --test-dir build
```

The complete suite takes about 25 seconds. The unit tests alone run in a fraction of a second:

```bash
ctest --test-dir build -L unit
```

[Tests](/overview/Tests) describes the test programs.

## Configuring

All compile-time options are defined in `Peddle/PeddleConfig.h`. Each option has a default value and is documented in the file. Since every option is guarded by `#ifndef`, it can also be set from the build system without editing the file, e.g. with CMake:

```cmake
target_compile_definitions(peddle PUBLIC PEDDLE_NOTIFY_PC=true)
```

All options are described in [Configuration Options](/api/ConfigOptions).
