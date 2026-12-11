# Using the Disassembler

Peddle has a built-in disassembler. It translates instructions into text, using a format string that determines which information is shown, and a style that determines how numbers are printed.

## Disassembling an Instruction

`disassemble()` disassembles the instruction at a given address:

```c++
int len;
std::string s = cpu.disassemble("%p: %8b %i", 0x0200, &len);
```

The result is `0200: A2 01    LDX #01`. The optional third argument receives the length of the instruction in bytes, which is the offset of the next instruction. The instruction bytes are fetched with `readDasm()`, so disassembling has no side effects.

The format string contains directives that start with `%`. All other characters are copied to the output:

| Directive | Output |
|:----------|:-------|
| `%p` | Instruction address |
| `%b` | Instruction bytes |
| `%i` | Instruction |
| `%f` | Status register flags |
| `%a` | Accumulator |
| `%x` | X register |
| `%y` | Y register |
| `%s` | Stack pointer |
| `%l` | Label of the instruction address |

A number between `%` and the letter pads the output with spaces to the given width. In the example above, `%8b` reserves eight characters for the bytes, so the instructions line up, no matter how long they are.

The register directives print the current values of the registers. `%f` prints the flags as `NV-BDIZC`, with uppercase letters for set flags and lowercase letters for cleared ones:

```c++
cpu.disassemble("%p  %f  A=%a X=%x Y=%y SP=%s", cpu.getPC0());
// 0200  nv-BdIzc  A=00 X=00 Y=00 SP=FD
```

An invalid format string throws a `std::runtime_error`.

## Choosing a Style

The style determines how numbers are printed. It contains two number formats, one for the numbers inside an instruction (`instr`) and one for addresses, instruction bytes and registers (`data`), and the column at which the operand starts (`tab`). A number format has these fields:

| Field | Meaning |
|:------|:--------|
| `prefix` | Prefix of hexadecimal numbers, e.g. `"$"` or `""` |
| `radix` | 16 (hexadecimal) or 10 (decimal) |
| `upperCase` | Prints the hexadecimal digits A to F in uppercase |
| `fill` | Fills numbers to their full width with this character: `'0'`, `' '`, or 0 for no filling |
| `plainZero` | Prints 0 without prefix |

The default style prints hexadecimal numbers without prefix. `DasmStyle::hex()` returns a style with the prefix `$`. `setDasmStyle()` changes the style of all subsequent calls:

```c++
cpu.setDasmStyle(DasmStyle::hex());
cpu.disassemble("%p: %8b %i", 0x0200);
// $0200: $A2 $01  LDX #$01
```

A style can also be passed to a single call. This is useful for output that must not depend on the user's settings:

```c++
DasmStyle style;
style.instr = { .prefix = "", .radix = 10, .upperCase = true, .fill = 0 };
cpu.disassemble("%p: %i", 0x0202, style);
// 0202: STX 512
```

A style with a missing prefix (`nullptr`) or an unsupported radix throws a `std::runtime_error`.

## Labels

The disassembler replaces addresses with labels if a symbol table is loaded. The symbol table is `Peddle::symbolTable`. It reads the debug information files written by the [cc65](https://cc65.github.io) linker (`ld65 --dbgfile`):

```c++
if (!cpu.symbolTable.loadCS65File("program.dbg")) { /* File not found */ }
```

With a symbol table, the operands of instructions are printed as labels, and the directive `%l` prints the label of the instruction address. In the following listing, the label `start` is defined at $0200 and `sub` at $0300:

```
->         start: $0200  $A2 $01     LDX #$01
                  $0202  $8E $00 $02 STX start
                  $0205  $20 $00 $03 JSR sub
```

## Disassembling Larger Sections

The debugger provides functions that disassemble several instructions at once:

- `debugger.disassembleRange(os, addr, count)` prints `count` instructions, starting at `addr`. The instruction at the program counter is marked with `->`, and addresses with a breakpoint are marked with `B` (enabled) or `b` (disabled). The listing above was created with this function.
- `debugger.disassembleRange(os, { first, last })` prints all instructions in an address range.
- `debugger.disassembleRecorded(fmt, nr)` disassembles an instruction from the instruction log. The register directives print the values that were recorded with the instruction. See [Using the Debugger](/guides/howto/HowToUseTheDebugger).

## Instruction Metadata

To analyze code without formatting it, use the metadata functions:

- `getInstrInfo(opcode)` returns the mnemonic, the [addressing mode](/api/enum-AddrMode) and the length of an opcode.
- `instrLength(addr)` returns the length of the instruction at an address.
- `getAddressOfNextInstruction()` returns the address of the instruction that follows the current one.
