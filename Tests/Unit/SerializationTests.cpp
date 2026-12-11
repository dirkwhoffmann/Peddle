// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

/* Serialization
 *
 * Snapshots (serialize() with the archives of PeddleSerialization.h),
 * checksums, and copyState().
 */

#include "doctest.h"
#include "TestCPU.h"

using namespace test;

namespace {

TEST_SUITE_BEGIN("Serialization");

// A program that keeps changing the registers, memory and the stack
void bootProgram(TestCPU &cpu)
{
    cpu.boot({

        0x58,                   // $0200  CLI
        0xE8,                   // $0201  INX
        0x8A,                   // $0202  TXA
        0x48,                   // $0203  PHA
        0x68,                   // $0204  PLA
        0x9D, 0x00, 0x30,       // $0205  STA $3000,X
        0x4C, 0x01, 0x02,       // $0208  JMP $0201
    });
}

// Runs two CPUs side by side and checks that they behave identically
void runInLockstep(TestCPU &a, TestCPU &b, int cycles)
{
    a.clearRecords();
    b.clearRecords();
    for (int i = 0; i < cycles; i++) {

        // Raise an IRQ now and then
        if (i % 50 == 10) { a.pullDownIrqLine(1); b.pullDownIrqLine(1); }
        if (i % 50 == 20) { a.releaseIrqLine(1); b.releaseIrqLine(1); }

        a.executeCycle();
        b.executeCycle();
    }
    CHECK(a.bus == b.bus);
    CHECK(a.checksum() == b.checksum());
}

TEST_CASE("A snapshot restores the state in the middle of an instruction")
{
    TestCPU cpu;
    bootProgram(cpu);
    cpu.pullDownNmiLine(1);
    for (int i = 0; i < 123; i++) cpu.executeCycle();
    REQUIRE(!cpu.inFetchPhase());

    ByteWriter writer;
    cpu.serialize(writer);

    TestCPU copy;
    std::copy(std::begin(cpu.ram), std::end(cpu.ram), std::begin(copy.ram));
    ByteReader reader(writer.data());
    copy.serialize(reader);

    CHECK(reader.consumed() == writer.size());
    CHECK(copy.checksum() == cpu.checksum());
    CHECK(copy.getClock() == cpu.getClock());
    CHECK(copy.getNmiLine() == 1);

    runInLockstep(cpu, copy, 500);
}

TEST_CASE("A truncated snapshot is rejected")
{
    TestCPU cpu;
    ByteWriter writer;
    cpu.serialize(writer);

    auto data = writer.data();
    data.pop_back();
    ByteReader reader(data);
    CHECK_THROWS_AS(cpu.serialize(reader), SnapshotError);
}

TEST_CASE("The checksum covers the state")
{
    TestCPU cpu1, cpu2;
    CHECK(cpu1.checksum() == cpu2.checksum());

    cpu2.setA(1);
    CHECK(cpu1.checksum() != cpu2.checksum());

    cpu2.setA(0);
    CHECK(cpu1.checksum() == cpu2.checksum());

    cpu2.setClock(1);
    CHECK(cpu1.checksum() != cpu2.checksum());
}

TEST_CASE("copyState() clones the CPU, but not the debugger")
{
    TestCPU cpu(CPUModel::MOS_6510);
    bootProgram(cpu);
    cpu.debugger.breakpoints.setAt(0x0201);
    cpu.debugger.enableLogging();
    for (int i = 0; i < 77; i++) cpu.executeCycle();

    TestCPU copy;
    std::copy(std::begin(cpu.ram), std::end(cpu.ram), std::begin(copy.ram));
    copy.copyState(cpu);

    CHECK(copy.getModel() == CPUModel::MOS_6510);
    CHECK(copy.checksum() == cpu.checksum());
    CHECK(copy.debugger.breakpoints.elements() == 0);
    CHECK(copy.debugger.loggedInstructions() == 0);

    cpu.debugger.breakpoints.removeAll();
    cpu.debugger.disableLogging();
    runInLockstep(cpu, copy, 500);
}

TEST_SUITE_END();

}
