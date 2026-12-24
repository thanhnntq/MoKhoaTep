#include "LogPanel.h"
#include "app/Localization.h"
#include "util/Logger.h"

#include <imgui.h>
#include <algorithm>
#include <cstring>

namespace mkt {

namespace {
ImVec4 LevelColor(LogLevel l) {
    switch (l) {
        case LogLevel::Debug: return ImVec4(0.65f, 0.65f, 0.70f, 1.0f);
        case LogLevel::Info:  return ImVec4(0.80f, 0.85f, 0.95f, 1.0f);
        case LogLevel::Warn:  return ImVec4(0.95f, 0.80f, 0.30f, 1.0f);
        case LogLevel::Error: return ImVec4(0.95f, 0.40f, 0.40f, 1.0f);
    }
    return ImVec4(1, 1, 1, 1);
}
const char* LevelStr(LogLevel l) {
    // Do rong co dinh 5 ky tu -> cac cot noi dung thang hang.
    switch (l) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info:  return " INFO";
        case LogLevel::Warn:  return " WARN";
        case LogLevel::Error: return "ERROR";
    }
    return "  ???";
}
}  // namespace

void LogPanel::Draw() {
    // Dung Button thuong (khong SmallButton) de chu khong bi cat khi FramePadding lon.
    // AlignTextToFramePadding can chinh chu "Nhat ky" giua dong cung cac control khac (button, checkbox, combo).
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(L::kLogTitle);
    ImGui::SameLine();
    if (ImGui::Button(L::kLogClear)) {
        Logger::Instance().Clear();
    }
    ImGui::SameLine();
    ImGui::Checkbox(L::kLogAutoScroll, &autoScroll_);
    ImGui::SameLine();
    // Width du cho text "Debug+" + arrow + FramePadding lon.
    const char* levels[] = {"Debug+", "Info+", "Warn+", "Error"};
    float lvlW = 0;
    for (auto* l : levels) lvlW = std::max(lvlW, ImGui::CalcTextSize(l).x);
    lvlW += ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.x * 2 + 8;
    ImGui::SetNextItemWidth(lvlW);
    ImGui::Combo("##lvl", &filterLevel_, levels, IM_ARRAYSIZE(levels));
    ImGui::SameLine();
    // Search input stretch het khoang con lai (toi thieu 120 px).
    float searchW = ImGui::GetContentRegionAvail().x;
    if (searchW < 120) searchW = 120;
    ImGui::SetNextItemWidth(searchW);
    ImGui::InputTextWithHint("##search", L::kLogSearchHint, search_, sizeof(search_));

    ImGui::Separator();
    ImGui::BeginChild("##log_scroll", ImVec2(0, 0), true,
                      ImGuiWindowFlags_HorizontalScrollbar);

    auto entries = Logger::Instance().Snapshot();
    std::string filter = search_;
    std::transform(filter.begin(), filter.end(), filter.begin(),
                   [](char c) { return (char)std::tolower((unsigned char)c); });

    for (const auto& e : entries) {
        if (static_cast<int>(e.level) < filterLevel_) continue;
        if (!filter.empty()) {
            std::string low = e.message;
            std::transform(low.begin(), low.end(), low.begin(),
                           [](char c) { return (char)std::tolower((unsigned char)c); });
            if (low.find(filter) == std::string::npos) continue;
        }

        // Thoi gian mo dan, muc do dam mau, noi dung mau trung tinh -> de quet mat.
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.42f, 0.45f, 0.50f, 1.0f));
        ImGui::TextUnformatted(e.time.c_str());
        ImGui::PopStyleColor();

        ImGui::SameLine(0, 8);
        ImGui::PushStyleColor(ImGuiCol_Text, LevelColor(e.level));
        ImGui::TextUnformatted(LevelStr(e.level));
        ImGui::PopStyleColor();

        ImGui::SameLine(0, 8);
        if (e.level == LogLevel::Warn || e.level == LogLevel::Error) {
            ImGui::PushStyleColor(ImGuiCol_Text, LevelColor(e.level));
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.80f, 0.83f, 0.88f, 1.0f));
        }
        ImGui::TextUnformatted(e.message.c_str());
        ImGui::PopStyleColor();
    }

    if (autoScroll_ && ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
        ImGui::SetScrollHereY(1.0f);
    }
    ImGui::EndChild();
}

}  // namespace mkt
