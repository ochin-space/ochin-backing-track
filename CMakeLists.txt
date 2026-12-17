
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


target_include_directories(ochin_backing_track PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

find_path(LV2_INCLUDE_DIR lv2/core/lv2.h)
if(NOT LV2_INCLUDE_DIR)
    message(FATAL_ERROR "Install LV2 development headers (lv2-dev)")
endif()
target_include_directories(ochin_backing_track PRIVATE "${LV2_INCLUDE_DIR}")

set(bundle "${CMAKE_CURRENT_BINARY_DIR}/ochin_backing_track.lv2")
set(bass "${bundle}/samples/bass")
set(freepats "samples/bass/freepats")
set(meatbass "samples/bass/meatbass")
add_custom_target(bundle_lv2 ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory "${bundle}/patterns/bass/rock"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE:ochin_backing_track>" manifest.ttl plugin.ttl
        samples/DRS-Kit-LICENSE.txt "${bundle}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory patterns "${bundle}/patterns"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${freepats}/converted" "${bass}"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${meatbass}/converted/upright_pcm16" "${bass}/upright"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${meatbass}/LICENSE" "${meatbass}/readme.txt" "${bass}/upright"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    DEPENDS ochin_backing_track
    VERBATIM
)
foreach(style finger pick)
    file(GLOB docs "${CMAKE_CURRENT_SOURCE_DIR}/${freepats}/extracted/${style}/*/*.txt")
    add_custom_command(TARGET bundle_lv2 POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${docs} "${bass}/${style}"
        VERBATIM)
endforeach()
install(DIRECTORY "${bundle}" DESTINATION lib/lv2)

include(CTest)
if(BUILD_TESTING)
    add_executable(test_meter tests/test_meter.cpp)
    target_include_directories(test_meter PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
    add_test(NAME meter COMMAND test_meter "${bundle}/patterns")
    add_executable(test_midi tests/test_midi.cpp)
    target_include_directories(test_midi PRIVATE "${LV2_INCLUDE_DIR}")
    target_link_libraries(test_midi PRIVATE ${CMAKE_DL_LIBS})
    add_dependencies(test_midi bundle_lv2)
    add_test(NAME midi COMMAND test_midi "${bundle}/")
    add_executable(test_bundle tests/test_bundle.cpp)
    target_include_directories(test_bundle PRIVATE "${LV2_INCLUDE_DIR}")
    target_link_libraries(test_bundle PRIVATE ${CMAKE_DL_LIBS})
    add_dependencies(test_bundle bundle_lv2)
    add_test(NAME playback COMMAND test_bundle "${bundle}/")
    add_executable(test_samples tests/test_samples.cpp)
    add_test(NAME samples COMMAND test_samples)
    add_test(NAME metadata COMMAND ${CMAKE_COMMAND} -E compare_files
        "${CMAKE_CURRENT_SOURCE_DIR}/plugin.ttl" "${bundle}/plugin.ttl")
endif()
