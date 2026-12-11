add_library(port_platform STATIC
    crash.cpp
    log.cpp
    runtime.cpp)
target_link_libraries(port_platform PUBLIC port_common)
port_sdk_module(port_platform)
# runtime.cpp is the C++ ABI support of the game's units, so it is compiled for their ABI.
set_source_files_properties(runtime.cpp PROPERTIES COMPILE_OPTIONS
    "--target=i686-pc-windows-itanium;/GR;/EHs-c-;/Zc:threadSafeInit-;/GS-")
