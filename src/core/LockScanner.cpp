#include "LockScanner.h"
#include "NtApi.h"
#include "PathUtil.h"
#include "ProcessUtil.h"
#include "util/Logger.h"
#include "util/StringConv.h"
#include "util/ScopeGuard.h"

#include <windows.h>
#include <RestartManager.h>
#include <psapi.h>
#include <tlhelp32.h>
#include <vector>
#include <algorithm>
#include <thread>
#include <future>
#include <chrono>
#include <unordered_map>
#include <unordered_set>

#pragma comment(lib, "rstrtmgr.lib")
#pragma comment(lib, "psapi.lib")

namespace mkt {

namespace {

// ---- Restart Manager scan -------------------------------------------------------------------
std::vector<FileLockInfo> ScanWithRestartManager(const std::wstring& path) {
    std::vector<FileLockInfo> result;

    DWORD sessionHandle = 0;
    WCHAR sessionKey[CCH_RM_SESSION_KEY + 1] = {0};
    DWORD r = ::RmStartSession(&sessionHandle, 0, sessionKey);
    if (r != ERROR_SUCCESS) {
        MKT_LOG_WARN(Fmt("RmStartSession that bai: %s", FormatWin32Error(r).c_str()));
        return result;
    }
    MKT_SCOPE_GUARD({ ::RmEndSession(sessionHandle); });

    LPCWSTR files[1] = {path.c_str()};
    r = ::RmRegisterResources(sessionHandle, 1, files, 0, nullptr, 0, nullptr);
    if (r != ERROR_SUCCESS) {
        MKT_LOG_WARN(Fmt("RmRegisterResources that bai: %s", FormatWin32Error(r).c_str()));
        return result;
    }

    UINT nProcInfoNeeded = 0;
    UINT nProcInfo = 0;
    DWORD rebootReasons = RmRebootReasonNone;
    std::vector<RM_PROCESS_INFO> procs;
    for (int retry = 0; retry < 5; ++retry) {
        nProcInfo = static_cast<UINT>(procs.size());
        r = ::RmGetList(sessionHandle, &nProcInfoNeeded, &nProcInfo,
                        procs.empty() ? nullptr : procs.data(), &rebootReasons);
        if (r == ERROR_SUCCESS) break;
        if (r == ERROR_MORE_DATA) {
            procs.resize(nProcInfoNeeded);
            continue;
        }
        MKT_LOG_WARN(Fmt("RmGetList that bai: %s", FormatWin32Error(r).c_str()));
        return result;
    }

    for (UINT i = 0; i < nProcInfo; ++i) {
        FileLockInfo info{};
        info.pid = procs[i].Process.dwProcessId;
        info.processName = procs[i].strAppName;
        info.processPath = GetProcessImagePath(info.pid);
        if (info.processPath.empty()) info.processPath = procs[i].strAppName;
        info.userName = GetProcessUserName(info.pid);
        info.source = LockSource::RestartManager;
        result.push_back(std::move(info));
    }

    return result;
}

// ---- Handle scan (NtQuerySystemInformation) -------------------------------------------------

// Mot so type index thuong gap (khong on dinh giua phien ban, ta query bang ten thay vi index).
constexpr ULONG kSystemHandleInformationEx = 0x40;
constexpr ULONG kObjectNameInformation     = 0x01;
constexpr ULONG kObjectTypeInformation     = 0x02;

// Query NtQueryObject(name) co rui ro hang neu handle la pipe khong co reader -> ta dung
// thread voi timeout.
bool QueryObjectNameWithTimeout(HANDLE h, std::wstring& outName, DWORD timeoutMs = 100) {
    auto& nt = NtApi::Instance();
    if (!nt.Ready()) return false;

    struct Args {
        HANDLE h;
        std::vector<BYTE> buf;
        NTSTATUS status;
    };
    Args args;
    args.h = h;
    args.buf.resize(0x1000);
    args.status = -1;

    std::thread th([&]() {
        ULONG ret = 0;
        args.status = nt.NtQueryObject(args.h, kObjectNameInformation, args.buf.data(),
                                       static_cast<ULONG>(args.buf.size()), &ret);
        if (args.status == STATUS_INFO_LENGTH_MISMATCH ||
            args.status == STATUS_BUFFER_OVERFLOW ||
            args.status == STATUS_BUFFER_TOO_SMALL) {
            args.buf.resize(ret + 16);
            args.status = nt.NtQueryObject(args.h, kObjectNameInformation, args.buf.data(),
                                           static_cast<ULONG>(args.buf.size()), &ret);
        }
    });

    if (th.joinable()) {
        // Dung timed_join thu cong
        auto fut = std::async(std::launch::async, [&]() {
            if (th.joinable()) th.join();
        });
        if (fut.wait_for(std::chrono::milliseconds(timeoutMs)) != std::future_status::ready) {
            // Hang -> ta phai bo qua handle nay. Khong the kill thread an toan, nhung de tien trinh
            // tu giai phong. Ta detach.
            th.detach();
            return false;
        }
    }

    if (args.status != 0) return false;
    auto* info = reinterpret_cast<OBJECT_NAME_INFORMATION*>(args.buf.data());
    if (info->Name.Length == 0 || info->Name.Buffer == nullptr) return false;
    outName.assign(info->Name.Buffer, info->Name.Length / sizeof(wchar_t));
    return true;
}

bool QueryObjectTypeName(HANDLE h, std::wstring& outName) {
    auto& nt = NtApi::Instance();
    if (!nt.Ready()) return false;
    std::vector<BYTE> buf(0x400);
    ULONG ret = 0;
    NTSTATUS st = nt.NtQueryObject(h, kObjectTypeInformation, buf.data(),
                                   static_cast<ULONG>(buf.size()), &ret);
    if (st == STATUS_INFO_LENGTH_MISMATCH || st == STATUS_BUFFER_OVERFLOW || st == STATUS_BUFFER_TOO_SMALL) {
        buf.resize(ret + 16);
        st = nt.NtQueryObject(h, kObjectTypeInformation, buf.data(),
                              static_cast<ULONG>(buf.size()), &ret);
    }
    if (st != 0) return false;
    auto* info = reinterpret_cast<OBJECT_TYPE_INFORMATION*>(buf.data());
    if (info->TypeName.Length == 0 || info->TypeName.Buffer == nullptr) return false;
    outName.assign(info->TypeName.Buffer, info->TypeName.Length / sizeof(wchar_t));
    return true;
}

std::vector<BYTE> QuerySystemHandleInfoEx() {
    auto& nt = NtApi::Instance();
    std::vector<BYTE> buf(1u << 20);  // 1MB
    for (int i = 0; i < 16; ++i) {
        ULONG ret = 0;
        NTSTATUS st = nt.NtQuerySystemInformation(kSystemHandleInformationEx, buf.data(),
                                                  static_cast<ULONG>(buf.size()), &ret);
        if (st == 0) {
            buf.resize(ret);
            return buf;
        }
        if (st == STATUS_INFO_LENGTH_MISMATCH || st == STATUS_BUFFER_OVERFLOW ||
            st == STATUS_BUFFER_TOO_SMALL) {
            buf.resize(buf.size() * 2);
            continue;
        }
        MKT_LOG_WARN(Fmt("NtQuerySystemInformation that bai: 0x%08X", st));
        return {};
    }
    return {};
}

// So sanh duong dan resolve cua handle voi target (lower-case).
bool MatchesTarget(const std::wstring& handleNtName, const std::wstring& targetLowerDos) {
    if (handleNtName.empty()) return false;
    std::wstring dos = NtPathToDos(handleNtName);
    if (dos.empty()) return false;
    std::wstring norm = NormalizeDosPath(dos);
    if (norm.empty()) return false;
    return norm == targetLowerDos;
}

// ---- Module scan (EnumProcessModulesEx) ------------------------------------------------------
// Day la co che DUY NHAT bat duoc truong hop DLL/EXE dang duoc nap boi 1 tien trinh:
// khi loader nap 1 assembly, no mo file -> tao image section object -> DONG file handle.
// Ket qua: bang handle he thong KHONG con file handle nao tro toi tep, nhung tep VAN bi
// khoa boi section. RmGetList va NtQuerySystemInformation deu mu voi ca nay.
//
// matchByNameOnly = true: chi so khop TEN TEP o duong dan KHAC - dung cho goi y
// "tien trinh dang dung ban sao cung ten o duong dan khac".
std::vector<FileLockInfo> ScanModulesInternal(const std::wstring& path, bool matchByNameOnly) {
    std::vector<FileLockInfo> result;

    const std::wstring targetNorm = NormalizeDosPath(path);
    const FileIdentity targetId = matchByNameOnly ? FileIdentity{} : GetFileIdentity(path);

    std::wstring targetName = FileNameOf(path);
    std::transform(targetName.begin(), targetName.end(), targetName.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(::towlower(c)); });
    if (targetName.empty()) return result;

    HANDLE snap = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        MKT_LOG_WARN("CreateToolhelp32Snapshot thất bại, bỏ qua quét module.");
        return result;
    }
    MKT_SCOPE_GUARD({ ::CloseHandle(snap); });

    const DWORD myPid = ::GetCurrentProcessId();

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (!::Process32FirstW(snap, &pe)) return result;

    // Dem so tien trinh KHONG truy cap duoc. Neu con so nay lon ma khong tim ra thu pham,
    // rat co the do thieu quyen -> phai bao cho nguoi dung biet thay vi im lang.
    int total = 0, deniedOpen = 0, deniedEnum = 0;

    std::vector<HMODULE> mods(1024);
    do {
        const DWORD pid = pe.th32ProcessID;
        if (pid == 0 || pid == 4 || pid == myPid) continue;
        ++total;

        // PROCESS_VM_READ can thiet cho EnumProcessModulesEx tren 1 so cau hinh.
        HANDLE hProc = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ,
                                     FALSE, pid);
        if (!hProc) {
            hProc = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (!hProc) {
                ++deniedOpen;
                continue;
            }
        }
        MKT_SCOPE_GUARD({ ::CloseHandle(hProc); });

        DWORD needed = 0;
        // LIST_MODULES_ALL: lay ca module 32-bit lan 64-bit.
        if (!::EnumProcessModulesEx(hProc, mods.data(),
                                    static_cast<DWORD>(mods.size() * sizeof(HMODULE)), &needed,
                                    LIST_MODULES_ALL)) {
            ++deniedEnum;
            continue;
        }
        size_t count = needed / sizeof(HMODULE);
        if (count > mods.size()) {
            mods.resize(count + 64);
            if (!::EnumProcessModulesEx(hProc, mods.data(),
                                        static_cast<DWORD>(mods.size() * sizeof(HMODULE)),
                                        &needed, LIST_MODULES_ALL)) {
                continue;
            }
            count = needed / sizeof(HMODULE);
        }
        if (count > mods.size()) count = mods.size();

        wchar_t modPath[MAX_PATH * 2];
        for (size_t i = 0; i < count; ++i) {
            DWORD len = ::GetModuleFileNameExW(hProc, mods[i], modPath,
                                               static_cast<DWORD>(std::size(modPath)));
            if (len == 0) continue;
            std::wstring mp(modPath, len);

            // Loc nhanh theo ten tep truoc (re) roi moi so khop chinh xac (dat).
            std::wstring modName = FileNameOf(mp);
            std::transform(modName.begin(), modName.end(), modName.begin(),
                           [](wchar_t c) { return static_cast<wchar_t>(::towlower(c)); });
            if (modName != targetName) continue;

            bool matched = false;
            if (matchByNameOnly) {
                // Chi lay cac ban o duong dan KHAC voi target.
                matched = (NormalizeDosPath(mp) != targetNorm);
            } else if (NormalizeDosPath(mp) == targetNorm) {
                matched = true;
            } else if (targetId.valid) {
                // So khop bang File-ID: bat duoc hard link / symlink / short name.
                matched = (GetFileIdentity(mp) == targetId);
            }
            if (!matched) continue;

            FileLockInfo info{};
            info.pid = static_cast<uint32_t>(pid);
            info.processName = pe.szExeFile;
            info.processPath = GetProcessImagePath(info.pid);
            if (info.processPath.empty()) info.processPath = pe.szExeFile;
            info.userName = GetProcessUserName(info.pid);
            info.source = LockSource::LoadedModule;
            info.matchedPath = mp;
            result.push_back(std::move(info));
            break;  // 1 tien trinh chi bao cao 1 lan
        }
    } while (::Process32NextW(snap, &pe));

    MKT_LOG_DEBUG(Fmt("Quét module: %d tiến trình, không mở được %d, không liệt kê module %d.",
                      total, deniedOpen, deniedEnum));
    if (result.empty() && (deniedOpen + deniedEnum) > total / 3) {
        MKT_LOG_WARN(Fmt("Quét module bị từ chối truy cập %d/%d tiến trình. "
                         "Kết quả có thể THIẾU — hãy chạy với quyền Administrator/SYSTEM.",
                         deniedOpen + deniedEnum, total));
    }
    return result;
}

std::vector<FileLockInfo> ScanWithModuleScan(const std::wstring& path) {
    return ScanModulesInternal(path, /*matchByNameOnly=*/false);
}

// ---- Mapped section scan (NtQueryVirtualMemory) ----------------------------------------------
// Bat file duoc anh xa vao bo nho (CreateFileMapping) ma khong phai module da nap.
std::vector<FileLockInfo> ScanWithMappedSection(const std::wstring& path) {
    std::vector<FileLockInfo> result;

    auto& nt = NtApi::Instance();
    if (!nt.Load() || !nt.NtQueryVirtualMemory) {
        MKT_LOG_WARN("NtQueryVirtualMemory không sẵn sàng, bỏ qua quét vùng nhớ ánh xạ.");
        return result;
    }

    const std::wstring targetNorm = NormalizeDosPath(path);
    if (targetNorm.empty()) return result;
    RefreshDeviceMap();

    HANDLE snap = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return result;
    MKT_SCOPE_GUARD({ ::CloseHandle(snap); });

    const DWORD myPid = ::GetCurrentProcessId();

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (!::Process32FirstW(snap, &pe)) return result;

    // Buffer cho MEMORY_SECTION_NAME (UNICODE_STRING + buffer ngay sau).
    std::vector<BYTE> nameBuf(sizeof(MKT_UNICODE_STRING) + MAX_PATH * 2 * sizeof(wchar_t));

    do {
        const DWORD pid = pe.th32ProcessID;
        if (pid == 0 || pid == 4 || pid == myPid) continue;

        HANDLE hProc = ::OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (!hProc) continue;
        MKT_SCOPE_GUARD({ ::CloseHandle(hProc); });

        bool found = false;
        MEMORY_BASIC_INFORMATION mbi{};
        BYTE* addr = nullptr;
        // Gioi han so buoc de tranh quet vo han tren address space 64-bit.
        for (int steps = 0; steps < 200000 && !found; ++steps) {
            if (::VirtualQueryEx(hProc, addr, &mbi, sizeof(mbi)) != sizeof(mbi)) break;

            // Chi vung MAPPED/IMAGE moi co section name.
            if (mbi.State == MEM_COMMIT && (mbi.Type == MEM_MAPPED || mbi.Type == MEM_IMAGE)) {
                SIZE_T retLen = 0;
                NTSTATUS st = nt.NtQueryVirtualMemory(hProc, mbi.BaseAddress,
                                                      MKT_MemorySectionName, nameBuf.data(),
                                                      nameBuf.size(), &retLen);
                if (st == 0) {
                    auto* us = reinterpret_cast<MKT_UNICODE_STRING*>(nameBuf.data());
                    if (us->Buffer && us->Length > 0) {
                        std::wstring ntName(us->Buffer, us->Length / sizeof(wchar_t));
                        if (MatchesTarget(ntName, targetNorm)) {
                            FileLockInfo info{};
                            info.pid = static_cast<uint32_t>(pid);
                            info.processName = pe.szExeFile;
                            info.processPath = GetProcessImagePath(info.pid);
                            if (info.processPath.empty()) info.processPath = pe.szExeFile;
                            info.userName = GetProcessUserName(info.pid);
                            info.source = LockSource::MappedSection;
                            info.matchedPath = NtPathToDos(ntName);
                            result.push_back(std::move(info));
                            found = true;
                        }
                    }
                }
            }

            BYTE* next = static_cast<BYTE*>(mbi.BaseAddress) + mbi.RegionSize;
            if (next <= addr) break;  // chong tran / lap vo han
            addr = next;
        }
    } while (::Process32NextW(snap, &pe));

    return result;
}

std::vector<FileLockInfo> ScanWithHandleScan(const std::wstring& path) {
    std::vector<FileLockInfo> result;

    auto& nt = NtApi::Instance();
    if (!nt.Load()) {
        MKT_LOG_ERROR("Không dùng được NtApi, bỏ qua quét handle.");
        return result;
    }

    std::wstring target = NormalizeDosPath(path);
    if (target.empty()) {
        MKT_LOG_WARN("NormalizeDosPath rỗng, bỏ qua quét handle.");
        return result;
    }

    // So khop bang File-ID thay vi bang TEN. Loi ich:
    //  - Khong can goi NtQueryObject(ObjectNameInformation) cho tung handle (thu tung tao
    //    1 std::thread + 1 std::async cho MOI handle -> hang chuc nghin thread -> treo).
    //  - Chinh xac hon: bat duoc hard link, symlink, 8.3 short name.
    const FileIdentity targetId = GetFileIdentity(path);
    if (!targetId.valid) {
        MKT_LOG_WARN("Không lấy được File-ID của tệp đích, sẽ so khớp bằng tên.");
    }

    const auto tStart = std::chrono::steady_clock::now();

    RefreshDeviceMap();

    DWORD myPid = ::GetCurrentProcessId();
    HANDLE myProc = ::GetCurrentProcess();

    // QUAN TRONG: mo selfFile TRUOC khi chup snapshot handle table, de selfFile co
    // mat trong snapshot va minh tim ra ObjectTypeIndex cua "File".
    HANDLE selfFile = ::CreateFileW(L"C:\\", FILE_READ_ATTRIBUTES,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);

    auto buf = QuerySystemHandleInfoEx();
    if (buf.empty()) {
        if (selfFile != INVALID_HANDLE_VALUE) ::CloseHandle(selfFile);
        return result;
    }

    auto* info = reinterpret_cast<SYSTEM_HANDLE_INFORMATION_EX*>(buf.data());
    ULONG_PTR n = info->NumberOfHandles;
    MKT_LOG_DEBUG(Fmt("Tổng số handle hệ thống: %llu", static_cast<unsigned long long>(n)));

    // Tim type index cua "File"
    USHORT fileTypeIndex = 0xFFFF;
    if (selfFile != INVALID_HANDLE_VALUE) {
        for (ULONG_PTR i = 0; i < n; ++i) {
            const auto& e = info->Handles[i];
            if (e.UniqueProcessId != myPid) continue;
            if (reinterpret_cast<HANDLE>(e.HandleValue) != selfFile) continue;
            fileTypeIndex = e.ObjectTypeIndex;
            break;
        }
        ::CloseHandle(selfFile);
    }
    MKT_LOG_DEBUG(Fmt("File type index = %u", fileTypeIndex));

    if (fileTypeIndex == 0xFFFF) {
        // Khong nen quet ca 100k+ handle bang QueryObjectTypeName -> qua cham va co the treo.
        MKT_LOG_WARN("Không xác định được 'File' type index. Bỏ qua quét handle.");
        return result;
    }

    // Cache: pid -> remote process handle (PROCESS_DUP_HANDLE)
    struct ProcCache {
        HANDLE hProc = nullptr;
        bool tried = false;
    };
    std::unordered_map<ULONG_PTR, ProcCache> procCache;
    auto getProc = [&](ULONG_PTR pid) -> HANDLE {
        auto it = procCache.find(pid);
        if (it != procCache.end()) return it->second.hProc;
        ProcCache pc;
        pc.tried = true;
        pc.hProc = ::OpenProcess(PROCESS_DUP_HANDLE, FALSE, static_cast<DWORD>(pid));
        procCache[pid] = pc;
        return pc.hProc;
    };

    std::unordered_map<uint32_t, FileLockInfo> byPid;  // gom theo pid

    ULONG_PTR examined = 0;   // so handle kieu File da xet
    ULONG_PTR duplicated = 0; // so handle duplicate thanh cong

    for (ULONG_PTR i = 0; i < n; ++i) {
        const auto& e = info->Handles[i];
        // Chi bo qua Idle (PID 0). KHONG bo qua PID 4 (System): System thuc su co the giu
        // tep qua SMB / paging file / driver.
        if (e.UniqueProcessId == 0) continue;
        if (e.ObjectTypeIndex != fileTypeIndex) continue;

        // Loc nhanh: granted access ko co bit nao -> bo qua
        if (e.GrantedAccess == 0) continue;

        // LUU Y: truoc day co filter bo qua GrantedAccess == 0x0012019F vi so treo
        // NtQueryObject. Nhung 0x0012019F la access mask RAT PHO BIEN cua file that mo
        // read/write -> filter do gay BO SOT hang loat thu pham hop le.
        // Nay ta khong con goi NtQueryObject trong vong lap nua (dung GetFileType +
        // GetFileInformationByHandle, ca hai deu KHONG treo) nen bo han filter do.
        ++examined;

        HANDLE hProc = getProc(e.UniqueProcessId);
        if (!hProc) continue;

        // Duplicate handle vao process hien tai (chi de query)
        HANDLE dup = nullptr;
        if (!::DuplicateHandle(hProc, reinterpret_cast<HANDLE>(e.HandleValue), myProc, &dup, 0,
                               FALSE, DUPLICATE_SAME_ACCESS)) {
            continue;
        }
        MKT_SCOPE_GUARD({ if (dup) ::CloseHandle(dup); });
        ++duplicated;

        // Loai bo pipe/socket/console AN TOAN va CUC NHANH: GetFileType khong bao gio
        // block (khac han NtQueryObject(Name) tren pipe khong co reader).
        if (::GetFileType(dup) != FILE_TYPE_DISK) continue;

        bool matched = false;
        if (targetId.valid) {
            // GetFileInformationByHandle tren handle kieu DISK khong block.
            matched = (GetFileIdentityFromHandle(dup) == targetId);
        } else {
            // Fallback hiem gap: target khong mo duoc de lay ID -> so khop bang ten.
            std::wstring objName;
            if (!QueryObjectNameWithTimeout(dup, objName, 50)) continue;
            matched = MatchesTarget(objName, target);
        }
        if (!matched) continue;

        // Khop! Gom vao byPid
        auto& entry = byPid[static_cast<uint32_t>(e.UniqueProcessId)];
        if (entry.pid == 0) {
            entry.pid = static_cast<uint32_t>(e.UniqueProcessId);
            entry.processName = GetProcessName(entry.pid);
            entry.processPath = GetProcessImagePath(entry.pid);
            entry.userName = GetProcessUserName(entry.pid);
            entry.source = LockSource::HandleScan;
        }
        HandleRef hr;
        hr.handleValue = static_cast<uint64_t>(e.HandleValue);
        hr.grantedAccess = e.GrantedAccess;
        hr.objectTypeIndex = e.ObjectTypeIndex;
        entry.handles.push_back(hr);
    }

    // dong cac process handle cache
    for (auto& [_, pc] : procCache) {
        if (pc.hProc) ::CloseHandle(pc.hProc);
    }

    result.reserve(byPid.size());
    for (auto& [_, v] : byPid) {
        result.push_back(std::move(v));
    }

    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - tStart).count();
    MKT_LOG_DEBUG(Fmt("Quét handle: xét %llu handle File, dup OK %llu, mất %lld ms.",
                      static_cast<unsigned long long>(examined),
                      static_cast<unsigned long long>(duplicated),
                      static_cast<long long>(ms)));
    return result;
}

}  // namespace

std::vector<FileLockInfo> FindProcessesUsingSameFileName(const std::wstring& path) {
    return ScanModulesInternal(path, /*matchByNameOnly=*/true);
}

std::vector<FileLockInfo> ScanFileLocks(const std::wstring& path, const ScanOptions& opts) {
    std::vector<FileLockInfo> out;
    if (!PathExists(path)) {
        MKT_LOG_WARN(std::string("Đường dẫn không tồn tại: ") + ToUtf8(path));
        return out;
    }

    if (opts.useRestartManager) {
        MKT_LOG_INFO("Bắt đầu quét với Restart Manager...");
        auto rm = ScanWithRestartManager(path);
        MKT_LOG_INFO(Fmt("Restart Manager phát hiện %zu tiến trình.", rm.size()));
        for (auto& r : rm) out.push_back(std::move(r));
    }

    // Gop ket qua, tranh trung (cung pid + cung source).
    auto merge = [&out](std::vector<FileLockInfo>& src) {
        for (auto& r : src) {
            bool dup = false;
            for (auto& exist : out) {
                if (exist.pid == r.pid && exist.source == r.source) {
                    dup = true;
                    break;
                }
            }
            if (!dup) out.push_back(std::move(r));
        }
    };

    if (opts.useHandleScan) {
        MKT_LOG_INFO("Bắt đầu quét handle hệ thống...");
        auto hs = ScanWithHandleScan(path);
        MKT_LOG_INFO(Fmt("Quét handle phát hiện %zu tiến trình.", hs.size()));
        merge(hs);
    }

    if (opts.useModuleScan) {
        MKT_LOG_INFO("Bắt đầu quét module đã nạp...");
        auto ms = ScanWithModuleScan(path);
        MKT_LOG_INFO(Fmt("Quét module phát hiện %zu tiến trình.", ms.size()));
        merge(ms);
    }

    if (opts.useMappedSection) {
        MKT_LOG_INFO("Bắt đầu quét vùng nhớ ánh xạ...");
        auto sec = ScanWithMappedSection(path);
        MKT_LOG_INFO(Fmt("Quét vùng nhớ ánh xạ phát hiện %zu tiến trình.", sec.size()));
        // Neu 1 pid da co o LoadedModule thi khong them lai dang MappedSection (trung y nghia).
        std::vector<FileLockInfo> filtered;
        for (auto& r : sec) {
            bool already = false;
            for (auto& exist : out) {
                if (exist.pid == r.pid) { already = true; break; }
            }
            if (!already) filtered.push_back(std::move(r));
        }
        merge(filtered);
    }

    return out;
}

}  // namespace mkt
