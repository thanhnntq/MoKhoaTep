#include "ConfirmDialog.h"
#include "app/Localization.h"

#include <imgui.h>
#include <vector>
#include <string>

namespace mkt {

namespace {

struct PendingDialog {
    std::string title;
    std::string message;
    std::function<void()> onYes;
    std::function<void()> onNo;
    bool isInfo = false;
    bool justRequested = true;  // can OpenPopup o frame nay
};

std::vector<PendingDialog> g_dialogs;

}  // namespace

void OpenConfirmDialog(std::string title, std::string message, std::function<void()> onYes,
                       std::function<void()> onNo) {
    PendingDialog d;
    d.title = std::move(title);
    d.message = std::move(message);
    d.onYes = std::move(onYes);
    d.onNo = std::move(onNo);
    g_dialogs.push_back(std::move(d));
}

void ShowInfoMessage(std::string title, std::string message) {
    PendingDialog d;
    d.title = std::move(title);
    d.message = std::move(message);
    d.isInfo = true;
    g_dialogs.push_back(std::move(d));
}

void RenderConfirmDialogs() {
    if (g_dialogs.empty()) return;

    // Chi xu ly 1 dialog tai 1 thoi diem (cai dau tien)
    auto& d = g_dialogs.front();
    const char* id = d.title.empty() ? L::kDlgConfirmTitle : d.title.c_str();

    if (d.justRequested) {
        ImGui::OpenPopup(id);
        d.justRequested = false;
    }

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(420, 0), ImGuiCond_Appearing);

    bool open = true;
    if (ImGui::BeginPopupModal(id, &open,
                               ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse)) {
        ImGui::TextWrapped("%s", d.message.c_str());
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        if (d.isInfo) {
            if (ImGui::Button(L::kDlgOk, ImVec2(120, 0)) ||
                ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                ImGui::CloseCurrentPopup();
                g_dialogs.erase(g_dialogs.begin());
                ImGui::EndPopup();
                return;
            }
        } else {
            if (ImGui::Button(L::kDlgYes, ImVec2(120, 0)) || ImGui::IsKeyPressed(ImGuiKey_Enter)) {
                ImGui::CloseCurrentPopup();
                auto cb = std::move(d.onYes);
                g_dialogs.erase(g_dialogs.begin());
                ImGui::EndPopup();
                if (cb) cb();
                return;
            }
            ImGui::SameLine();
            if (ImGui::Button(L::kDlgNo, ImVec2(120, 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                ImGui::CloseCurrentPopup();
                auto cb = std::move(d.onNo);
                g_dialogs.erase(g_dialogs.begin());
                ImGui::EndPopup();
                if (cb) cb();
                return;
            }
        }
        ImGui::EndPopup();
    }

    if (!open) {
        // User dong popup bang nut X
        auto cb = std::move(d.onNo);
        g_dialogs.erase(g_dialogs.begin());
        if (cb) cb();
    }
}

}  // namespace mkt
