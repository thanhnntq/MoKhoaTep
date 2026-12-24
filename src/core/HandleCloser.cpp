#include "HandleCloser.h"
#include "NtApi.h"
#include "util/Logger.h"
#include "util/StringConv.h"
#include "util/ScopeGuard.h"

#include <windows.h>
#include <RestartManager.h>

#pragma comment(lib, "rstrtmgr.lib")

namespace mkt {

bool ForceCloseHandle(uint32_t pid, uint64_t handleValue) {
    HANDLE hProc = ::OpenProcess(PROCESS_DUP_HANDLE, FALSE, static_cast<DWORD>(pid));
    if (!hProc) {
        MKT_LOG_ERROR(Fmt("OpenProcess(PROCESS_DUP_HANDLE, %u) that bai: %s", pid,
                          LastErrorString().c_str()));
        return false;
    }
    MKT_SCOPE_GUARD({ ::CloseHandle(hProc); });

    HANDLE dup = nullptr;
    BOOL ok = ::DuplicateHandle(hProc, reinterpret_cast<HANDLE>(handleValue),
                                ::GetCurrentProcess(), &dup, 0, FALSE, DUPLICATE_CLOSE_SOURCE);
    if (!ok) {
        MKT_LOG_ERROR(Fmt("DuplicateHandle(CLOSE_SOURCE) that bai PID=%u h=0x%llX: %s", pid,
                          handleValue, LastErrorString().c_str()));
        return false;
    }
    if (dup) ::CloseHandle(dup);
    MKT_LOG_INFO(Fmt("Đóng cưỡng bức handle PID=%u h=0x%llX thành công.", pid, handleValue));
    return true;
}

int ForceCloseHandles(const FileLockInfo& info) {
    int closed = 0;
    for (const auto& h : info.handles) {
        if (ForceCloseHandle(info.pid, h.handleValue)) ++closed;
    }
    return closed;
}

int RestartManagerShutdown(const std::wstring& path, bool forceShutdown) {
    DWORD sess = 0;
    WCHAR key[CCH_RM_SESSION_KEY + 1] = {0};
    if (::RmStartSession(&sess, 0, key) != ERROR_SUCCESS) return 0;
    MKT_SCOPE_GUARD({ ::RmEndSession(sess); });

    LPCWSTR files[1] = {path.c_str()};
    if (::RmRegisterResources(sess, 1, files, 0, nullptr, 0, nullptr) != ERROR_SUCCESS) return 0;

    DWORD r =
        ::RmShutdown(sess, forceShutdown ? RmForceShutdown : 0, nullptr);
    if (r != ERROR_SUCCESS) {
        MKT_LOG_WARN(Fmt("RmShutdown(%s) tra ve %s",
                         forceShutdown ? "Force" : "Normal", FormatWin32Error(r).c_str()));
        return 0;
    }
    MKT_LOG_INFO(Fmt("RmShutdown(%s) thành công.", forceShutdown ? "Force" : "Normal"));
    // Khong biet chinh xac so process, tra ve 1 lam tin hieu "OK".
    return 1;
}

int RestartManagerRestart(const std::wstring& path) {
    DWORD sess = 0;
    WCHAR key[CCH_RM_SESSION_KEY + 1] = {0};
    if (::RmStartSession(&sess, 0, key) != ERROR_SUCCESS) return 0;
    MKT_SCOPE_GUARD({ ::RmEndSession(sess); });

    LPCWSTR files[1] = {path.c_str()};
    if (::RmRegisterResources(sess, 1, files, 0, nullptr, 0, nullptr) != ERROR_SUCCESS) return 0;

    DWORD r = ::RmRestart(sess, 0, nullptr);
    if (r != ERROR_SUCCESS) {
        MKT_LOG_WARN(Fmt("RmRestart that bai: %s", FormatWin32Error(r).c_str()));
        return 0;
    }
    return 1;
}

}  // namespace mkt
