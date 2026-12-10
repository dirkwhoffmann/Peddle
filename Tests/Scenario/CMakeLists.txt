# -----------------------------------------------------------------------------
# This file is part of Peddle - A MOS 65xx CPU emulator
#
# Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
# Published under the terms of the MIT License
# -----------------------------------------------------------------------------

# Deterministic scenario tests: Peddle vs. perfect6502
#
# The executables are restricted to non-commercial use, because they link the
# perfect6502 netlist (CC BY-NC-SA 3.0). See Tests/README.md.

set(PEDDLE_DIR ${CMAKE_SOURCE_DIR}/Peddle)

add_executable(nmiperfect6502

NmiPerfect6502.cpp
${PEDDLE_DIR}/Peddle.cpp
${PEDDLE_DIR}/PeddleDebugger.cpp
${PEDDLE_DIR}/PeddleDisassembler.cpp
${PEDDLE_DIR}/StrWriter.cpp
${PEDDLE_DIR}/SymbolTable.cpp

)

target_include_directories(nmiperfect6502 PRIVATE ${PEDDLE_DIR})
target_link_libraries(nmiperfect6502 perfect6502)

if(NOT MSVC)
    target_compile_options(nmiperfect6502 PRIVATE -Wno-unused-parameter)
endif()

add_test(NAME NmiPerfect6502 COMMAND nmiperfect6502)
set_tests_properties(NmiPerfect6502 PROPERTIES LABELS scenario)
