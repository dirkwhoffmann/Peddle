#!/usr/bin/env python3
"""Doxygen input filter (see FILTER_PATTERNS in the Doxyfile).

PeddleInterface.h is included inside the class body of Peddle. Doxygen doesn't
follow this include, so the filter replaces the include directive with the
content of the file. Other files are passed through unchanged.

Usage: inline_interface.py <header>
"""
import sys
from pathlib import Path

path = Path(sys.argv[1])
text = path.read_text()
if path.name == "Peddle.h":
    interface = (path.parent / "PeddleInterface.h").read_text()
    text = text.replace('#include "PeddleInterface.h"', interface, 1)
sys.stdout.write(text)
