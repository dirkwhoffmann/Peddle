# -----------------------------------------------------------------------------
# This file is part of Peddle - A MOS 65xx CPU emulator
#
# Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
# Published under the terms of the MIT License
# -----------------------------------------------------------------------------

# Unit tests (doctest). All tests are compiled into a single executable.
#
# Examples:
#   unit                    Run everything
#   unit -ts="Interrupts"   Run a test suite
#   unit -ltc               List all test cases
#
# Unlike the netlist tests (UnitNetlist/), the executable doesn't link the
# perfect6502 netlist and is MIT licensed as a whole.

# Include the standard headers instead of forward declaring std types, which
# newer MSVC versions reject (C5285)
add_compile_definitions(DOCTEST_CONFIG_USE_STD_HEADERS)

# The tests compile Peddle themselves to enable the PC notification
set(PEDDLE_DIR ${CMAKE_SOURCE_DIR}/Peddle)

add_executable(unit

main.cpp
ResetTests.cpp
ExecutionTests.cpp
InterruptTests.cpp
ModelTests.cpp
DisassemblerTests.cpp
DebuggerTests.cpp
SerializationTests.cpp
NotifyTests.cpp
${PEDDLE_DIR}/Peddle.cpp
${PEDDLE_DIR}/PeddleDebugger.cpp
${PEDDLE_DIR}/PeddleDisassembler.cpp
${PEDDLE_DIR}/StrWriter.cpp
${PEDDLE_DIR}/SymbolTable.cpp

)

target_include_directories(unit PRIVATE ${PEDDLE_DIR})
target_compile_definitions(unit PRIVATE PEDDLE_EMULATE_JAM=true PEDDLE_NOTIFY_PC=true)

if(NOT MSVC)
    target_compile_options(unit PRIVATE -Wno-unused-parameter)
endif()

add_test(NAME Unit COMMAND unit)
set_tests_properties(Unit PROPERTIES LABELS unit)
