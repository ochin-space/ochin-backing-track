
cmake_minimum_required(VERSION 3.16)

project(OchinBackingTrack LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(ochin_backing_track SHARED
    src/plugin.cpp
)

target_compile_options(ochin_backing_track PRIVATE
    -O2
    -Wall
    -Wextra
    -fvisibility=hidden
)

target_link_libraries(ochin_backing_track PRIVATE m)

set_target_properties(ochin_backing_track PROPERTIES
    PREFIX ""
    OUTPUT_NAME "ochin_backing_track"
)

