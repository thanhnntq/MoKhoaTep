#include "UiKit.h"

#include "app/Theme.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

namespace mkt::ui {
float Scaled(float px96) { return px96 * UiScale(); }



// Theo doi so mau da push cho tung cap BeginCard/EndCard (chung long nhau tuan tu).
namespace {
int g_cardColorStack[32] = {0};  // so mau da push cho moi cap Begin/EndCard
int g_cardDepth = 0;
}  // namespace

bool BeginCard(const char* id, float height, const ImVec4* bg, const ImVec4* border,
               float borderSize) {
    int colors = 0;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, bg ? *bg : Col::kCardBg);
    ++colors;
    if (border) {
        ImGui::PushStyleColor(ImGuiCol_Border, *border);
        ++colors;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, Scaled(8.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, borderSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Scaled(12), Scaled(10)));

    if (g_cardDepth < 32) g_cardColorStack[g_cardDepth] = colors;
    ++g_cardDepth;

    return ImGui::BeginChild(id, ImVec2(0, height), true,
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
}

void EndCard() {
    ImGui::EndChild();
    ImGui::PopStyleVar(3);

    --g_cardDepth;
    int colors = (g_cardDepth >= 0 && g_cardDepth < 32) ? g_cardColorStack[g_cardDepth] : 1;
    if (colors < 1) colors = 1;
    ImGui::PopStyleColor(colors);
    if (g_cardDepth < 0) g_cardDepth = 0;
}

void Badge(const char* text, const ImVec4& color) {
    const ImGuiStyle& s = ImGui::GetStyle();
    ImVec2 ts = ImGui::CalcTextSize(text);
    ImVec2 pad(Scaled(8.0f), Scaled(3.0f));
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 size(ts.x + pad.x * 2, ts.y + pad.y * 2);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Nen mo cua chinh mau chu -> hai hoa, khong can dinh nghia them mau nen.
    ImU32 bg = ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, 0.16f));
    ImU32 br = ImGui::GetColorU32(ImVec4(color.x, color.y, color.z, 0.45f));
    const float round = size.y * 0.5f;
    dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), bg, round);
    dl->AddRect(p, ImVec2(p.x + size.x, p.y + size.y), br, round);
    dl->AddText(ImVec2(p.x + pad.x, p.y + pad.y), ImGui::GetColorU32(color), text);

    ImGui::Dummy(size);
    (void)s;
}

void SectionHeader(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, Col::kMuted);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();

    // Duong ke mo ngay duoi tieu de
    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    float y = p.y + Scaled(2);
    ImGui::GetWindowDrawList()->AddLine(ImVec2(p.x, y), ImVec2(p.x + w, y),
                                        ImGui::GetColorU32(ImGuiCol_Separator), 1.0f);
    ImGui::Dummy(ImVec2(0, Scaled(6)));
}

float SectionHeaderHeight() {
    const ImGuiStyle& s = ImGui::GetStyle();
    // Khop SectionHeader(): 1 dong chu + Dummy(6) + ItemSpacing sau MOI item (2 item).
    return ImGui::GetTextLineHeight() + s.ItemSpacing.y + Scaled(6) + s.ItemSpacing.y;
}

void Callout(const char* text, const ImVec4& accent, const ImVec4& bg) {
    const ImGuiStyle& s = ImGui::GetStyle();
    float availW = ImGui::GetContentRegionAvail().x;
    float padX = Scaled(12.0f), padY = Scaled(9.0f), barW = Scaled(4.0f);
    float textW = availW - padX * 2 - barW;
    if (textW < Scaled(40)) textW = Scaled(40);

    ImVec2 ts = ImGui::CalcTextSize(text, nullptr, false, textW);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImVec2 sz(availW, ts.y + padY * 2);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), ImGui::GetColorU32(bg), Scaled(6.0f));
    // Dai mau ben trai
    dl->AddRectFilled(p, ImVec2(p.x + barW, p.y + sz.y), ImGui::GetColorU32(accent), Scaled(6.0f),
                      ImDrawFlags_RoundCornersLeft);

    ImGui::SetCursorScreenPos(ImVec2(p.x + barW + padX, p.y + padY));
    ImGui::PushStyleColor(ImGuiCol_Text, accent);
    ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + textW);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();

    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + sz.y + s.ItemSpacing.y));
}

float CalloutHeight(const char* text) {
    const ImGuiStyle& s = ImGui::GetStyle();
    float availW = ImGui::GetContentRegionAvail().x;
    float padX = Scaled(12.0f), padY = Scaled(9.0f), barW = Scaled(4.0f);
    float textW = availW - padX * 2 - barW;
    if (textW < Scaled(40)) textW = Scaled(40);
    ImVec2 ts = ImGui::CalcTextSize(text, nullptr, false, textW);
    // Khop Callout(): than khoi + khoang cach day cursor xuong duoi.
    return ts.y + padY * 2 + s.ItemSpacing.y;
}

void TextMuted(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    ImGui::PushStyleColor(ImGuiCol_Text, Col::kMuted);
    ImGui::TextV(fmt, args);
    ImGui::PopStyleColor();
    va_end(args);
}

void TooltipIfHovered(const char* text) {
    if (ImGui::IsItemHovered() && text && *text) {
        ImGui::SetTooltip("%s", text);
    }
}

bool TextEllipsisMiddle(const char* text, float maxWidth) {
    if (!text) return false;
    float full = ImGui::CalcTextSize(text).x;
    if (full <= maxWidth) {
        ImGui::TextUnformatted(text);
        return false;
    }

    // Cat giua: giu ~40% dau va ~60% cuoi (duoi tep quan trong hon dau duong dan).
    std::string s(text);
    const char* kEll = "...";
    float ellW = ImGui::CalcTextSize(kEll).x;
    float budget = maxWidth - ellW;
    if (budget <= 0) {
        ImGui::TextUnformatted(kEll);
        return true;
    }

    size_t lo = 0, hi = s.size();
    std::string best = kEll;
    // Tim nhi phan so ky tu giu duoc.
    while (lo <= hi) {
        size_t mid = (lo + hi) / 2;
        if (mid >= s.size()) break;
        size_t headN = static_cast<size_t>(mid * 0.4);
        size_t tailN = mid - headN;
        if (tailN > s.size()) break;
        std::string cand = s.substr(0, headN) + kEll + s.substr(s.size() - tailN);
        if (ImGui::CalcTextSize(cand.c_str()).x <= maxWidth) {
            best = cand;
            lo = mid + 1;
        } else {
            if (mid == 0) break;
            hi = mid - 1;
        }
    }
    ImGui::TextUnformatted(best.c_str());
    return true;
}

bool AutoButton(const char* label, const ImVec4* tint) {
    const ImGuiStyle& s = ImGui::GetStyle();
    float w = ImGui::CalcTextSize(label).x + s.FramePadding.x * 2.0f;
    int pushed = 0;
    if (tint) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(tint->x, tint->y, tint->z, 0.55f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(tint->x, tint->y, tint->z, 0.80f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(tint->x, tint->y, tint->z, 1.00f));
        pushed = 3;
    }
    bool r = ImGui::Button(label, ImVec2(w, 0));
    if (pushed) ImGui::PopStyleColor(pushed);
    return r;
}

void VSpace(float px96) { ImGui::Dummy(ImVec2(0, Scaled(px96))); }

float VSpaceHeight(float px96) {
    // Dummy tao ra 1 item -> ImGui con them ItemSpacing.y sau no.
    return Scaled(px96) + ImGui::GetStyle().ItemSpacing.y;
}

}  // namespace mkt::ui
