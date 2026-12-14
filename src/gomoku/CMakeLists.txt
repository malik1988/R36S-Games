cmake_minimum_required(VERSION 3.20)
project(r36s_gomoku VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 CONFIG QUIET)
if(NOT SDL2_FOUND)
    find_package(SDL2 REQUIRED)
endif()

set(GOMOKU_SOURCES
    src/main.cpp
    src/game.cpp
    src/renderer.cpp
    src/text.cpp
    src/audio.cpp
)

add_executable(gomoku ${GOMOKU_SOURCES})
target_include_directories(gomoku PRIVATE src)

if(TARGET SDL2::SDL2)
    target_link_libraries(gomoku PRIVATE SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
    target_link_libraries(gomoku PRIVATE SDL2::SDL2-static)
else()
    target_include_directories(gomoku PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(gomoku PRIVATE ${SDL2_LIBRARIES})
endif()

if(WIN32)
    target_compile_definitions(gomoku PRIVATE SDL_MAIN_HANDLED _CRT_SECURE_NO_WARNINGS)
    if(SDL2_DIR)
        add_custom_command(TARGET gomoku POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${SDL2_DIR}/../../bin/SDL2.dll"
                    "$<TARGET_FILE_DIR:gomoku>/SDL2.dll")
    endif()
endif()

if(MSVC)
    target_compile_options(gomoku PRIVATE /W3 /utf-8)
else()
    target_compile_options(gomoku PRIVATE -Wall -Wextra)
endif()

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set_target_properties(gomoku PROPERTIES OUTPUT_NAME "gomoku.aarch64")
endif()
