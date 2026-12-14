cmake_minimum_required(VERSION 3.20)
project(r36s_poker VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 CONFIG QUIET)
if(NOT SDL2_FOUND)
    find_package(SDL2 REQUIRED)
endif()

set(POKER_SOURCES
    src/main.cpp
    src/cards.cpp
    src/combo.cpp
    src/ddz.cpp
    src/sj.cpp
    src/ui.cpp
    src/text.cpp
    src/audio.cpp
    src/scale.cpp
)

add_executable(poker ${POKER_SOURCES})
target_include_directories(poker PRIVATE src)

if(TARGET SDL2::SDL2)
    target_link_libraries(poker PRIVATE SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
    target_link_libraries(poker PRIVATE SDL2::SDL2-static)
else()
    target_include_directories(poker PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(poker PRIVATE ${SDL2_LIBRARIES})
endif()

if(WIN32)
    target_compile_definitions(poker PRIVATE SDL_MAIN_HANDLED _CRT_SECURE_NO_WARNINGS)
    if(SDL2_DIR)
        add_custom_command(TARGET poker POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${SDL2_DIR}/../../bin/SDL2.dll"
                    "$<TARGET_FILE_DIR:poker>/SDL2.dll")
    endif()
endif()

if(MSVC)
    target_compile_options(poker PRIVATE /W3 /utf-8)
else()
    target_compile_options(poker PRIVATE -Wall -Wextra)
endif()

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set_target_properties(poker PROPERTIES OUTPUT_NAME "poker.aarch64")
endif()
