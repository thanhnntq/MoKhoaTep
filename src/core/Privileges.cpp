#include "Privileges.h"
#include "util/Logger.h"
#include "util/StringConv.h"

#include <windows.h>

namespace mkt {

bool EnablePrivilege(const wchar_t* name) {
    HANDLE hToken = nullptr;
    if (!::OpenProcessToken(::GetCurrentProcess(),
                            TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
        return false;
    }

    LUID luid;
    if (!::LookupPrivilegeValueW(nullptr, name, &luid)) {
        ::CloseHandle(hToken);
        return false;
    }

    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Luid = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    BOOL ok = ::AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(tp), nullptr, nullptr);
    DWORD err = ::GetLastError();
    ::CloseHandle(hToken);

    if (!ok || err == ERROR_NOT_ALL_ASSIGNED) {
        return false;
    }
    return true;
}

int EnableAllUsefulPrivileges() {
    const wchar_t* names[] = {
        L"SeDebugPrivilege",
        L"SeTakeOwnershipPrivilege",
        L"SeRestorePrivilege",
        L"SeBackupPrivilege",
        L"SeShutdownPrivilege",
        L"SeSecurityPrivilege",
    };
    int ok = 0;
    for (auto* n : names) {
        if (EnablePrivilege(n)) {
            ++ok;
            MKT_LOG_DEBUG(std::string("Privilege enabled: ") + ToUtf8(n));
        } else {
            MKT_LOG_WARN(std::string("Không bật được đặc quyền: ") + ToUtf8(n) + " (" + LastErrorString() + ")");
        }
    }
    return ok;
}

bool IsRunningAsAdmin() {
    BOOL isAdmin = FALSE;
    PSID adminGroup = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    if (::AllocateAndInitializeSid(&ntAuth, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                   DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &adminGroup)) {
        ::CheckTokenMembership(nullptr, adminGroup, &isAdmin);
        ::FreeSid(adminGroup);
    }
    return isAdmin == TRUE;
}

}  // namespace mkt
