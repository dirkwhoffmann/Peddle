# -----------------------------------------------------------------------------
# This file is part of Peddle - A MOS 65xx CPU emulator
#
# Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
# Published under the terms of the MIT License
# -----------------------------------------------------------------------------

# Tests and test tools
#
#   Random/     randomperfect6502           Randomized tests Peddle vs. perfect6502
#   Scenario/   nmiperfect6502              Deterministic NMI tests Peddle vs. perfect6502

add_subdirectory(ThirdParty)
add_subdirectory(Random)
add_subdirectory(Scenario)
