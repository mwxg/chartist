# Chartist

Chartist is a desktop app in development for turning images, animated GIFs, and videos into ASCII art. It converts each image or frame into a grid of characters, using lighter and denser characters to represent different shades.

## Planned features

- Open a still image and preview the ASCII result as you adjust the output width.
- Save still-image conversions as plain text.
- Convert animated GIFs and videos frame by frame for animated ASCII playback.

## Development

Chartist is planned as a C++20 application using Qt 6 Widgets for the desktop interface and CMake for builds. The initial development target is Windows with MSVC 2022 x64.

The first milestone is a working still-image converter with a live preview and text export. GIF and video support will follow.

## Build and run on Windows

Install Visual Studio 2022 with **Desktop development with C++**, CMake 3.24 or later, and the Qt 6 **MSVC 2022 64-bit** desktop package. The supplied preset uses `C:/Qt/6.12.1/msvc2022_64`. If your Qt path differs, create a local `CMakeUserPresets.json` preset that inherits from `windows-msvc` and overrides `CMAKE_PREFIX_PATH`.

In VS Code with CMake Tools, open the repository and select the `windows-msvc` configure preset and `windows-debug` build preset. Build, then run the `chartist` target. From PowerShell in the repository root, the equivalent commands are

```powershell
cmake --preset windows-msvc
cmake --build --preset windows-debug
.\build\windows-msvc\Debug\chartist.exe
```

The starter window shows a placeholder for the ASCII preview.

VS Code gets the Qt and MSVC include paths from CMake Tools. If IntelliSense reports missing headers on first open, select the `windows-msvc` configure preset and run **CMake: Configure** from the Command Palette.
