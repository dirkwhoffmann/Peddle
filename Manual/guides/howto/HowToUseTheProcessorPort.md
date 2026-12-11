# Using the Processor Port

The 6510 and the 8502 have an 8-bit I/O port that is mapped to the addresses 0 and 1. Address 0 is the data direction register: a set bit configures the corresponding port pin as an output, a cleared bit as an input. Address 1 is the port register. In a C64, the port selects the memory configuration and controls the datasette.

`hasProcessorPort()` tells whether the selected model has a port. On the 6502 and the 6507, the addresses 0 and 1 are ordinary memory addresses.

## How the Port Is Accessed

Accesses to the addresses 0 and 1 don't reach `read()` and `write()`. The CPU calls these functions instead:

| Access | Function | Default behavior |
|:-------|:---------|:-----------------|
| Read address 0 | `readPortDir()` | Returns the direction register. |
| Read address 1 | `readPort()` | Returns the output bits combined with `externalPortBits()`. |
| Write address 0 | `writePortDir(val)` | Writes the direction register. |
| Write address 1 | `writePort(val)` | Writes the port register. |

`externalPortBits()` returns the levels of the pins that are configured as inputs. The default implementation returns 0. Thus, without further work, the port behaves like a port with nothing connected to its inputs.

The port registers are part of the CPU state. They are saved in snapshots and can be read with `getRegisters().pport`. A reset sets the direction register to 0, so that all pins are inputs.

## Connecting Inputs

To connect a device to an input pin, override `externalPortBits()`. In a C64, bit 4 is connected to the sense line of the datasette, which is low while a button is pressed:

```c++
u8 externalPortBits() const override {

    return datasette.playKeyPressed() ? 0x00 : 0x10;
}
```

`readPort()` then returns the output bits for all pins that are configured as outputs, and the external bits for all others.

## Reacting to Port Changes

To react when the program changes the port, override `writePort()` and `writePortDir()`. Call the base class to keep the register up to date:

```c++
void writePort(u8 val) override {

    Peddle::writePort(val);
    memory.updateBankMap(readPort());
}

void writePortDir(u8 val) override {

    Peddle::writePortDir(val);
    memory.updateBankMap(readPort());
}
```

Override `readPort()` and `readPortDir()` if a read has to return something else than the register contents. In a C64, for example, the bits that are switched from output to input keep their last value for a while, because the pins are not driven.
