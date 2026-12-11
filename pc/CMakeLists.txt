# Shadow the Hedgehog PC port. Build with pc/build.ps1 (it sets up the 32-bit clang-cl toolchain).
#
# Layout (ROADMAP.md, "Framework"): one library per module, named port_<module>.
#   include/port/   prelude.h, force-included in every decomp unit and SDK module
#   src/app         the program: entry point, settings, startup
#   src/audio       AX, AI, DSP, AXFX, MIX; CRI audio and movies                 (to come)
#   src/disc        the disc image and the SDK's DVD functions
#   src/gfx         the GPU device the RenderWare driver draws with             (to come)
#   src/input       PAD, SI: gamepads, keyboard, bindings, rumble                (to come)
#   src/platform    OS, VI, MTX, the MSL and C++ runtimes, logging
#   src/rw          the PC RenderWare driver                                     (to come)
#   src/save        CARD: the save file                                          (to come)
#   src/skeleton    the frame loop around the game                               (to come)
cmake_minimum_required(VERSION 3.25)

set(CMAKE_C_COMPILER_TARGET i686-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET i686-pc-windows-msvc)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(ShadowPC LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The PC port is 32-bit for now (see pc/include/port/prelude.h). Build with pc/build.ps1.")
endif()

get_filename_component(SHADOW_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
set(PORT_PRELUDE ${CMAKE_CURRENT_SOURCE_DIR}/include/port/prelude.h)

# ---- Third-party ------------------------------------------------------------------------------

include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.22
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(SDL3)

# ---- The decomp's units -----------------------------------------------------------------------

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/units.cmake)
set(PC_ALL_UNITS ${PC_GAME_UNITS} ${PC_CRI_UNITS} ${PC_RW_UNITS})
list(LENGTH PC_ALL_UNITS PC_UNITS_TOTAL)

# Units known to compile (written by pc/tools/port_status.py). They are built into shadow_game so
# a regression shows up in the normal build; the executable links them once the platform layer
# provides what they call (pc/ROADMAP.md, stage 2).
set(PC_COMPILING_UNITS "")
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiling_units.cmake)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/compiling_units.cmake)
endif()
list(LENGTH PC_COMPILING_UNITS PC_UNITS_COMPILING)

# Flags shared with port_status.py.
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/cmake/flags.txt _flag_lines)
set(_group common)
set(PC_FLAGS_common "")
set(PC_FLAGS_c "")
set(PC_FLAGS_cxx "")
foreach(_line IN LISTS _flag_lines)
    string(STRIP "${_line}" _line)
    if(_line STREQUAL "" OR _line MATCHES "^#")
        continue()
    elseif(_line MATCHES "^\\[(.+)\\]$")
        set(_group ${CMAKE_MATCH_1})
    else()
        string(REPLACE "\${ROOT}" "${SHADOW_ROOT}" _line "${_line}")
        if(NOT _line MATCHES "^/T[CP]$")  # CMake picks the language itself
            list(APPEND PC_FLAGS_${_group} "${_line}")
        endif()
    endif()
endforeach()

if(PC_COMPILING_UNITS)
    list(TRANSFORM PC_COMPILING_UNITS PREPEND "${SHADOW_ROOT}/")
    add_library(shadow_game STATIC ${PC_COMPILING_UNITS})
    target_compile_options(shadow_game PRIVATE
        ${PC_FLAGS_common}
        $<$<COMPILE_LANGUAGE:C>:${PC_FLAGS_c}>
        $<$<COMPILE_LANGUAGE:CXX>:${PC_FLAGS_cxx}>)
    # The decomp units pick their own language level (flags.txt); drop CMake's.
    set_target_properties(shadow_game PROPERTIES CXX_STANDARD 14 C_STANDARD 90 C_EXTENSIONS ON)
endif()

# ---- The port's modules ----------------------------------------------------------------------

# What every module shares: its headers by module path ("disc/dvd.h").
add_library(port_common INTERFACE)
target_include_directories(port_common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/include)
# Frame pointers, so crash reports (src/platform/crash.cpp) can walk the stack.
target_compile_options(port_common INTERFACE /Oy-)
target_compile_definitions(port_common INTERFACE _CRT_SECURE_NO_WARNINGS)

add_subdirectory(src)
