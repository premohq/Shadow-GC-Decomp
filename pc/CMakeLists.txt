# Shadow the Hedgehog PC port. Build with pc/build.ps1 (it sets up the 32-bit clang-cl toolchain).
cmake_minimum_required(VERSION 3.25)

set(CMAKE_C_COMPILER_TARGET i686-pc-windows-msvc)
set(CMAKE_CXX_COMPILER_TARGET i686-pc-windows-msvc)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(ShadowPC LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "The PC port is 32-bit for now (see pc/include/pc/compat.h). Build with pc/build.ps1.")
endif()

get_filename_component(SHADOW_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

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

# ---- The PC executable ------------------------------------------------------------------------

# The Dolphin SDK replacements. They use the decomp's SDK headers (include/dolphin) for the
# structure layouts the game shares with them, with the host's C++ library.
add_library(pc_platform STATIC
    platform/disc.cpp
    platform/dvd.cpp)
target_include_directories(pc_platform PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} PRIVATE ${SHADOW_ROOT}/include)
target_compile_options(pc_platform PRIVATE /FI${CMAKE_CURRENT_SOURCE_DIR}/include/pc/compat.h)
target_compile_definitions(pc_platform PRIVATE _CRT_SECURE_NO_WARNINGS)

add_executable(ShadowPC WIN32
    host/main.cpp
    host/config.cpp)
target_include_directories(ShadowPC PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/host)
target_compile_definitions(ShadowPC PRIVATE
    PC_UNITS_TOTAL=${PC_UNITS_TOTAL}
    PC_UNITS_COMPILING=${PC_UNITS_COMPILING}
    _CRT_SECURE_NO_WARNINGS)
target_link_libraries(ShadowPC PRIVATE pc_platform SDL3::SDL3-static)
set_target_properties(ShadowPC PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
