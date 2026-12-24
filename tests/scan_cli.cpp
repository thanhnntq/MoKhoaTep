// scan_cli.cpp - Cong cu dong lenh de kiem chung LockScanner ma khong can GUI.
// Build: xem tests/CMakeLists.txt (target MoKhoaTepScanCli).
// Dung: MoKhoaTepScanCli.exe "D:\duong\dan\den\tep.dll"
#include "core/LockScanner.h"
#include "core/PathUtil.h"
#include "core/Privileges.h"
#include "util/Logger.h"
#include "util/StringConv.h"

#include <windows.h>
#include <cstdio>
#include <chrono>

using namespace mkt;

static const char* SourceName(LockSource s) {
    switch (s) {
        case LockSource::RestartManager: return "RestartManager";
        case LockSource::HandleScan:     return "HandleScan";
        case LockSource::LoadedModule:   return "LoadedModule";
        case LockSource::MappedSection:  return "MappedSection";
    }
    return "?";
}

static void PrintLocks(const std::vector<FileLockInfo>& locks) {
    if (locks.empty()) {
        std::printf("    (khong co)\n");
        return;
    }
    for (const auto& l : locks) {
        std::printf("    PID %-6u  %-24s  [%s]\n", l.pid, ToUtf8(l.processName).c_str(),
                    SourceName(l.source));
        if (!l.matchedPath.empty()) {
            std::printf("             -> khop: %s\n", ToUtf8(l.matchedPath).c_str());
        }
        if (!l.handles.empty()) {
            std::printf("             -> %zu handle, dong duoc: %s\n", l.handles.size(),
                        l.CanForceCloseHandles() ? "CO" : "KHONG");
        }
    }
}

int wmain(int argc, wchar_t** argv) {
    ::SetConsoleOutputCP(CP_UTF8);
    Logger::Instance().Init();

    if (argc < 2) {
        std::printf("Dung: MoKhoaTepScanCli.exe \"<duong dan tep>\"\n");
        return 2;
    }

    std::wstring target = AbsolutePath(argv[1]);
    std::printf("=== Muc tieu: %s\n", ToUtf8(target).c_str());

    if (!PathExists(target)) {
        std::printf("LOI: tep khong ton tai.\n");
        return 3;
    }

    int privs = EnableAllUsefulPrivileges();
    std::printf("Privilege bat duoc: %d | Admin: %s\n", privs,
                IsRunningAsAdmin() ? "CO" : "KHONG");

    // Phep thu THAT: tep co dang bi khoa khong?
    const bool locked = IsFileActuallyLocked(target);
    std::printf("Kiem chung CreateFileW(share=0): %s\n",
                locked ? "BI KHOA" : "KHONG bi khoa");

    FileIdentity id = GetFileIdentity(target);
    std::printf("File-ID: valid=%d vol=0x%08X idx=0x%016llX\n", static_cast<int>(id.valid),
                id.volumeSerial, static_cast<unsigned long long>(id.fileIndex));

    auto timeIt = [&](const char* name, ScanOptions o) {
        auto t0 = std::chrono::steady_clock::now();
        auto r = ScanFileLocks(target, o);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now() - t0).count();
        std::printf("\n[%s] %zu ket qua, %lld ms\n", name, r.size(), static_cast<long long>(ms));
        PrintLocks(r);
        return r;
    };

    timeIt("Restart Manager", ScanOptions{true, false, false, false});
    auto mods = timeIt("Module scan",     ScanOptions{false, false, true, false});
    timeIt("Handle scan",    ScanOptions{false, true, false, false});
    timeIt("Mapped section", ScanOptions{false, false, false, true});

    std::printf("\n[Goi y cung ten, khac duong dan]\n");
    PrintLocks(FindProcessesUsingSameFileName(target));

    // Ket luan kiem chung
    std::printf("\n=== KET LUAN ===\n");
    if (locked && mods.empty()) {
        std::printf("CANH BAO: tep bi khoa nhung module scan khong tim ra thu pham.\n");
    } else if (locked && !mods.empty()) {
        std::printf("OK: da xac dinh duoc %zu tien trinh nap tep nay.\n", mods.size());
    } else {
        std::printf("OK: tep khong bi khoa.\n");
    }
    return 0;
}
