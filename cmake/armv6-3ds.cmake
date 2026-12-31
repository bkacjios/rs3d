# Nintendo 3DS (ARM11, PICA200): devkitPro's toolchain with libctru. DEVKITPRO names its folder; default /opt/devkitpro.
if(NOT DEFINED ENV{DEVKITPRO})
    set(ENV{DEVKITPRO} /opt/devkitpro)
endif()
include($ENV{DEVKITPRO}/cmake/3DS.cmake)
set(RE_3DS ON CACHE BOOL "Nintendo 3DS build")
