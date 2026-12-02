cmake_minimum_required(VERSION 3.20)
project(eldorado_bots CXX)

# This DLL is injected into eldorado.exe, which is a 32-bit process.
# Configure with a 32-bit generator, e.g.:
#   cmake -S . -B build -A Win32

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(eldorado_bots SHARED
    src/main.cpp
    src/agent.cpp
    src/config.cpp
    src/ipc.cpp
)

target_include_directories(eldorado_bots PRIVATE src)
target_link_libraries(eldorado_bots PRIVATE ws2_32)

if (MSVC)
    target_compile_options(eldorado_bots PRIVATE /W4 /permissive-)
else()
    target_compile_options(eldorado_bots PRIVATE -Wall -Wextra -Wpedantic)
endif()
