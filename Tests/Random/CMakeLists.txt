# -----------------------------------------------------------------------------
# This file is part of Peddle - A MOS 65xx CPU emulator
#
# Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
# Published under the terms of the MIT License
# -----------------------------------------------------------------------------

# Randomized test: Peddle vs. perfect6502
#
# The executable is restricted to non-commercial use, because it links the
# perfect6502 netlist (CC BY-NC-SA 3.0). See Tests/README.md.

add_executable(randomperfect6502 RandomPerfect6502.cpp)
target_link_libraries(randomperfect6502 peddle perfect6502)

if(NOT MSVC)
    target_compile_options(randomperfect6502 PRIVATE -Wno-unused-parameter)
endif()

add_test(NAME RandomPerfect6502 COMMAND randomperfect6502 --programs 20)
add_test(NAME RandomPerfect6502IRQ COMMAND randomperfect6502 --programs 20 --irq)
add_test(NAME RandomPerfect6502NMI COMMAND randomperfect6502 --programs 20 --irq --nmi)
set_tests_properties(RandomPerfect6502 RandomPerfect6502IRQ RandomPerfect6502NMI PROPERTIES LABELS random)
