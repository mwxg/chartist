# Chartist

Chartist is a C++ desktop app in development that reconstructs a still image by layering colored characters on a canvas. Inspired by Geometrize, it will build the approximation one glyph at a time and update the preview after each placement so you can watch the image take shape. Each glyph can have its own position, size, and rotation, and glyphs can overlap.

The first implementation will use Latin letters and special characters such as punctuation and symbols. Additional character sets are planned for later.

## Project status

The current prototype opens a Qt window with an ASCII preview placeholder from the earlier project concept. Image loading, glyph placement, and the progressive preview are planned features. The project uses C++20, Qt 6 Widgets, and CMake, with Windows and MSVC 2022 x64 as the initial development target.

## How reconstruction will work

1. Load a target image and start with a blank canvas of the same size.
2. Rasterize font glyphs into reusable alpha masks that describe how much of each pixel a glyph covers.
3. Generate candidate placements and use hill climbing to refine them. Test changes to the character, position, size, and rotation, and fit the candidate's color to the target pixels it covers.
4. Score each candidate by how much it reduces the squared color error in the pixels it affects.
5. Blend the best candidate into the canvas if it improves the match, refresh the preview, and repeat until the character limit is reached or the search finds no improvement.

Caching glyph masks avoids repeated font rasterization. Scoring only affected pixels and compositing into a persistent image buffer lets Chartist build on previous placements without redrawing them at each step. Implementing the optimizer and pixel compositing in C++ is part of the learning goal for the project.

## Build and run on Windows

Install Visual Studio 2022 with the **Desktop development with C++** workload, CMake 3.24 or later, and the Qt 6 **MSVC 2022 64-bit** desktop package. The supplied preset uses `C:/Qt/6.12.1/msvc2022_64`. If Qt is installed elsewhere, create a local configure preset in `CMakeUserPresets.json` that inherits from `windows-msvc` and overrides `CMAKE_PREFIX_PATH`, along with a Debug build preset that uses your local configure preset.

With the supplied presets, run these commands from the repository root in PowerShell.

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-debug
.\build\windows-msvc\Debug\chartist.exe
```

In VS Code with CMake Tools, select the `windows-msvc` configure preset and the `windows-debug` build preset, then build and run the `chartist` target. If IntelliSense reports missing Qt headers, run **CMake: Configure** from the Command Palette.
