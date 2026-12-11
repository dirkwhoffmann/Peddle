// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

/* Debugger
 *
 * Breakpoints, watchpoints, soft stops (step into, step over), and the
 * instruction log.
 */

#include "doctest.h"
#include "TestCPU.h"

using namespace test;

namespace {

TEST_SUITE_BEGIN("Debugger");

// A program with a subroutine call
void bootProgram(TestCPU &cpu)
{
    cpu.boot({

        0xEA,                   // $0200  NOP
        0x20, 0x00, 0x03,       // $0201  JSR $0300
        0xAD, 0x00, 0x30,       // $0204  LDA $3000
        0x8D, 0x01, 0x30,       // $0207  STA $3001
        0x4C, 0x00, 0x02,       // $020A  JMP $0200
    });
    cpu.load(0x0300, { 0xE8, 0xE8, 0x60 }); // INX, INX, RTS
}

TEST_CASE("Breakpoints are reported before the instruction is executed")
{
    TestCPU cpu;
    bootProgram(cpu);
    cpu.debugger.breakpoints.setAt(0x0204);

    for (int i = 0; i < 5; i++) cpu.execute(); // NOP, JSR, INX, INX, RTS
    CHECK(cpu.breakpoints == std::vector<u16> { 0x0204 });
    CHECK(cpu.getPC() == 0x0204);

    // The CPU doesn't stop. The application decides what to do.
    cpu.execute();
    CHECK(cpu.getPC() == 0x0207);
}

TEST_CASE("Breakpoints can be disabled, ignored and removed")
{
    TestCPU cpu;
    bootProgram(cpu);
    auto &bp = cpu.debugger.breakpoints;

    bp.setAt(0x0200);
    bp.setAt(0x0300, 1);    // Ignore the first hit
    CHECK(bp.elements() == 2);
    CHECK(bp.isSetAt(0x0300));
    CHECK(bp.guardAddr(1) == 0x0300);

    // One loop iteration takes 8 instructions
    for (int i = 0; i < 16; i++) cpu.execute();
    CHECK(cpu.breakpoints == std::vector<u16> { 0x0200, 0x0300, 0x0200 });

    cpu.breakpoints.clear();
    bp.disableAt(0x0200);
    CHECK(bp.isDisabledAt(0x0200));
    for (int i = 0; i < 8; i++) cpu.execute();
    CHECK(cpu.breakpoints == std::vector<u16> { 0x0300 });

    cpu.breakpoints.clear();
    bp.removeAll();
    CHECK(bp.elements() == 0);
    for (int i = 0; i < 8; i++) cpu.execute();
    CHECK(cpu.breakpoints.empty());
}

TEST_CASE("Watchpoints are reported when an address is accessed")
{
    TestCPU cpu;
    bootProgram(cpu);
    cpu.debugger.watchpoints.setAt(0x3000);
    cpu.debugger.watchpoints.setAt(0x3001);

    for (int i = 0; i < 7; i++) cpu.execute(); // ..., LDA $3000, STA $3001
    CHECK(cpu.watchpoints == std::vector<u16> { 0x3000, 0x3001 });
}

TEST_CASE("stepInto() stops at the next instruction")
{
    TestCPU cpu;
    bootProgram(cpu);
    cpu.execute();                      // NOP

    cpu.debugger.stepInto();
    cpu.execute();                      // JSR
    CHECK(cpu.softstops == std::vector<u16> { 0x0300 });

    // The soft stop is deleted when it is reached
    cpu.execute();
    CHECK(cpu.softstops.size() == 1);
}

TEST_CASE("stepOver() stops behind a subroutine call")
{
    TestCPU cpu;
    bootProgram(cpu);
    cpu.execute();                      // NOP

    cpu.debugger.stepOver();
    for (int i = 0; i < 4; i++) cpu.execute(); // JSR, INX, INX, RTS
    CHECK(cpu.softstops == std::vector<u16> { 0x0204 });
    CHECK(cpu.getX() == 2);
}

TEST_CASE("Soft stops take precedence over breakpoints")
{
    TestCPU cpu;
    bootProgram(cpu);
    cpu.debugger.breakpoints.setAt(0x0201);

    cpu.debugger.stepInto();
    cpu.execute();
    CHECK(cpu.softstops == std::vector<u16> { 0x0201 });
    CHECK(cpu.breakpoints.empty());
}

TEST_CASE("The instruction log")
{
    TestCPU cpu;
    bootProgram(cpu);
    cpu.debugger.enableLogging();

    for (int i = 0; i < 3; i++) cpu.execute(); // NOP, JSR, INX
    CHECK(cpu.debugger.loggedInstructions() == 3);
    CHECK(cpu.logged.size() == 3);

    // Absolute indices count from the oldest entry, relative ones from the newest
    CHECK(cpu.debugger.loggedPC0Abs(0) == 0x0200);
    CHECK(cpu.debugger.loggedPC0Abs(2) == 0x0300);
    CHECK(cpu.debugger.loggedPC0Rel(0) == 0x0300);
    CHECK(cpu.debugger.loggedPC0Rel(2) == 0x0200);

    auto &entry = cpu.debugger.logEntryAbs(1);
    CHECK(entry.pc == 0x0201);
    CHECK(entry.byte1 == 0x20);
    CHECK(entry.byte2 == 0x00);
    CHECK(entry.byte3 == 0x03);
    CHECK(cpu.logged[1].pc == 0x0201);

    cpu.debugger.disableLogging();
    cpu.execute();
    CHECK(cpu.debugger.loggedInstructions() == 3);

    cpu.debugger.clearLog();
    CHECK(cpu.debugger.loggedInstructions() == 0);
}

TEST_CASE("The instruction log keeps the most recent entries")
{
    TestCPU cpu;
    bootProgram(cpu);
    cpu.debugger.enableLogging();

    for (isize i = 0; i < LOG_BUFFER_CAPACITY + 10; i++) cpu.execute();
    CHECK(cpu.debugger.loggedInstructions() == LOG_BUFFER_CAPACITY);
    CHECK(cpu.debugger.loggedPC0Rel(0) == cpu.logged.back().pc);
    CHECK(cpu.debugger.loggedPC0Abs(0) == cpu.logged[10].pc);
}

TEST_SUITE_END();

}
