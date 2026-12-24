// ProcessUtil.h - Tien ich lien quan tien trinh.
#pragma once

#include <string>
#include <cstdint>

namespace mkt {

// Lay ten exe (vd "notepad.exe") cua PID. Tra ve L"" neu loi.
std::wstring GetProcessName(uint32_t pid);

// Lay duong dan day du tien trinh. Tra ve L"" neu loi.
std::wstring GetProcessImagePath(uint32_t pid);

// Lay "DOMAIN\\User" cua tien trinh. Tra ve L"" neu loi.
std::wstring GetProcessUserName(uint32_t pid);

// Ket thuc 1 tien trinh. true neu thanh cong.
bool KillProcess(uint32_t pid, uint32_t exitCode = 1);

// True neu pid van con song.
bool IsProcessAlive(uint32_t pid);

}  // namespace mkt
