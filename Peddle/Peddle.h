// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

#pragma once

#include "PeddleConfig.h"
#include "PeddleTypes.h"
#include "PeddleDisassembler.h"
#include "PeddleDebugger.h"
#include "SymbolTable.h"
#include "PeddleUtils.h"
#include <string>

namespace peddle {

namespace Version {

inline constexpr int major = 2;
inline constexpr int minor = 1;
inline constexpr int patch = 0;
inline constexpr int beta  = 1;

}

class Peddle {

    friend class Debugger;
    friend class Disassembler;
    friend class Breakpoints;
    friend class Watchpoints;
    friend class StrWriter;

    //
    // Static lookup tables
    //

protected:

    // Table storing the first microinstruction for each opcode
    static MicroInstruction actionFunc[256];

    // Table storing a textual representation for each opcode
    static const char *mnemonic[256];

    // Table storing the adressing mode for each opcode
    static AddrMode addressingMode[256];


    //
    // Configuration
    //

protected:

    /* Instance ID (to distinguish different CPU instances)
     * Peddle assigns a unique number in the constructor and doesn't use the
     * value otherwise. Applications can read it or assign their own.
     */
    isize id;

    // Emulated CPU model
    CPUModel cpuModel = CPUModel::MOS_6510;


    //
    // Subcomponents
    //

public:

    Debugger debugger = Debugger(*this);
    Disassembler disassembler = Disassembler(*this);
    SymbolTable symbolTable = SymbolTable();


    //
    // Internal state
    //

public:

    /* Elapsed clock cycles since power up.
     * The clock is advanced by executeCycle(). Use getClock() and setClock()
     * to access it. Direct access is deprecated.
     */
    i64 clock;

    i64 getClock() const { return clock; }
    void setClock(i64 val) { clock = val; }

protected:

    /* State flags
     * The flags mirror the debugger state (breakpoints, watchpoints,
     * instruction logging) and are maintained by the debugger. They are
     * neither cleared by reset() nor part of the snapshot.
     */
    isize flags = 0;

    // The next microinstruction to be executed
    MicroInstruction next;

    // Pending read operation (used in PEDDLE_ASYNC_READS mode)
    Async::ReadTarget pendingRead {};

    
    //
    // Registers
    //

public:

    /* The register set.
     * Use the getters and setters (getPC(), setA(), getRegisters(), ...) to
     * access the registers. Direct access is deprecated.
     */
    Registers reg;


    //
    // Ports
    //

protected:

    /* Ready line (RDY)
     * 
     * The variable is usually 0, indicating the RDY line is high. If the
     * variable differs from 0, the RDY line is considered low. In this case,
     * the CPU freezes on the next read (writes are unaffected). The variable
     * is a bit mask since multiple sources can drive the RDY line low. The
     * line is considered low precisely if one or more bits are set.
     */
    u8 rdyLine;

    // Cycle of the most recent rising edge of the RDY line
    i64 rdyLineUp;

    // Cycle of the most recent falling edge of the RDY line
    i64 rdyLineDown;

    /* Interrupt lines (NMI and IRQ)
     *
     * Usually, both variables equal 0, indicating the two interrupt lines are
     * high. When an external component requests an interrupt, the NMI or the
     * IRQ line is pulled low. In that case, the corresponding variable is set
     * to a positive value, indicating the interrupt source. The variables are
     * used as bit masks since both interrupt lines are driven by multiple
     * sources. The corresponding line is considered low precisely if one or
     * more bits are set.
     */
    u8 nmiLine;
    u8 irqLine;

    /* Edge detector (NMI line)
     * https://wiki.nesdev.com/w/index.php/CPU_interrupts
     * "The NMI input is connected to an edge detector. This edge detector polls
     *  the status of the NMI line during φ2 of each CPU cycle (i.e., during the
     *  second half of each cycle) and raises an internal signal if the input
     *  goes from being high during one cycle to being low during the next. The
     *  internal signal goes high during φ1 of the cycle that follows the one
     *  where the edge is detected, and stays high until the NMI has been
     *  handled."
     */
    TimeDelayed <u8,1> edgeDetector = TimeDelayed <u8,1> (&clock);

    /* Level detector of IRQ line.
     * https://wiki.nesdev.com/w/index.php/CPU_interrupts
     * "The IRQ input is connected to a level detector. If a low level is
     *  detected on the IRQ input during φ2 of a cycle, an internal signal is
     *  raised during φ1 the following cycle, remaining high for that cycle only
     *  (or put another way, remaining high as long as the IRQ input is low
     *  during the preceding cycle's φ2).
     */
    TimeDelayed <u8,1> levelDetector = TimeDelayed <u8,1> (&clock);

    /* Result of the edge detector polling operation.
     * https://wiki.nesdev.com/w/index.php/CPU_interrupts
     * "The output from the edge detector and level detector are polled at
     *  certain points to detect pending interrupts. For most instructions, this
     *  polling happens during the final cycle of the instruction, before the
     *  opcode fetch for the next instruction. If the polling operation detects
     *  that an interrupt has been asserted, the next "instruction" executed
     *  is the interrupt sequence. Many references will claim that interrupts
     *  are polled during the last cycle of an instruction, but this is true
     *  only when talking about the output from the edge and level detectors."
     */
    bool doNmi;

    /* Result of the level detector polling operation.
     * https://wiki.nesdev.com/w/index.php/CPU_interrupts
     * "If both an NMI and an IRQ are pending at the end of an instruction, the
     *  NMI will be handled and the pending status of the IRQ forgotten (though
     *  it's likely to be detected again during later polling)."
     */
    bool doIrq;


    //
    // Constructing
    //

public:

    Peddle();
    virtual ~Peddle() = default;

    // Returns or sets the instance ID
    isize getId() const { return id; }
    void setId(isize val) { id = val; }

    // Returns the version number, e.g., "2.1b1"
    static std::string version();

    // Returns the version number together with build information
    static std::string build();


    //
    // Serializing
    //

public:

    /* Serializes the internal state.
     * The function applies the worker to all state variables with operator
     * <<. The clock is not included, because applications usually treat it
     * separately (e.g., VirtualC64 keeps it on a soft reset). The state flags
     * are not included either. They are derived from the debugger state
     * (breakpoints, watchpoints, instruction logging), which is not part of
     * the snapshot, so they stay valid when a snapshot is restored.
     */
    template <class W> void serialize(W &worker)
    {
        worker

        << next
        << pendingRead

        << reg.pc
        << reg.pc0
        << reg.ir
        << reg.sp
        << reg.a
        << reg.x
        << reg.y
        << reg.adl
        << reg.adh
        << reg.idl
        << reg.d
        << reg.ovl
        << reg.sr.n
        << reg.sr.v
        << reg.sr.b
        << reg.sr.d
        << reg.sr.i
        << reg.sr.z
        << reg.sr.c
        << reg.pport.data
        << reg.pport.direction

        << rdyLine
        << rdyLineUp
        << rdyLineDown
        << nmiLine
        << irqLine
        << edgeDetector
        << levelDetector
        << doNmi
        << doIrq;
    }


    //
    // Initializing (PeddleInit_cpp)
    //

private:

    // Registers the instruction set
    void registerInstructions();
    void registerLegalInstructions();
    void registerIllegalInstructions();

    // Registers a single instruction
    void registerCallback(u8 opcode,
                          const char *mnemonic,
                          AddrMode mode,
                          MicroInstruction mInstr);


    //
    // Configuring the CPU
    //

public:

    // Selects the emulated CPU model
    void setModel(CPUModel cpuModel);

    // Returns the emulated CPU model
    CPUModel getModel() const { return cpuModel; }


    //
    // Querying CPU properties and the CPU state
    //

public:

    // Informs whether the selected CPU model has a processor port
    bool hasProcessorPort() const;

    // Returns the address bus mask for this CPU model
    u16 getAddrMask() const;

protected:

    template <CPUModel C> bool hasProcessorPort() const;
    template <CPUModel C> u16 addrMask() const;

public:

    // Returns true if the next cycle marks the beginning of an instruction
    bool inFetchPhase() const { return next == fetch; }

    /* Continues execution at the specified address.
     * The current instruction (or interrupt or reset sequence) is aborted,
     * and the CPU fetches the next opcode from the specified address.
     */
    void jump(u16 addr);


    //
    // Examining instructions
    //

public:
    
    // Returns the length of an instruction in bytes
    isize instrLength(u16 addr) const;
    isize getLengthOfInstruction(u8 opcode) const;
    isize getLengthOfCurrentInstruction() const;

    // Returns the address of the instruction following the current one
    u16 getAddressOfNextInstruction() const;


    //
    // Running the CPU (PeddleExec_cpp)
    //

public:

    /* Performs a hard reset (power up). The registers are cleared and the
     * reset sequence is started. It takes 7 cycles, reads the reset vector
     * and leaves the stack pointer at $FD.
     */
    void reset();

    /* Executes a single clock cycle.
     * The function advances the clock and runs one microinstruction. The
     * clock is advanced first, so the microinstruction sees the number of the
     * current cycle.
     */
    void executeCycle();
    template <CPUModel C> void executeCycle();

    /* Runs the next microinstruction without advancing the clock.
     * This is the low-level variant of executeCycle() for applications that
     * advance the clock themselves, e.g., to update other components with the
     * new cycle number before the CPU runs. The clock has to be advanced
     * before the call.
     */
    void executeMicroInstruction();
    template <CPUModel C> void executeMicroInstruction();

    /* Executes a single instruction.
     * The function runs the CPU up to the next fetch phase. If called in the
     * middle of an instruction (or an interrupt or reset sequence), it
     * completes the instruction or sequence.
     *
     * @return The number of cycles that have elapsed
     */
    i64 execute();
    template <CPUModel C> i64 execute();

    /* Executes instructions for a given number of cycles.
     * Since the CPU only stops at instruction boundaries, the number of
     * cycles that actually elapse may exceed the budget by the duration of
     * the last instruction.
     *
     * @return The number of cycles that have elapsed
     */
    i64 execute(i64 cycles);

    /* Executes instructions until the clock reaches a specific value.
     * Like execute(i64), the function may overshoot by the duration of the
     * last instruction.
     *
     * @return The number of cycles that have elapsed
     */
    i64 executeUntil(i64 cycle);

    // Executes the CPU until the fetch phase is reached
    void finishInstruction();

protected:

    template <CPUModel C> void reset();
    template <CPUModel C> void finishInstruction();

    // Called after the last microcycle has been completed
    template <CPUModel C> void done();


    //
    // Handling interrupts and the Ready line
    //

public:

    // Pulls down a line
    void pullDownNmiLine(u8 mask);
    void pullDownIrqLine(u8 mask);
    void pullDownRdyLine(u8 mask);

    // Releases a line
    void releaseNmiLine(u8 mask);
    void releaseIrqLine(u8 mask);
    void releaseRdyLine(u8 mask);

    // Checks the status of a line
    u8 getNmiLine() const { return nmiLine; }
    u8 getIrqLine() const { return irqLine; }
    u8 getRdyLine() const { return rdyLine; }


    //
    // Accessing registers and flags
    //

public:

    /* Returns the frozen program counter.
     * Variable pc0 matches the value of the program counter when the CPU
     * starts to execute an instruction. In contrast to the real program
     * counter, the value isn't changed until the CPU starts to process the
     * next instruction. In other words: This value always contains the start
     * address of the currently executed command, even if some microcycles of
     * the command have already been computed.
     */
    u16 getPC0() const { return reg.pc0; }
    void setPC0(u16 val) { reg.pc0 = val; }

    /* Returns or sets the program counter.
     * setPC() only changes the register. To continue execution at another
     * address, use jump().
     */
    u16 getPC() const { return reg.pc; }
    void setPC(u16 val) { reg.pc = val; }

    u8 getSP() const { return reg.sp; }
    void setSP(u8 val) { reg.sp = val; }

    u8 getA() const { return reg.a; }
    void setA(u8 val) { reg.a = val; }

    u8 getX() const { return reg.x; }
    void setX(u8 val) { reg.x = val; }

    u8 getY() const { return reg.y; }
    void setY(u8 val) { reg.y = val; }

    // Grants read access to the complete register set
    const Registers &getRegisters() const { return reg; }

    bool getN() const { return reg.sr.n; }
    void setN(bool value) { reg.sr.n = value; }

    bool getV() const { return reg.sr.v; }
    void setV(bool value) { reg.sr.v = value; }

    bool getB() const { return reg.sr.b; }
    void setB(bool value) { reg.sr.b = value; }

    bool getD() const { return reg.sr.d; }
    void setD(bool value) { reg.sr.d = value; }

    bool getI() const { return reg.sr.i; }
    void setI(bool value) { reg.sr.i = value; }

    bool getZ() const { return reg.sr.z; }
    void setZ(bool value) { reg.sr.z = value; }

    bool getC() const { return reg.sr.c; }
    void setC(bool value) { reg.sr.c = value; }

    u8 getP() const;
    void setP(u8 p);

private:
    
    u8 getPWithClearedB() const;
    void setPWithoutB(u8 p);


    //
    // Interfacing with the memory (high-level interface)
    //

private:

    template <CPUModel C> u8 read(u16 addr);
    template <CPUModel C> u8 readZeroPage(u8 addr);
    template <CPUModel C> u8 readStack(u8 sp);

    template <CPUModel C> void readIdle(u16 addr);
    template <CPUModel C> void readZeroPageIdle(u8 addr);
    template <CPUModel C> void readStackIdle(u8 sp);

    template <CPUModel C> void write(u16 addr, u8 value);
    template <CPUModel C> void writeZeroPage(u8 addr, u8 value);
    template <CPUModel C> void writeStack(u8 sp, u8 value);

    template <CPUModel C> u16 readDasm(u16 addr) const;

    
    //
    // Interfacing with the application (PeddleInterface.h)
    //

#include "PeddleInterface.h"

public:

    // Feeds the result of an asynchronous read operation into the CPU
    void concludeRead(u8 value);


    //
    // Operating the Arithmetical Logical Unit (ALU)
    //

private:

    void adc(u8 op);
    void adcBinary(u8 op);
    void adcBcd(u8 op);
    void sbc(u8 op);
    void sbcBinary(u8 op);
    void sbcBcd(u8 op);
    void cmp(u8 op1, u8 op2);
};

}
