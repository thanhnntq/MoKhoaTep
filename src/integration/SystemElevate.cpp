#include "SystemElevate.h"
#include "util/Logger.h"
#include "util/StringConv.h"
#include "util/ScopeGuard.h"

#include <windows.h>
#include <wtsapi32.h>
#include <userenv.h>
#include <tlhelp32.h>
#include <sddl.h>
#include <vector>
#include <string>

#pragma comment(lib, "wtsapi32.lib")
#pragma comment(lib, "userenv.lib")

namespace mkt {

namespace {

constexpr const wchar_t* kServiceName = L"MoKhoaTepElevator";
constexpr const wchar_t* kServiceDisplay = L"MoKhoaTep SYSTEM Elevator";

bool EnablePriv(const wchar_t* name) {
    HANDLE tok = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(),
                            TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok))
        return false;
    bool ok = false;
    LUID luid;
    if (::LookupPrivilegeValueW(nullptr, name, &luid)) {
        TOKEN_PRIVILEGES tp{};
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Luid = luid;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (::AdjustTokenPrivileges(tok, FALSE, &tp, sizeof(tp), nullptr, nullptr))
            ok = (::GetLastError() == ERROR_SUCCESS);
    }
    ::CloseHandle(tok);
    return ok;
}

std::wstring GetExePath() {
    wchar_t buf[1024];
    DWORD n = ::GetModuleFileNameW(nullptr, buf, 1024);
    return std::wstring(buf, n);
}

// Tim PID cua winlogon.exe trong session do.
DWORD FindWinlogonPid(DWORD sessionId) {
    HANDLE snap = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    DWORD result = 0;
    if (::Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"winlogon.exe") == 0) {
                DWORD sid = 0;
                if (::ProcessIdToSessionId(pe.th32ProcessID, &sid) && sid == sessionId) {
                    result = pe.th32ProcessID;
                    break;
                }
            }
        } while (::Process32NextW(snap, &pe));
    }
    ::CloseHandle(snap);
    return result;
}

// Spawn lai exe duoi SYSTEM nhung trong session interactive cua user.
// Dung token cua winlogon.exe + CreateProcessWithTokenW (chi can SeImpersonatePrivilege - Admin co).
bool LaunchAsSystemInUserSession(const std::wstring& exePath, const std::wstring& extraArgs) {
    EnablePriv(SE_DEBUG_NAME);
    EnablePriv(SE_IMPERSONATE_NAME);
    EnablePriv(SE_ASSIGNPRIMARYTOKEN_NAME);
    EnablePriv(SE_INCREASE_QUOTA_NAME);

    DWORD sessionId = ::WTSGetActiveConsoleSessionId();
    MKT_LOG_INFO(Fmt("WTSGetActiveConsoleSessionId = %u (cur=%u)",
                     sessionId, ::GetCurrentProcessId()));
    if (sessionId == 0xFFFFFFFF) {
        // Fallback: dung session cua chinh process Admin hien tai
        ::ProcessIdToSessionId(::GetCurrentProcessId(), &sessionId);
        MKT_LOG_WARN(Fmt("Fallback sang session cua process Admin = %u", sessionId));
    }

    DWORD wlPid = FindWinlogonPid(sessionId);
    if (wlPid == 0) {
        MKT_LOG_ERROR(Fmt("Không tìm được winlogon.exe trong phiên %u.", sessionId));
        return false;
    }
    MKT_LOG_INFO(Fmt("Winlogon PID = %u trong session %u", wlPid, sessionId));

    HANDLE hProc = ::OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION,
                                 FALSE, wlPid);
    if (!hProc) {
        // Try only LIMITED
        hProc = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, wlPid);
    }
    if (!hProc) {
        MKT_LOG_ERROR(Fmt("OpenProcess(winlogon=%u) that bai: %s", wlPid,
                          LastErrorString().c_str()));
        return false;
    }
    MKT_SCOPE_GUARD({ ::CloseHandle(hProc); });

    HANDLE hToken = nullptr;
    if (!::OpenProcessToken(hProc,
                            TOKEN_DUPLICATE | TOKEN_QUERY | TOKEN_IMPERSONATE |
                                TOKEN_ASSIGN_PRIMARY,
                            &hToken)) {
        MKT_LOG_ERROR(Fmt("OpenProcessToken that bai: %s", LastErrorString().c_str()));
        return false;
    }
    MKT_SCOPE_GUARD({ ::CloseHandle(hToken); });

    HANDLE dupToken = nullptr;
    if (!::DuplicateTokenEx(hToken, MAXIMUM_ALLOWED, nullptr, SecurityImpersonation,
                            TokenPrimary, &dupToken)) {
        MKT_LOG_ERROR(Fmt("DuplicateTokenEx that bai: %s", LastErrorString().c_str()));
        return false;
    }
    MKT_SCOPE_GUARD({ ::CloseHandle(dupToken); });

    // Ep token ve dung SESSION dang hien thi. Token winlogon thuong da dung session,
    // nhung neu Admin process nam o session khac (vd chay qua RDP / service) thi
    // tien trinh moi se sinh ra o session khong co man hinh -> cua so KHONG HIEN,
    // nguoi dung tuong la "khong hoat dong".
    if (!::SetTokenInformation(dupToken, TokenSessionId, &sessionId, sizeof(sessionId))) {
        // Khong chet nguoi: neu that bai thi van thu chay tiep.
        MKT_LOG_WARN(Fmt("SetTokenInformation(TokenSessionId=%u) that bai: %s",
                         sessionId, LastErrorString().c_str()));
    }

    LPVOID env = nullptr;
    ::CreateEnvironmentBlock(&env, dupToken, FALSE);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.lpDesktop = const_cast<LPWSTR>(L"winsta0\\default");
    PROCESS_INFORMATION pi{};

    std::wstring cmd = L"\"" + exePath + L"\"";
    if (!extraArgs.empty()) {
        cmd += L" ";
        cmd += extraArgs;
    }
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(0);

    // CreateProcessWithTokenW chi yeu cau SeImpersonatePrivilege (Admin co san).
    // Khong can SeAssignPrimaryTokenPrivilege/SeTcbPrivilege nhu CreateProcessAsUserW.
    //
    // QUAN TRONG - dwLogonFlags = 0, KHONG dung LOGON_WITH_PROFILE:
    // LOGON_WITH_PROFILE bat Windows nap user profile cua token. Voi token SYSTEM,
    // viec nap profile (C:\Windows\System32\config\systemprofile) thuong that bai
    // hoac lam tien trinh moi thoat ngay -> nguoi dung thay "khong co gi xay ra".
    // Ta khong can profile: app chi ve UI va goi Win32 API.
    BOOL ok = ::CreateProcessWithTokenW(
        dupToken,
        0,
        exePath.c_str(),
        cmdBuf.data(),
        CREATE_UNICODE_ENVIRONMENT | NORMAL_PRIORITY_CLASS,
        env,
        nullptr,
        &si,
        &pi);

    if (!ok) {
        DWORD err = ::GetLastError();
        MKT_LOG_WARN(Fmt("CreateProcessWithTokenW thất bại: %s. Đang thử CreateProcessAsUserW...",
                         FormatWin32Error(err).c_str()));
        // Fallback: CreateProcessAsUserW (yeu cau SeAssignPrimaryTokenPrivilege)
        ok = ::CreateProcessAsUserW(dupToken, exePath.c_str(), cmdBuf.data(), nullptr, nullptr,
                                    FALSE, CREATE_UNICODE_ENVIRONMENT | NORMAL_PRIORITY_CLASS,
                                    env, nullptr, &si, &pi);
        if (!ok) {
            MKT_LOG_ERROR(Fmt("CreateProcessAsUserW cung that bai: %s",
                              LastErrorString().c_str()));
        }
    }

    if (env) ::DestroyEnvironmentBlock(env);

    if (!ok) return false;

    ::CloseHandle(pi.hThread);

    // KIEM CHUNG THAT SU: truoc day chi cho ra "thanh cong" ngay khi CreateProcess
    // tra ve TRUE. Nhung tien trinh moi co the thoat ngay sau do (vd loi nap profile,
    // thieu quyen truy cap desktop...) -> nguoi dung thay "khong co gi xay ra" va
    // log lai bao thanh cong. Nay ta cho 1.5s roi kiem tra no con song khong.
    ::WaitForSingleObject(pi.hProcess, 1500);
    DWORD exitCode = STILL_ACTIVE;
    ::GetExitCodeProcess(pi.hProcess, &exitCode);
    ::CloseHandle(pi.hProcess);

    if (exitCode != STILL_ACTIVE) {
        MKT_LOG_ERROR(Fmt("Tiến trình SYSTEM (PID %u) đã thoát ngay với mã %u. "
                          "Nâng quyền KHÔNG thành công.", pi.dwProcessId, exitCode));
        return false;
    }

    MKT_LOG_INFO(Fmt("Đã khởi chạy MoKhoaTep dưới quyền SYSTEM (PID %u).", pi.dwProcessId));
    return true;
}

// ---------- Service entry (khi chay --service-mode) ----------
SERVICE_STATUS_HANDLE g_svcHandle = nullptr;
SERVICE_STATUS g_svcStatus{};

void UpdateStatus(DWORD state) {
    g_svcStatus.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    g_svcStatus.dwCurrentState = state;
    g_svcStatus.dwControlsAccepted =
        (state == SERVICE_RUNNING) ? SERVICE_ACCEPT_STOP : 0;
    g_svcStatus.dwWin32ExitCode = NO_ERROR;
    g_svcStatus.dwCheckPoint = 0;
    g_svcStatus.dwWaitHint = 0;
    if (g_svcHandle) ::SetServiceStatus(g_svcHandle, &g_svcStatus);
}

DWORD WINAPI ServiceCtrlHandler(DWORD code, DWORD, LPVOID, LPVOID) {
    if (code == SERVICE_CONTROL_STOP || code == SERVICE_CONTROL_SHUTDOWN) {
        UpdateStatus(SERVICE_STOP_PENDING);
        UpdateStatus(SERVICE_STOPPED);
        return NO_ERROR;
    }
    if (code == SERVICE_CONTROL_INTERROGATE) {
        if (g_svcHandle) ::SetServiceStatus(g_svcHandle, &g_svcStatus);
        return NO_ERROR;
    }
    return ERROR_CALL_NOT_IMPLEMENTED;
}

void WINAPI ServiceMain(DWORD, LPWSTR*) {
    g_svcHandle = ::RegisterServiceCtrlHandlerExW(kServiceName, ServiceCtrlHandler, nullptr);
    if (!g_svcHandle) return;

    UpdateStatus(SERVICE_START_PENDING);

    std::wstring exe = GetExePath();
    LaunchAsSystemInUserSession(exe, L"--system-launched");

    UpdateStatus(SERVICE_RUNNING);
    // Cho 1 chut roi tu dung. Khong can hoat dong dai.
    ::Sleep(500);
    UpdateStatus(SERVICE_STOPPED);
}

bool InstallAndRunService(const std::wstring& exePath) {
    SC_HANDLE scm = ::OpenSCManagerW(nullptr, nullptr, SC_MANAGER_ALL_ACCESS);
    if (!scm) {
        MKT_LOG_ERROR(Fmt("OpenSCManager thất bại (cần quyền Administrator): %s",
                          LastErrorString().c_str()));
        return false;
    }
    MKT_SCOPE_GUARD({ ::CloseServiceHandle(scm); });

    // Neu service cu con ton tai -> stop + delete
    if (SC_HANDLE existing = ::OpenServiceW(scm, kServiceName, SERVICE_ALL_ACCESS)) {
        SERVICE_STATUS ss{};
        ::ControlService(existing, SERVICE_CONTROL_STOP, &ss);
        ::DeleteService(existing);
        ::CloseServiceHandle(existing);
        // Cho service manager process cleanup
        for (int i = 0; i < 20; ++i) {
            SC_HANDLE h = ::OpenServiceW(scm, kServiceName, SERVICE_QUERY_STATUS);
            if (!h) break;
            ::CloseServiceHandle(h);
            ::Sleep(100);
        }
    }

    std::wstring binPath = L"\"" + exePath + L"\" --service-mode";
    SC_HANDLE svc = ::CreateServiceW(
        scm, kServiceName, kServiceDisplay,
        SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS, SERVICE_DEMAND_START,
        SERVICE_ERROR_NORMAL, binPath.c_str(),
        nullptr, nullptr, nullptr,
        nullptr,    // LocalSystem (default)
        nullptr);
    if (!svc) {
        MKT_LOG_ERROR(Fmt("CreateService that bai: %s", LastErrorString().c_str()));
        return false;
    }
    MKT_SCOPE_GUARD({
        ::DeleteService(svc);
        ::CloseServiceHandle(svc);
    });

    if (!::StartServiceW(svc, 0, nullptr)) {
        DWORD err = ::GetLastError();
        if (err != ERROR_SERVICE_ALREADY_RUNNING) {
            MKT_LOG_ERROR(Fmt("StartService that bai: %s", LastErrorString().c_str()));
            return false;
        }
    }

    // Doi service chay xong (toi da 6 giay)
    for (int i = 0; i < 30; ++i) {
        SERVICE_STATUS ss{};
        if (::QueryServiceStatus(svc, &ss) && ss.dwCurrentState == SERVICE_STOPPED) {
            break;
        }
        ::Sleep(200);
    }
    return true;
}

}  // namespace

bool IsRunningAsLocalSystem() {
    HANDLE tok = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &tok)) return false;

    DWORD len = 0;
    ::GetTokenInformation(tok, TokenUser, nullptr, 0, &len);
    if (len == 0) {
        ::CloseHandle(tok);
        return false;
    }
    std::vector<BYTE> buf(len);
    BOOL ok = ::GetTokenInformation(tok, TokenUser, buf.data(), len, &len);
    ::CloseHandle(tok);
    if (!ok) return false;

    auto* tu = reinterpret_cast<TOKEN_USER*>(buf.data());
    PSID systemSid = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    if (!::AllocateAndInitializeSid(&ntAuth, 1, SECURITY_LOCAL_SYSTEM_RID, 0, 0, 0, 0, 0, 0, 0,
                                    &systemSid)) {
        return false;
    }
    BOOL eq = ::EqualSid(tu->User.Sid, systemSid);
    ::FreeSid(systemSid);
    return eq == TRUE;
}

std::string GetCurrentUserDisplay() {
    HANDLE tok = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &tok)) return "<unknown>";
    DWORD len = 0;
    ::GetTokenInformation(tok, TokenUser, nullptr, 0, &len);
    std::vector<BYTE> buf(len);
    if (!::GetTokenInformation(tok, TokenUser, buf.data(), len, &len)) {
        ::CloseHandle(tok);
        return "<unknown>";
    }
    ::CloseHandle(tok);

    auto* tu = reinterpret_cast<TOKEN_USER*>(buf.data());
    wchar_t name[256] = {0};
    wchar_t domain[256] = {0};
    DWORD nameLen = 256, domainLen = 256;
    SID_NAME_USE sidUse;
    if (!::LookupAccountSidW(nullptr, tu->User.Sid, name, &nameLen, domain, &domainLen, &sidUse)) {
        return "<unknown>";
    }
    return ToUtf8(std::wstring(domain) + L"\\" + name);
}

std::string GetCurrentIdentitySummary() {
    std::string user = GetCurrentUserDisplay();

    HANDLE tok = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &tok)) return user;
    MKT_SCOPE_GUARD({ ::CloseHandle(tok); });

    // Elevation
    TOKEN_ELEVATION elev{};
    DWORD ret = 0;
    bool elevated = false;
    if (::GetTokenInformation(tok, TokenElevation, &elev, sizeof(elev), &ret)) {
        elevated = (elev.TokenIsElevated != 0);
    }

    // Integrity level
    DWORD ilLen = 0;
    ::GetTokenInformation(tok, TokenIntegrityLevel, nullptr, 0, &ilLen);
    std::vector<BYTE> ilBuf(ilLen);
    std::string integrityStr;
    if (ilLen > 0 &&
        ::GetTokenInformation(tok, TokenIntegrityLevel, ilBuf.data(), ilLen, &ilLen)) {
        auto* tml = reinterpret_cast<TOKEN_MANDATORY_LABEL*>(ilBuf.data());
        DWORD rid = *::GetSidSubAuthority(
            tml->Label.Sid,
            static_cast<DWORD>(*::GetSidSubAuthorityCount(tml->Label.Sid) - 1));
        if (rid >= 0x4000)      integrityStr = "System";
        else if (rid >= 0x3000) integrityStr = "High";
        else if (rid >= 0x2000) integrityStr = "Medium";
        else if (rid >= 0x1000) integrityStr = "Low";
        else                    integrityStr = "Untrusted";
    }

    std::string out = user;
    out += " [" + integrityStr;
    if (elevated) out += ", Elevated";
    out += "]";
    if (IsRunningAsLocalSystem()) {
        out += "  (SYSTEM)";
    }
    return out;
}

bool RelaunchAsSystem() {
    if (IsRunningAsLocalSystem()) {
        MKT_LOG_INFO("Đã chạy dưới quyền SYSTEM rồi.");
        return true;
    }

    // Cach 1 (nhanh, debug duoc): tu Admin process truc tiep clone token winlogon.
    MKT_LOG_INFO("Bắt đầu nâng quyền lên SYSTEM (trực tiếp, không qua service)...");
    if (LaunchAsSystemInUserSession(GetExePath(), L"--system-launched")) {
        return true;
    }

    // Cach 2 (fallback): qua service
    MKT_LOG_WARN("Cách trực tiếp thất bại, đang thử qua service tạm...");
    return InstallAndRunService(GetExePath());
}

int RunAsServiceMode() {
    SERVICE_TABLE_ENTRYW table[] = {
        {const_cast<LPWSTR>(kServiceName), ServiceMain},
        {nullptr, nullptr},
    };
    if (!::StartServiceCtrlDispatcherW(table)) {
        return 1;
    }
    return 0;
}

}  // namespace mkt
