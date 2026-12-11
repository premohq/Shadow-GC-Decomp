# Shadow the Hedgehog: PC port (work in progress)

A native Windows build of the decompiled GameCube game. It is at stage 3 of
[the roadmap](ROADMAP.md): every unit of game code compiles for PC, and the link report lists
what the port still has to provide; the game itself does not run yet. Progress:
[STATUS.md](STATUS.md) (compiling) and [LINK.md](LINK.md) (linking).

## Requirements

- Windows 10/11
- [Visual Studio 2022 Build Tools](https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio-2022)
  with the *Desktop development with C++* workload, *C++ Clang tools for Windows* and *C++ CMake
  tools for Windows*. In one command:

  ```powershell
  winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--quiet --wait --norestart --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --add Microsoft.VisualStudio.Component.VC.Llvm.Clang --add Microsoft.VisualStudio.Component.VC.Llvm.ClangToolset --add Microsoft.VisualStudio.Component.VC.CMake.Project"
  ```

- Python 3.10+
- Your own copy of *Shadow the Hedgehog* for GameCube, USA (`GUPE8P`), as a raw disc image
  (`.iso`/`.gcm`) or extracted with Dolphin. Compressed images (`.rvz`, `.gcz`, ...) need
  converting to ISO first.

## Building

From the repository root, in PowerShell:

```powershell
pc\build.ps1
```

The executable is `build\pc\bin\ShadowPC.exe`. Run it and drop the disc image onto the window,
or pass it: `ShadowPC.exe --disc path\to\game.iso`. Settings are kept in
`%APPDATA%\ShadowPC\config.ini`.

To refresh the compile tracker after changing code:

```powershell
pc\build.ps1 -Status
```

To build and refresh the link report:

```powershell
pc\build.ps1 -Link
```

## Layout

The modules follow Black Arms Decompiled's layout ([ROADMAP.md](ROADMAP.md#framework)).

| Path | What |
| ---- | ---- |
| `build.ps1` | toolchain setup and build |
| `CMakeLists.txt` | the PC build; `src/*/CMakeLists.txt`, one library per module |
| `cmake/units.cmake` | units the port keeps and the ones it replaces (generated) |
| `cmake/flags.txt` | clang-cl flags for the decomp's units |
| `include/port/prelude.h` | Metrowerks compatibility, force-included in every unit |
| `src/app/` | the program: entry point, settings, startup |
| `src/platform/` | OS, VI, MTX, the MSL and C++ runtimes, logging, crash reports |
| `src/disc/` | the disc image and the SDK's DVD functions |
| `src/input/`, `audio/`, `gfx/`, `rw/`, `save/`, `skeleton/` | to come (roadmap) |
| `tools/` | unit list, compile tracker, link report |

PC-only changes in `src/` go under `#ifdef TARGET_PC`, so the GameCube build still matches.
