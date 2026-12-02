cmake_minimum_required(VERSION 3.20)
project(vela VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(VELA_NATIVE "Build with -march=native" OFF)
option(VELA_LTO "Enable link time optimization" ON)
option(VELA_USE_RNNOISE "Enable RNNoise noise suppression when available" ON)

set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG -pipe")
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG -pipe")

if(VELA_NATIVE)
    add_compile_options(-march=native -mtune=native)
endif()

if(VELA_LTO)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT VELA_IPO_OK OUTPUT VELA_IPO_MSG)
    if(VELA_IPO_OK)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
    endif()
endif()

add_compile_options(-Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers)

find_package(Threads REQUIRED)
find_package(OpenGL REQUIRED)
find_package(PkgConfig REQUIRED)

pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavcodec libavformat libavutil libswscale libswresample)
pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11 xext xcomposite xfixes xrandr)
pkg_check_modules(PULSE REQUIRED IMPORTED_TARGET libpulse libpulse-simple)

set(VELA_RNNOISE_FOUND FALSE)
if(VELA_USE_RNNOISE)
    find_library(RNNOISE_LIBRARY NAMES rnnoise)
    find_path(RNNOISE_INCLUDE_DIR NAMES rnnoise.h)
    if(RNNOISE_LIBRARY AND RNNOISE_INCLUDE_DIR)
        set(VELA_RNNOISE_FOUND TRUE)
    endif()
endif()

set(VELA_SOURCES
    src/main.cpp
    src/cli/ConsoleApp.cpp
    src/core/Application.cpp
    src/core/Config.cpp
    src/core/Log.cpp
    src/core/Paths.cpp
    src/render/GL.cpp
    src/render/Renderer.cpp
    src/render/Compositor.cpp
    src/capture/X11Capture.cpp
    src/capture/X11Info.cpp
    src/scene/Sources.cpp
    src/scene/SceneRuntime.cpp
    src/audio/Denoiser.cpp
    src/audio/PulseDevices.cpp
    src/audio/AudioEngine.cpp
    src/encode/Encoders.cpp
    src/encode/OutputSession.cpp
    src/stream/Twitch.cpp
    src/stream/StreamController.cpp
    src/ui/UI.cpp
    src/ui/PixelUI.cpp
    src/ui/FileBrowser.cpp
)

set(IMGUI_SOURCES
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/backends/imgui_impl_sdl2.cpp
    third_party/imgui/backends/imgui_impl_opengl3.cpp
)

add_executable(vela ${VELA_SOURCES} ${IMGUI_SOURCES})

target_include_directories(vela PRIVATE
    src
    third_party
    third_party/imgui
    third_party/imgui/backends
)

target_compile_definitions(vela PRIVATE
    VELA_VERSION="${PROJECT_VERSION}"
)

if(VELA_RNNOISE_FOUND)
    include(CheckCXXSourceCompiles)
    include(CheckSymbolExists)
    set(CMAKE_REQUIRED_INCLUDES ${RNNOISE_INCLUDE_DIR})
    set(CMAKE_REQUIRED_LIBRARIES ${RNNOISE_LIBRARY})
    check_cxx_source_compiles(
        "#include <rnnoise.h>\nint main() { DenoiseState* state = rnnoise_create(nullptr); rnnoise_destroy(state); return 0; }"
        VELA_RNNOISE_TAKES_MODEL)
    check_symbol_exists(rnnoise_get_frame_size "rnnoise.h" VELA_RNNOISE_HAS_FRAME_SIZE)
    unset(CMAKE_REQUIRED_INCLUDES)
    unset(CMAKE_REQUIRED_LIBRARIES)

    target_compile_definitions(vela PRIVATE VELA_HAVE_RNNOISE=1)
    if(VELA_RNNOISE_TAKES_MODEL)
        target_compile_definitions(vela PRIVATE VELA_RNNOISE_TAKES_MODEL=1)
    endif()
    if(VELA_RNNOISE_HAS_FRAME_SIZE)
        target_compile_definitions(vela PRIVATE VELA_RNNOISE_HAS_FRAME_SIZE=1)
    endif()
    target_include_directories(vela PRIVATE ${RNNOISE_INCLUDE_DIR})
    target_link_libraries(vela PRIVATE ${RNNOISE_LIBRARY})
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    target_compile_options(vela PRIVATE -Wno-return-local-addr)
    target_link_options(vela PRIVATE -Wno-return-local-addr)
endif()

target_link_libraries(vela PRIVATE
    PkgConfig::SDL2
    PkgConfig::FFMPEG
    PkgConfig::X11
    PkgConfig::PULSE
    OpenGL::GL
    Threads::Threads
    dl
    m
)

install(TARGETS vela RUNTIME DESTINATION bin)
install(DIRECTORY third_party/fonts DESTINATION share/vela)
