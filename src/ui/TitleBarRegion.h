// TitleBarRegion.h - chia se thong tin vung "title bar" giua WndProc va MainWindow.
// MainWindow update moi frame; WndProc doc trong WM_NCHITTEST de quyet dinh drag vs client.
#pragma once

namespace mkt {

// Tat ca toa do o WINDOW-LOCAL space (cung he toa do voi GetClientRect).
struct TitleBarRegion {
    int titleBarHeight = 32;
    // Khoang X trong title bar la HTCAPTION (drag). Ngoai khoang nay -> HTCLIENT.
    int dragLeft = 240;
    int dragRight = 800;   // se duoc cap nhat
};

// Singleton instance.
TitleBarRegion& GetTitleBarRegion();

}  // namespace mkt
