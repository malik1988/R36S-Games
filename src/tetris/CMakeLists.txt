cmake_minimum_required(VERSION 3.20)
project(r36s_tetris VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(SDL2 CONFIG REQUIRED)

set(TETRIS_SOURCES
    src/main.c
    src/tetris.c
    src/render.c
    src/input.c
    src/audio.c
)

set(TETRIS_HEADERS
    src/tetris.h
    src/render.h
    src/input.h
    src/audio.h
    src/font.h
)

add_executable(tetris ${TETRIS_SOURCES} ${TETRIS_HEADERS})
target_include_directories(tetris PRIVATE src)
target_link_libraries(tetris PRIVATE SDL2::SDL2)

if(WIN32)
    target_compile_definitions(tetris PRIVATE SDL_MAIN_HANDLED _CRT_SECURE_NO_WARNINGS)
endif()

if(MSVC)
    target_compile_options(tetris PRIVATE /W3)
else()
    target_compile_options(tetris PRIVATE -Wall -Wextra)
endif()

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set_target_properties(tetris PROPERTIES OUTPUT_NAME "tetris.aarch64")
endif()
