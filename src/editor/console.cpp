// RE_EDITOR: the Console (see console.h).
#include <float.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <atomic>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

#include <dear-imgui/imgui.h>
#include <dear-imgui/imgui_internal.h>      // the settings of a window

#include "editor/console.h"
#include "editor/edui.h"
#include "editor/hangar_ui.h"

namespace console {
namespace {

enum { INFO, WARNING, ERROR_, LEVELS };         // as RE_LOG_INFO and so on
const size_t kMost = 5000;                      // lines; the oldest go

struct Line {
    int level;
    char time[12];
    std::string text;
};
struct Row { size_t line; int count; };         // the newest of equal lines, and how many there are

// Lines come from any thread, everything else is the game thread's.
std::atomic_flag s_lock = ATOMIC_FLAG_INIT;
struct Lock {
    Lock() { while (s_lock.test_and_set(std::memory_order_acquire)) {} }
    ~Lock() { s_lock.clear(std::memory_order_release); }
};
std::vector<Line> s_new;                        // under the lock, until Take

std::deque<Line> s_lines;
int s_count[LEVELS];
std::string s_problem;                          // the last warning or error, until there is a newer status
int s_problemLevel;
bool s_shown[LEVELS] = {true, true, true}, s_collapse = true, s_changed = true, s_toEnd = true;
bool s_front, s_window = true, s_open;                    // the dockable one, the panel
char s_filter[64];
std::string s_selected;                         // its text
std::vector<Row> s_rows;
float s_height = 220;                           // of the panel, times the scale

float S() { return edui_Scale(); }
const ImVec4 kColors[LEVELS] = {{0.80f, 0.82f, 0.85f, 1}, {0.95f, 0.75f, 0.40f, 1}, {1.0f, 0.5f, 0.4f, 1}};
const char* const kNames[LEVELS][2] = {{"message", "messages"}, {"warning", "warnings"}, {"error", "errors"}};

void Take()
{
    std::vector<Line> now;
    {
        Lock l;
        now.swap(s_new);
    }
    for (Line& l : now) {
        s_count[l.level]++;
        if (l.level != INFO) {
            s_problem = l.text;
            s_problemLevel = l.level;
        } else if (l.text.compare(0, 8, "editor: ") == 0) {      // ed_SetStatus
            s_problem.clear();
        }
        s_lines.push_back(std::move(l));
        s_changed = true;
    }
    while (s_lines.size() > kMost) {
        s_count[s_lines.front().level]--;
        s_lines.pop_front();
        s_changed = true;
    }
}

bool Contains(const std::string& text, const char* part)
{
    auto low = [](char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; };
    const char* end = part + strlen(part);
    return std::search(text.begin(), text.end(), part, end, [&](char a, char b) { return low(a) == low(b); }) != text.end();
}

void MakeRows()
{
    if (!s_changed)
        return;
    s_changed = false;
    s_rows.clear();
    std::unordered_map<std::string, size_t> at;
    for (size_t i = 0; i < s_lines.size(); i++) {
        const Line& l = s_lines[i];
        if (!s_shown[l.level] || (s_filter[0] && !Contains(l.text, s_filter)))
            continue;
        if (s_collapse) {
            const auto [known, fresh] = at.try_emplace(char('0' + l.level) + l.text, s_rows.size());
            if (!fresh) {
                s_rows[known->second].line = i;
                s_rows[known->second].count++;
                continue;
            }
        }
        s_rows.push_back({i, 1});
    }
}

// "mods/slave1/ship.lua: ...", also with \: the mod's folder, "" none.
std::string ModOf(const std::string& text)
{
    for (size_t p = text.find("mods"); p != std::string::npos; p = text.find("mods", p + 1)) {
        if (p + 5 >= text.size() || (text[p + 4] != '/' && text[p + 4] != '\\'))
            continue;
        const size_t end = text.find_first_of("/\\: ", p + 5);
        return text.substr(p + 5, end == std::string::npos ? end : end - p - 5);
    }
    return "";
}

void Mark(ImDrawList* dl, ImVec2 c, int level)  // a dot, a triangle, a square: not only the colour tells them apart
{
    const float r = 4.5f * S();
    const ImU32 col = ImGui::GetColorU32(kColors[level]);
    if (level == INFO)
        dl->AddCircleFilled(c, r * 0.6f, col);
    else if (level == WARNING)
        dl->AddTriangleFilled(ImVec2(c.x, c.y - r), ImVec2(c.x + r, c.y + r * 0.8f), ImVec2(c.x - r, c.y + r * 0.8f), col);
    else
        dl->AddRectFilled(ImVec2(c.x - r * 0.85f, c.y - r * 0.85f), ImVec2(c.x + r * 0.85f, c.y + r * 0.85f), col);
}

// A mark and a number, as wide as Width says.
float CountWidth(int level) { return 16 * S() + ImGui::CalcTextSize(std::to_string(s_count[level]).c_str()).x + 12 * S(); }
bool CountButton(int level, bool on, float height)
{
    ImGui::PushID(level);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = CountWidth(level);
    const bool hit = ImGui::InvisibleButton("##count", ImVec2(w, height));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (on || ImGui::IsItemHovered())
        dl->AddRectFilled(p, ImVec2(p.x + w, p.y + height), ImGui::GetColorU32(ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered : ImGuiCol_FrameBg), 3 * S());
    Mark(dl, ImVec2(p.x + 10 * S(), p.y + height * 0.5f), level);
    dl->AddText(ImVec2(p.x + 20 * S(), p.y + (height - ImGui::GetFontSize()) * 0.5f),
                ImGui::GetColorU32(s_count[level] && level != INFO ? kColors[level] : ImGui::GetStyleColorVec4(on ? ImGuiCol_Text : ImGuiCol_TextDisabled)),
                std::to_string(s_count[level]).c_str());
    ImGui::PopID();
    return hit;
}

void Content(bool close)                        // close: with a button for it, where there is no tab
{
    Take();
    // the bar
    if (ImGui::Button("Clear"))
        Clear();
    ImGui::SameLine();
    if (ImGui::Checkbox("Collapse", &s_collapse))
        s_changed = true;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Equal lines once, with their number");
    ImGui::SameLine();
    float counts = 0;
    for (int i = 0; i < LEVELS; i++)
        counts += CountWidth(i) + ImGui::GetStyle().ItemSpacing.x;
    if (close)
        counts += ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x;
    ImGui::SetNextItemWidth(std::max(60 * S(), std::min(260 * S(), ImGui::GetContentRegionAvail().x - counts)));
    if (ImGui::InputTextWithHint("##filter", "Search", s_filter, sizeof s_filter))
        s_changed = true;
    ImGui::SameLine(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowWidth() - counts - ImGui::GetStyle().WindowPadding.x));
    for (int i = 0; i < LEVELS; i++) {
        if (i)
            ImGui::SameLine();
        if (CountButton(i, s_shown[i], ImGui::GetFrameHeight())) {
            s_shown[i] = !s_shown[i];
            s_changed = true;
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s the %s", s_shown[i] ? "Hide" : "Show", kNames[i][1]);
    }
    if (close) {
        ImGui::SameLine();
        if (ImGui::Button("x", ImVec2(ImGui::GetFrameHeight(), 0)))
            s_open = false;
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Hide the Console");
    }
    MakeRows();
    // the lines, and the whole text of the chosen one under them
    const float detail = s_selected.empty() ? 0 : ImGui::GetTextLineHeightWithSpacing() * 2.6f + ImGui::GetStyle().ItemSpacing.y;
    ImGui::BeginChild("##lines", ImVec2(0, std::max(ImGui::GetTextLineHeightWithSpacing() * 2, ImGui::GetContentRegionAvail().y - detail)),
                      ImGuiChildFlags_Borders);
    const bool atEnd = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1;
    ImGuiListClipper clip;
    clip.Begin((int)s_rows.size());
    while (clip.Step())
        for (int i = clip.DisplayStart; i < clip.DisplayEnd; i++) {
            const Row& r = s_rows[(size_t)i];
            const Line& l = s_lines[r.line];
            ImGui::PushID(i);
            const ImVec2 p = ImGui::GetCursorScreenPos();
            const float w = ImGui::GetContentRegionAvail().x, h = ImGui::GetTextLineHeight();
            if (ImGui::Selectable("##line", l.text == s_selected, ImGuiSelectableFlags_AllowDoubleClick)) {
                s_selected = l.text;
                if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !ModOf(l.text).empty())
                    hangar_ui::OpenMod(ModOf(l.text));
            }
            if (ImGui::BeginPopupContextItem("##menu")) {
                if (ImGui::MenuItem("Copy"))
                    ImGui::SetClipboardText(l.text.c_str());
                if (!ModOf(l.text).empty() && ImGui::MenuItem("Show the ship"))
                    hangar_ui::OpenMod(ModOf(l.text));
                ImGui::EndPopup();
            }
            ImDrawList* dl = ImGui::GetWindowDrawList();
            Mark(dl, ImVec2(p.x + 8 * S(), p.y + h * 0.5f), l.level);
            dl->AddText(ImVec2(p.x + 20 * S(), p.y), ImGui::GetColorU32(ImGuiCol_TextDisabled), l.time);
            const std::string n = r.count > 1 ? std::to_string(r.count) : "";
            const float nw = n.empty() ? 0 : ImGui::CalcTextSize(n.c_str()).x + 14 * S();
            const float x = p.x + 28 * S() + ImGui::CalcTextSize("00:00:00").x;
            dl->PushClipRect(ImVec2(x, p.y), ImVec2(p.x + w - nw, p.y + h + 2), true);
            dl->AddText(ImVec2(x, p.y), ImGui::GetColorU32(l.level == INFO ? ImGui::GetStyleColorVec4(ImGuiCol_Text) : kColors[l.level]), l.text.c_str());
            dl->PopClipRect();
            if (nw > 0) {
                dl->AddRectFilled(ImVec2(p.x + w - nw + 4 * S(), p.y), ImVec2(p.x + w, p.y + h), ImGui::GetColorU32(ImGuiCol_FrameBg), h * 0.5f);
                dl->AddText(ImVec2(p.x + w - nw + 9 * S(), p.y), ImGui::GetColorU32(ImGuiCol_Text), n.c_str());
            }
            ImGui::PopID();
        }
    if (atEnd || s_toEnd)                       // it follows, unless it was scrolled up
        ImGui::SetScrollHereY(1.0f);
    s_toEnd = false;
    ImGui::EndChild();
    if (!s_selected.empty()) {
        ImGui::BeginChild("##detail", ImVec2(0, 0));
        ImGui::PushTextWrapPos(0);
        ImGui::TextUnformatted(s_selected.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
    }
}

} // namespace

void Clear()
{
    Take();
    s_lines.clear();
    memset(s_count, 0, sizeof s_count);
    s_problem.clear();
    s_selected.clear();
    s_changed = true;
}

int Count(int level) { return Take(), s_count[level]; }

bool Has(int level, const char* part)
{
    Take();
    return std::any_of(s_lines.begin(), s_lines.end(), [&](const Line& l) { return l.level == level && Contains(l.text, part); });
}

void Window()
{
    if (!s_window)
        return;
    if (s_front)
        ImGui::SetNextWindowFocus();
    s_front = false;
    if (ImGui::Begin("Console", &s_window, ImGuiWindowFlags_NoFocusOnAppearing))
        Content(false);
    ImGui::End();
}

void DockBesideProject()
{
    const ImGuiWindowSettings* project = ImGui::FindWindowSettingsByID(ImHashStr("Project"));
    if (project && project->DockId && !ImGui::FindWindowSettingsByID(ImHashStr("Console")))
        ImGui::DockBuilderDockWindow("Console", project->DockId);
}

float PanelHeight()
{
    const float most = ImGui::GetMainViewport()->WorkSize.y * 0.7f;
    return s_open ? std::min(most, s_height * S()) : 0;
}

void Panel()
{
    if (!s_open)
        return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float h = PanelHeight();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - ImGui::GetFrameHeight() - h));
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, h));
    ImGui::Begin("Console###panel", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove |
                                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
    // its upper edge is dragged
    const ImVec2 next = ImGui::GetCursorPos();
    ImGui::SetCursorPos(ImVec2(0, 0));
    ImGui::InvisibleButton("##edge", ImVec2(vp->WorkSize.x, 6 * S()));
    if (ImGui::IsItemHovered() || ImGui::IsItemActive())
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    if (ImGui::IsItemActive())
        s_height = std::max(110.0f, std::min(vp->WorkSize.y * 0.7f, h - ImGui::GetIO().MouseDelta.y) / S());
    ImGui::SetCursorPos(next);
    Content(true);
    ImGui::End();
}

void Show(bool docked)
{
    if (!docked) {
        s_open = true;
    } else {
        s_front = true;             // the window may only be there in this frame
        s_window = true;
    }
    s_toEnd = true;
}

void Hide(bool docked) { (docked ? s_window : s_open) = false; }
bool Open(bool docked) { return docked ? s_window : s_open; }

void Status(const char* status, bool docked)
{
    Take();
    const float h = ImGui::GetTextLineHeight();
    bool hit = false;
    for (int i = ERROR_; i >= WARNING; i--) {
        hit |= CountButton(i, false, h);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%d %s: the Console", s_count[i], kNames[i][s_count[i] != 1]);
        ImGui::SameLine();
    }
    if (s_problem.empty())
        ImGui::TextUnformatted(status);
    else
        ImGui::TextColored(kColors[s_problemLevel], "%s", s_problem.c_str());
    hit |= ImGui::IsItemClicked();
    if (!hit)
        return;
    if (!docked && s_open)
        s_open = false;
    else
        Show(docked);
}

} // namespace console

extern "C" void console_Add(int level, const char* text)
{
    using namespace console;
    Line l;
    l.level = level < INFO ? INFO : level > ERROR_ ? ERROR_ : level;
    l.text = text;
    while (!l.text.empty() && (l.text.back() == '\n' || l.text.back() == '\r'))
        l.text.pop_back();
    const time_t now = time(nullptr);
    Lock lock;
    const tm* t = localtime(&now);
    if (!t || !strftime(l.time, sizeof l.time, "%H:%M:%S", t))
        l.time[0] = 0;
    if (s_new.size() >= kMost)                  // nobody takes them: a game without the editor's windows
        s_new.erase(s_new.begin(), s_new.begin() + kMost / 2);
    s_new.push_back(std::move(l));
}
