#include "Theme.h"

#include <imgui.h>
#include <windows.h>

#include <vector>
#include <string>
#include <filesystem>

namespace mkt {

namespace {

// Ti le DPI hien hanh, do ApplyTheme() ghi lai de phan con lai cua UI dung chung.
float g_uiScale = 1.0f;

// Load file font tu Windows\Fonts neu co.
std::vector<unsigned char> LoadFontFile(const wchar_t* name) {
    wchar_t winDir[MAX_PATH];
    if (::GetWindowsDirectoryW(winDir, MAX_PATH) == 0) return {};
    std::wstring path = std::wstring(winDir) + L"\\Fonts\\" + name;
    HANDLE h = ::CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return {};
    DWORD sz = ::GetFileSize(h, nullptr);
    if (sz == 0 || sz == INVALID_FILE_SIZE) {
        ::CloseHandle(h);
        return {};
    }
    std::vector<unsigned char> buf(sz);
    DWORD read = 0;
    BOOL ok = ::ReadFile(h, buf.data(), sz, &read, nullptr);
    ::CloseHandle(h);
    if (!ok || read != sz) return {};
    return buf;
}

}  // namespace

float UiScale() { return g_uiScale; }

void ApplyTheme(ImGuiIO& io, float dpiScale) {
    if (dpiScale > 0.0f) g_uiScale = dpiScale;
    ImGui::StyleColorsDark();

    ImGuiStyle& s = ImGui::GetStyle();
    // Bo goc dong bo: cang lon cang "mem", nhung phai nhat quan giua cac loai widget.
    s.WindowRounding = 6.0f;
    s.ChildRounding = 6.0f;
    s.FrameRounding = 4.0f;
    s.GrabRounding = 4.0f;
    s.ScrollbarRounding = 6.0f;
    s.TabRounding = 4.0f;
    s.PopupRounding = 6.0f;

    // Khoang dem GON: du tho cho de nhin nhung khong pho truong,
    // giup cua so nho lai dang ke ma van thoang.
    s.WindowPadding = ImVec2(10, 8);
    // Chieu cao frame van du de chu tieng Viet co dau khong bi cat.
    s.FramePadding = ImVec2(9, 5);
    s.ItemSpacing = ImVec2(6, 5);
    s.ItemInnerSpacing = ImVec2(5, 4);
    s.CellPadding = ImVec2(6, 3);
    s.IndentSpacing = 16.0f;

    // Vien mong 1px cho moi thanh phan -> nhin sac net, co chieu sau.
    s.WindowBorderSize = 1.0f;
    s.ChildBorderSize = 1.0f;
    s.FrameBorderSize = 0.0f;
    s.PopupBorderSize = 1.0f;
    s.TabBorderSize = 0.0f;

    s.ScrollbarSize = 10.0f;
    s.GrabMinSize = 10.0f;

    // Can giua nhan trong cac thanh phan co khung.
    s.WindowTitleAlign = ImVec2(0.5f, 0.5f);
    s.ButtonTextAlign = ImVec2(0.5f, 0.5f);
    s.SelectableTextAlign = ImVec2(0.0f, 0.5f);
    s.SeparatorTextBorderSize = 1.0f;
    s.SeparatorTextAlign = ImVec2(0.0f, 0.5f);
    s.SeparatorTextPadding = ImVec2(16, 6);

    // Lam min duong cong / vien.
    s.AntiAliasedLines = true;
    s.AntiAliasedLinesUseTex = true;
    s.AntiAliasedFill = true;

    // Bang mau toi trung tinh (hoi ngA xanh) + diem nhan xanh duong.
    // Nen chia 3 tang do sau: Window (toi nhat) < Child/Card < Frame (sang nhat).
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text]                 = ImVec4(0.90f, 0.92f, 0.95f, 1.00f);
    c[ImGuiCol_TextDisabled]         = ImVec4(0.48f, 0.50f, 0.55f, 1.00f);
    c[ImGuiCol_WindowBg]             = ImVec4(0.086f, 0.090f, 0.102f, 1.00f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.114f, 0.121f, 0.137f, 1.00f);
    c[ImGuiCol_PopupBg]              = ImVec4(0.098f, 0.105f, 0.121f, 0.99f);
    c[ImGuiCol_Border]               = ImVec4(0.22f, 0.24f, 0.28f, 1.00f);
    c[ImGuiCol_BorderShadow]         = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

    c[ImGuiCol_FrameBg]              = ImVec4(0.16f, 0.17f, 0.20f, 1.00f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.20f, 0.22f, 0.26f, 1.00f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.24f, 0.26f, 0.31f, 1.00f);

    c[ImGuiCol_TitleBg]              = ImVec4(0.098f, 0.105f, 0.121f, 1.00f);
    c[ImGuiCol_TitleBgActive]        = ImVec4(0.13f, 0.15f, 0.19f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed]     = ImVec4(0.098f, 0.105f, 0.121f, 1.00f);
    c[ImGuiCol_MenuBarBg]            = ImVec4(0.098f, 0.105f, 0.121f, 1.00f);

    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.26f, 0.28f, 0.33f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.33f, 0.36f, 0.42f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive]  = ImVec4(0.40f, 0.44f, 0.51f, 1.00f);

    c[ImGuiCol_Header]               = ImVec4(0.20f, 0.42f, 0.72f, 0.45f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.24f, 0.50f, 0.84f, 0.65f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.28f, 0.56f, 0.92f, 0.85f);

    c[ImGuiCol_Button]               = ImVec4(0.20f, 0.23f, 0.29f, 1.00f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.26f, 0.42f, 0.66f, 1.00f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.22f, 0.48f, 0.80f, 1.00f);

    c[ImGuiCol_CheckMark]            = ImVec4(0.35f, 0.68f, 0.98f, 1.00f);
    c[ImGuiCol_SliderGrab]           = ImVec4(0.30f, 0.60f, 0.95f, 1.00f);
    c[ImGuiCol_SliderGrabActive]     = ImVec4(0.38f, 0.68f, 1.00f, 1.00f);

    c[ImGuiCol_Separator]            = ImVec4(0.20f, 0.22f, 0.26f, 1.00f);
    c[ImGuiCol_SeparatorHovered]     = ImVec4(0.28f, 0.50f, 0.80f, 0.78f);
    c[ImGuiCol_SeparatorActive]      = ImVec4(0.32f, 0.58f, 0.92f, 1.00f);

    c[ImGuiCol_ResizeGrip]           = ImVec4(0.28f, 0.50f, 0.80f, 0.20f);
    c[ImGuiCol_ResizeGripHovered]    = ImVec4(0.30f, 0.58f, 0.92f, 0.55f);
    c[ImGuiCol_ResizeGripActive]     = ImVec4(0.34f, 0.64f, 1.00f, 0.85f);

    c[ImGuiCol_Tab]                  = ImVec4(0.14f, 0.16f, 0.20f, 1.00f);
    c[ImGuiCol_TabHovered]           = ImVec4(0.26f, 0.46f, 0.74f, 0.85f);
    c[ImGuiCol_TabActive]            = ImVec4(0.20f, 0.40f, 0.68f, 1.00f);

    // Bang: vien mo + soc xen ke rat nhe cho de doc.
    c[ImGuiCol_TableHeaderBg]        = ImVec4(0.145f, 0.158f, 0.185f, 1.00f);
    c[ImGuiCol_TableBorderStrong]    = ImVec4(0.22f, 0.24f, 0.29f, 1.00f);
    c[ImGuiCol_TableBorderLight]     = ImVec4(0.17f, 0.19f, 0.23f, 1.00f);
    c[ImGuiCol_TableRowBg]           = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_TableRowBgAlt]        = ImVec4(1.00f, 1.00f, 1.00f, 0.020f);

    c[ImGuiCol_TextSelectedBg]       = ImVec4(0.28f, 0.52f, 0.86f, 0.40f);
    c[ImGuiCol_NavHighlight]         = ImVec4(0.35f, 0.65f, 1.00f, 0.80f);
    c[ImGuiCol_ModalWindowDimBg]     = ImVec4(0.02f, 0.03f, 0.05f, 0.62f);

    if (dpiScale > 1.0f) {
        s.ScaleAllSizes(dpiScale);
    }

    // ----- Load font Segoe UI (co dau tieng Viet) -----
    io.Fonts->Clear();

    static const ImWchar kVietnameseRanges[] = {
        0x0020, 0x00FF,  // Basic Latin + Latin Supplement
        0x0100, 0x017F,  // Latin Extended-A
        0x0180, 0x024F,  // Latin Extended-B
        0x1E00, 0x1EFF,  // Latin Extended Additional (Vietnamese)
        0x2000, 0x206F,  // General Punctuation
        0x25A0, 0x25FF,  // Geometric Shapes (cho min/max button: □ ▢)
        0x2700, 0x27BF,  // Dingbats (cho close button: ✕)
        0
    };

    auto segoe = LoadFontFile(L"segoeui.ttf");
    if (!segoe.empty()) {
        ImFontConfig cfg;
        cfg.FontDataOwnedByAtlas = false;  // memory cua ta
        cfg.OversampleH = 2;
        cfg.OversampleV = 2;
        // 14pt la co chu chuan cho ung dung cong cu tren Windows (Segoe UI 9pt ~ 12px
        // o 96 DPI; ta dung 14 cho de doc ma khong chiem cho).
        float fontSize = 14.0f * dpiScale;
        io.Fonts->AddFontFromMemoryTTF(segoe.data(), static_cast<int>(segoe.size()), fontSize, &cfg,
                                       kVietnameseRanges);
    } else {
        io.Fonts->AddFontDefault();
    }
    // Giu segoe trong static vector de song mai (FontDataOwnedByAtlas=false)
    static std::vector<unsigned char> s_segoeBuffer;
    s_segoeBuffer = std::move(segoe);
}

}  // namespace mkt
