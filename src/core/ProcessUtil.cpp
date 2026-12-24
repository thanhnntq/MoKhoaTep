#include "ProcessUtil.h"
#include "util/StringConv.h"
#include "util/Logger.h"

#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <sddl.h>
#include <vector>

#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "secur32.lib")

namespace mkt {

std::wstring GetProcessName(uint32_t pid) {
    HANDLE snap = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return {};
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    std::wstring name;
    if (::Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == pid) {
                name = pe.szExeFile;
                break;
            }
        } while (::Process32NextW(snap, &pe));
    }
    ::CloseHandle(snap);
    return name;
}

std::wstring GetProcessImagePath(uint32_t pid) {
    HANDLE h = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return {};
    wchar_t buf[1024];
    DWORD sz = 1024;
    std::wstring out;
    if (::QueryFullProcessImageNameW(h, 0, buf, &sz)) {
        out.assign(buf, sz);
    }
    ::CloseHandle(h);
    return out;
}

std::wstring GetProcessUserName(uint32_t pid) {
    HANDLE h = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return {};

    HANDLE token = nullptr;
    if (!::OpenProcessToken(h, TOKEN_QUERY, &token)) {
        ::CloseHandle(h);
        return {};
    }

    DWORD need = 0;
    ::GetTokenInformation(token, TokenUser, nullptr, 0, &need);
    if (need == 0) {
        ::CloseHandle(token);
        ::CloseHandle(h);
        return {};
    }
    std::vector<BYTE> buf(need);
    if (!::GetTokenInformation(token, TokenUser, buf.data(), need, &need)) {
        ::CloseHandle(token);
        ::CloseHandle(h);
        return {};
    }
    auto* tu = reinterpret_cast<TOKEN_USER*>(buf.data());

    wchar_t name[256] = {0};
    wchar_t domain[256] = {0};
    DWORD nameLen = 256, domainLen = 256;
    SID_NAME_USE sidUse;
    std::wstring out;
    if (::LookupAccountSidW(nullptr, tu->User.Sid, name, &nameLen, domain, &domainLen, &sidUse)) {
        out = std::wstring(domain) + L"\\" + name;
    }
    ::CloseHandle(token);
    ::CloseHandle(h);
    return out;
}

bool KillProcess(uint32_t pid, uint32_t exitCode) {
    HANDLE h = ::OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (!h) {
        MKT_LOG_ERROR(Fmt("Không mở được PID %u để kết thúc: %s", pid, LastErrorString().c_str()));
        return false;
    }
    BOOL ok = ::TerminateProcess(h, exitCode);
    if (!ok) {
        MKT_LOG_ERROR(Fmt("TerminateProcess(%u) that bai: %s", pid, LastErrorString().c_str()));
    }
    ::WaitForSingleObject(h, 2000);
    ::CloseHandle(h);
    return ok != FALSE;
}

bool IsProcessAlive(uint32_t pid) {
    HANDLE h = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return false;
    DWORD code = 0;
    BOOL ok = ::GetExitCodeProcess(h, &code);
    ::CloseHandle(h);
    return ok && code == STILL_ACTIVE;
}

}  // namespace mkt
