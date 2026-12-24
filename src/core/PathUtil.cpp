#include "PathUtil.h"
#include "util/StringConv.h"

#include <windows.h>
#include <shlwapi.h>
#include <mutex>
#include <unordered_map>
#include <algorithm>

namespace mkt {

namespace {
std::mutex g_deviceMapMu;
// map "\Device\HarddiskVolume3" -> "C:"
std::unordered_map<std::wstring, std::wstring> g_deviceMap;

std::wstring ToLowerCopy(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t c) {
        if (c >= L'A' && c <= L'Z') return static_cast<wchar_t>(c - L'A' + L'a');
        return c;
    });
    return s;
}

std::wstring StripPrefix(std::wstring_view s, std::wstring_view prefix) {
    if (s.size() >= prefix.size() &&
        ToLowerCopy(std::wstring(s.substr(0, prefix.size()))) == ToLowerCopy(std::wstring(prefix))) {
        return std::wstring(s.substr(prefix.size()));
    }
    return std::wstring(s);
}
}  // namespace

void RefreshDeviceMap() {
    std::lock_guard<std::mutex> lk(g_deviceMapMu);
    g_deviceMap.clear();

    // Liet ke logical drives
    DWORD mask = ::GetLogicalDrives();
    for (wchar_t d = L'A'; d <= L'Z'; ++d) {
        if (!(mask & (1u << (d - L'A')))) continue;
        wchar_t letter[3] = {d, L':', 0};
        wchar_t target[MAX_PATH] = {0};
        if (::QueryDosDeviceW(letter, target, MAX_PATH) > 0) {
            // target la "\Device\HarddiskVolumeX"
            g_deviceMap[ToLowerCopy(target)] = std::wstring(letter);  // -> "c:"
        }
    }
}

std::wstring NtPathToDos(std::wstring_view ntPath) {
    if (ntPath.empty()) return {};

    // Neu da la DOS path roi thi tra ve luon
    if (ntPath.size() >= 2 && ntPath[1] == L':') {
        return std::wstring(ntPath);
    }
    // Neu bat dau bang "\??\" thi bo
    if (ntPath.size() >= 4 && ntPath.substr(0, 4) == L"\\??\\") {
        return std::wstring(ntPath.substr(4));
    }

    // Bao dam map duoc nap; goi RefreshDeviceMap ben ngoai khoa
    {
        std::unique_lock<std::mutex> lk(g_deviceMapMu);
        bool empty = g_deviceMap.empty();
        lk.unlock();
        if (empty) RefreshDeviceMap();
    }

    std::lock_guard<std::mutex> lk(g_deviceMapMu);
    std::wstring lower = ToLowerCopy(std::wstring(ntPath));
    for (auto& [dev, letter] : g_deviceMap) {
        if (lower.size() > dev.size() && lower.compare(0, dev.size(), dev) == 0 &&
            (lower[dev.size()] == L'\\' || lower[dev.size()] == 0)) {
            return letter + std::wstring(ntPath.substr(dev.size()));
        }
    }
    return {};
}


std::wstring NormalizeDosPath(std::wstring_view path) {
    if (path.empty()) return {};
    std::wstring p(path);

    // Bo prefix "\\?\" tam thoi
    bool hadLongPrefix = false;
    if (p.size() >= 4 && p.substr(0, 4) == L"\\\\?\\") {
        p = p.substr(4);
        hadLongPrefix = true;
    }

    // GetFullPathNameW
    wchar_t buf[1024];
    DWORD n = ::GetFullPathNameW(p.c_str(), 1024, buf, nullptr);
    if (n == 0) {
        // van tra ve nguyen ban lower-case
        return ToLowerCopy(std::wstring(path));
    }
    std::wstring full(buf, n);

    // Long-path prefix
    if (full.size() >= 2 && full[1] == L':') {
        full = L"\\\\?\\" + full;
    }
    (void)hadLongPrefix;
    return ToLowerCopy(full);
}

void* OpenForQuery(std::wstring_view path) {
    std::wstring p(path);
    HANDLE h = ::CreateFileW(
        p.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS,  // can de mo thu muc
        nullptr);
    return h;
}

std::wstring GetFinalPathFromHandle(void* hFile) {
    if (!hFile || hFile == INVALID_HANDLE_VALUE) return {};
    wchar_t buf[1024];
    DWORD n = ::GetFinalPathNameByHandleW(static_cast<HANDLE>(hFile), buf, 1024,
                                          VOLUME_NAME_DOS | FILE_NAME_NORMALIZED);
    if (n == 0 || n >= 1024) return {};
    return std::wstring(buf, n);
}

bool SamePath(std::wstring_view a, std::wstring_view b) {
    return NormalizeDosPath(a) == NormalizeDosPath(b);
}

FileIdentity GetFileIdentityFromHandle(void* hFile) {
    FileIdentity id;
    if (!hFile || hFile == INVALID_HANDLE_VALUE) return id;
    BY_HANDLE_FILE_INFORMATION bhfi{};
    if (!::GetFileInformationByHandle(static_cast<HANDLE>(hFile), &bhfi)) return id;
    id.volumeSerial = bhfi.dwVolumeSerialNumber;
    id.fileIndex = (static_cast<uint64_t>(bhfi.nFileIndexHigh) << 32) | bhfi.nFileIndexLow;
    id.valid = true;
    return id;
}

FileIdentity GetFileIdentity(std::wstring_view path) {
    FileIdentity id;
    std::wstring p(path);
    HANDLE h = ::CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                             OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (h == INVALID_HANDLE_VALUE) return id;
    id = GetFileIdentityFromHandle(h);
    ::CloseHandle(h);
    return id;
}

bool IsFileActuallyLocked(std::wstring_view path) {
    std::wstring p(path);
    DWORD attr = ::GetFileAttributesW(p.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) return false;

    // Thu muc: khong ap dung phep thu share=0 (luon that bai) -> coi nhu khong khoa.
    if (attr & FILE_ATTRIBUTE_DIRECTORY) return false;

    // Mo doc-ghi voi share = 0. Neu bat ky ai dang giu file (ke ca qua image section
    // do loader tao ra), CreateFileW se tra ve ERROR_SHARING_VIOLATION.
    HANDLE h = ::CreateFileW(p.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        ::CloseHandle(h);
        return false;
    }
    DWORD err = ::GetLastError();
    return err == ERROR_SHARING_VIOLATION || err == ERROR_LOCK_VIOLATION ||
           err == ERROR_USER_MAPPED_FILE;
}

bool PathExists(std::wstring_view path) {
    std::wstring p(path);
    DWORD attr = ::GetFileAttributesW(p.c_str());
    return attr != INVALID_FILE_ATTRIBUTES;
}

bool IsDirectory(std::wstring_view path) {
    std::wstring p(path);
    DWORD attr = ::GetFileAttributesW(p.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) return false;
    return (attr & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

std::wstring FileNameOf(std::wstring_view path) {
    auto pos = path.find_last_of(L"\\/");
    if (pos == std::wstring_view::npos) return std::wstring(path);
    return std::wstring(path.substr(pos + 1));
}

std::wstring ParentDirOf(std::wstring_view path) {
    auto pos = path.find_last_of(L"\\/");
    if (pos == std::wstring_view::npos) return {};
    return std::wstring(path.substr(0, pos));
}

std::wstring AbsolutePath(std::wstring_view path) {
    std::wstring p(path);
    wchar_t buf[1024];
    DWORD n = ::GetFullPathNameW(p.c_str(), 1024, buf, nullptr);
    if (n == 0) return p;
    return std::wstring(buf, n);
}

}  // namespace mkt
