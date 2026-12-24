// ConfirmDialog.h - Helper hien thi modal xac nhan (Yes/No) trong ImGui.
#pragma once

#include <string>
#include <functional>

namespace mkt {

// Goi yeu cau mo dialog. onYes/onNo se duoc goi khi user chon.
// Dialog dung modal, render bang RenderConfirmDialogs() trong moi frame.
void OpenConfirmDialog(std::string title, std::string message, std::function<void()> onYes,
                       std::function<void()> onNo = nullptr);

// Render tat ca confirm dialog dang pending. Goi 1 lan/frame.
void RenderConfirmDialogs();

// Helper hien thi message box thong tin don gian (1 nut OK)
void ShowInfoMessage(std::string title, std::string message);

}  // namespace mkt
