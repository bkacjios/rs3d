# A Mac with an Apple chip, built on a Mac with Apple's Command Line Tools (RE_64). See docs/building.md.
set(CMAKE_OSX_ARCHITECTURES arm64 CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET 12.0 CACHE STRING "")
set(RE_64 ON CACHE BOOL "64-bit build")
