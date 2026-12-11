# Interrupts

The 6502 has three interrupt sources: the IRQ line, the NMI line and the `BRK` instruction. This article explains when the CPU reacts to an interrupt and what happens in the corner cases. Peddle follows the description of the interrupt logic in the [NESdev Wiki](https://www.nesdev.org/wiki/CPU_interrupts) and is compared with [perfect6502](https://github.com/mist64/perfect6502), a transistor-level simulation of the chip.

## Detecting Interrupts

The CPU doesn't react to the interrupt lines directly. Each line is connected to a detector:

- The IRQ line is connected to a level detector. It checks the line in the second half of each cycle. If the line is low, it raises an internal signal in the following cycle.
- The NMI line is connected to an edge detector. It checks the line in the second half of each cycle and raises an internal signal if the line has changed from high to low. The signal stays up until the NMI has been handled.

Because of this, a change of an interrupt line has an effect one cycle later at the earliest.

## Polling

The CPU polls the output of the detectors at fixed points, usually in the last cycle of an instruction. If an interrupt is pending, the next "instruction" is the interrupt sequence. IRQs are only accepted if the I flag is clear. If both an NMI and an IRQ are pending, the NMI wins. The IRQ is forgotten, but it is detected again if the line is still low.

There are exceptions to the polling rule:

- **CLI, SEI and PLP** poll the interrupts before they change the I flag. Hence, an IRQ that is pending while `CLI` is executed is accepted only after the next instruction. And an IRQ can still be accepted right after `SEI`.
- **RTI** restores the I flag before the interrupts are polled. A pending IRQ is accepted right after `RTI` if the restored flag is clear.
- **Branches** poll the interrupts in their second cycle. A taken branch that doesn't cross a page boundary doesn't poll again, so an interrupt that occurs in its third cycle is accepted only after the next instruction. A branch that crosses a page boundary polls again in its last cycle.

## The Interrupt Sequence

An IRQ or NMI sequence takes 7 cycles:

| Cycle | Bus access |
|:-----:|:-----------|
| 1 | Dummy read of the opcode at PC |
| 2 | Dummy read at PC |
| 3 | Push the high byte of PC |
| 4 | Push the low byte of PC |
| 5 | Push the status register (with the B flag cleared) |
| 6 | Read the low byte of the vector, set the I flag |
| 7 | Read the high byte of the vector |

`BRK` uses the same sequence. It increments the program counter in cycle 2, so the return address skips the byte that follows the opcode, and it pushes the status register with the B flag set. IRQ and `BRK` use the vector at $FFFE/$FFFF, NMI the vector at $FFFA/$FFFB.

The CPU calls `willInterrupt()` when a sequence starts and `didJumpToVector()` when it has read the vector (see [Using the Delegation System](/guides/howto/HowToUseDelegates)).

## Interrupt Hijacking

The CPU decides which vector to use in the fifth cycle, when the status register is pushed. If an NMI is detected by then, the CPU reads the NMI vector, even if the sequence was started for an IRQ or a `BRK` instruction. The NMI has taken over the sequence. The return address and the status register on the stack are the ones of the original sequence. For a hijacked `BRK`, the B flag on the stack is set, which allows the NMI handler to detect the situation.

In this case, `willInterrupt()` reports `IntSource::IRQ` or `IntSource::BRK`, and `didJumpToVector()` reports the NMI vector $FFFA.

## Lost NMIs

An NMI that is detected while the vector of an IRQ or `BRK` sequence is read comes too late for hijacking. The sequence clears the NMI signal when it reads the vector. If the NMI line is still low at this point, the CPU raises the signal again, and the NMI is accepted after the first instruction of the interrupt handler. If the line has already gone high, the NMI is lost.

The same happens in the reset sequence. An NMI edge that is detected before the reset vector has been read is cleared.

After a `BRK` sequence, the CPU only polls the IRQ line. A pending NMI is accepted after the first instruction of the `BRK` handler.

## An NMI Line Held Low

As NMI is edge-triggered, an NMI line that is held low triggers a single NMI. It doesn't trigger again when the handler returns, and later IRQ sequences don't trigger it either. The line has to go high and low again to trigger the next NMI.

## Interrupts and RDY

While RDY stalls the CPU, the interrupt lines are still sampled. An interrupt that is requested during the stall is handled when the CPU continues. If RDY stalls the last cycle of an instruction, the real CPU polls the interrupts in each stalled cycle, while Peddle polls them once. In a C64, this makes no difference, since the interrupt sources keep their lines low until the interrupt is acknowledged.
