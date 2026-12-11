# Snapshots

Peddle saves and restores its state without an external serialization framework. The functions are members of [peddle::Peddle](/api/peddle-Peddle). The archives that store the data are declared in `PeddleSerialization.h`. For a walk-through, see [Saving and Restoring Snapshots](/guides/howto/HowToSaveSnapshots).

## Functions

| Function | Purpose |
|:---------|:--------|
| `template <class A> void serialize(A &ar)` | Passes the state to an archive. |
| `void copyState(const Peddle &other)` | Copies the CPU model and the state of another instance. |
| `u64 checksum() const` | Computes a 64-bit checksum of the state. |
| `void clearState()` | Restores the power-up state. |

- `serialize(ar)`

  Passes all state items to the archive `ar`: the clock, the next microinstruction, all registers including the internal ones, the processor port, the interrupt lines, the RDY line and the interrupt detectors. The same function writes, reads and inspects snapshots. The archive decides what happens to the values (see [Archives](#archives)). A snapshot can be taken in any cycle, also in the middle of an instruction.

  The CPU model is not part of the snapshot, because it belongs to the configuration. Neither is the debugger state (breakpoints, watchpoints, the instruction log). Restore the model with `setModel()` before reading a snapshot. The snapshot carries no version number. If you store snapshots in files, add a version number of your own and reject snapshots of other versions, since the format changes when the internal state of the CPU changes.

  Archives may throw exceptions. `ByteReader` throws a `SnapshotError` if the data ends prematurely.

- `copyState(other)`

  Copies the CPU model and the items passed by `serialize()` from `other`. Both instances then behave identically, provided that they see the same memory. This is the basis for cloning a CPU, e.g. to implement a run-ahead feature. Internally, the function writes `other` to a `ByteWriter` and reads it back with a `ByteReader`.

- `checksum()`

  Computes a 64-bit FNV-1a checksum of the items passed by `serialize()` with a `Checksummer`. Two instances with the same checksum are in the same state. The checksum is meant for comparing instances at runtime. Don't store it, because it changes when the snapshot format changes.

- `clearState()`

  Gives all state items their initial values. This includes the clock, which is set to 0. The configuration and the debugger are kept. A subsequent `hardReset()` runs the reset sequence, so that a used CPU behaves exactly like a new one.

## Archives

An archive is any class that provides the operator

```c++
template <class T> A &operator<<(T &value);
```

for the types `bool`, `u8`, `u16`, `u32`, `u64`, `i8`, `i16`, `i32` and `i64`. `serialize()` converts all other types (e.g., enumerations) into these types itself. A writing archive stores the value, a reading archive overwrites it, and other archives only inspect it.

`PeddleSerialization.h` provides three archives:

| Archive | Purpose |
|:--------|:--------|
| [ByteWriter](/api/peddle-ByteWriter) | Appends the values to a byte buffer (big-endian). `data()` returns the buffer. |
| [ByteReader](/api/peddle-ByteReader) | Reads the values back from a byte buffer. Throws a [SnapshotError](/api/peddle-SnapshotError) if the buffer is too short. |
| [Checksummer](/api/peddle-Checksummer) | Computes a 64-bit FNV-1a checksum of the values. |

Applications that have their own serialization framework can pass their own archives instead, as long as they support the operator above. This is how VirtualC64 integrates the CPU state into its snapshots.
