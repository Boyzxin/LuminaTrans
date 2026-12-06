cmake_minimum_required(VERSION 3.22)
project(LuminaTrans VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static CRT (/MT) so LuminaTrans.exe runs on any Windows 10/11 PC with zero VC++ redistributable needed!
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(SOURCES
    src/main.cpp
    src/config.cpp
    src/screen_capture.cpp
    src/ocr_winrt.cpp
    src/translator.cpp
    src/audio_wasapi.cpp
    src/overlay_d2d.cpp
    src/region_selector.cpp
    src/controller.cpp
    src/main_window.cpp
    assets/resource.rc
    assets/app.manifest
)

add_executable(LuminaTrans WIN32 ${SOURCES})

target_include_directories(LuminaTrans PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(LuminaTrans PRIVATE
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    WINVER=0x0A00
    _WIN32_WINNT=0x0A00
)

if(MSVC)
    target_compile_options(LuminaTrans PRIVATE
        /W3
        /utf-8
        /EHsc
        /bigobj
        /permissive-
        /Zc:__cplusplus
        $<$<CONFIG:Release>:/O2>
    )
    target_link_options(LuminaTrans PRIVATE
        /SUBSYSTEM:WINDOWS
    )
endif()

target_link_libraries(LuminaTrans PRIVATE
    windowsapp
    d2d1
    dwrite
    dwmapi
    winhttp
    gdi32
    user32
    shell32
    comctl32
    ole32
    advapi32
    uxtheme
    shlwapi
    avrt
)
