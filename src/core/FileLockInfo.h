// FileLockInfo.h - Struct mo ta 1 tien trinh dang giu khoa 1 file.
#pragma once

#include <string>
#include <vector>
#include <cstdint>

namespace mkt {

// Kieu nguon thong tin: tu Restart Manager, duyet handle, hay duyet module da nap.
enum class LockSource {
    RestartManager,  // Co the RmShutdown
    HandleScan,      // Tu NtQuerySystemInformation - phai DuplicateHandle de close
    LoadedModule,    // DLL/EXE da duoc loader nap (image section) - KHONG co file handle de dong
    MappedSection,   // File duoc anh xa vao bo nho (memory-mapped) - KHONG co file handle de dong
};

// Thong tin 1 handle cu the giu file (cho HandleScan).
struct HandleRef {
    uint64_t handleValue = 0;  // Value cua handle trong process do
    uint32_t grantedAccess = 0;
    uint16_t objectTypeIndex = 0;
};

struct FileLockInfo {
    uint32_t pid = 0;
    std::wstring processName;     // ten exe (vd "notepad.exe")
    std::wstring processPath;     // duong dan day du
    std::wstring userName;        // "DOMAIN\\user" hoac trong neu khong lay duoc
    LockSource source = LockSource::HandleScan;

    // Voi RestartManager: handles trong, dung RmShutdown.
    // Voi HandleScan: danh sach handle cu the (thuong chi 1).
    std::vector<HandleRef> handles;

    // Duong dan module/section khop (chi voi LoadedModule / MappedSection).
    // Huu ich khi target la 1 ban sao cung ten o thu muc khac.
    std::wstring matchedPath;

    // Mo ta ngan dung de hien thi.
    std::wstring DisplayName() const {
        if (!processName.empty()) return processName;
        if (!processPath.empty()) return processPath;
        return L"<pid " + std::to_wstring(pid) + L">";
    }

    // True neu nguon nay co handle cu the de force-close.
    // Voi LoadedModule/MappedSection thi KHONG ton tai file handle nao trong bang handle
    // he thong (loader da dong sau khi tao section) -> chi co the ket thuc tien trinh.
    bool CanForceCloseHandles() const {
        return source == LockSource::HandleScan && !handles.empty();
    }
};

}  // namespace mkt
