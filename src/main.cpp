// main.cpp - Entry point cua MoKhoaTep (WinMain).
#include "app/App.h"
#include "core/Privileges.h"
#include "integration/CommandLine.h"
#include "integration/ShellContextMenu.h"
#include "integration/SystemElevate.h"
#include "util/Logger.h"
#include "util/StringConv.h"

#include <windows.h>
#include <objbase.h>

int APIENTRY wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPWSTR, _In_ int) {
    using namespace mkt;

    // Parse command line truoc - service-mode khong dung UI/COM
    auto cmd = ParseCommandLine();
    if (cmd.serviceMode) {
        // Khong init logger qua %LOCALAPPDATA% trong service (chay duoi SYSTEM)
        // Goi StartServiceCtrlDispatcher
        return RunAsServiceMode();
    }

    // COM cho IFileOpenDialog
    ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    // Logger
    Logger::Instance().Init();
    MKT_LOG_INFO("MoKhoaTep đang khởi động...");
    // Ghi ro BAN BUILD va DUONG DAN EXE dang chay. Cuc ky quan trong khi chan doan:
    // neu chay nham EXE cu, log se lo ra ngay thay vi phai doan.
    {
        wchar_t exePath[1024] = {0};
        DWORD n = ::GetModuleFileNameW(nullptr, exePath, 1024);
        MKT_LOG_INFO(std::string("Build: " __DATE__ " " __TIME__ " | EXE: ") +
                     (n ? ToUtf8(std::wstring(exePath, n)) : std::string("<?>")));
    }
    if (cmd.systemLaunched) {
        MKT_LOG_INFO("Instance nay duoc launch duoi quyen SYSTEM.");
    }
    if (IsRunningAsAdmin()) {
        MKT_LOG_INFO("Đang chạy với quyền Administrator.");
    } else {
        MKT_LOG_WARN("Không có quyền Administrator — một số chức năng có thể không hoạt động.");
    }
    EnableAllUsefulPrivileges();

    if (cmd.doRegister) {
        bool ok = RegisterShellMenu();
        if (cmd.silent) {
            ::CoUninitialize();
            return ok ? 0 : 1;
        }
    }
    if (cmd.doUnregister) {
        bool ok = UnregisterShellMenu();
        if (cmd.silent) {
            ::CoUninitialize();
            return ok ? 0 : 1;
        }
    }

    // Tao app
    App app;
    if (!cmd.filePath.empty()) {
        app.SetInitialFile(cmd.filePath);
    }
    if (!app.Init()) {
        MKT_LOG_ERROR("Khởi tạo thất bại.");
        ::MessageBoxW(nullptr, L"Khởi tạo thất bại. Vui lòng xem tệp nhật ký để biết chi tiết.",
                      L"MoKhoaTep", MB_ICONERROR);
        ::CoUninitialize();
        return 1;
    }

    int rc = app.Run();
    MKT_LOG_INFO("MoKhoaTep kết thúc.");
    ::CoUninitialize();
    return rc;
}
