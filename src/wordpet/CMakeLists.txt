cmake_minimum_required(VERSION 3.20)
project(r36s_wordpet VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 CONFIG QUIET)
if(NOT SDL2_FOUND)
    find_package(SDL2 REQUIRED)
endif()

set(WORDPET_SOURCES
    src/main.cpp
    src/game.cpp
    src/renderer.cpp
    src/wordbank.cpp
    src/audio.cpp
)

add_executable(wordpet ${WORDPET_SOURCES})
target_include_directories(wordpet PRIVATE src)

add_executable(wordpet_mp3_to_wav tools/mp3_to_wav.cpp)
target_include_directories(wordpet_mp3_to_wav PRIVATE third_party/minimp3)
if(MSVC)
    target_compile_options(wordpet_mp3_to_wav PRIVATE /W3)
else()
    target_compile_options(wordpet_mp3_to_wav PRIVATE -Wall -Wextra)
endif()

if(TARGET SDL2::SDL2)
    target_link_libraries(wordpet PRIVATE SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
    target_link_libraries(wordpet PRIVATE SDL2::SDL2-static)
else()
    target_include_directories(wordpet PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(wordpet PRIVATE ${SDL2_LIBRARIES})
endif()

if(WIN32)
    target_compile_definitions(wordpet PRIVATE SDL_MAIN_HANDLED _CRT_SECURE_NO_WARNINGS)
    if(SDL2_DIR)
        add_custom_command(TARGET wordpet POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${SDL2_DIR}/../../bin/SDL2.dll"
                    "$<TARGET_FILE_DIR:wordpet>/SDL2.dll")
    endif()
endif()

if(MSVC)
    target_compile_options(wordpet PRIVATE /W3 /utf-8)
else()
    target_compile_options(wordpet PRIVATE -Wall -Wextra)
endif()

if(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set_target_properties(wordpet PROPERTIES OUTPUT_NAME "wordpet.aarch64")
endif()
