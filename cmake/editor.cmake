# RE_EDITOR: Dear ImGui (from bgfx's 3rdparty, with ImGuizmo among its widgets) and the C++ half of the level editor
# (src/editor/*.cpp). The C half is part of rogue_re like every other src/*.c. Defines the library re_imgui.
set(RE_IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/bgfx/3rdparty/dear-imgui)
set(RE_IMGUI_EXAMPLE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/bgfx/examples/common/imgui)
file(GLOB RE_EDITOR_CXX CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/editor/*.cpp)
add_library(re_imgui STATIC ${RE_IMGUI_DIR}/imgui.cpp ${RE_IMGUI_DIR}/imgui_draw.cpp ${RE_IMGUI_DIR}/imgui_tables.cpp
    ${RE_IMGUI_DIR}/imgui_widgets.cpp ${RE_IMGUI_DIR}/imgui_demo.cpp ${RE_EDITOR_CXX})
# Without the game's prelude (C only); -mstackrealign as for re_bgfx: the game calls with a 4-byte aligned stack.
set_target_properties(re_imgui PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON
    COMPILE_OPTIONS "-O2;-fno-exceptions;-fno-rtti;-msse4.2;-mstackrealign;-Wno-unused-function")
target_compile_definitions(re_imgui PRIVATE RE_EDITOR)
target_include_directories(re_imgui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${RE_IMGUI_DIR}/.. ${RE_IMGUI_EXAMPLE})
if(WIN32)
    target_compile_definitions(re_imgui PRIVATE WIN32 MINGW_HAS_SECURE_API=1)
    target_include_directories(re_imgui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/bx/include/compat/mingw)
else()
    target_include_directories(re_imgui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/third_party/bx/include/compat/linux)
    # the game's calling conventions, as src/re/prelude.h has them for C
    target_compile_definitions(re_imgui PRIVATE "__cdecl=__attribute__((cdecl))" "__stdcall=__attribute__((stdcall))"
        "__fastcall=__attribute__((fastcall))")
endif()
target_link_libraries(re_imgui PUBLIC re_bgfx)
# the asset browser's sound player (src/editor/asset_db.cpp); SDL3::SDL3-static comes from cmake/sdl.cmake
if(RE_SDL)
    target_link_libraries(re_imgui PRIVATE SDL3::SDL3-static)
endif()
