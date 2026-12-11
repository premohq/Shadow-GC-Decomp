// Boost 1.32 compiler configuration for the PC build (selected by pc/include/port/prelude.h).
//
// The vendored Boost only carries the Metrowerks configuration. clang-cl identifies itself as
// MSVC, for which Boost would look for config/compiler/visualc.hpp; this replaces it. Modern
// clang supports everything Boost 1.32 tests for, so nothing is switched off.
//
// The platform configuration stays off (BOOST_NO_PLATFORM_CONFIG in prelude.h) as on the
// GameCube, which leaves BOOST_HAS_THREADS undefined: shared_ptr's count is a plain integer with
// no mutex, the layout the game's structures are built around.
#define BOOST_COMPILER "clang-cl (Shadow the Hedgehog PC port)"
#define BOOST_DISABLE_THREADS
#define BOOST_NO_STD_LOCALE
// long long, as the Metrowerks configuration has it.
#ifndef BOOST_HAS_LONG_LONG
#define BOOST_HAS_LONG_LONG
#endif
// The game is built without exceptions: boost calls the program's throw_exception
// (Game/BoostThrowException.cpp), which does nothing.
#define BOOST_NO_EXCEPTIONS
