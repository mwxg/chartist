# Chartist

Chartist is a C++ desktop app that approximates a still image by layering colored glyphs. Inspired by Geometrize, it builds the reconstruction one glyph at a time and shows the result alongside the target after each placement.

The current prototype uses one glyph per reconstruction. The character is set in the source code and currently defaults to `我`. Each placement can vary in position, size, rotation, and color. Chartist uses C++20, Qt 6 Widgets, Qt Concurrent, and CMake, with Windows and MSVC 2022 x64 as the initial development target.

## Use Chartist

1. Choose **File → Open Image…** or press **Ctrl+O**. The **Target** pane displays a preview from the original image. Chartist scales its working copy down to at most 512 pixels on the longest edge, preserving the aspect ratio. The reconstruction canvas uses the working copy’s dimensions and starts with its average RGB color.
2. Use **Reconstruction → Place One Glyph** to try a single placement, or click **Start** in the sidebar to run placements automatically. **Stop** keeps the glyphs already drawn. Opening another image stops the current run and initializes a new canvas.
3. Adjust **Candidates per glyph** (default 200) to control how many random candidates each search tries before hill climbing. **Glyphs per run** (default 1,000) caps the number of successful placements after each click of **Start**. A run also stops if a search finds no improving placement. Use **Reconstruction → Settings Panel** to show or hide the sidebar.

## How reconstruction works

1. Qt rasterizes the glyph into reusable alpha masks at font sizes from 4 to 256 pixels. An automatic run builds the masks once and reuses them across placements.
2. Each candidate picks a random mask, rotates it by an integer angle from 0° through 359°, and samples a position using the rotated mask’s dimensions.
3. Chartist fits a single RGB color to the pixels under the rotated mask. The fit accounts for the current canvas color and how much of each pixel the glyph covers. The scorer measures how much the placement would reduce squared RGB error.
4. Hill climbing refines the best sampled position with progressively smaller moves, refitting the color at each position. If the final score is positive, Chartist blends the glyph into the canvas.

Manual and automatic placement both run the search on a background thread. The UI applies one result at a time and refreshes the preview before an automatic run schedules its next placement.

## Build and run on Windows

Install Visual Studio 2022 with the **Desktop development with C++** workload, CMake 3.24 or later, and the Qt 6 **MSVC 2022 64-bit** desktop package. The supplied preset uses `C:/Qt/6.12.1/msvc2022_64`. If Qt is installed elsewhere, create a local configure preset in `CMakeUserPresets.json` that inherits from `windows-msvc` and overrides `CMAKE_PREFIX_PATH`, along with a Debug build preset that uses your local configure preset.

With the supplied presets, run these commands from the repository root in PowerShell.

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-debug
.\build\windows-msvc\Debug\chartist.exe
```

In VS Code with CMake Tools, select the `windows-msvc` configure preset and the `windows-debug` build preset, then build and run the `chartist` target. If IntelliSense reports missing Qt headers, run **CMake: Configure** from the Command Palette.
