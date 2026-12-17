cmake_minimum_required(VERSION 3.20)
project(rsarc LANGUAGES CXX)

# rsarc: archive extractor/repacker.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(rsarc
    src/main.cpp
    src/common.cpp
    src/bundle.cpp
    src/dat.cpp
    src/ifpr.cpp
)
if(MSVC)
    target_compile_options(rsarc PRIVATE /W4)
else()
    target_compile_options(rsarc PRIVATE -Wall -Wextra -Wpedantic)
endif()
