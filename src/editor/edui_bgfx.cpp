// RE_EDITOR: Dear ImGui over bgfx, for three threads (see edui.h).
// The game thread runs ImGui and copies what it drew (vertices, indices, commands) and the textures it made or changed;
// the render thread draws the newest copy, as often as Frame shows a picture. Textures are kept on the CPU as well, so
// that a change of video device (bgfx shut down and started again) only uploads them again.
#include "edui_platform.h"
#include <float.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include <bgfx/bgfx.h>
#include <bgfx/embedded_shader.h>
#include <dear-imgui/imgui.h>

#include "vs_ocornut_imgui.bin.h"
#include "fs_ocornut_imgui.bin.h"
#include "roboto_regular.ttf.h"

#include "edui.h"

static const bgfx::EmbeddedShader s_shaders[] = {
    BGFX_EMBEDDED_SHADER(vs_ocornut_imgui),
    BGFX_EMBEDDED_SHADER(fs_ocornut_imgui),
    BGFX_EMBEDDED_SHADER_END()
};

// ---- window thread to game thread: input events ----

namespace {

enum EvKind { EV_POS, EV_BUTTON, EV_WHEEL, EV_KEY, EV_CHAR, EV_FOCUS, EV_LEAVE };

struct Event {
    EvKind kind;
    int a, b;          // pos: x, y; button: index, down; wheel: dx*120, dy*120; key: ImGuiKey, down; char; focus
};

CRITICAL_SECTION s_evLock;
std::vector<Event> s_events;
HWND s_hwnd;
volatile LONG s_wantMouse, s_wantKeyboard;
bool s_ready;          // edui_Init done

void Push(EvKind k, int a, int b)
{
    if (!s_ready)
        return;
    EnterCriticalSection(&s_evLock);
    s_events.push_back(Event{k, a, b});
    LeaveCriticalSection(&s_evLock);
}

ImGuiKey VirtualKeyToKey(WPARAM vk)
{
    if (vk >= '0' && vk <= '9')
        return (ImGuiKey)(ImGuiKey_0 + (vk - '0'));
    if (vk >= 'A' && vk <= 'Z')
        return (ImGuiKey)(ImGuiKey_A + (vk - 'A'));
    if (vk >= VK_F1 && vk <= VK_F12)
        return (ImGuiKey)(ImGuiKey_F1 + (vk - VK_F1));
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)
        return (ImGuiKey)(ImGuiKey_Keypad0 + (vk - VK_NUMPAD0));
    switch (vk) {
    case VK_TAB: return ImGuiKey_Tab;
    case VK_LEFT: return ImGuiKey_LeftArrow;
    case VK_RIGHT: return ImGuiKey_RightArrow;
    case VK_UP: return ImGuiKey_UpArrow;
    case VK_DOWN: return ImGuiKey_DownArrow;
    case VK_PRIOR: return ImGuiKey_PageUp;
    case VK_NEXT: return ImGuiKey_PageDown;
    case VK_HOME: return ImGuiKey_Home;
    case VK_END: return ImGuiKey_End;
    case VK_INSERT: return ImGuiKey_Insert;
    case VK_DELETE: return ImGuiKey_Delete;
    case VK_BACK: return ImGuiKey_Backspace;
    case VK_SPACE: return ImGuiKey_Space;
    case VK_RETURN: return ImGuiKey_Enter;
    case VK_ESCAPE: return ImGuiKey_Escape;
    case VK_OEM_7: return ImGuiKey_Apostrophe;
    case VK_OEM_COMMA: return ImGuiKey_Comma;
    case VK_OEM_MINUS: return ImGuiKey_Minus;
    case VK_OEM_PERIOD: return ImGuiKey_Period;
    case VK_OEM_2: return ImGuiKey_Slash;
    case VK_OEM_1: return ImGuiKey_Semicolon;
    case VK_OEM_PLUS: return ImGuiKey_Equal;
    case VK_OEM_4: return ImGuiKey_LeftBracket;
    case VK_OEM_5: return ImGuiKey_Backslash;
    case VK_OEM_6: return ImGuiKey_RightBracket;
    case VK_OEM_3: return ImGuiKey_GraveAccent;
    case VK_DECIMAL: return ImGuiKey_KeypadDecimal;
    case VK_DIVIDE: return ImGuiKey_KeypadDivide;
    case VK_MULTIPLY: return ImGuiKey_KeypadMultiply;
    case VK_SUBTRACT: return ImGuiKey_KeypadSubtract;
    case VK_ADD: return ImGuiKey_KeypadAdd;
    case VK_SHIFT: return ImGuiKey_LeftShift;
    case VK_CONTROL: return ImGuiKey_LeftCtrl;
    case VK_MENU: return ImGuiKey_LeftAlt;
    default: return ImGuiKey_None;
    }
}

// ---- game thread to render thread: the drawn frame and the textures ----

struct Cmd {
    ImVec4 clip;
    ImTextureID tex;
    unsigned vtxOffset, idxOffset, count;
};

struct List {
    std::vector<ImDrawVert> vtx;
    std::vector<ImDrawIdx> idx;
    std::vector<Cmd> cmds;
};

struct Snapshot {
    float w = 0, h = 0;
    std::vector<List> lists;
};

struct Texture {
    int w = 0, h = 0;
    std::vector<unsigned char> rgba;   // the whole picture, kept for a new device
    bool dirty = true;                 // to upload (again)
    bool dead = false;                 // to destroy
    bgfx::TextureHandle handle = BGFX_INVALID_HANDLE;
};

CRITICAL_SECTION s_drawLock;
Snapshot s_snap;                       // newest frame, guarded by s_drawLock
std::vector<Texture> s_tex;            // index + 1 = ImTextureID; guarded by s_drawLock

// render thread only
bgfx::ProgramHandle s_program = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_uTex = BGFX_INVALID_HANDLE;
bgfx::UniformHandle s_uOutput = BGFX_INVALID_HANDLE;
bgfx::VertexLayout s_layout;

void* Alloc(size_t n, void*) { return malloc(n); }
void Free(void* p, void*) { free(p); }

// Texture requests of this frame: kept as CPU copies for the render thread (game thread, s_drawLock held).
void TakeTextures(ImDrawData* dd)
{
    if (dd->Textures == NULL)
        return;
    for (ImTextureData* t : *dd->Textures) {
        if (t->Status == ImTextureStatus_OK || t->Status == ImTextureStatus_Destroyed)
            continue;
        if (t->Status == ImTextureStatus_WantDestroy) {
            const ImTextureID id = t->GetTexID();
            if (id != ImTextureID_Invalid && id <= s_tex.size())
                s_tex[(size_t)id - 1].dead = true;
            t->SetTexID(ImTextureID_Invalid);
            t->SetStatus(ImTextureStatus_Destroyed);
            continue;
        }
        size_t slot;
        if (t->Status == ImTextureStatus_WantCreate) {
            slot = s_tex.size();
            for (size_t i = 0; i < s_tex.size(); i++) {
                if (s_tex[i].dead && !bgfx::isValid(s_tex[i].handle)) {
                    slot = i;
                    break;
                }
            }
            if (slot == s_tex.size())
                s_tex.emplace_back();
            s_tex[slot] = Texture();
            t->SetTexID((ImTextureID)(slot + 1));
        } else {
            slot = (size_t)t->GetTexID() - 1;
        }
        Texture& dst = s_tex[slot];
        dst.w = t->Width;
        dst.h = t->Height;
        dst.rgba.resize((size_t)t->Width * t->Height * 4);
        // the whole texture each time: updates are rare (new glyphs) and this keeps the copy simple
        if (t->Format == ImTextureFormat_RGBA32) {
            memcpy(dst.rgba.data(), t->GetPixels(), dst.rgba.size());
        } else {
            const unsigned char* a = (const unsigned char*)t->GetPixels();
            for (size_t i = 0; i < (size_t)t->Width * t->Height; i++) {
                dst.rgba[i * 4 + 0] = dst.rgba[i * 4 + 1] = dst.rgba[i * 4 + 2] = 255;
                dst.rgba[i * 4 + 3] = a[i];
            }
        }
        dst.dirty = true;
        t->SetStatus(ImTextureStatus_OK);
    }
}

void TakeDrawData(ImDrawData* dd)
{
    s_snap.w = dd->DisplaySize.x;
    s_snap.h = dd->DisplaySize.y;
    s_snap.lists.resize((size_t)dd->CmdLists.Size);
    for (int i = 0; i < dd->CmdLists.Size; i++) {
        const ImDrawList* src = dd->CmdLists[i];
        List& l = s_snap.lists[(size_t)i];
        l.vtx.assign(src->VtxBuffer.begin(), src->VtxBuffer.end());
        l.idx.assign(src->IdxBuffer.begin(), src->IdxBuffer.end());
        l.cmds.clear();
        for (const ImDrawCmd& c : src->CmdBuffer) {
            if (c.UserCallback != NULL || c.ElemCount == 0)
                continue;
            l.cmds.push_back(Cmd{c.ClipRect, c.GetTexID(), c.VtxOffset, c.IdxOffset, c.ElemCount});
        }
    }
}

void SetStyle()
{
    ImGuiStyle& s = ImGui::GetStyle();
    ImGui::StyleColorsDark(&s);
    s.WindowRounding = 2.0f;
    s.FrameRounding = 2.0f;
    s.TabRounding = 2.0f;
    s.WindowBorderSize = 1.0f;
    s.FrameBorderSize = 0.0f;
    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.16f, 0.16f, 0.17f, 1.00f);
    c[ImGuiCol_ChildBg] = ImVec4(0.14f, 0.14f, 0.15f, 1.00f);
    c[ImGuiCol_TitleBg] = ImVec4(0.11f, 0.11f, 0.12f, 1.00f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.13f, 0.13f, 0.14f, 1.00f);
    c[ImGuiCol_MenuBarBg] = ImVec4(0.12f, 0.12f, 0.13f, 1.00f);
    c[ImGuiCol_Header] = ImVec4(0.24f, 0.36f, 0.55f, 0.70f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.28f, 0.42f, 0.64f, 0.80f);
    c[ImGuiCol_HeaderActive] = ImVec4(0.30f, 0.46f, 0.70f, 1.00f);
    c[ImGuiCol_Tab] = ImVec4(0.13f, 0.13f, 0.14f, 1.00f);
    c[ImGuiCol_TabSelected] = ImVec4(0.20f, 0.20f, 0.22f, 1.00f);
    c[ImGuiCol_DockingEmptyBg] = ImVec4(0, 0, 0, 0);
}

// ---- the desktop's scale (Windows' "Scale" setting: 96 dpi is 100 %) ----

float s_scale = 0;          // what the style is scaled by now

float WindowScale(HWND hwnd)
{
#ifndef _WIN32
    (void)hwnd;
    const float s = linux_WindowScale();
#else
    typedef UINT(WINAPI * GetDpiForWindowFn)(HWND);
    static GetDpiForWindowFn getDpi = (GetDpiForWindowFn)(void*)GetProcAddress(GetModuleHandleA("user32.dll"),
                                                                                  "GetDpiForWindow");
    UINT dpi = 0;
    if (getDpi && hwnd)
        dpi = getDpi(hwnd);
    if (dpi == 0) {
        HDC dc = GetDC(NULL);
        dpi = (UINT)GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(NULL, dc);
    }
    const float s = dpi ? dpi / 96.0f : 1.0f;
#endif
    return s < 1.0f ? 1.0f : s > 4.0f ? 4.0f : s;
}

// The style made again at this scale: sizes and spacing (ScaleAllSizes) and the font (FontScaleDpi: Dear ImGui draws the
// glyphs anew at that size, so text stays sharp).
void ApplyScale(float scale)
{
    s_scale = scale;
    ImGui::GetStyle() = ImGuiStyle();
    SetStyle();
    ImGui::GetStyle().ScaleAllSizes(scale);
    ImGui::GetStyle().FontScaleDpi = scale;
}

} // namespace

extern "C" float edui_Scale(void) { return s_scale > 0 ? s_scale : 1.0f; }

// ---- window thread ----

extern "C" int edui_WndProc(void* hwnd, unsigned msg, unsigned wParam, long lParam)
{
    if (!s_ready)
        return 0;
    s_hwnd = (HWND)hwnd;
    const int mouse = s_wantMouse != 0;
    const int keys = s_wantKeyboard != 0;
    switch (msg) {
    case WM_MOUSEMOVE:
        Push(EV_POS, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        return 0;              // the editor's own camera control reads it as well
    case WM_MOUSELEAVE:
        Push(EV_LEAVE, 0, 0);
        return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: Push(EV_BUTTON, 0, 1); SetCapture((HWND)hwnd); return mouse;
    case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: Push(EV_BUTTON, 1, 1); SetCapture((HWND)hwnd); return mouse;
    case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: Push(EV_BUTTON, 2, 1); SetCapture((HWND)hwnd); return mouse;
    case WM_LBUTTONUP: Push(EV_BUTTON, 0, 0); ReleaseCapture(); return mouse;
    case WM_RBUTTONUP: Push(EV_BUTTON, 1, 0); ReleaseCapture(); return mouse;
    case WM_MBUTTONUP: Push(EV_BUTTON, 2, 0); ReleaseCapture(); return mouse;
    case WM_MOUSEWHEEL: Push(EV_WHEEL, 0, GET_WHEEL_DELTA_WPARAM(wParam)); return mouse;
    case WM_MOUSEHWHEEL: Push(EV_WHEEL, -GET_WHEEL_DELTA_WPARAM(wParam), 0); return mouse;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP: {
        const int down = msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN;
        const ImGuiKey k = VirtualKeyToKey(wParam);
        if (k != ImGuiKey_None)
            Push(EV_KEY, (int)k, down);
        return keys && wParam != VK_F11;
    }
    case WM_CHAR:
        if (wParam > 0 && wParam < 0x10000)
            Push(EV_CHAR, (int)wParam, 0);
        return keys;
    case WM_SETFOCUS: Push(EV_FOCUS, 1, 0); return 0;
    case WM_KILLFOCUS: Push(EV_FOCUS, 0, 0); return 0;
    }
    return 0;
}

// ---- game thread ----

extern "C" void edui_Init(void* hwnd)
{
    if (s_ready)
        return;
    s_hwnd = (HWND)hwnd;
    InitializeCriticalSection(&s_evLock);
    InitializeCriticalSection(&s_drawLock);
    ImGui::SetAllocatorFunctions(Alloc, Free, NULL);
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = "rogue_re_editor.ini";
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable | ImGuiConfigFlags_NavEnableKeyboard;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
    io.BackendRendererName = "rs3d_bgfx";
    io.BackendPlatformName = "rs3d_win32";
    ImFontConfig cfg;
    cfg.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryTTF((void*)s_robotoRegularTtf, sizeof(s_robotoRegularTtf), 15.0f, &cfg);
    SetStyle();
    s_ready = true;
}

extern "C" int edui_BeginFrame(float dt)
{
    if (!s_ready)
        return 0;
    ImGuiIO& io = ImGui::GetIO();
    RECT r = {0, 0, 0, 0};
    if (s_hwnd != NULL)
        GetClientRect(s_hwnd, &r);
    io.DisplaySize = ImVec2((float)(r.right > 0 ? r.right : 1), (float)(r.bottom > 0 ? r.bottom : 1));
    const float scale = WindowScale(s_hwnd);       // the window may have gone to a monitor of another scale
    if (scale != s_scale)
        ApplyScale(scale);
    io.DeltaTime = dt > 0.0f ? dt : 1.0f / 60.0f;
    EnterCriticalSection(&s_evLock);
    for (const Event& e : s_events) {
        switch (e.kind) {
        case EV_POS: io.AddMousePosEvent((float)e.a, (float)e.b); break;
        case EV_LEAVE: io.AddMousePosEvent(-FLT_MAX, -FLT_MAX); break;
        case EV_BUTTON: io.AddMouseButtonEvent(e.a, e.b != 0); break;
        case EV_WHEEL: io.AddMouseWheelEvent((float)e.a / WHEEL_DELTA, (float)e.b / WHEEL_DELTA); break;
        case EV_KEY:
            io.AddKeyEvent((ImGuiKey)e.a, e.b != 0);
            if (e.a == ImGuiKey_LeftCtrl) io.AddKeyEvent(ImGuiMod_Ctrl, e.b != 0);
            if (e.a == ImGuiKey_LeftShift) io.AddKeyEvent(ImGuiMod_Shift, e.b != 0);
            if (e.a == ImGuiKey_LeftAlt) io.AddKeyEvent(ImGuiMod_Alt, e.b != 0);
            break;
        case EV_CHAR: io.AddInputCharacterUTF16((ImWchar16)e.a); break;
        case EV_FOCUS: io.AddFocusEvent(e.a != 0); break;
        }
    }
    s_events.clear();
    LeaveCriticalSection(&s_evLock);
    ImGui::NewFrame();
    return 1;
}

extern "C" void edui_EndFrame(void)
{
    ImGui::Render();
    ImGuiIO& io = ImGui::GetIO();
    InterlockedExchange(&s_wantMouse, io.WantCaptureMouse ? 1 : 0);
    InterlockedExchange(&s_wantKeyboard, io.WantCaptureKeyboard ? 1 : 0);
    EnterCriticalSection(&s_drawLock);
    TakeTextures(ImGui::GetDrawData());
    TakeDrawData(ImGui::GetDrawData());
    LeaveCriticalSection(&s_drawLock);
}

// The editor's own pictures share s_tex with ImGui's: a free slot (dead and destroyed) or a new one.
extern "C" unsigned long long edui_NewImage(int w, int h, const void* rgba)
{
    if (!s_ready || w <= 0 || h <= 0)
        return 0;
    EnterCriticalSection(&s_drawLock);
    size_t slot = s_tex.size();
    for (size_t i = 0; i < s_tex.size(); i++) {
        if (s_tex[i].dead && !bgfx::isValid(s_tex[i].handle)) {
            slot = i;
            break;
        }
    }
    if (slot == s_tex.size())
        s_tex.emplace_back();
    Texture& t = s_tex[slot];
    t = Texture();
    t.w = w;
    t.h = h;
    t.rgba.assign((const unsigned char*)rgba, (const unsigned char*)rgba + (size_t)w * h * 4);
    LeaveCriticalSection(&s_drawLock);
    return (unsigned long long)(slot + 1);
}

extern "C" void edui_SetImage(unsigned long long id, int w, int h, const void* rgba)
{
    if (!s_ready || id == 0 || w <= 0 || h <= 0)
        return;
    EnterCriticalSection(&s_drawLock);
    if (id <= s_tex.size() && !s_tex[(size_t)id - 1].dead) {
        Texture& t = s_tex[(size_t)id - 1];
        t.w = w;
        t.h = h;
        t.rgba.assign((const unsigned char*)rgba, (const unsigned char*)rgba + (size_t)w * h * 4);
        t.dirty = true;
    }
    LeaveCriticalSection(&s_drawLock);
}

extern "C" void edui_FreeImage(unsigned long long id)
{
    if (!s_ready || id == 0)
        return;
    EnterCriticalSection(&s_drawLock);
    if (id <= s_tex.size()) {
        s_tex[(size_t)id - 1].dead = true;
        s_tex[(size_t)id - 1].rgba.clear();
        s_tex[(size_t)id - 1].rgba.shrink_to_fit();
    }
    LeaveCriticalSection(&s_drawLock);
}

extern "C" int edui_WantsMouse(void) { return s_wantMouse != 0; }
extern "C" int edui_WantsKeyboard(void) { return s_wantKeyboard != 0; }

// ---- render thread ----

extern "C" void edui_DeviceLost(void)
{
    if (!s_ready)
        return;
    s_program = BGFX_INVALID_HANDLE;
    s_uTex = BGFX_INVALID_HANDLE;
    s_uOutput = BGFX_INVALID_HANDLE;
    EnterCriticalSection(&s_drawLock);
    for (Texture& t : s_tex) {
        t.handle = BGFX_INVALID_HANDLE;
        t.dirty = !t.dead;
    }
    LeaveCriticalSection(&s_drawLock);
}

extern "C" void edui_Render(unsigned short view, unsigned width, unsigned height)
{
    if (!s_ready || width == 0 || height == 0)
        return;
    if (!bgfx::isValid(s_program)) {
        const bgfx::RendererType::Enum type = bgfx::getRendererType();
        s_program = bgfx::createProgram(bgfx::createEmbeddedShader(s_shaders, type, "vs_ocornut_imgui"),
                                        bgfx::createEmbeddedShader(s_shaders, type, "fs_ocornut_imgui"), true);
        s_uTex = bgfx::createUniform("s_tex", bgfx::UniformType::Sampler);
        s_uOutput = bgfx::createUniform("u_imguiOutput", bgfx::UniformType::Vec4);
        s_layout.begin()
            .add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
            .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true)
            .end();
    }

    EnterCriticalSection(&s_drawLock);
    for (Texture& t : s_tex) {
        if (t.dead) {
            if (bgfx::isValid(t.handle))
                bgfx::destroy(t.handle);
            t.handle = BGFX_INVALID_HANDLE;
            continue;
        }
        if (!t.dirty || t.w == 0)
            continue;
        if (bgfx::isValid(t.handle)) {
            const bgfx::TextureInfo* none = NULL;
            (void)none;
            bgfx::destroy(t.handle);          // sizes can change: made again
        }
        t.handle = bgfx::createTexture2D((uint16_t)t.w, (uint16_t)t.h, false, 1, bgfx::TextureFormat::RGBA8, 0,
                                         bgfx::copy(t.rgba.data(), (uint32_t)t.rgba.size()));
        t.dirty = false;
    }

    const float w = s_snap.w, h = s_snap.h;
    if (w > 0 && h > 0) {
        bgfx::setViewName(view, "Editor");
        bgfx::setViewMode(view, bgfx::ViewMode::Sequential);
        bgfx::setViewFrameBuffer(view, BGFX_INVALID_HANDLE);
        bgfx::setViewRect(view, 0, 0, (uint16_t)width, (uint16_t)height);
        bgfx::setViewClear(view, BGFX_CLEAR_NONE);
        const bgfx::Caps* caps = bgfx::getCaps();
        float ortho[16] = {0};
        // x: 0..w to -1..1, y: 0..h to 1..-1 (or the other way round where the origin is at the bottom)
        ortho[0] = 2.0f / w;
        ortho[5] = -2.0f / h;
        ortho[10] = caps->homogeneousDepth ? -0.002f : -0.001f;
        ortho[12] = -1.0f;
        ortho[13] = 1.0f;
        ortho[14] = caps->homogeneousDepth ? -1.0f : 0.0f;
        ortho[15] = 1.0f;
        bgfx::setViewTransform(view, NULL, ortho);
        const float output[4] = {0, 1, 0, 0};
        const float sx = (float)width / w, sy = (float)height / h;   // the window may have changed since

        for (const List& l : s_snap.lists) {
            const uint32_t nv = (uint32_t)l.vtx.size(), ni = (uint32_t)l.idx.size();
            if (nv == 0 || ni == 0)
                continue;
            if (bgfx::getAvailTransientVertexBuffer(nv, s_layout) < nv ||
                bgfx::getAvailTransientIndexBuffer(ni, sizeof(ImDrawIdx) == 4) < ni)
                break;
            bgfx::TransientVertexBuffer tvb;
            bgfx::TransientIndexBuffer tib;
            bgfx::allocTransientVertexBuffer(&tvb, nv, s_layout);
            bgfx::allocTransientIndexBuffer(&tib, ni, sizeof(ImDrawIdx) == 4);
            memcpy(tvb.data, l.vtx.data(), nv * sizeof(ImDrawVert));
            memcpy(tib.data, l.idx.data(), ni * sizeof(ImDrawIdx));
            for (const Cmd& c : l.cmds) {
                bgfx::TextureHandle th = BGFX_INVALID_HANDLE;
                if (c.tex >= EDUI_TEX_EXTERNAL) {
                    th.idx = (uint16_t)(c.tex - EDUI_TEX_EXTERNAL);
                } else if (c.tex != ImTextureID_Invalid && c.tex <= s_tex.size()) {
                    th = s_tex[(size_t)c.tex - 1].handle;
                }
                if (!bgfx::isValid(th))
                    continue;
                const float x0 = c.clip.x * sx > 0 ? c.clip.x * sx : 0;
                const float y0 = c.clip.y * sy > 0 ? c.clip.y * sy : 0;
                const float x1 = c.clip.z * sx < (float)width ? c.clip.z * sx : (float)width;
                const float y1 = c.clip.w * sy < (float)height ? c.clip.w * sy : (float)height;
                if (x1 <= x0 || y1 <= y0)
                    continue;
                bgfx::setScissor((uint16_t)x0, (uint16_t)y0, (uint16_t)(x1 - x0), (uint16_t)(y1 - y0));
                bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                               BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA,
                                                              BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_INV_SRC_ALPHA));
                bgfx::setTexture(0, s_uTex, th);
                bgfx::setUniform(s_uOutput, output);
                bgfx::setVertexBuffer(0, &tvb, c.vtxOffset, nv);
                bgfx::setIndexBuffer(&tib, c.idxOffset, c.count);
                bgfx::submit(view, s_program);
            }
        }
    }
    LeaveCriticalSection(&s_drawLock);
}
