#include "ShellContextMenu.h"
#include "util/Logger.h"
#include "util/StringConv.h"

#include <windows.h>
#include <string>

namespace mkt {

namespace {

constexpr const wchar_t* kKeyName = L"MoKhoaTep";
constexpr const wchar_t* kDisplayName = L"Mở khóa với MoKhoaTep";

std::wstring GetExePath() {
    wchar_t buf[1024];
    DWORD n = ::GetModuleFileNameW(nullptr, buf, 1024);
    return std::wstring(buf, n);
}

bool WriteReg(HKEY root, const std::wstring& subkey, const std::wstring& name,
              const std::wstring& value) {
    HKEY h = nullptr;
    LONG r = ::RegCreateKeyExW(root, subkey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
                               KEY_WRITE, nullptr, &h, nullptr);
    if (r != ERROR_SUCCESS) return false;
    r = ::RegSetValueExW(h, name.empty() ? nullptr : name.c_str(), 0, REG_SZ,
                         reinterpret_cast<const BYTE*>(value.c_str()),
                         static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    ::RegCloseKey(h);
    return r == ERROR_SUCCESS;
}

bool DeleteRegTree(HKEY root, const std::wstring& subkey) {
    LONG r = ::RegDeleteTreeW(root, subkey.c_str());
    return r == ERROR_SUCCESS || r == ERROR_FILE_NOT_FOUND;
}

bool KeyExists(HKEY root, const std::wstring& subkey) {
    HKEY h = nullptr;
    LONG r = ::RegOpenKeyExW(root, subkey.c_str(), 0, KEY_READ, &h);
    if (r != ERROR_SUCCESS) return false;
    ::RegCloseKey(h);
    return true;
}

bool RegisterForRoot(const std::wstring& classBase) {
    std::wstring exe = GetExePath();
    std::wstring command = L"\"" + exe + L"\" \"%1\"";
    std::wstring icon = exe + L",0";

    std::wstring base = L"Software\\Classes\\" + classBase + L"\\shell\\" + kKeyName;
    if (!WriteReg(HKEY_CURRENT_USER, base, L"", kDisplayName)) return false;
    WriteReg(HKEY_CURRENT_USER, base, L"Icon", icon);

    std::wstring cmd = base + L"\\command";
    if (!WriteReg(HKEY_CURRENT_USER, cmd, L"", command)) return false;
    return true;
}

}  // namespace

bool RegisterShellMenu() {
    bool ok1 = RegisterForRoot(L"*");
    bool ok2 = RegisterForRoot(L"Directory");
    if (ok1 && ok2) {
        MKT_LOG_INFO("Đã đăng ký menu chuột phải.");
    } else {
        MKT_LOG_WARN("Đăng ký menu chuột phải thiếu một phần.");
    }
    return ok1 && ok2;
}

bool UnregisterShellMenu() {
    bool ok1 = DeleteRegTree(HKEY_CURRENT_USER,
                             std::wstring(L"Software\\Classes\\*\\shell\\") + kKeyName);
    bool ok2 = DeleteRegTree(HKEY_CURRENT_USER,
                             std::wstring(L"Software\\Classes\\Directory\\shell\\") + kKeyName);
    if (ok1 && ok2) MKT_LOG_INFO("Đã gỡ menu chuột phải.");
    return ok1 && ok2;
}

bool IsShellMenuRegistered() {
    return KeyExists(HKEY_CURRENT_USER,
                     std::wstring(L"Software\\Classes\\*\\shell\\") + kKeyName);
}

}  // namespace mkt
