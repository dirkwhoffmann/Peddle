// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

/* Program counter notification
 *
 * The unit tests are compiled with PEDDLE_NOTIFY_PC enabled. The CPU calls
 * didChangePC() whenever the program counter is loaded with a new value.
 */

#include "doctest.h"
#include "TestCPU.h"

using namespace test;

namespace {

TEST_SUITE_BEGIN("Notify");

static_assert(PEDDLE_NOTIFY_PC, "The unit tests require PEDDLE_NOTIFY_PC");

TEST_CASE("didChangePC() is called for every change of the control flow")
{
    TestCPU cpu;
    cpu.boot({

        0xEA,                   // $0200  NOP
        0x20, 0x00, 0x03,       // $0201  JSR $0300
        0xA2, 0x00,             // $0204  LDX #$00
        0xD0, 0x02,             // $0206  BNE (not taken)
        0xF0, 0x01,             // $0208  BEQ $020B
        0xEA,                   // $020A  NOP
        0x00, 0xFF,             // $020B  BRK
        0x4C, 0x00, 0x06,       // $020D  JMP $0600
    });
    cpu.load(0x0300, { 0x60 }); // RTS

    for (int i = 0; i < 9; i++) cpu.execute();

    CHECK(cpu.pcChanges == std::vector<u16> {

        0x0300,                 // JSR
        0x0204,                 // RTS
        0x020B,                 // BEQ
        TestCPU::irqAddr,       // BRK
        0x020D,                 // RTI
        0x0600,                 // JMP
    });

    cpu.pcChanges.clear();
    cpu.jump(0x0700);
    CHECK(cpu.pcChanges == std::vector<u16> { 0x0700 });
}

TEST_CASE("didChangePC() is called for interrupts and resets")
{
    TestCPU cpu;
    cpu.boot({ 0xEA, 0xEA, 0xEA });

    cpu.pullDownNmiLine(1);
    cpu.execute();
    cpu.execute();
    CHECK(cpu.pcChanges == std::vector<u16> { TestCPU::nmiAddr });

    cpu.pcChanges.clear();
    cpu.softReset();
    cpu.execute();
    CHECK(cpu.pcChanges == std::vector<u16> { TestCPU::resetAddr });
}

TEST_SUITE_END();

}
