cmake_minimum_required(VERSION 3.10)

project(chiptune_synth VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_executable(chiptune_synth
    src/main.c
    src/oscillator.c
    src/envelope.c
    src/voice.c
    src/synth.c
    src/effects.c
    src/preset.c
)

target_include_directories(chiptune_synth PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
    target_compile_options(chiptune_synth PRIVATE /W4)
else()
    target_compile_options(chiptune_synth PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(UNIX AND NOT APPLE)
    target_link_libraries(chiptune_synth PRIVATE m)
elseif(WIN32)
    target_link_libraries(chiptune_synth PRIVATE advapi32)
endif()

# CLAP Plugin (.clap shared library)
add_library(chiptune_synth_clap SHARED
    src/clap_plugin.c
    src/midi.c
    src/synth.c
    src/voice.c
    src/envelope.c
    src/oscillator.c
    src/effects.c
    src/preset.c
    src/preset_view.c
    src/oscillator_view.c
    src/envelope_view.c
    src/effect_view.c
    src/gui_win32.c
)

target_include_directories(chiptune_synth_clap PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/external/clap/include
)

set_target_properties(chiptune_synth_clap PROPERTIES
    OUTPUT_NAME "chiptune_synth"
    PREFIX ""
    SUFFIX ".clap"
)

if(MSVC)
    target_compile_options(chiptune_synth_clap PRIVATE /W4)
else()
    target_compile_options(chiptune_synth_clap PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(MINGW)
    target_link_options(chiptune_synth_clap PRIVATE -static-libgcc)
endif()

if(WIN32)
    target_link_libraries(chiptune_synth_clap PRIVATE gdi32 user32 advapi32)
endif()

if(UNIX AND NOT APPLE)
    target_link_libraries(chiptune_synth_clap PRIVATE m)
endif()
