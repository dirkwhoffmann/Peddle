# -----------------------------------------------------------------------------
# This file is part of Peddle - A MOS 65xx CPU emulator
#
# Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
# Published under the terms of the MIT License
# -----------------------------------------------------------------------------

# Third-party code that is used by the tests

#
# perfect6502 (transistor-level simulation of the NMOS 6502)
#
# The simulator is MIT licensed, but the netlist (netlist_6502.h) is licensed
# under CC BY-NC-SA 3.0. Every program linking this library is restricted to
# non-commercial use. See Tests/README.md.
#

add_library(perfect6502 STATIC
    perfect6502/perfect6502.c
    perfect6502/netlist_sim.c)

target_include_directories(perfect6502 PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/perfect6502)

# Warnings in third-party code are not ours to fix
if(MSVC)
    target_compile_options(perfect6502 PRIVATE /w)
else()
    target_compile_options(perfect6502 PRIVATE -w)
endif()
