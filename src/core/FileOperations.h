// FileOperations.h - Cac thao tac file sau khi (hoac trong khi) mo khoa.
#pragma once

#include <string>

namespace mkt {

struct OpResult {
    bool ok = false;
    std::string error;  // UTF-8
    bool delayedUntilReboot = false;  // True neu da MoveFileEx delay
};

// Xoa 1 file (hoac thu muc rong).
// recursive=true: cho phep xoa de quy thu muc.
OpResult DeleteFileOrDir(const std::wstring& path, bool recursive = false);

// Xoa "an toan" - ghi de bang random data N lan roi xoa. Khong dung cho thu muc.
OpResult ShredFile(const std::wstring& path, int passes = 1);

// Doi ten / di chuyen.
// Luu y: dat ten "...To" de tranh xung dot voi macro MoveFile/CopyFile/DeleteFile cua Win32.
OpResult RenameFileTo(const std::wstring& src, const std::wstring& newName);

OpResult MoveFileTo(const std::wstring& src, const std::wstring& dst);

OpResult CopyFileTo(const std::wstring& src, const std::wstring& dst, bool overwrite = false);

// Danh dau xoa sau khi reboot (MoveFileEx + DELAY_UNTIL_REBOOT).
OpResult ScheduleDeleteOnReboot(const std::wstring& path);

// Goi sequenced unlock: tat ca strategy 1->2->3. Tra ve ok neu cuoi cung file da xoa thanh cong
// hoac da duoc dat lich xoa.
OpResult UnlockAndDelete(const std::wstring& path);

}  // namespace mkt
