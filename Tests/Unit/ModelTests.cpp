// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

/* CPU models
 *
 * The processor port of the 6510 and 8502 and the reduced address bus of the
 * 6507.
 */

#include "doctest.h"
#include "TestCPU.h"

using namespace test;

namespace {

TEST_SUITE_BEGIN("Models");

TEST_CASE("Only the 6510 and the 8502 have a processor port")
{
    TestCPU cpu;

    cpu.setModel(CPUModel::MOS_6502);
    CHECK(!cpu.hasProcessorPort());
    cpu.setModel(CPUModel::MOS_6507);
    CHECK(!cpu.hasProcessorPort());
    cpu.setModel(CPUModel::MOS_6510);
    CHECK(cpu.hasProcessorPort());
    cpu.setModel(CPUModel::MOS_8502);
    CHECK(cpu.hasProcessorPort());
    CHECK(cpu.getModel() == CPUModel::MOS_8502);
}

TEST_CASE("The 6507 has a 13-bit address bus")
{
    TestCPU cpu(CPUModel::MOS_6507);
    CHECK(cpu.getAddrMask() == 0x1FFF);

    cpu.setModel(CPUModel::MOS_6502);
    CHECK(cpu.getAddrMask() == 0xFFFF);

    // The reset vector is read from $1FFC and $1FFD
    TestCPU cpu2(CPUModel::MOS_6507);
    cpu2.load(0x1FFC, { 0x00, 0x10 });
    cpu2.hardReset();
    cpu2.execute();
    CHECK(cpu2.getPC() == 0x1000);
    CHECK(cpu2.bus[5].addr == 0x1FFC);
    CHECK(cpu2.bus[6].addr == 0x1FFD);

    // Absolute addresses are masked
    cpu2.load(0x1000, { 0xAD, 0x34, 0xF2 }); // LDA $F234
    cpu2.ram[0x1234] = 0x99;
    cpu2.clearRecords();
    cpu2.execute();
    CHECK(cpu2.bus.back().addr == 0x1234);
    CHECK(cpu2.getA() == 0x99);
}

TEST_CASE("The processor port of the 6510")
{
    TestCPU cpu(CPUModel::MOS_6510);
    cpu.externalBits = 0xA5;
    cpu.boot({

        0xA9, 0x0F,             // LDA #$0F
        0x85, 0x00,             // STA $00          Bits 0-3 are outputs
        0xA9, 0x3C,             // LDA #$3C
        0x85, 0x01,             // STA $01
        0xA5, 0x01,             // LDA $01
        0xA6, 0x00,             // LDX $00
    });
    for (int i = 0; i < 6; i++) cpu.execute();

    CHECK(cpu.getRegisters().pport.direction == 0x0F);
    CHECK(cpu.getRegisters().pport.data == 0x3C);

    // Output bits come from the port register, input bits from the outside
    CHECK(cpu.getA() == ((0x3C & 0x0F) | (0xA5 & 0xF0)));
    CHECK(cpu.getX() == 0x0F);

    // Port accesses don't reach the memory interface
    for (auto &a : cpu.bus) CHECK(a.addr > 1);
    CHECK(cpu.ram[0] == 0);
    CHECK(cpu.ram[1] == 0);
}

TEST_CASE("The 6502 accesses addresses 0 and 1 in memory")
{
    TestCPU cpu;
    cpu.boot({ 0xA9, 0x0F, 0x85, 0x00, 0xA5, 0x01 }); // LDA #$0F, STA $00, LDA $01
    cpu.ram[1] = 0x77;
    for (int i = 0; i < 3; i++) cpu.execute();

    CHECK(cpu.ram[0] == 0x0F);
    CHECK(cpu.getA() == 0x77);
}

TEST_CASE("Decimal mode")
{
    TestCPU cpu;
    cpu.boot({

        0xF8,                   // SED
        0x18,                   // CLC
        0xA9, 0x19,             // LDA #$19
        0x69, 0x28,             // ADC #$28
        0xAA,                   // TAX
        0x38,                   // SEC
        0xE9, 0x48,             // SBC #$48
    });
    for (int i = 0; i < 5; i++) cpu.execute();
    CHECK(cpu.getX() == 0x47);
    for (int i = 0; i < 2; i++) cpu.execute();
    CHECK(cpu.getA() == 0x99);
    CHECK(!cpu.getC());
}

TEST_SUITE_END();

}
