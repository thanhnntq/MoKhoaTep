// LogPanel.h - Hien thi log trong UI.
#pragma once

namespace mkt {

class LogPanel {
public:
    // Goi trong vung ImGui hien tai (vi du sau ImGui::BeginChild)
    void Draw();

    // True neu user dong panel.
    bool open_ = true;

private:
    bool autoScroll_ = true;
    int  filterLevel_ = 0;  // 0=Debug+, 1=Info+, 2=Warn+, 3=Error
    char search_[256] = {0};
};

}  // namespace mkt
