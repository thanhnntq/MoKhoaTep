// Theme.h - Tuy chinh style cho ImGui (dark, dep, ho tro tieng Viet)
#pragma once

struct ImGuiIO;

namespace mkt {

// Ap dung theme va load font ho tro tieng Viet.
// Goi sau ImGui::CreateContext().
void ApplyTheme(ImGuiIO& io, float dpiScale = 1.0f);

// Ti le DPI dang dung (1.0 = 96 DPI, 2.0 = man hinh 200%).
// ImGui da tu nhan style/font theo ti le nay, NHUNG cac hang so pixel viet tay
// trong code ve (vd: chieu cao icon 46px) thi khong. Nhan chung voi UiScale()
// de bo cuc giu dung ti le tren moi man hinh.
// An toan goi truoc ApplyTheme (tra ve 1.0).
float UiScale();

}  // namespace mkt
