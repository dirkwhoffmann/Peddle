// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

/* Disassembler
 *
 * Format strings, output styles, labels, and the disassembly of recorded
 * instructions and code ranges.
 */

#include "doctest.h"
#include "TestCPU.h"
#include <sstream>
#include <stdexcept>

using namespace test;

namespace {

TEST_SUITE_BEGIN("Disassembler");

// A CPU with a short program at $1000
struct DasmCPU : TestCPU {

    DasmCPU()
    {
        load(0x1000, {

            0xA9, 0x2A,             // LDA #$2A
            0x9D, 0x00, 0xC0,       // STA $C000,X
            0xD0, 0xF9,             // BNE $1000
            0xB1, 0xFB,             // LDA ($FB),Y
            0x6C, 0x34, 0x12,       // JMP ($1234)
            0xEA,                   // NOP
        });
        setDasmStyle(DasmStyle::hex());
    }
};

TEST_CASE("Instructions are disassembled in all addressing modes")
{
    DasmCPU cpu;
    int len = 0;

    CHECK(cpu.disassemble("%i", 0x1000, &len) == "LDA #$2A");
    CHECK(len == 2);
    CHECK(cpu.disassemble("%i", 0x1002, &len) == "STA $C000,X");
    CHECK(len == 3);
    CHECK(cpu.disassemble("%i", 0x1005) == "BNE $1000");
    CHECK(cpu.disassemble("%i", 0x1007) == "LDA ($FB),Y");
    CHECK(cpu.disassemble("%i", 0x1009) == "JMP ($1234)");
    CHECK(cpu.disassemble("%i", 0x100C, &len) == "NOP");
    CHECK(len == 1);
}

TEST_CASE("Format directives")
{
    DasmCPU cpu;
    cpu.setA(0x12);
    cpu.setX(0x34);
    cpu.setY(0x56);
    cpu.setSP(0x78);
    cpu.setP(0x81);

    CHECK(cpu.disassemble("%p", 0x1002) == "$1002");
    CHECK(cpu.disassemble("%b", 0x1002) == "$9D $00 $C0");
    CHECK(cpu.disassemble("%a %x %y %s", 0x1002) == "$12 $34 $56 $78");
    CHECK(cpu.disassemble("%f", 0x1002) == "Nv-bdizC");
    CHECK(cpu.disassemble("[%p] %i!", 0x1000) == "[$1000] LDA #$2A!");

    // A number pads the output with spaces
    CHECK(cpu.disassemble("%12i|", 0x100C) == "NOP         |");
}

TEST_CASE("Invalid format strings are rejected")
{
    DasmCPU cpu;
    CHECK_THROWS_AS(cpu.disassemble("%q", 0x1000), std::runtime_error);
    CHECK_THROWS_AS(cpu.disassemble("%", 0x1000), std::runtime_error);
}

TEST_CASE("Output styles")
{
    DasmCPU cpu;

    auto dec = cpu.getDasmStyle();
    dec.instr.radix = 10;
    dec.data.radix = 10;

    // A style passed as argument is used for a single call
    auto text = cpu.disassemble("%p %i", 0x1002, dec);
    CHECK(text != cpu.disassemble("%p %i", 0x1002));
    CHECK(cpu.disassemble("%i", 0x1000) == "LDA #$2A");

    // A style set with setDasmStyle() is used by all calls
    cpu.setDasmStyle(dec);
    CHECK(cpu.disassemble("%p %i", 0x1002) == text);
    CHECK(cpu.disassemble("%i", 0x1000, DasmStyle::hex()) == "LDA #$2A");
}

TEST_CASE("Invalid styles are rejected")
{
    DasmCPU cpu;

    auto bad = DasmStyle::hex();
    bad.instr.radix = 8;
    CHECK_THROWS_AS(cpu.setDasmStyle(bad), std::runtime_error);
    CHECK_THROWS_AS(cpu.disassemble("%i", 0x1000, bad), std::runtime_error);

    bad = DasmStyle::hex();
    bad.data.prefix = nullptr;
    CHECK_THROWS_AS(cpu.setDasmStyle(bad), std::runtime_error);

    // The old style is kept
    CHECK(cpu.disassemble("%i", 0x1000) == "LDA #$2A");
}

TEST_CASE("Labels from the symbol table")
{
    DasmCPU cpu;
    cpu.symbolTable.symbols.parse("id=0,name=\"loop\",val=0x1000");

    CHECK(cpu.disassemble("%i", 0x1005) == "BNE loop");
    CHECK(cpu.disassemble("%l", 0x1000).find("loop:") != std::string::npos);
    CHECK(cpu.disassemble("%l", 0x1002).find_first_not_of(' ') == std::string::npos);
}

TEST_CASE("Recorded instructions are disassembled with the recorded state")
{
    TestCPU cpu;
    cpu.setDasmStyle(DasmStyle::hex());
    cpu.debugger.enableLogging();
    cpu.boot({ 0xA9, 0x2A, 0xEA });     // LDA #$2A, NOP
    cpu.execute();
    cpu.execute();

    REQUIRE(cpu.debugger.loggedInstructions() == 2);

    // The memory has changed since then
    cpu.ram[0x0200] = 0xEA;

    int len = 0;
    CHECK(cpu.debugger.disassembleRecorded("%p %i", 0, &len) == "$0200 LDA #$2A");
    CHECK(len == 2);
    CHECK(cpu.debugger.disassembleRecorded("%a", 1) == "$2A");
}

TEST_CASE("Code ranges")
{
    DasmCPU cpu;
    std::stringstream ss;
    cpu.debugger.disassembleRange(ss, 0x1000, 3, "%p %i");

    std::string line;
    std::vector<std::string> lines;
    while (std::getline(ss, line)) lines.push_back(line);

    REQUIRE(lines.size() == 3);
    CHECK(lines[0].find("$1000 LDA #$2A") != std::string::npos);
    CHECK(lines[1].find("$1002 STA $C000,X") != std::string::npos);
    CHECK(lines[2].find("$1005 BNE $1000") != std::string::npos);
}

TEST_SUITE_END();

}
