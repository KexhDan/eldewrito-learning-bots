cmake_minimum_required(VERSION 3.20)
project(eldorado_injector CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(injector injector.cpp)

if (MSVC)
    target_compile_options(injector PRIVATE /W4 /permissive-)
else()
    target_compile_options(injector PRIVATE -Wall -Wextra -Wpedantic)
endif()
