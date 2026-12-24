#include "NtApi.h"
#include "util/Logger.h"

namespace mkt {

NtApi& NtApi::Instance() {
    static NtApi inst;
    return inst;
}

bool NtApi::Load() {
    if (ready_) return true;
    ntdll_ = ::GetModuleHandleW(L"ntdll.dll");
    if (!ntdll_) ntdll_ = ::LoadLibraryW(L"ntdll.dll");
    if (!ntdll_) {
        MKT_LOG_ERROR("Không nạp được ntdll.dll");
        return false;
    }
    NtQuerySystemInformation =
        reinterpret_cast<PFN_NtQuerySystemInformation>(::GetProcAddress(ntdll_, "NtQuerySystemInformation"));
    NtQueryObject =
        reinterpret_cast<PFN_NtQueryObject>(::GetProcAddress(ntdll_, "NtQueryObject"));
    NtDuplicateObject =
        reinterpret_cast<PFN_NtDuplicateObject>(::GetProcAddress(ntdll_, "NtDuplicateObject"));
    RtlNtStatusToDosError =
        reinterpret_cast<PFN_RtlNtStatusToDosError>(::GetProcAddress(ntdll_, "RtlNtStatusToDosError"));
    NtQueryVirtualMemory =
        reinterpret_cast<PFN_NtQueryVirtualMemory>(::GetProcAddress(ntdll_, "NtQueryVirtualMemory"));

    ready_ = NtQuerySystemInformation && NtQueryObject && NtDuplicateObject;
    if (!ready_) {
        MKT_LOG_ERROR("Thieu symbol trong ntdll.dll");
    }
    return ready_;
}

}  // namespace mkt
