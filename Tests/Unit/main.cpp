// -----------------------------------------------------------------------------
// This file is part of Peddle - A MOS 65xx CPU emulator
//
// Copyright (C) Dirk W. Hoffmann. www.dirkwhoffmann.de
// Published under the terms of the MIT License
// -----------------------------------------------------------------------------

#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"
#include "Peddle.h"
#include <cstdio>

int main(int argc, char **argv)
{
    printf("Peddle unit tests\n");
    printf("Core under test: Peddle %s\n\n", peddle::Peddle::build().c_str());

    doctest::Context context(argc, argv);
    return context.run();
}
