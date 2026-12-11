# Compiling without Virtual Functions

By default, the functions that connect the CPU to your application are virtual, and you override them in a subclass of `Peddle`. This is the most convenient setup, but it costs a virtual function call for every memory access and every delegate. Peddle offers two options to remove this overhead. Both are compile-time options in `PeddleConfig.h` (see [Configuration Options](/api/ConfigOptions)).

## The Non-Virtual API

If `PEDDLE_VIRTUAL_API` is disabled, the interface functions are declared as ordinary member functions of `Peddle`. You don't derive a class. Instead, you define the functions yourself, in the namespace of Peddle. The compiler can then call them directly or inline them.

You have to define all interface functions, including the optional ones. The following example defines all of them, with the default behavior for the processor port and empty delegates:

```c++
namespace peddle {

// Memory access
u8 Peddle::read(u16 addr) { return ram[addr]; }
void Peddle::write(u16 addr, u8 val) { ram[addr] = val; }
u8 Peddle::readDasm(u16 addr) const { return ram[addr]; }

// Processor port (the default behavior)
u8 Peddle::readPort() const { return (reg.pport.data & reg.pport.direction) | (externalPortBits() & ~reg.pport.direction); }
u8 Peddle::readPortDir() const { return reg.pport.direction; }
void Peddle::writePort(u8 val) { reg.pport.data = val; }
void Peddle::writePortDir(u8 val) { reg.pport.direction = val; }
u8 Peddle::externalPortBits() const { return 0; }

// Delegates
void Peddle::phi1() { }
void Peddle::didResetCPU() { }
void Peddle::didHaltCPU() { }
void Peddle::willInterrupt(IntSource source) { }
void Peddle::didJumpToVector(u16 vector, u16 addr) { }
void Peddle::didReachBreakpoint(u16 addr) { }
void Peddle::didReachWatchpoint(u16 addr) { }
void Peddle::didReachSoftstop(u16 addr) { }
void Peddle::didLogInstruction(const RecordedInstruction &entry) { }
void Peddle::didChangePC(u16 addr) { }

}
```

Since the functions are members of `Peddle`, they have no access to your application objects. Use global objects, or use the instance ID to tell several CPUs apart. Each CPU gets a unique ID in its constructor. You can read it with `getId()` and assign your own with `setId()`:

```c++
u8 Peddle::read(u16 addr)
{
    return getId() == 0 ? c64.mem.peek(addr) : drive.mem.peek(addr);
}
```

## The Internal Memory API

Internally, the CPU uses specialized functions for the different kinds of memory accesses:

| Function | Access |
|:---------|:-------|
| `read<C>(addr)`, `write<C>(addr, val)` | Ordinary read and write |
| `readZeroPage<C>(addr)`, `writeZeroPage<C>(addr, val)` | Zero-page read and write |
| `readStack<C>(sp)`, `writeStack<C>(sp, val)` | Stack read and write |
| `readIdle<C>(addr)`, `readZeroPageIdle<C>(addr)`, `readStackIdle<C>(sp)` | Dummy reads whose result is discarded |

If `PEDDLE_SIMPLE_MEMORY_API` is enabled (the default), Peddle defines these functions itself. They check watchpoints, handle the processor port and the address mask of the 6507, and call `read()` and `write()`.

If the option is disabled, you define them yourself. This lets you give the different kinds of accesses a fast path. Zero-page and stack accesses, for example, never reach I/O registers in many computers, so they can access RAM directly. The functions are templates that take the CPU model as an argument. Define them in the namespace of Peddle and instantiate them for all models:

```c++
namespace peddle {

template <CPUModel C> u8 Peddle::read(u16 addr)
{
    if (hasProcessorPort<C>() && addr < 2) return addr ? readPort() : readPortDir();
    return mem.peek(addr & addrMask<C>());
}

template <CPUModel C> u8 Peddle::readZeroPage(u8 addr)
{
    if (hasProcessorPort<C>() && addr < 2) return addr ? readPort() : readPortDir();
    return mem.ram[addr];
}

template <CPUModel C> u8 Peddle::readStack(u8 sp) { return mem.ram[0x100 + sp]; }

// ... readIdle, readZeroPageIdle, readStackIdle, write, writeZeroPage, writeStack

#define PEDDLE_INSTANTIATE(C) \
template u8 Peddle::read<C>(u16); \
template u8 Peddle::readZeroPage<C>(u8); \
template u8 Peddle::readStack<C>(u8); \
template void Peddle::readIdle<C>(u16); \
template void Peddle::readZeroPageIdle<C>(u8); \
template void Peddle::readStackIdle<C>(u8); \
template void Peddle::write<C>(u16, u8); \
template void Peddle::writeZeroPage<C>(u8, u8); \
template void Peddle::writeStack<C>(u8, u8);

PEDDLE_INSTANTIATE(CPUModel::MOS_6502)
PEDDLE_INSTANTIATE(CPUModel::MOS_6507)
PEDDLE_INSTANTIATE(CPUModel::MOS_6510)
PEDDLE_INSTANTIATE(CPUModel::MOS_8502)

}
```

Your functions take over all duties of the default implementation. In particular, they have to handle the processor port (6510 and 8502) and the address mask (6507) if you use these models, and they have to check watchpoints if you need them. The default implementation in `PeddleMemory_cpp.h` shows how.

`read()`, `write()` and `readDasm()` still have to be implemented, because they are part of the interface. In this configuration, the CPU doesn't call `read()` and `write()` itself, but the disassembler and the debugger use `readDasm()`.

## Combining the Options

The two options are independent. Disabling both gives the fastest setup, as every memory access is a direct, inlinable call into your application.
