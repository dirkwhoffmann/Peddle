// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

/* Interrupts
 *
 * IRQ (level triggered, masked by the I flag), NMI (edge triggered), BRK and
 * RTI, interrupt hijacking, and the interrupt delegates. The interrupt
 * sequences have been verified against perfect6502 (see Tests/Random and
 * Tests/Scenario). These tests pin down the behavior at the API level.
 */

#include "doctest.h"
#include "TestCPU.h"

using namespace test;

namespace {

TEST_SUITE_BEGIN("Interrupts");

// A program that clears the I flag and runs NOPs
TestCPU *bootWithCli(TestCPU &cpu)
{
    cpu.load(0x0200, { 0x58 });                         // CLI
    for (u16 a = 0x0201; a < 0x0280; a++) cpu.ram[a] = 0xEA; // NOP
    cpu.boot({ }, 0x0200);
    cpu.execute();
    cpu.execute();                                      // CLI takes effect after this NOP
    cpu.clearRecords();
    return &cpu;
}

TEST_CASE("An IRQ is taken after the current instruction")
{
    TestCPU cpu;
    bootWithCli(cpu);
    auto pc = cpu.getPC();
    auto sp = cpu.getSP();

    cpu.pullDownIrqLine(1);
    cpu.execute();                      // The NOP during which the line went low
    CHECK(cpu.execute() == 7);          // The interrupt sequence

    CHECK(cpu.interrupts == std::vector<IntSource> { IntSource::IRQ });
    CHECK(cpu.vectors == std::vector<std::pair<u16, u16>> { { 0xFFFE, TestCPU::irqAddr } });
    CHECK(cpu.getPC() == TestCPU::irqAddr);
    CHECK(cpu.getI());
    CHECK(cpu.getSP() == u8(sp - 3));

    // The sequence pushes the return address and P with B cleared
    auto w = cpu.writes();
    REQUIRE(w.size() == 3);
    CHECK(w[0].addr == 0x100 + sp);
    CHECK(w[0].value == u8((pc + 1) >> 8));
    CHECK(w[1].value == u8(pc + 1));
    CHECK((w[2].value & 0x10) == 0);
    CHECK((w[2].value & 0x20) != 0);
    CHECK((w[2].value & 0x04) == 0);    // I was clear
}

TEST_CASE("An IRQ is ignored while the I flag is set")
{
    TestCPU cpu;
    cpu.boot({ 0xEA, 0xEA, 0xEA, 0xEA, 0x58, 0xEA, 0xEA }); // NOP x 4, CLI, NOP, NOP
    REQUIRE(cpu.getI());

    cpu.pullDownIrqLine(1);
    for (int i = 0; i < 4; i++) cpu.execute();
    CHECK(cpu.interrupts.empty());

    // The IRQ is taken after the instruction following CLI
    cpu.execute();                      // CLI
    cpu.execute();                      // NOP
    CHECK(cpu.interrupts.empty());
    cpu.execute();
    CHECK(cpu.interrupts == std::vector<IntSource> { IntSource::IRQ });
}

TEST_CASE("RTI returns from an interrupt")
{
    TestCPU cpu;
    bootWithCli(cpu);
    auto pc = cpu.getPC();
    auto sp = cpu.getSP();

    cpu.pullDownIrqLine(1);
    cpu.execute();
    cpu.execute();
    cpu.releaseIrqLine(1);
    CHECK(cpu.execute() == 6);          // RTI

    CHECK(cpu.getPC() == pc + 1);
    CHECK(cpu.getSP() == sp);
    CHECK(!cpu.getI());
}

TEST_CASE("An IRQ line pulled down by two sources stays low until both release it")
{
    TestCPU cpu;
    bootWithCli(cpu);

    cpu.pullDownIrqLine(1);
    cpu.pullDownIrqLine(2);
    cpu.releaseIrqLine(1);
    CHECK(cpu.getIrqLine() == 2);

    cpu.execute();
    cpu.execute();
    CHECK(cpu.interrupts.size() == 1);
}

TEST_CASE("BRK pushes P with B set and jumps through the IRQ vector")
{
    TestCPU cpu;
    cpu.boot({ 0x00, 0xFF, 0xEA });     // BRK, padding byte, NOP
    auto sp = cpu.getSP();

    CHECK(cpu.execute() == 7);
    CHECK(cpu.getPC() == TestCPU::irqAddr);
    CHECK(cpu.bus[5].addr == 0xFFFE);
    CHECK(cpu.bus[6].addr == 0xFFFF);

    // BRK is reported like an interrupt
    CHECK(cpu.interrupts == std::vector<IntSource> { IntSource::BRK });
    CHECK(cpu.vectors == std::vector<std::pair<u16, u16>> { { 0xFFFE, TestCPU::irqAddr } });

    auto w = cpu.writes();
    REQUIRE(w.size() == 3);
    CHECK(w[0] == Access { u16(0x100 + sp), 0x02, true, 3 });
    CHECK(w[1] == Access { u16(0x100 + u8(sp - 1)), 0x02, true, 4 });
    CHECK((w[2].value & 0x10) != 0);

    // RTI returns behind the padding byte
    cpu.execute();
    CHECK(cpu.getPC() == 0x0202);
}

TEST_CASE("An NMI is triggered by a falling edge")
{
    TestCPU cpu;
    cpu.boot({ 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA, 0xEA });
    REQUIRE(cpu.getI());

    // NMIs are not masked by the I flag
    cpu.pullDownNmiLine(1);
    cpu.execute();
    CHECK(cpu.execute() == 7);
    CHECK(cpu.interrupts == std::vector<IntSource> { IntSource::NMI });
    CHECK(cpu.vectors == std::vector<std::pair<u16, u16>> { { 0xFFFA, TestCPU::nmiAddr } });
    CHECK(cpu.getPC() == TestCPU::nmiAddr);
}

TEST_CASE("An NMI line held low triggers a single NMI")
{
    TestCPU cpu;
    bootWithCli(cpu);

    cpu.pullDownNmiLine(1);
    for (int i = 0; i < 20; i++) cpu.execute();
    CHECK(cpu.interrupts.size() == 1);

    // Pulling the line down by a second source causes no new edge
    cpu.pullDownNmiLine(2);
    for (int i = 0; i < 20; i++) cpu.execute();
    CHECK(cpu.interrupts.size() == 1);

    // A new edge triggers a new NMI
    cpu.releaseNmiLine(3);
    cpu.execute();
    cpu.pullDownNmiLine(1);
    for (int i = 0; i < 4; i++) cpu.execute();
    CHECK(cpu.interrupts.size() == 2);
}

TEST_CASE("An NMI line held low doesn't trigger again after an IRQ")
{
    // Regression test: The IRQ sequence must not re-arm a serviced NMI
    TestCPU cpu;
    bootWithCli(cpu);

    cpu.pullDownNmiLine(1);
    for (int i = 0; i < 4; i++) cpu.execute();
    REQUIRE(cpu.interrupts == std::vector<IntSource> { IntSource::NMI });

    for (int k = 0; k < 3; k++) {

        cpu.pullDownIrqLine(1);
        for (int i = 0; i < 2; i++) cpu.execute();
        cpu.releaseIrqLine(1);
        for (int i = 0; i < 4; i++) cpu.execute();
    }
    CHECK(cpu.interrupts == std::vector<IntSource> {
        IntSource::NMI, IntSource::IRQ, IntSource::IRQ, IntSource::IRQ });
}

TEST_CASE("An NMI can hijack a BRK sequence")
{
    TestCPU cpu;
    cpu.boot({ 0x00, 0xFF, 0xEA });     // BRK, padding byte, NOP

    cpu.executeCycle();                 // Opcode
    cpu.executeCycle();                 // Padding byte
    cpu.pullDownNmiLine(1);
    cpu.finishInstruction();

    // BRK pushes P with B set and continues with the NMI vector
    CHECK(cpu.getPC() == TestCPU::nmiAddr);
    CHECK(cpu.bus[5].addr == 0xFFFA);
    CHECK(cpu.bus[6].addr == 0xFFFB);
    auto w = cpu.writes();
    REQUIRE(w.size() == 3);
    CHECK((w[2].value & 0x10) != 0);

    // The sequence starts as BRK and ends with the NMI vector
    CHECK(cpu.interrupts == std::vector<IntSource> { IntSource::BRK });
    CHECK(cpu.vectors == std::vector<std::pair<u16, u16>> { { 0xFFFA, TestCPU::nmiAddr } });

    // The NMI is not taken a second time
    cpu.clearRecords();
    cpu.execute();                      // RTI
    cpu.execute();
    CHECK(cpu.getPC() == 0x0203);
    CHECK(cpu.vectors.empty());
}

TEST_CASE("An NMI can hijack an IRQ sequence")
{
    TestCPU cpu;
    bootWithCli(cpu);

    cpu.pullDownIrqLine(1);
    cpu.execute();
    cpu.executeCycle();                 // First cycle of the IRQ sequence
    cpu.executeCycle();
    cpu.pullDownNmiLine(1);
    cpu.finishInstruction();

    CHECK(cpu.interrupts == std::vector<IntSource> { IntSource::IRQ });
    CHECK(cpu.vectors == std::vector<std::pair<u16, u16>> { { 0xFFFA, TestCPU::nmiAddr } });
    CHECK(cpu.getPC() == TestCPU::nmiAddr);
    CHECK((cpu.writes()[2].value & 0x10) == 0);
}

TEST_CASE("Interrupt line changes in phi1() are seen one cycle later")
{
    // Pull the line down in the last cycle of a NOP
    auto run = [](bool inPhi1) {

        TestCPU cpu;
        bootWithCli(cpu);
        cpu.executeCycle();

        if (inPhi1) {
            cpu.onPhi1 = [&]() { cpu.pullDownIrqLine(1); };
            cpu.executeCycle();
            cpu.onPhi1 = nullptr;
        } else {
            cpu.pullDownIrqLine(1);
            cpu.executeCycle();
        }
        cpu.execute();
        return cpu.interrupts.size();
    };

    // Between cycles: the IRQ is polled in the last cycle of the NOP
    CHECK(run(false) == 1);

    // In phi1: the IRQ is seen in the next cycle, which is too late for the NOP
    CHECK(run(true) == 0);
}

TEST_SUITE_END();

}
