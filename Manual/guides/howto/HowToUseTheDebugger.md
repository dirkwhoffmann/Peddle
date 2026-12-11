# Using the Debugger

Each CPU has a debugger, which is available as `Peddle::debugger`. It manages breakpoints and watchpoints, implements single-stepping and records the most recently executed instructions.

The debugger never stops the CPU. When a breakpoint or a watchpoint hits, the CPU calls a delegate and continues. It is up to your application to react, typically by setting a flag in the delegate and leaving its emulation loop:

```c++
class CPU : public Peddle {

public:

    bool stop = false;

protected:

    void didReachBreakpoint(u16 addr) override { stop = true; }
    void didReachWatchpoint(u16 addr) override { stop = true; }
    void didReachSoftstop(u16 addr) override { stop = true; }
};

while (!cpu.stop) cpu.execute();
```

## Breakpoints

A breakpoint hits when the CPU is about to execute the instruction at the observed address. The CPU calls `didReachBreakpoint()` at the end of the previous instruction. Hence, when your emulation loop stops, the instruction at the breakpoint hasn't been executed yet, and `getPC0()` returns its address.

Breakpoints are managed by `debugger.breakpoints`:

```c++
cpu.debugger.breakpoints.setAt(0xE5CD);          // Set a breakpoint
cpu.debugger.breakpoints.setAt(0xE5D4, 9);       // Skip the first 9 hits
cpu.debugger.breakpoints.disableAt(0xE5CD);      // Keep it, but don't hit
cpu.debugger.breakpoints.removeAt(0xE5D4);       // Remove it
```

All functions exist in two variants: the variants ending in `At` identify a breakpoint by its address, the others by its index in the list. `elements()` returns the number of breakpoints, `guardNr(n)` returns a breakpoint by index. The second argument of `setAt()` is an ignore counter: the breakpoint skips the given number of hits before it triggers. `ignore(nr, count)` sets the counter of an existing breakpoint.

## Watchpoints

A watchpoint hits when the CPU accesses the observed address. Every bus access counts, including instruction fetches and, if `PEDDLE_EMULATE_IDLE_ACCESSES` is enabled, the dummy reads of the CPU. The CPU calls `didReachWatchpoint()` during the access, i.e., in the middle of the instruction. The instruction is completed before your emulation loop regains control.

Watchpoints are managed by `debugger.watchpoints`, which has the same functions as `debugger.breakpoints`:

```c++
cpu.debugger.watchpoints.setAt(0xD020);
```

Checking watchpoints costs time, even if none is set. If you don't need them, disable the option `PEDDLE_ENABLE_WATCHPOINTS` (see [Configuration Options](/api/ConfigOptions)).

## Single-Stepping

The debugger implements the usual stepping commands with soft stops. A soft stop is a temporary breakpoint that is removed when it is reached. When it hits, the CPU calls `didReachSoftstop()`.

- `stepInto()` stops before the next instruction, whatever it is. If the current instruction is a `JSR`, the CPU stops at the first instruction of the subroutine.
- `stepOver()` stops at the instruction that follows the current one in memory. If the current instruction is a `JSR`, the subroutine is executed as a whole.

```c++
cpu.debugger.stepOver();
while (!cpu.stop) cpu.execute();
```

If a soft stop and a breakpoint are reached at the same time, only `didReachSoftstop()` is called.

## Instruction Logging

The debugger can record the executed instructions in a log buffer. The buffer is a ring buffer that keeps the last 256 instructions (`LOG_BUFFER_CAPACITY`). Logging is turned on and off with `enableLogging()` and `disableLogging()`. While it is on, the CPU records each instruction when it has been executed, together with the register values at that time, and calls `didLogInstruction()`.

`dumpLogBuffer()` prints the most recent entries, oldest first:

```c++
cpu.debugger.enableLogging();
...
cpu.debugger.dumpLogBuffer(std::cout, 4);
```

```
               $0202  nv-BdIzc    STX start
               $0205  nv-BdIzc    JSR sub
          sub: $0300  nv-BdIzc    NOP
               $0301  nv-BdIzc    RTS
```

The entries can also be accessed individually. `loggedInstructions()` returns the number of available entries, `logEntryRel(n)` returns an entry counting from the newest one, and `logEntryAbs(n)` counting from the oldest one. `disassembleRecorded()` formats an entry with a format string (see [Using the Disassembler](/guides/howto/HowToUseTheDisassembler)). The register directives print the recorded values:

```c++
for (isize i = 0; i < cpu.debugger.loggedInstructions(); i++) {

    std::cout << cpu.debugger.disassembleRecorded("%p  A=%a X=%x Y=%y  %i", i) << "\n";
}
```

A hard reset clears the log buffer. The breakpoints and watchpoints are kept.

## Changing the Program Flow

`jump(addr)` aborts the current instruction and continues at the given address. Unlike `setPC()`, which only changes the register, it takes effect immediately: the next cycle fetches the opcode at the new address. Use it to implement a "go to" command in your debugger.
