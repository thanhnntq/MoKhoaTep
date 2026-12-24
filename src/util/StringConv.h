// StringConv.h - Chuyen doi giua UTF-8 (std::string) va UTF-16 (std::wstring)
#pragma once

#include <string>
#include <string_view>

namespace mkt {

// UTF-16 -> UTF-8
std::string ToUtf8(std::wstring_view ws);
std::string ToUtf8(const wchar_t* ws);

// UTF-8 -> UTF-16
std::wstring ToUtf16(std::string_view s);
std::wstring ToUtf16(const char* s);

// Lower-case ASCII (chi dung cho so sanh path khong nhay cam case kieu Windows)
std::wstring ToLowerAscii(std::wstring_view s);

// Mo ta error code Win32 (FormatMessage) -> chuoi UTF-8
std::string FormatWin32Error(unsigned long errorCode);
std::string LastErrorString();

}  // namespace mkt
