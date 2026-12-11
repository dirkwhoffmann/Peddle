# -----------------------------------------------------------------------------
# This file is part of Peddle - A MOS 65xx CPU emulator
#
# Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
# Published under the terms of the MIT License
# -----------------------------------------------------------------------------

# Unit tests that compare Peddle with perfect6502 (doctest). They share main.cpp
# and doctest.h with the unit tests in Unit/.
#
# Examples:
#   unitnetlist                 Run everything
#   unitnetlist -ts="NMI"       Run a test suite
#   unitnetlist -ltc            List all test cases
#
# NOTE: The executable links the perfect6502 netlist, which is licensed under
# CC BY-NC-SA 3.0 (see Tests/README.md).

set(PEDDLE_DIR ${CMAKE_SOURCE_DIR}/Peddle)
set(UNIT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../Unit)

add_executable(unitnetlist

${UNIT_DIR}/main.cpp
NmiTests.cpp
${PEDDLE_DIR}/Peddle.cpp
${PEDDLE_DIR}/PeddleDebugger.cpp
${PEDDLE_DIR}/PeddleDisassembler.cpp
${PEDDLE_DIR}/StrWriter.cpp
${PEDDLE_DIR}/SymbolTable.cpp

)

target_include_directories(unitnetlist PRIVATE ${PEDDLE_DIR} ${UNIT_DIR})
target_compile_definitions(unitnetlist PRIVATE DOCTEST_CONFIG_USE_STD_HEADERS PEDDLE_TEST_NETLIST)
target_link_libraries(unitnetlist perfect6502)

if(NOT MSVC)
    target_compile_options(unitnetlist PRIVATE -Wno-unused-parameter)
endif()

add_test(NAME UnitNetlist COMMAND unitnetlist)
set_tests_properties(UnitNetlist PROPERTIES LABELS netlist)
