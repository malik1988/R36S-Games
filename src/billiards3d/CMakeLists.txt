cmake_minimum_required(VERSION 3.20)
project(r36s_billiards3d VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 CONFIG QUIET)
if(NOT SDL2_FOUND)
    find_package(SDL2 REQUIRED)
endif()

set(BILLIARDS_SOURCES
    src/main.cpp
    src/billiards.cpp
    src/renderer.cpp
    src/input.cpp
    src/audio.cpp
)

add_executable(billiards3d ${BILLIARDS_SOURCES})
target_include_directories(billiards3d PRIVATE src)

if(TARGET SDL2::SDL2)
    target_link_libraries(billiards3d PRIVATE SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
    target_link_libraries(billiards3d PRIVATE SDL2::SDL2-static)
else()
    target_include_directories(billiards3d PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(billiards3d PRIVATE ${SDL2_LIBRARIES})
endif()

if(WIN32)
    target_compile_definitions(billiards3d PRIVATE SDL_MAIN_HANDLED _CRT_SECURE_NO_WARNINGS)
endif()

if(MSVC)
    target_compile_options(billiards3d PRIVATE /W3)
else()
    target_compile_options(billiards3d PRIVATE -Wall -Wextra)
endif()

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set_target_properties(billiards3d PROPERTIES OUTPUT_NAME "billiards3d.aarch64")
endif()
