add_library(port_disc STATIC
    disc_image.cpp
    dvd.cpp)
target_link_libraries(port_disc PUBLIC port_common PRIVATE port_platform)
port_sdk_module(port_disc)
