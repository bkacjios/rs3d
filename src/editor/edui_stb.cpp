// RE_EDITOR: the stb parts that bgfx's imconfig.h leaves out of Dear ImGui (IMGUI_DISABLE_STB_*_IMPLEMENTATION).
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define STB_RECT_PACK_IMPLEMENTATION
#include <dear-imgui/imstb_rectpack.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <dear-imgui/imstb_truetype.h>
