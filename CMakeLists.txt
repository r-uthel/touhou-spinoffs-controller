cmake_minimum_required(VERSION 3.24)

project(TH075DInput8Proxy LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "TH075 DInput8 proxy must be built for Windows.")
endif()

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR "TH075 is a 32-bit process; configure CMake with -A Win32.")
endif()

add_library(dinput8 SHARED
    src/proxy/dinput8_proxy.cpp
    src/proxy/dinput8_proxy.def
    src/directinput/dualsense_device.cpp
    src/diagnostics/logging.cpp
)

target_compile_features(dinput8 PRIVATE cxx_std_17)
target_compile_definitions(dinput8 PRIVATE
    DIRECTINPUT_VERSION=0x0800
)

if(MSVC)
    target_compile_options(dinput8 PRIVATE /W4 /permissive- /EHsc /utf-8)
endif()

set_target_properties(dinput8 PROPERTIES
    OUTPUT_NAME "dinput8"
    PREFIX ""
    WINDOWS_EXPORT_ALL_SYMBOLS OFF
)

# Avoid requiring the Visual C++ runtime DLL to be installed separately.
# The game process is 32-bit; use the static MSVC runtime for this proxy.
if(MSVC)
    set_property(TARGET dinput8 PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Windows HID discovery and input-report parsing for the in-process DualSense device.
target_link_libraries(dinput8 PRIVATE hid setupapi shell32 ole32)
