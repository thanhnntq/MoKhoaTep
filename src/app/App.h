// App.h - Vong doi ung dung: tao cua so Win32, init D3D11+ImGui, render loop.
#pragma once

#include <string>
#include <memory>

namespace mkt {

class MainWindow;

class App {
public:
    App();
    ~App();

    // Khoi tao tat ca subsystem. Tra ve false neu loi.
    bool Init();

    // Goi khi nguoi dung tu keo doi kich thuoc cua so (WM_EXITSIZEMOVE).
    void NotifyUserResized();

    // Chay event loop cho den khi user dong cua so.
    int Run();

    // Tep tin se duoc nap luc khoi dong (vd tu command line / shell).
    void SetInitialFile(std::wstring path) { initialFile_ = std::move(path); }

private:
    void* hwnd_ = nullptr;  // HWND
    std::unique_ptr<MainWindow> mainWindow_;
    std::wstring initialFile_;

    // D3D11 state nam trong .cpp duoi dang static
    bool initialized_ = false;

    bool InitWindow();
    bool InitGraphics();
    void Shutdown();
    void RenderFrame();
};

}  // namespace mkt
