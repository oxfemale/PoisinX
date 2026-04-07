#include "admin.h"
#include "log.h"

// ---------------------------------------------------------------
BOOL IsRunningAsAdmin(void)
{
    BOOL isAdmin = FALSE;

    SID_IDENTIFIER_AUTHORITY ntAuthority = SECURITY_NT_AUTHORITY;
    PSID adminSid = NULL;

    if (!AllocateAndInitializeSid(
        &ntAuthority, 2,
        SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS,
        0, 0, 0, 0, 0, 0,
        &adminSid))
    {
        LogError(L"IsRunningAsAdmin: AllocateAndInitializeSid", GetLastError());
        return FALSE;
    }

    if (!CheckTokenMembership(NULL, adminSid, &isAdmin))
    {
        LogError(L"IsRunningAsAdmin: CheckTokenMembership", GetLastError());
        isAdmin = FALSE;
    }

    FreeSid(adminSid);

    LogVerbose(L"IsRunningAsAdmin: result = %s", isAdmin ? L"YES" : L"NO");
    return isAdmin;
}

// ---------------------------------------------------------------
BOOL EnableDebugPrivilege(void)
{
    HANDLE hToken = NULL;

    if (!OpenProcessToken(
        GetCurrentProcess(),
        TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
        &hToken))
    {
        LogError(L"EnableDebugPrivilege: OpenProcessToken", GetLastError());
        return FALSE;
    }

    LUID luid = { 0 };
    if (!LookupPrivilegeValueW(NULL, SE_DEBUG_NAME, &luid))
    {
        LogError(L"EnableDebugPrivilege: LookupPrivilegeValueW", GetLastError());
        CloseHandle(hToken);
        return FALSE;
    }

    TOKEN_PRIVILEGES tp = { 0 };
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Luid = luid;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    if (!AdjustTokenPrivileges(hToken, FALSE, &tp, sizeof(tp), NULL, NULL))
    {
        LogError(L"EnableDebugPrivilege: AdjustTokenPrivileges", GetLastError());
        CloseHandle(hToken);
        return FALSE;
    }

    // AdjustTokenPrivileges returns TRUE even when not all privileges
    // were assigned — ERROR_NOT_ALL_ASSIGNED indicates actual failure
    if (GetLastError() == ERROR_NOT_ALL_ASSIGNED)
    {
        LogErrorMsg(L"EnableDebugPrivilege: SeDebugPrivilege could not be assigned "
            L"— insufficient account rights");
        CloseHandle(hToken);
        return FALSE;
    }

    LogVerbose(L"EnableDebugPrivilege: SeDebugPrivilege enabled successfully");
    CloseHandle(hToken);
    return TRUE;
}
