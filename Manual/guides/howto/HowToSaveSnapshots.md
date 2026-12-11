# Saving and Restoring Snapshots

A snapshot is a copy of the CPU state that can be restored later. Emulators use snapshots to save and restore the state of the emulated machine, to rewind time, or to clone a CPU for a run-ahead feature. This guide shows how to create and restore snapshots. The functions are listed in [Snapshots](/api/Snapshots).

## Saving the State

`serialize()` passes the complete state of the CPU to an archive. The archive `ByteWriter` stores the values in a byte buffer:

```c++
ByteWriter writer;
cpu.serialize(writer);

const std::vector<u8> &data = writer.data();
```

A snapshot can be taken at any time, even in the middle of an instruction. Its size is less than 100 bytes.

The snapshot contains the state of the CPU, but not its configuration: the CPU model is not included, nor is the debugger state (breakpoints, watchpoints and the instruction log). The memory isn't included either, since it belongs to your application.

## Restoring the State

To restore the state, pass a `ByteReader` to the same function:

```c++
ByteReader reader(data);
cpu.serialize(reader);
```

Restore the CPU model with `setModel()` before, if it may differ. If the buffer is too short, `ByteReader` throws a `SnapshotError`.

## Versioning

The snapshot doesn't contain a version number. Its format changes whenever the internal state of the CPU changes, e.g. in a new version of Peddle. If you store snapshots in files, write a version number of your own in front of the CPU state and reject snapshots with a different number. The archives accept your own values, too:

```c++
static constexpr u32 SNAPSHOT_VERSION = 1;

std::vector<u8> save(CPU &cpu)
{
    ByteWriter writer;
    u32 version = SNAPSHOT_VERSION;
    writer << version;
    cpu.serialize(writer);
    return writer.data();
}

void load(CPU &cpu, const std::vector<u8> &data)
{
    ByteReader reader(data);
    u32 version;
    reader << version;
    if (version != SNAPSHOT_VERSION) throw SnapshotError("Unsupported snapshot version");
    cpu.serialize(reader);
}
```

## Cloning a CPU

To copy the state of one CPU to another, use `copyState()`. It copies the CPU model and the state:

```c++
runAheadCpu.copyState(cpu);
```

Afterwards, both CPUs behave identically, provided that they see the same memory.

## Comparing States

`checksum()` computes a 64-bit checksum of the state. Two CPUs with the same checksum are in the same state. This is useful for testing, e.g. to check that a restored CPU behaves like the original one:

```c++
assert(clone.checksum() == cpu.checksum());
```

The checksum changes when the snapshot format changes. Use it for comparisons at runtime, but don't store it.

## Using Your Own Serialization Framework

If your application has a serialization framework of its own, you can pass its archives to `serialize()` directly. An archive only has to provide the operator `<<` for `bool` and the integer types (see [Archives](/api/Snapshots#archives)). This way, the CPU state becomes part of your snapshots without an intermediate buffer.
