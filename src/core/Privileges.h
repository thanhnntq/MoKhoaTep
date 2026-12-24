// Privileges.h - Bat cac privilege can thiet cho thao tac mo khoa file.
#pragma once

namespace mkt {

// Bat 1 privilege cho process hien tai theo ten (LPCWSTR), vd L"SeDebugPrivilege".
// Tra ve true neu thanh cong.
bool EnablePrivilege(const wchar_t* name);

// Bat day du cac privilege thuong dung: SeDebugPrivilege, SeTakeOwnershipPrivilege,
// SeRestorePrivilege, SeBackupPrivilege, SeShutdownPrivilege.
// Tra ve so privilege bat duoc.
int EnableAllUsefulPrivileges();

// True neu process hien tai chay voi quyen admin.
bool IsRunningAsAdmin();

}  // namespace mkt
