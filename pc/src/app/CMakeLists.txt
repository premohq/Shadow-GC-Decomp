add_executable(ShadowPC WIN32
    entry.cpp
    settings.cpp)
target_compile_definitions(ShadowPC PRIVATE
    PC_UNITS_TOTAL=${PC_UNITS_TOTAL}
    PC_UNITS_COMPILING=${PC_UNITS_COMPILING})
target_link_libraries(ShadowPC PRIVATE port_common port_disc port_platform SDL3::SDL3-static)
# Frame pointers, so crash reports (platform/crash.cpp) can walk the stack.
target_compile_options(ShadowPC PRIVATE /Oy-)
