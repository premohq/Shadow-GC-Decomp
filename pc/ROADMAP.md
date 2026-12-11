# PC port roadmap

The decomp matches retail at 100%, but it is GameCube code: it talks to the Dolphin SDK (GX
graphics, DVD, OS threads and alarms, PAD, AX audio, CARD), reads big-endian data straight off
the disc and lays its structures out for 32-bit pointers. The port keeps the game's own code
(`src/Game`, `src/CRI`, `src/RenderWare`) and replaces everything under it with host code in
`pc/`. The GameCube build is never affected: PC-only changes in `src/` are guarded by
`TARGET_PC`, which MWCC never defines, and `ninja` must keep ending in `main.dol: OK`.

## Stage 1: toolchain and host shell (done)

`ShadowPC.exe` builds, opens its window, and reads the USA disc (`GUPE8P` rev 0: 3,479 files,
1.29 GB) from an ISO or an extracted folder. 1,121 of the 1,201 units compile
([STATUS.md](STATUS.md)) and are built into `shadow_game.lib`, not yet linked. With every
`TARGET_PC` change in place the GameCube build still ends in `main.dol: OK` (SHA-1
`118ef49ebd45b371b6f514e0e1b6d1ba7cf12904`, 100% matched).

- `pc/build.ps1`: finds Visual Studio 2022 Build Tools, loads the x86 environment, builds with
  CMake + Ninja + clang-cl into `build/pc`.
- `pc/tools/gen_units.py`: the unit list, read from `configure.py`.
- `pc/tools/port_status.py`: compiles every unit on its own and writes `pc/STATUS.md`, the
  port's progress tracker.
- `pc/include/pc/compat.h`: Metrowerks intrinsics (`__fabs`, `__frsqrte`, `__cntlzw`,
  `__lwbrx`, cache ops) for the host.
- `pc/platform/disc.*`: reads the game's files from a raw ISO/GCM or a Dolphin-extracted folder,
  with the SDK's entry numbering.
- `pc/host`: SDL3 window, `%APPDATA%\ShadowPC\config.ini`, drag-and-drop disc check (GUPE8P),
  aspect-ratio viewport. `--disc-info` lists the disc; `--screenshot <file.bmp>` renders one
  frame and exits.
- Header changes, all guarded so MWCC sees the original text: `size_t` is the host's own type
  on PC (clang-cl predeclares it as `unsigned int`), `operator new` overloads take
  `new_size_t` (`u32` under MWCC), Boost uses `pc/include/pc/boost_compiler.hpp`, and
  `SIZE_ASSERT` skips polymorphic classes (below).

**Class layout.** MWCC puts a class's vtable pointer after the data members declared before its
first virtual function, and lays out virtual bases its own way; clang-cl (Microsoft ABI) puts
the vtable pointer first. Polymorphic classes therefore have other sizes and offsets on PC. That
is harmless while code reaches members by name, which nearly all of it does: only about 18
raw byte-offset accesses were found (10 game files). They need fixing before those functions
run, and any polymorphic class that maps onto file data needs a loader.

## Stage 2: every unit compiles

Drive `pc/STATUS.md` to 100% (80 units left). Known work:

- Inline PowerPC assembly in 10 CRI units (Sofdec MPEG/IDCT, `cftcnv`, `sfh_info`, `sftmr`) and
  7 RenderWare units (`RwMatrix`, `RwV3d`, skinning, morphing, PTank, multitexture): each needs
  a C version under `#ifdef TARGET_PC`.
- Units that define their own PowerPC `va_list` (`csdPlatform.cpp`, `gcaxSnd.c`,
  `PjsEventActionManager.cpp`, `lsc_api.c`, ...): use the host `<stdarg.h>` on PC.
- MWCC leniencies clang rejects: C-style casts of temporaries to references
  (`(const Vec3f &)fn()`, about 20 units), explicit specializations declared after use
  (`Game/CsdScene.h`, 10 units), a covariant `std::string` return (`Game/CharCommand.h`),
  `memset` declared with `unsigned long`.
- The GX FIFO declared at a hardware address (`GXWGFifo : 0xCC008000`, `dolphin/gx/GXPrivate.h`):
  on PC the FIFO writes go to the GX backend.
- Whatever the per-unit errors in `pc/STATUS.md` show next.

## Stage 3: it links

Link all units into `ShadowPC.exe`, with `pc/platform` providing what they call from the SDK.
The unresolved-symbol list of that link is the exact work list. About 155 SDK functions are
called directly; many are still known only by address (`fn_8037...`) and need aliases.

| SDK library | PC replacement |
| ----------- | -------------- |
| OS (arena, heaps, threads, alarms, time, interrupts) | host memory arena, threads, timers |
| DVD | `pc/platform/dvd.cpp` over `disc.*`: done (open, read, async read, directories, status, cancel; SDK and `fn_` names) |
| PAD / SI | SDL3 gamepad + keyboard |
| VI | the SDL3 window, frame pacing |
| CARD | save files in `%APPDATA%\ShadowPC` |
| AX / AI / DSP / AXFX / MIX | a software mixer on SDL3 audio |
| GX | see below |

**GX.** RenderWare's GameCube driver and the game's own 2D code call GX directly. Two options:

1. [Aurora](https://github.com/encounter/aurora): GX implemented over WebGPU (Dawn), with TEV
   shader generation. It is what the Metroid Prime and Twilight Princess decomp ports use.
   Least new code; recommended.
2. A GX layer written on `plume` (the D3D12/Vulkan abstraction ShadowRecomp renders with), to
   share ShadowRecomp's GPU backend. Much more work: plume is a low-level API and the TEV
   pipeline would have to be written from scratch.

## Stage 4: it boots

- **Byte order.** The game's own formats on the disc are big-endian and read in place: CSD
  projects (`.gncp`), set data, `.one` archives, motion and collision data. RenderWare streams
  (`.txd`, `.dff`, `.bsp`) are the exception: they are little-endian even on the GameCube disc
  (checked: `.txd` files start `16 00 00 00`), and the GameCube RenderWare code byte-swaps them
  with `__lwbrx`/`__stwbrx`, which `compat.h` turns into plain reads. CRI's ADX/SFD decoders
  parse their formats byte by byte.
- **Bitfields.** MWCC allocates bitfields from the most significant bit; MSVC/clang from the
  least. Structures with bitfields that come from files need accessors.
- **Hardware assumptions.** Locked cache, the 24 MB main memory layout, ARAM (`AR*`), FIFO
  writes (`GXWGFifo`).

## Stage 5: playable

Input, audio, saves, movies (Sofdec), full-game testing.

## Stage 6: ShadowRecomp features

[ShadowRecomp](https://github.com/FoxWorkshop/ShadowRecomp) recompiles the **Xbox** game, so its
patches hook Xbox addresses and cannot be applied to this code as they are. What carries over:

- **Widescreen HUD.** The GameCube game uses the same Chao CSD UI library and the same
  `csdFiles/<project>` scenes (`.gncp` here, `.xncp` on Xbox). ShadowRecomp's
  `patches/aspect_ratio_patches.cpp` keys its HUD layout table (about 1,000 scenes and casts:
  unstretch, align left/right/centre, maximum HUD width) by those paths, so the table and the
  scaling math can be shared nearly unchanged and applied in the decomp's CSD draw path
  (`src/Game/csdScreen.cpp`, `csdRW.cpp`). This is the largest piece of real code sharing.
- **3D widescreen.** The camera's projection (RenderWare `RwCamera` view window) is widened in
  the decomp's camera code instead of patching Xbox code.
- **Resolution and upscaling.** Internal resolution is a property of the GX backend (render
  target size); UI upscaling falls out of rendering CSD at output resolution.
- **Options menu, installer, config.** `ui/options_menu.cpp`, `ui/installer_wizard.cpp`,
  `user/config*.{h,cpp}` are ImGui code over ShadowRecomp's own video layer; they can be reused
  once the port renders through a backend that hosts ImGui.
- **High frame rate.** ShadowRecomp's fixes describe which game systems break above 60 fps;
  the fixes themselves have to be redone against the decomp's functions.

**Button prompts stay GameCube.** The game draws its prompts from the GameCube disc's own CSD
projects and textures, so they show the GameCube buttons (A, B, X, Y, Z, the C-stick, START).
Anything taken from ShadowRecomp must keep it that way:

- Its button guide and options menu (`ui/button_guide.cpp`, `ui/options_menu.cpp`) draw Xbox
  glyphs from ShadowRecompResources: replace that atlas with GameCube button glyphs.
- Its HUD layout table has Xbox-only scenes and casts (for example `Logo.xncp/XBox/...`): map
  each entry to the GameCube project (`.gncp`) and its own cast names, and drop the ones with no
  GameCube counterpart.
- Controller input maps a PC pad onto the GameCube pad (PAD library), not onto an Xbox pad, so
  prompts and actions keep the GameCube layout.

**License.** ShadowRecomp is GPL-3.0; the decomp is CC0. Any code taken from ShadowRecomp makes
the PC port (the combined program) GPL-3.0. Keep such code in its own directory
(`pc/recomp_shared/`) with its license and attribution.
