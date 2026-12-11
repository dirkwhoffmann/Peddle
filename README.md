<p align="center">
  <a href = "https://dirkwhoffmann.github.io/Peddle"><img src="https://dirkwhoffmann.github.io/Peddle/images/redirect2.png"></a>
</p>

## Repository layout

| Folder | Content |
|--------|---------|
| `Peddle/` | The CPU core. This is the only folder you need to use Peddle in your own project. |
| `main.cpp` | A small example program that shows how to use Peddle. |
| `Tests/` | All tests and test tools. See `Tests/README.md`. |
| `Manual/` | Sources of the manual: guides (Markdown) and the API reference (Doxygen, moxygen, VitePress). Run `make` inside the folder to build it. |
| `Peddle.xcodeproj` | Xcode project for the example and the test tools. |

## License

Peddle is published under the terms of the MIT License (see `LICENSE`).

The test tools `Tests/UnitNetlist/unitnetlist` and `Tests/Random/randomperfect6502`
link the perfect6502 netlist, which is licensed under CC BY-NC-SA 3.0. They may
therefore only be used for non-commercial purposes. The restriction doesn't apply
to Peddle itself. See `Tests/README.md` for details.
