// HandleCloser.h - Dong cuong buc handle dang giu file qua DuplicateHandle(DUPLICATE_CLOSE_SOURCE).
//                  Hoac shutdown qua Restart Manager.
#pragma once

#include "FileLockInfo.h"
#include <vector>
#include <cstdint>

namespace mkt {

// Force close 1 handle cu the trong process khac.
// Tra ve true neu CloseHandle thanh cong.
bool ForceCloseHandle(uint32_t pid, uint64_t handleValue);

// Force close tat ca handle trong FileLockInfo (chi voi LockSource::HandleScan).
// Tra ve so handle dong duoc.
int ForceCloseHandles(const FileLockInfo& info);

// Shutdown cac tien trinh qua Restart Manager doi voi path.
// Tra ve so process duoc shutdown.
// forceShutdown=true se truyen co RmForceShutdown.
int RestartManagerShutdown(const std::wstring& path, bool forceShutdown);

// Khoi dong lai cac ung dung sau khi RmShutdown (neu can).
int RestartManagerRestart(const std::wstring& path);

}  // namespace mkt
