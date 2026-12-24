// LockScanner.h - Liet ke cac tien trinh dang giu file/thu muc.
// Su dung Restart Manager API + NtQuerySystemInformation handle scan.
#pragma once

#include "FileLockInfo.h"

#include <string>
#include <vector>

namespace mkt {

// Quet xem ai dang giu khoa "path".
// useRestartManager: thu RM truoc; useHandleScan: bo sung tu duyet handle.
// Ket qua co the trung lap PID nhung khac source (de UI hien thi 2 cach).
struct ScanOptions {
    bool useRestartManager = true;
    bool useHandleScan     = true;
    // Quet module da nap (EnumProcessModulesEx). BAT BUOC de bat duoc DLL/EXE dang chay:
    // loader tao image section roi DONG file handle -> khong con handle nao trong bang
    // handle he thong, ca RM lan handle scan deu mu.
    bool useModuleScan     = true;
    // Quet vung nho anh xa (NtQueryVirtualMemory). Bat duoc memory-mapped file khong phai
    // module. Ton kem hon nen mac dinh tat.
    bool useMappedSection  = false;
};

std::vector<FileLockInfo> ScanFileLocks(const std::wstring& path, const ScanOptions& opts = {});

// Tim cac tien trinh dang nap 1 module TRUNG TEN voi target nhung o duong dan KHAC.
// Dung de goi y khi nguoi dung chon nham ban sao cua tep (vd chon o libs\ trong khi
// tien trinh that su giu ban o services\).
std::vector<FileLockInfo> FindProcessesUsingSameFileName(const std::wstring& path);

}  // namespace mkt
