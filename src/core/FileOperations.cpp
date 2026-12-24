#include "FileOperations.h"
#include "LockScanner.h"
#include "HandleCloser.h"
#include "PathUtil.h"
#include "util/Logger.h"
#include "util/StringConv.h"
#include "util/ScopeGuard.h"

#include <windows.h>
#include <shellapi.h>
#include <random>
#include <chrono>
#include <thread>
#include <filesystem>

namespace fs = std::filesystem;

namespace mkt {

namespace {

OpResult MakeFail(const std::string& msg) {
    OpResult r;
    r.ok = false;
    r.error = msg;
    return r;
}
OpResult MakeOk() {
    OpResult r;
    r.ok = true;
    return r;
}

// Xoa de quy bang Win32 (SHFileOperation truyen thong, khong show UI).
bool RecursiveDeleteWin32(const std::wstring& path) {
    // SHFileOperationW yeu cau path ket thuc bang \0\0
    std::wstring p = path;
    if (p.size() >= 4 && p.substr(0, 4) == L"\\\\?\\") p = p.substr(4);  // bo prefix
    p.push_back(L'\0');
    p.push_back(L'\0');

    SHFILEOPSTRUCTW op{};
    op.wFunc = FO_DELETE;
    op.pFrom = p.c_str();
    op.fFlags = FOF_NO_UI | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
    int rc = ::SHFileOperationW(&op);
    return rc == 0 && !op.fAnyOperationsAborted;
}

}  // namespace

OpResult DeleteFileOrDir(const std::wstring& path, bool recursive) {
    if (!PathExists(path)) {
        return MakeFail("Tệp không tồn tại: " + ToUtf8(path));
    }

    // Bo thuoc tinh ReadOnly neu co
    DWORD attr = ::GetFileAttributesW(path.c_str());
    if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_READONLY)) {
        ::SetFileAttributesW(path.c_str(), attr & ~FILE_ATTRIBUTE_READONLY);
    }

    bool isDir = IsDirectory(path);
    if (isDir) {
        if (recursive) {
            if (RecursiveDeleteWin32(path)) {
                MKT_LOG_INFO("Đã xóa thư mục (đệ quy): " + ToUtf8(path));
                return MakeOk();
            }
            return MakeFail("Xóa thư mục đệ quy thất bại: " + LastErrorString());
        }
        if (::RemoveDirectoryW(path.c_str())) {
            MKT_LOG_INFO("Đã xóa thư mục rỗng: " + ToUtf8(path));
            return MakeOk();
        }
        return MakeFail("RemoveDirectory that bai: " + LastErrorString());
    }

    if (::DeleteFileW(path.c_str())) {
        MKT_LOG_INFO("Đã xóa tệp: " + ToUtf8(path));
        return MakeOk();
    }
    return MakeFail("DeleteFile that bai: " + LastErrorString());
}

OpResult ShredFile(const std::wstring& path, int passes) {
    if (!PathExists(path)) return MakeFail("Tệp không tồn tại.");
    if (IsDirectory(path)) return MakeFail("Xóa an toàn không hỗ trợ thư mục.");

    HANDLE h = ::CreateFileW(path.c_str(), GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                             FILE_FLAG_WRITE_THROUGH | FILE_FLAG_NO_BUFFERING, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        // Thu lai ma khong NO_BUFFERING (yeu cau align)
        h = ::CreateFileW(path.c_str(), GENERIC_WRITE,
                         FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                         FILE_FLAG_WRITE_THROUGH, nullptr);
    }
    if (h == INVALID_HANDLE_VALUE) {
        return MakeFail("Không mở được tệp để xóa an toàn: " + LastErrorString());
    }
    MKT_SCOPE_GUARD({ ::CloseHandle(h); });

    LARGE_INTEGER sz;
    if (!::GetFileSizeEx(h, &sz)) {
        return MakeFail("GetFileSizeEx that bai.");
    }

    const size_t kBuf = 64 * 1024;
    std::vector<BYTE> buf(kBuf);
    std::mt19937 rng(static_cast<unsigned>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count()));
    std::uniform_int_distribution<int> dist(0, 255);

    for (int p = 0; p < passes; ++p) {
        for (auto& b : buf) b = static_cast<BYTE>(dist(rng));
        LARGE_INTEGER zero{};
        ::SetFilePointerEx(h, zero, nullptr, FILE_BEGIN);
        long long remain = sz.QuadPart;
        while (remain > 0) {
            DWORD chunk = static_cast<DWORD>(std::min<long long>(kBuf, remain));
            DWORD written = 0;
            if (!::WriteFile(h, buf.data(), chunk, &written, nullptr) || written == 0) {
                return MakeFail("WriteFile (shred) that bai: " + LastErrorString());
            }
            remain -= written;
        }
        ::FlushFileBuffers(h);
    }
    ::CloseHandle(h);

    // dismiss scope guard cu (da CloseHandle thu cong)
    // Roi xoa file
    if (::DeleteFileW(path.c_str())) {
        MKT_LOG_INFO("Đã ghi đè và xóa tệp: " + ToUtf8(path));
        return MakeOk();
    }
    return MakeFail("Sau khi shred, DeleteFile that bai: " + LastErrorString());
}

OpResult RenameFileTo(const std::wstring& src, const std::wstring& newName) {
    if (!PathExists(src)) return MakeFail("Tệp nguồn không tồn tại.");

    std::wstring dst;
    // newName co the la ten don gian hoac path day du
    if (newName.find(L'\\') != std::wstring::npos || newName.find(L'/') != std::wstring::npos) {
        dst = newName;
    } else {
        dst = ParentDirOf(src);
        if (!dst.empty() && dst.back() != L'\\') dst.push_back(L'\\');
        dst += newName;
    }

    if (::MoveFileExW(src.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
        MKT_LOG_INFO("Đổi tên: " + ToUtf8(src) + " -> " + ToUtf8(dst));
        return MakeOk();
    }
    return MakeFail("MoveFileEx (rename) that bai: " + LastErrorString());
}

OpResult MoveFileTo(const std::wstring& src, const std::wstring& dst) {
    if (!PathExists(src)) return MakeFail("Tệp nguồn không tồn tại.");
    if (::MoveFileExW(src.c_str(), dst.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
        MKT_LOG_INFO("Di chuyen: " + ToUtf8(src) + " -> " + ToUtf8(dst));
        return MakeOk();
    }
    return MakeFail("MoveFileEx that bai: " + LastErrorString());
}

OpResult CopyFileTo(const std::wstring& src, const std::wstring& dst, bool overwrite) {
    if (!PathExists(src)) return MakeFail("Tệp nguồn không tồn tại.");
    if (::CopyFileW(src.c_str(), dst.c_str(), overwrite ? FALSE : TRUE)) {
        MKT_LOG_INFO("Sao chep: " + ToUtf8(src) + " -> " + ToUtf8(dst));
        return MakeOk();
    }
    return MakeFail("CopyFile that bai: " + LastErrorString());
}

OpResult ScheduleDeleteOnReboot(const std::wstring& path) {
    if (::MoveFileExW(path.c_str(), nullptr, MOVEFILE_DELAY_UNTIL_REBOOT)) {
        OpResult r;
        r.ok = true;
        r.delayedUntilReboot = true;
        MKT_LOG_INFO("Đã đặt lịch xóa sau khi khởi động lại: " + ToUtf8(path));
        return r;
    }
    return MakeFail("MoveFileEx(DELAY_UNTIL_REBOOT) that bai: " + LastErrorString());
}

OpResult UnlockAndDelete(const std::wstring& path) {
    MKT_LOG_INFO("=== UnlockAndDelete bat dau ===");

    // Buoc 0: thu xoa truc tiep
    {
        auto r = DeleteFileOrDir(path, /*recursive=*/IsDirectory(path));
        if (r.ok) return r;
        MKT_LOG_WARN("Xóa trực tiếp thất bại, đang thử mở khóa...");
    }

    // Buoc 1: Restart Manager shutdown
    int rmCount = RestartManagerShutdown(path, /*force=*/false);
    if (rmCount > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        auto r = DeleteFileOrDir(path, /*recursive=*/IsDirectory(path));
        if (r.ok) {
            MKT_LOG_INFO("Đã mở khóa và xóa qua Restart Manager.");
            return r;
        }
    }

    // Buoc 2: Handle scan + force close
    auto locks = ScanFileLocks(path, ScanOptions{/*rm=*/false, /*hs=*/true, /*mod=*/false, /*sec=*/false});
    int closed = 0;
    for (auto& info : locks) {
        if (info.source == LockSource::HandleScan) {
            closed += ForceCloseHandles(info);
        }
    }
    if (closed > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        auto r = DeleteFileOrDir(path, /*recursive=*/IsDirectory(path));
        if (r.ok) {
            MKT_LOG_INFO(Fmt("Đã đóng %d handle, xóa thành công.", closed));
            return r;
        }
    }

    // Buoc 3: thu RmForceShutdown
    rmCount = RestartManagerShutdown(path, /*force=*/true);
    if (rmCount > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        auto r = DeleteFileOrDir(path, /*recursive=*/IsDirectory(path));
        if (r.ok) {
            MKT_LOG_INFO("Đã mở khóa cưỡng bức và xóa.");
            return r;
        }
    }

    // Buoc 4: lich xoa khi reboot
    MKT_LOG_WARN("Không thể mở khóa ngay, đã đặt lịch xóa khi khởi động lại.");
    return ScheduleDeleteOnReboot(path);
}

}  // namespace mkt
