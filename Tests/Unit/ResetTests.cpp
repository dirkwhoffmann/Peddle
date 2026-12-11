// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

/* Power-up and reset
 *
 * clearState(), the reset sequence started by hardReset(), and the soft reset
 * that emulates the RES line.
 */

#include "doctest.h"
#include "TestCPU.h"

using namespace test;

namespace {

TEST_SUITE_BEGIN("Reset");

TEST_CASE("clearState() clears the registers, the clock and the lines")
{
    TestCPU cpu;
    cpu.boot({ 0xA9, 0x12, 0xA2, 0x34, 0xA0, 0x56 }); // LDA #$12, LDX #$34, LDY #$56
    cpu.execute(3);
    cpu.pullDownIrqLine(1);
    cpu.pullDownRdyLine(2);

    cpu.clearState();

    CHECK(cpu.getClock() == 0);
    CHECK(cpu.getA() == 0);
    CHECK(cpu.getX() == 0);
    CHECK(cpu.getY() == 0);
    CHECK(cpu.getSP() == 0);
    CHECK(cpu.getPC() == 0);
    CHECK(cpu.getIrqLine() == 0);
    CHECK(cpu.getRdyLine() == 0);
    CHECK(cpu.inFetchPhase());
}

TEST_CASE("The reset sequence takes 7 cycles and reads the reset vector")
{
    TestCPU cpu;
    cpu.setVectors(0x1234, TestCPU::nmiAddr, TestCPU::irqAddr);
    cpu.hardReset();

    CHECK(cpu.execute() == 7);
    CHECK(cpu.addresses() == std::vector<u16> { 0x0000, 0x0000, 0x0100, 0x01FF, 0x01FE, 0xFFFC, 0xFFFD });
    CHECK(cpu.writes().empty());
    CHECK(cpu.resets == 1);
    CHECK(cpu.getPC() == 0x1234);
    CHECK(cpu.getPC0() == 0x1234);
    CHECK(cpu.getSP() == 0xFD);
    CHECK(cpu.getI());
    CHECK(cpu.inFetchPhase());

    // The next cycle fetches the first opcode
    cpu.clearRecords();
    cpu.executeCycle();
    CHECK(cpu.bus.at(0).addr == 0x1234);
}

TEST_CASE("hardReset() keeps the clock")
{
    TestCPU cpu;
    cpu.boot({ 0xEA, 0xEA, 0xEA });     // NOP, NOP, NOP
    cpu.execute(6);
    auto clock = cpu.getClock();

    cpu.hardReset();

    CHECK(cpu.getClock() == clock);
    CHECK(cpu.execute() == 7);
    CHECK(cpu.getClock() == clock + 7);
}

TEST_CASE("hardReset() clears the instruction log")
{
    TestCPU cpu;
    cpu.debugger.enableLogging();
    cpu.boot({ 0xEA, 0xEA });           // NOP, NOP
    cpu.execute(4);
    REQUIRE(cpu.debugger.loggedInstructions() > 0);

    cpu.hardReset();

    CHECK(cpu.debugger.loggedInstructions() == 0);
}

TEST_CASE("softReset() keeps the registers and decreases SP by 3")
{
    TestCPU cpu;
    cpu.boot({ 0xA9, 0x12, 0xA2, 0x34, 0xA0, 0x56, 0x58, 0xEA }); // LDA, LDX, LDY, CLI, NOP
    while (cpu.getPC() != 0x0207) cpu.execute();
    REQUIRE(!cpu.getI());
    auto clock = cpu.getClock();
    auto sp = cpu.getSP();

    cpu.clearRecords();
    cpu.softReset();
    CHECK(cpu.execute() == 7);

    // The dummy reads go to the program counter and the stack
    CHECK(cpu.addresses() == std::vector<u16> {
        0x0207, 0x0207, u16(0x100 + sp), u16(0x100 + u8(sp - 1)), u16(0x100 + u8(sp - 2)), 0xFFFC, 0xFFFD });
    CHECK(cpu.writes().empty());

    CHECK(cpu.getClock() == clock + 7);
    CHECK(cpu.getA() == 0x12);
    CHECK(cpu.getX() == 0x34);
    CHECK(cpu.getY() == 0x56);
    CHECK(cpu.getSP() == u8(sp - 3));
    CHECK(cpu.getI());
    CHECK(cpu.getPC() == TestCPU::resetAddr);
    CHECK(cpu.resets == 1);
}

TEST_CASE("softReset() aborts the current instruction")
{
    TestCPU cpu;
    cpu.boot({ 0x8D, 0x00, 0x30 });     // STA $3000
    cpu.executeCycle();                 // Opcode fetch
    cpu.executeCycle();                 // Low byte of the address

    cpu.softReset();
    cpu.execute();

    // STA has not written
    CHECK(cpu.writes().empty());
    CHECK(cpu.getPC() == TestCPU::resetAddr);
}

TEST_CASE("softReset() configures the processor port pins as inputs")
{
    TestCPU cpu(CPUModel::MOS_6510);
    cpu.boot({ 0xA9, 0x2F, 0x85, 0x00, 0xEA }); // LDA #$2F, STA $00, NOP
    cpu.execute(5);
    REQUIRE(cpu.getRegisters().pport.direction == 0x2F);

    cpu.softReset();
    cpu.execute();

    CHECK(cpu.getRegisters().pport.direction == 0x00);
}

TEST_CASE("The clock can be set")
{
    TestCPU cpu;
    cpu.boot({ 0xEA });
    cpu.setClock(1000);
    cpu.execute();
    CHECK(cpu.getClock() == 1002);
}

TEST_SUITE_END();

}
