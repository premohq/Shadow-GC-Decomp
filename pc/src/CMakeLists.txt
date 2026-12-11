# The port's modules (layout: pc/CMakeLists.txt).

# A module that implements Dolphin SDK functions sees the decomp's SDK headers (include/dolphin),
# for the structures it shares with the game, and the prelude, as the game's units do.
#
# The game's units return every struct through a hidden pointer (-fpcc-struct-return, flags.txt);
# the modules do not, because they call SDL and the C++ library, which return small structs in
# registers. The two only have to agree on functions the game calls, and the SDK's functions
# return scalars and pointers, not structs. An SDK function that does return a struct by value
# goes in a file of its own with that flag (set_source_files_properties), calling no library code
# that returns a struct.
function(port_sdk_module target)
    target_include_directories(${target} PRIVATE ${SHADOW_ROOT}/include)
    target_compile_options(${target} PRIVATE /FI${PORT_PRELUDE})
endfunction()

add_subdirectory(platform)
add_subdirectory(disc)
add_subdirectory(app)
