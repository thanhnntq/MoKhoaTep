#include "StringConv.h"

#include <windows.h>
#include <cwctype>

namespace mkt {

std::string ToUtf8(std::wstring_view ws) {
    if (ws.empty()) return {};
    int needed = ::WideCharToMultiByte(CP_UTF8, 0, ws.data(), static_cast<int>(ws.size()),
                                       nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, ws.data(), static_cast<int>(ws.size()), out.data(), needed,
                          nullptr, nullptr);
    return out;
}

std::string ToUtf8(const wchar_t* ws) {
    return ws ? ToUtf8(std::wstring_view{ws}) : std::string{};
}

std::wstring ToUtf16(std::string_view s) {
    if (s.empty()) return {};
    int needed =
        ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

std::wstring ToUtf16(const char* s) {
    return s ? ToUtf16(std::string_view{s}) : std::wstring{};
}

std::wstring ToLowerAscii(std::wstring_view s) {
    std::wstring out;
    out.reserve(s.size());
    for (wchar_t c : s) {
        if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
        out.push_back(c);
    }
    return out;
}

std::string FormatWin32Error(unsigned long errorCode) {
    if (errorCode == 0) return "Success";
    LPWSTR buf = nullptr;
    DWORD len = ::FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, errorCode, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&buf), 0, nullptr);
    std::wstring ws;
    if (len > 0 && buf) {
        ws.assign(buf, len);
        while (!ws.empty() && (ws.back() == L'\r' || ws.back() == L'\n' || ws.back() == L' '))
            ws.pop_back();
    }
    if (buf) ::LocalFree(buf);
    std::string out = "[" + std::to_string(errorCode) + "] " + ToUtf8(ws);
    return out;
}

std::string LastErrorString() {
    return FormatWin32Error(::GetLastError());
}

}  // namespace mkt
