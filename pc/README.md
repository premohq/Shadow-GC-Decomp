# Shadow the Hedgehog: PC port (work in progress)

A native Windows build of the decompiled GameCube game. It is at stage 1 of
[the roadmap](ROADMAP.md): the toolchain, the host program and the compile tracker are in place;
the game itself does not run yet. Progress: [STATUS.md](STATUS.md).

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

## Layout

| Path | What |
| ---- | ---- |
| `build.ps1` | toolchain setup and build |
| `CMakeLists.txt` | the PC build |
| `cmake/units.cmake` | units the port keeps and the ones it replaces (generated) |
| `cmake/flags.txt` | clang-cl flags for the decomp's units |
| `include/pc/compat.h` | Metrowerks compatibility, force-included in every unit |
| `platform/` | host replacements for the Dolphin SDK |
| `host/` | the program: window, settings, main loop |
| `tools/` | unit list and compile tracker |

PC-only changes in `src/` go under `#ifdef TARGET_PC`, so the GameCube build still matches.
