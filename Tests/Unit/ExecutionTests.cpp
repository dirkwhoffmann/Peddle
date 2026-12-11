// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

/* Execution
 *
 * The execution functions (cycles, clock phases, instructions, cycle budgets),
 * the RDY line, the JAM halt, and the instruction metadata.
 */

#include "doctest.h"
#include "TestCPU.h"

using namespace test;

namespace {

TEST_SUITE_BEGIN("Execution");

TEST_CASE("execute() runs a single instruction and returns its duration")
{
    TestCPU cpu;
    cpu.boot({

        0xA9, 0x01,             // LDA #$01         2 cycles
        0xAD, 0x34, 0x12,       // LDA $1234        4 cycles
        0xA2, 0x01,             // LDX #$01         2 cycles
        0xBD, 0x00, 0x12,       // LDA $1200,X      4 cycles
        0xBD, 0xFF, 0x12,       // LDA $12FF,X      5 cycles (page crossed)
        0x9D, 0x00, 0x12,       // STA $1200,X      5 cycles
        0xE6, 0x10,             // INC $10          5 cycles
        0x20, 0x00, 0x03,       // JSR $0300        6 cycles
    });
    cpu.ram[0x0300] = 0x60;     // RTS              6 cycles

    for (i64 cycles : { 2, 4, 2, 4, 5, 5, 5, 6, 6 }) {
        CHECK(cpu.inFetchPhase());
        CHECK(cpu.execute() == cycles);
    }
    CHECK(cpu.getPC() == 0x0215);
}

TEST_CASE("Taken branches take an extra cycle, two if they cross a page")
{
    TestCPU cpu;
    cpu.load(0x02F0, {

        0xA2, 0x00,             // LDX #$00
        0xD0, 0x10,             // BNE (not taken)  2 cycles
        0xF0, 0x02,             // BEQ $02F8        3 cycles
        0xEA, 0xEA,
        0xF0, 0x10,             // BEQ $030A        4 cycles (page crossed)
    });
    cpu.boot({ }, 0x02F0);

    CHECK(cpu.execute() == 2);
    CHECK(cpu.execute() == 2);
    CHECK(cpu.execute() == 3);
    CHECK(cpu.getPC() == 0x02F8);
    CHECK(cpu.execute() == 4);
    CHECK(cpu.getPC() == 0x030A);
}

TEST_CASE("Every cycle performs exactly one bus access")
{
    TestCPU cpu;
    cpu.boot({ 0xEE, 0x00, 0x30 });     // INC $3000
    cpu.ram[0x3000] = 0x41;

    CHECK(cpu.execute() == 6);
    CHECK(cpu.bus == std::vector<Access> {

        { 0x0200, 0xEE, false, 1 },     // Opcode
        { 0x0201, 0x00, false, 2 },     // Address low
        { 0x0202, 0x30, false, 3 },     // Address high
        { 0x3000, 0x41, false, 4 },     // Operand
        { 0x3000, 0x41, true,  5 },     // Dummy write of the old value
        { 0x3000, 0x42, true,  6 },     // New value
    });
}

TEST_CASE("executeCycle() calls phi1() before the CPU's bus access")
{
    TestCPU cpu;
    cpu.boot({ 0xAD, 0x34, 0x12 });     // LDA $1234

    std::vector<size_t> accessesBefore;
    cpu.onPhi1 = [&]() { accessesBefore.push_back(cpu.bus.size()); };

    for (int i = 0; i < 4; i++) cpu.executeCycle();

    // phi1() sees the number of the current cycle
    CHECK(cpu.phi1Calls == std::vector<i64> { 1, 2, 3, 4 });
    for (size_t i = 0; i < 4; i++) CHECK(cpu.bus[i].cycle == cpu.phi1Calls[i]);

    // phi1() is called before the access of the same cycle
    CHECK(accessesBefore == std::vector<size_t> { 0, 1, 2, 3 });
}

TEST_CASE("phi2() neither advances the clock nor calls phi1()")
{
    TestCPU cpu;
    cpu.boot({ 0xEA, 0xEA });           // NOP, NOP

    cpu.setClock(cpu.getClock() + 1);
    cpu.phi2();
    cpu.phi2();

    CHECK(cpu.phi1Calls.empty());
    CHECK(cpu.getClock() == 1);
    CHECK(cpu.bus.size() == 2);
    CHECK(cpu.bus[0].cycle == 1);
    CHECK(cpu.bus[1].cycle == 1);
}

TEST_CASE("The model-specific variants behave like the generic ones")
{
    TestCPU cpu1, cpu2;
    cpu1.boot({ 0xA9, 0x05, 0x69, 0x03, 0x8D, 0x00, 0x30 }); // LDA #5, ADC #3, STA $3000
    cpu2.boot({ 0xA9, 0x05, 0x69, 0x03, 0x8D, 0x00, 0x30 });

    for (int i = 0; i < 8; i++) {

        cpu1.executeCycle();
        cpu2.setClock(cpu2.getClock() + 1);
        cpu2.phi2<CPUModel::MOS_6502>();
    }
    CHECK(cpu1.bus == cpu2.bus);
    CHECK(cpu1.checksum() == cpu2.checksum());
    CHECK(cpu2.ram[0x3000] == 8);

    CHECK(cpu1.execute<CPUModel::MOS_6502>() == cpu2.execute());
}

TEST_CASE("execute(cycles) and executeUntil() stop at instruction boundaries")
{
    TestCPU cpu;
    cpu.boot({ 0xAD, 0x00, 0x30, 0xAD, 0x00, 0x30, 0xAD, 0x00, 0x30 }); // 3 x LDA $3000

    // The budget is exceeded by the remaining cycles of the last instruction
    CHECK(cpu.execute(5) == 8);
    CHECK(cpu.inFetchPhase());
    CHECK(cpu.getClock() == 8);

    CHECK(cpu.executeUntil(9) == 4);
    CHECK(cpu.getClock() == 12);

    // Nothing happens if the target has been reached already
    CHECK(cpu.executeUntil(10) == 0);
}

TEST_CASE("finishInstruction() completes the current instruction")
{
    TestCPU cpu;
    cpu.boot({ 0x20, 0x00, 0x03 });     // JSR $0300

    cpu.executeCycle();
    cpu.executeCycle();
    REQUIRE(!cpu.inFetchPhase());

    cpu.finishInstruction();
    CHECK(cpu.inFetchPhase());
    CHECK(cpu.getClock() == 6);
    CHECK(cpu.getPC() == 0x0300);

    // In the fetch phase, nothing happens
    cpu.finishInstruction();
    CHECK(cpu.getClock() == 6);
}

TEST_CASE("RDY stalls read cycles, but not write cycles")
{
    TestCPU cpu;
    cpu.boot({ 0xAD, 0x00, 0x30, 0x8D, 0x00, 0x31 }); // LDA $3000, STA $3100
    cpu.ram[0x3000] = 0x77;

    SUBCASE("Read cycles")
    {
        cpu.executeCycle();             // Opcode
        cpu.pullDownRdyLine(1);
        for (int i = 0; i < 10; i++) cpu.executeCycle();
        CHECK(cpu.bus.size() == 1);
        cpu.releaseRdyLine(1);
        cpu.execute();
        CHECK(cpu.addresses() == std::vector<u16> { 0x0200, 0x0201, 0x0202, 0x3000 });
        CHECK(cpu.getClock() == 14);
        CHECK(cpu.getA() == 0x77);
    }
    SUBCASE("Write cycles")
    {
        cpu.execute();
        for (int i = 0; i < 3; i++) cpu.executeCycle();
        cpu.pullDownRdyLine(1);
        cpu.executeCycle();             // Write cycle
        CHECK(cpu.bus.back() == Access { 0x3100, 0x77, true, 8 });
        CHECK(cpu.inFetchPhase());
    }
}

TEST_CASE("The RDY line is pulled down by multiple sources")
{
    TestCPU cpu;
    cpu.pullDownRdyLine(1);
    cpu.pullDownRdyLine(4);
    CHECK(cpu.getRdyLine() == 5);
    cpu.releaseRdyLine(1);
    CHECK(cpu.getRdyLine() == 4);
    cpu.releaseRdyLine(4);
    CHECK(cpu.getRdyLine() == 0);
}

TEST_CASE("JAM halts the CPU")
{
    TestCPU cpu;
    cpu.boot({ 0xA9, 0x11, 0x02, 0xEA }); // LDA #$11, JAM, NOP

    cpu.execute();
    CHECK(!cpu.isHalted());
    cpu.execute();
    CHECK(cpu.isHalted());
    CHECK(cpu.halts == 1);

    // While halted, execute() runs a single cycle
    auto clock = cpu.getClock();
    CHECK(cpu.execute() == 1);
    CHECK(cpu.execute(10) == 10);
    CHECK(cpu.getClock() == clock + 11);
    CHECK(cpu.isHalted());
    CHECK(cpu.halts == 1);

    // A reset ends the halt
    cpu.softReset();
    CHECK(!cpu.isHalted());
    cpu.execute();
    CHECK(cpu.getPC() == TestCPU::resetAddr);
    CHECK(cpu.getA() == 0x11);
}

TEST_CASE("jump() continues at another address")
{
    TestCPU cpu;
    cpu.boot({ 0xEA });
    cpu.ram[0x0600] = 0xE8;             // INX

    cpu.jump(0x0600);
    CHECK(cpu.getPC() == 0x0600);
    CHECK(cpu.getPC0() == 0x0600);
    CHECK(cpu.inFetchPhase());
    cpu.execute();
    CHECK(cpu.getX() == 1);
}

TEST_CASE("Instruction metadata")
{
    TestCPU cpu;

    auto lda = cpu.getInstrInfo(0xAD);
    CHECK(std::string(lda.mnemonic) == "LDA");
    CHECK(lda.mode == AddrMode::ADDR_ABSOLUTE);
    CHECK(lda.length == 3);

    CHECK(cpu.getInstrInfo(0xA9).length == 2);
    CHECK(cpu.getInstrInfo(0xEA).length == 1);
    CHECK(cpu.getInstrInfo(0x00).length == 1);

    cpu.boot({ 0x20, 0x00, 0x03 });     // JSR $0300
    CHECK(cpu.instrLength(0x0200) == 3);
    CHECK(cpu.getAddressOfNextInstruction() == 0x0203);
}

TEST_CASE("Register and flag access")
{
    TestCPU cpu;

    cpu.setP(0xFF);
    CHECK(cpu.getN());
    CHECK(cpu.getV());
    CHECK(cpu.getD());
    CHECK(cpu.getI());
    CHECK(cpu.getZ());
    CHECK(cpu.getC());

    cpu.setP(0x00);
    CHECK(!cpu.getN());
    CHECK(!cpu.getC());
    CHECK((cpu.getP() & 0x20) != 0);   // Bit 5 always reads as 1

    cpu.setC(true);
    cpu.setZ(true);
    CHECK((cpu.getP() & 0x03) == 0x03);
}

TEST_SUITE_END();

}
