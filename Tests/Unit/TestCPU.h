// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

/* A test system with 64 KB of RAM
 *
 * The CPU records every bus access and every delegate call, so that the tests
 * can check what the CPU did and when it did it.
 */

#pragma once

#include "Peddle.h"
#include <functional>
#include <initializer_list>
#include <utility>
#include <vector>

namespace test {

using namespace peddle;

// A bus access
struct Access {

    u16 addr;
    u8 value;
    bool write;
    i64 cycle;

    bool operator==(const Access &other) const = default;
};

class TestCPU : public Peddle {

public:

    // Default vectors
    static constexpr u16 resetAddr = 0x0200;
    static constexpr u16 nmiAddr = 0x0400;
    static constexpr u16 irqAddr = 0x0500;

    u8 ram[65536] = { };

    // Bus accesses
    std::vector<Access> bus;

    // Value of the processor port pins that are configured as inputs
    u8 externalBits = 0;

    // Delegate calls
    std::vector<i64> phi1Calls;
    std::function<void()> onPhi1;
    int resets = 0;
    int halts = 0;
    std::vector<IntSource> interrupts;
    std::vector<std::pair<u16, u16>> vectors;
    std::vector<u16> breakpoints;
    std::vector<u16> watchpoints;
    std::vector<u16> softstops;
    std::vector<RecordedInstruction> logged;
    std::vector<u16> pcChanges;

    TestCPU(CPUModel model = CPUModel::MOS_6502)
    {
        setModel(model);
        setVectors(resetAddr, nmiAddr, irqAddr);

        // The default handlers return immediately
        ram[nmiAddr] = 0x40;    // RTI
        ram[irqAddr] = 0x40;    // RTI
    }

    // Memory interface
    u8 read(u16 addr) override { bus.push_back({ addr, ram[addr], false, clock }); return ram[addr]; }
    void write(u16 addr, u8 val) override { bus.push_back({ addr, val, true, clock }); ram[addr] = val; }
    u8 readDasm(u16 addr) const override { return ram[addr]; }
    u8 externalPortBits() const override { return externalBits; }

    // Delegates
    void phi1() override { phi1Calls.push_back(clock); if (onPhi1) onPhi1(); }
    void didResetCPU() override { resets++; }
    void didHaltCPU() override { halts++; }
    void willInterrupt(IntSource source) override { interrupts.push_back(source); }
    void didJumpToVector(u16 vector, u16 addr) override { vectors.push_back({ vector, addr }); }
    void didReachBreakpoint(u16 addr) override { breakpoints.push_back(addr); }
    void didReachWatchpoint(u16 addr) override { watchpoints.push_back(addr); }
    void didReachSoftstop(u16 addr) override { softstops.push_back(addr); }
    void didLogInstruction(const RecordedInstruction &entry) override { logged.push_back(entry); }
    void didChangePC(u16 addr) override { pcChanges.push_back(addr); }

    // Writes bytes into memory
    void load(u16 addr, std::initializer_list<u8> bytes)
    {
        for (auto b : bytes) ram[addr++] = b;
    }

    // Sets the reset, NMI and IRQ vectors
    void setVectors(u16 reset, u16 nmi, u16 irq)
    {
        load(0xFFFA, { u8(nmi), u8(nmi >> 8), u8(reset), u8(reset >> 8), u8(irq), u8(irq >> 8) });
    }

    /* Loads a program, runs the reset sequence, and clears all records.
     * Afterwards, the CPU is in the fetch phase of the first instruction, and
     * the clock is 0, i.e., the first cycle of the program is cycle 1.
     */
    void boot(std::initializer_list<u8> program, u16 addr = resetAddr)
    {
        load(addr, program);
        setVectors(addr, nmiAddr, irqAddr);
        hardReset();
        execute();
        setClock(0);
        clearRecords();
    }

    // Clears the recorded bus accesses and delegate calls
    void clearRecords()
    {
        bus.clear();
        phi1Calls.clear();
        resets = halts = 0;
        interrupts.clear();
        vectors.clear();
        breakpoints.clear();
        watchpoints.clear();
        softstops.clear();
        logged.clear();
        pcChanges.clear();
    }

    // Returns the addresses of the recorded bus accesses
    std::vector<u16> addresses() const
    {
        std::vector<u16> result;
        for (auto &a : bus) result.push_back(a.addr);
        return result;
    }

    // Returns the recorded write accesses
    std::vector<Access> writes() const
    {
        std::vector<Access> result;
        for (auto &a : bus) if (a.write) result.push_back(a);
        return result;
    }
};

}
