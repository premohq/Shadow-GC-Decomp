# PC port roadmap

The decomp matches retail at 100%, but it is GameCube code: it talks to the Dolphin SDK (GX
graphics, DVD, OS threads and alarms, PAD, AX audio, CARD), reads big-endian data straight off
the disc and lays its structures out for 32-bit pointers. The port keeps the game's own code
(`src/Game`, `src/CRI`, `src/RenderWare`) and replaces everything under it with host code in
`pc/`. The GameCube build is never affected: PC-only changes in `src/` are guarded by
`TARGET_PC`, which MWCC never defines, and `ninja` must keep ending in `main.dol: OK`.

## Framework

The port is organised the way Black Arms Decompiled, 2Balanced's own PC port of this decomp, is
organised: the same modules with the same responsibilities, one library per module. Its layout is
the framework; the code is written here (no code is taken from that port, which has no published
source).

| Module | Library | Replaces / provides |
| ------ | ------- | ------------------- |
| `include/port/` | (headers) | `prelude.h`, force-included in every decomp unit: Metrowerks intrinsics, PC-only macros |
| `src/app` | `ShadowPC.exe` | entry point, settings (`config.ini`), startup, disc choice |
| `src/platform` | `port_platform` | OS (threads, time, alarms, arena), VI, MTX, MSL and C++ runtime, logging, crash reports |
| `src/disc` | `port_disc` | the disc image (ISO/GCM or extracted folder) and the SDK's DVD functions |
| `src/input` | `port_input` | PAD / SI: gamepads and keyboard, bindings, rumble |
| `src/audio` | `port_audio` | AX / AI / DSP / AXFX / MIX: mixer and output; CRI audio and movies (`cri/`) |
| `src/gfx` | `port_gfx` | the GPU device (SDL3 GPU: Direct3D 12 / Vulkan) |
| `src/rw` | `port_rw` | the PC RenderWare driver: device, rasters, textures, Im2D/Im3D, skin, PTank, delta morph, MatFX |
| `src/save` | `port_save` | CARD: the save file |
| `src/skeleton` | `port_skeleton` | the frame loop around the game: pacing, pause on focus loss |

Done today: `app`, `disc`, and the logging, crash report and C++ runtime parts of `platform`
(a crash prints the exception, its message and the stack as `ShadowPC.exe+offset` lines, which
`llvm-symbolizer --obj=ShadowPC.exe --relative-address` turns into source lines). The rest are the
stages below. What this port adds on top of that layout is stage 6: widescreen, resolution and
UI scaling, and a settings menu.

## Stage 1: toolchain and host shell (done)

`ShadowPC.exe` builds, opens its window, and reads the USA disc (`GUPE8P` rev 0: 3,479 files,
1.29 GB) from an ISO or an extracted folder.

- `pc/build.ps1`: finds Visual Studio 2022 Build Tools, loads the x86 environment, builds with
  CMake + Ninja + clang-cl into `build/pc`. `-Status` refreshes `pc/STATUS.md`, `-Link`
  refreshes `pc/LINK.md`.
- `pc/tools/gen_units.py`: the unit list, read from `configure.py`.
- `pc/tools/port_status.py`: compiles every unit on its own and writes `pc/STATUS.md`.
- `pc/include/port/prelude.h`: Metrowerks intrinsics (`__fabs`, `__frsqrte`, `__cntlzw`,
  `__lwbrx`, cache ops, `__memcpy`) and the GameCube clock rates for the host.
- `pc/src/disc`: reads the game's files from a raw ISO/GCM or a Dolphin-extracted folder,
  with the SDK's entry numbering (`disc_image.cpp`), and the SDK's DVD functions over it (`dvd.cpp`).
- `pc/src/app`: SDL3 window, `%APPDATA%\ShadowPC\config.ini`, drag-and-drop disc check (GUPE8P),
  aspect-ratio viewport. `--disc-info` lists the disc; `--screenshot <file.bmp>` renders one
  frame and exits.

## Stage 2: every unit compiles (done)

All 1,201 units of game, CRI and RenderWare code compile ([STATUS.md](STATUS.md)), and with every
`TARGET_PC` change in place the GameCube build still ends in `main.dol: OK` (SHA-1
`118ef49ebd45b371b6f514e0e1b6d1ba7cf12904`, 100% matched).

**The C++ ABI.** The game units are compiled for `i686-pc-windows-itanium` (`pc/cmake/flags.txt`):
the Itanium C++ ABI on the Windows C runtime, with clang's Microsoft compatibility mode for the
front end. The decomp declares the same function or variable differently in different units
(other return types, `Unk...` stand-in types, data declared as C++ and defined in C); MWCC's
names leave those differences out, and so do Itanium's, while Microsoft's encode them. With the
Microsoft ABI the first link was missing 928 symbols; with Itanium, 496. Its support library is
`pc/src/platform/runtime.cpp` (type_info classes, `__dynamic_cast`, which about 110 units use, new and
delete), and MSL's `<typeinfo>` declares the Itanium record on PC. Every struct is returned
through a hidden first argument (`-fpcc-struct-return`), as on PowerPC, so the decomp's
`void fn(T *out, ...)` and `T fn(...)` declarations of one function agree. The port's own modules
are compiled without it, because the Microsoft C++ library and SDL return small structs in
registers; the SDK functions the game calls return no structs, so the two sides still agree.

**What changed in `src/` and `include/`** (all under `TARGET_PC`, so MWCC sees the original text):

- Host `size_t`; `mw_size_t` (MWCC's `unsigned long`) for `operator new` overloads and the
  game's own `memset` declarations.
- `PC_REF_CAST` / `PC_REINTERPRET_REF` for casts of temporaries to references (25 units).
- `ALIAS_EXTERN_C ... ALIAS_OF(name)` for a second declaration of a function under another
  signature in its own namespace (`ret::` and the like).
- Explicit specializations moved ahead of first use (`Game/CsdScene.h`), the debug-string slot
  of `CharCommand` declared `std::string` everywhere, `shared_ptr<void>`'s reference type,
  switch cases given scopes, host `<stdarg.h>` where units define their own `va_list`.
- `SIZE_ASSERT` skips polymorphic classes (class layout, below).
- **Assembly.** Quantisation-register and cache-control asm has nothing to do on PC (the HID2
  read returns 0, so the MPEG library's locked-cache paths are off); the Sofdec timer reads the
  OS time base; `RwMatrix`/`RwV3d` have C versions. 37 large routines are placeholders that log
  their first call (`PC_NOT_PORTED`): the Sofdec video decoder (`dct`, `mpv_idct`, `mpv_mc`,
  `mpv_mc2`, `cftcnv`) and RenderWare's GameCube pipelines (skinning, delta morphs,
  interpolation, multitexture, PTank particles). They are not translated one for one: stage 3
  replaces both layers (below).
- GX FIFO writes go through `GX_WRITE_*`, which on PC call `GXPcFifoWrite*`.

**Class layout.** MWCC puts a class's vtable pointer after the data members declared before its
first virtual function, and lays out virtual bases its own way; clang puts the vtable pointer
first. Polymorphic classes therefore have other sizes and offsets on PC. That is harmless while
code reaches members by name, which nearly all of it does: only about 18 raw byte-offset
accesses were found (10 game files). They need fixing before those functions run, and any
polymorphic class that maps onto file data needs a loader.

## Stage 3: it links

`pc\build.ps1 -Link` links every unit whole and writes [LINK.md](LINK.md), tracing each missing
symbol to the GameCube unit that defines it. Today: **496 undefined symbols, 33 duplicates.**

| Missing | Count | Work |
| ------- | ----: | ---- |
| SDK | 233 | the modules (table below): GX 106, OS 45, AX 16, CARD 16, AXFX 13, VI 12, MIX 8, PAD 6, AR 5, MTX 4, AI 1, SI 1 |
| Game names | 211 | 64 calls by MWCC-mangled C name (`__ct__22UnkAdbManager_80013BC4Fv`) and 144 methods the decomp *defines* as C functions under their MWCC names (`vfStat_0x10__Q27BkChaos7BkChaosFv`): a generated alias table between MWCC and Itanium names |
| MSL runtime | 35 | host C runtime or small shims |
| Other | 17 | the GX FIFO hooks, template statics, a few one-offs |

The 33 duplicates are functions and vtables the decomp defines in two units from the same source
(MWCC keeps one); they are identical, so the link can keep the first.

| SDK library | Module | PC replacement |
| ----------- | ------ | -------------- |
| OS (arena, heaps, threads, alarms, time, interrupts) | `platform` | host memory arena, threads, timers (`os_thread`, `os_time`, `os_misc`) |
| MTX | `platform` | C matrix library (`mtx.c`) |
| MSL, MWCC runtime | `platform` | host C runtime and shims (`msl.c`, `runtime.cpp`: done for C++) |
| DVD | `disc` | `dvd.cpp` over `disc_image.cpp`: done (open, read, async read, directories, status, cancel; SDK and `fn_` names) |
| VI | `platform` + `skeleton` | the SDL3 window, frame pacing (`vi`, `window`, `frame_lock`) |
| PAD / SI | `input` | SDL3 gamepad + keyboard, bindings, rumble |
| CARD | `save` | save file in `%APPDATA%\ShadowPC` |
| AX / AI / DSP / AXFX / MIX | `audio` | a software mixer on SDL3 audio; CRI ADX and Sofdec glue in `audio/cri` |
| GX | `rw` + `gfx` | see below |

**Graphics: a PC RenderWare driver, not GX emulation.** Nearly all drawing goes through
RenderWare, whose platform layer (the GameCube "device", raster, Im2D/Im3D, and the skin,
PTank, delta-morph and multitexture pipelines) is the part written against GX, much of it in
paired-single assembly. The port replaces that layer with a RenderWare driver for a modern GPU
API (SDL3's GPU API: Direct3D 12 / Vulkan), so the game, CRI and RenderWare core code stay as
they are and the assembly placeholders above are never called. Internal resolution, widescreen
and UI scaling then live in one place, the driver. The few direct GX calls outside RenderWare get
small replacements. (Emulating GX underneath instead, with
[Aurora](https://github.com/encounter/aurora), stays a fallback.)

**Movies.** The Sofdec video decoder's assembly (module `audio`, `movie`) is replaced the same way: decode the MPEG-1
stream of the `.sfd` files with a PC decoder at the Sofdec library's interface, and keep CRI's
ADX audio.

## Stage 4: it boots

- **Byte order.** The game's own formats on the disc are big-endian and read in place: CSD
  projects (`.gncp`), set data, `.one` archives, motion and collision data. RenderWare streams
  (`.txd`, `.dff`, `.bsp`) are the exception: they are little-endian even on the GameCube disc
  (checked: `.txd` files start `16 00 00 00`), and the GameCube RenderWare code byte-swaps them
  with `__lwbrx`/`__stwbrx`, which `prelude.h` turns into plain reads. CRI's ADX/SFD decoders
  parse their formats byte by byte.
- **Bitfields.** MWCC allocates bitfields from the most significant bit; MSVC/clang from the
  least. Structures with bitfields that come from files need accessors.
- **Hardware assumptions.** The 24 MB main memory layout, OS globals read from low memory
  (`*(u32 *)0x800000F8`, the bus clock), ARAM (`AR*`).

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
- **Resolution and upscaling.** Internal resolution is a property of the RenderWare driver
  (render target size); UI upscaling falls out of rendering CSD at output resolution.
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
