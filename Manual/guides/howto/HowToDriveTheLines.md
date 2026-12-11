# Driving the Interrupt and RDY Lines

The 6502 has two interrupt inputs, IRQ and NMI, and the RDY input, which stalls the CPU. All three are active low. In Peddle, each line is driven with two functions:

| Line | Pull down | Release | Query |
|:-----|:----------|:--------|:------|
| IRQ | `pullDownIrqLine(mask)` | `releaseIrqLine(mask)` | `getIrqLine()` |
| NMI | `pullDownNmiLine(mask)` | `releaseNmiLine(mask)` | `getNmiLine()` |
| RDY | `pullDownRdyLine(mask)` | `releaseRdyLine(mask)` | `getRdyLine()` |

The 6507 has no interrupt inputs. On this model, the interrupt lines have no effect.

## Multiple Sources

In a real computer, several chips are connected to the same line. Each of them can pull the line down, and the line stays low as long as at least one of them does. Peddle models this with a bit mask. Assign a bit to each source and pass it to the functions:

```c++
enum Source : u8 { CIA = 0x01, VIC = 0x02, EXPANSION = 0x04 };

cpu.pullDownIrqLine(CIA);      // Line goes low
cpu.pullDownIrqLine(VIC);      // Line stays low
cpu.releaseIrqLine(CIA);       // Line stays low, VIC still pulls it down
cpu.releaseIrqLine(VIC);       // Line goes high
```

The query functions return the bits of all sources that currently pull the line down. A value of 0 means that the line is high.

## IRQ

IRQ is level-triggered. The CPU checks the line near the end of each instruction. If it is low and the I flag is clear, the CPU executes the interrupt sequence instead of the next instruction. The sequence takes 7 cycles, pushes the program counter and the status register, sets the I flag and loads the program counter from $FFFE/$FFFF.

The source has to keep the line low until the CPU has noticed the interrupt. Usually, the interrupt handler acknowledges the interrupt by accessing a register of the source, which then releases the line. If the line is still low when the handler returns with `RTI`, the interrupt is triggered again.

## NMI

NMI is edge-triggered. The CPU reacts to the transition from high to low, not to the low level. Hence, an NMI is triggered once when the line goes low, and the line must go high again before the next NMI can be triggered. The I flag doesn't mask NMIs. The interrupt sequence reads the vector at $FFFA/$FFFB.

A pulse of a single cycle is sufficient to trigger an NMI. The CPU remembers the edge until it executes the interrupt sequence.

## RDY

While RDY is low, the CPU stops in the next read cycle and stays there until the line goes high. Write cycles are not affected, so the CPU stops at the latest after three cycles (the maximum number of consecutive writes, which occurs in interrupt sequences). This is how the video chip of the C64 takes over the bus for its bad lines.

While the CPU is stalled, Peddle doesn't call `read()`. The real CPU repeats the read access in every stalled cycle. In most systems, these repeated reads have no effect, because another chip controls the bus.

## Timing

The CPU samples the interrupt lines in the second half of each cycle and acts on them in the following cycle. Peddle emulates this delay. When exactly a change of a line takes effect depends on where it is made:

- **Between two cycles.** If you change a line after one call of `executeCycle()` and before the next one, the next cycle is the first one in which the line has the new state. This is the simplest model, and it matches the pins of the real chip.

- **In the first clock phase.** If you change a line in `phi1()` (or before calling `phi2()`), the change happens during the current cycle. Interrupt line changes made here are seen one cycle later than changes made before `executeCycle()`, because the CPU samples the lines in the second clock phase of the cycle. This is the right model for a chip that changes the line in sync with the system clock, e.g. the CIAs of a C64.

RDY changes take effect immediately: a read in the current cycle is stalled if RDY is low. Some effects depend on the cycle in which the CPU sees the RDY change, e.g. the dummy read of an indexed access that crosses a page boundary and the unstable instructions `SHA`, `SHX`, `SHY` and `TAS`. They are emulated correctly if RDY is changed in `phi1()` or before `phi2()`, which is how the video chip of the C64 drives the line. If RDY is changed between two calls of `executeCycle()`, the CPU stalls correctly, but these effects don't occur.

[Interrupts](/guides/concepts/Interrupts) describes when the CPU checks for interrupts and what happens if several interrupts occur at the same time.
