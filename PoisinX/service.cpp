#include "service.h"
#include "log.h"

// ---------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------

static void LogWinApiError(const WCHAR* context)
{
    DWORD code = GetLastError();
    LogError(context, code);
}

// ---------------------------------------------------------------
BOOL GetCurrentDir(WCHAR* outDir, DWORD bufSize)
{
    if (!outDir || bufSize == 0)
    {
        LogErrorMsg(L"GetCurrentDir: invalid arguments");
        return FALSE;
    }

    DWORD len = GetModuleFileNameW(NULL, outDir, bufSize);
    if (len == 0 || len >= bufSize)
    {
        LogWinApiError(L"GetModuleFileNameW");
        return FALSE;
    }
    LogVerbose(L"GetCurrentDir: exe full path = %s", outDir);

    // Trim at the last path separator, keeping trailing '\'
    WCHAR* lastSlash = NULL;
    for (WCHAR* p = outDir; *p; ++p)
        if (*p == L'\\' || *p == L'/')
            lastSlash = p;

    if (!lastSlash)
    {
        LogErrorMsg(L"GetCurrentDir: unexpected path format — no separator found");
        return FALSE;
    }

    *(lastSlash + 1) = L'\0';
    LogVerbose(L"GetCurrentDir: exe directory = %s", outDir);
    return TRUE;
}

// ---------------------------------------------------------------
// Open SCM with required access rights
// ---------------------------------------------------------------
static SC_HANDLE OpenSCM(DWORD access)
{
    LogVerbose(L"OpenSCManagerW: requesting access mask 0x%08X", access);
    SC_HANDLE hScm = OpenSCManagerW(NULL, NULL, access);
    if (!hScm)
        LogWinApiError(L"OpenSCManagerW");
    else
        LogVerbose(L"OpenSCManagerW: handle acquired");
    return hScm;
}

// ---------------------------------------------------------------
// Poll until the service reaches desiredState or times out
// ---------------------------------------------------------------
static BOOL WaitForServiceState(SC_HANDLE hSvc, DWORD desiredState,
    DWORD timeoutMs)
{
    const DWORD interval = 500;
    DWORD elapsed = 0;

    LogVerbose(L"WaitForServiceState: waiting for state %u (timeout %u ms)",
        desiredState, timeoutMs);

    while (elapsed < timeoutMs)
    {
        SERVICE_STATUS ss = { 0 };
        if (!QueryServiceStatus(hSvc, &ss))
        {
            LogWinApiError(L"QueryServiceStatus");
            return FALSE;
        }
        LogVerbose(L"WaitForServiceState: current state = %u (%u ms elapsed)",
            ss.dwCurrentState, elapsed);

        if (ss.dwCurrentState == desiredState)
        {
            LogVerbose(L"WaitForServiceState: desired state reached");
            return TRUE;
        }

        Sleep(interval);
        elapsed += interval;
    }

    LogErrorMsg(L"WaitForServiceState: timed out after %u ms waiting for state %u",
        timeoutMs, desiredState);
    return FALSE;
}

// ---------------------------------------------------------------
// INSTALL
// ---------------------------------------------------------------
BOOL DriverInstall(const WCHAR* driverName)
{
    if (!driverName || driverName[0] == L'\0')
    {
        LogErrorMsg(L"DriverInstall: driver name is empty");
        return FALSE;
    }

    LogInfo(L"Installing driver: %s", driverName);

    // --- Build full .sys path ---
    WCHAR currentDir[MAX_PATH];
    if (!GetCurrentDir(currentDir, MAX_PATH))
        return FALSE;

    if (lstrlenW(currentDir) + lstrlenW(driverName) + 4 >= MAX_PATH)
    {
        LogErrorMsg(L"DriverInstall: resulting path is too long");
        return FALSE;
    }

    WCHAR binPath[MAX_PATH];
    lstrcpyW(binPath, currentDir);
    lstrcatW(binPath, driverName);
    lstrcatW(binPath, L".sys");

    LogVerbose(L"DriverInstall: binary path = %s", binPath);

    // --- Verify the .sys file exists ---
    DWORD attr = GetFileAttributesW(binPath);
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))
    {
        LogErrorMsg(L"DriverInstall: file not found: %s", binPath);
        return FALSE;
    }
    LogVerbose(L"DriverInstall: .sys file found");

    // --- Open SCM ---
    SC_HANDLE hScm = OpenSCM(SC_MANAGER_CREATE_SERVICE);
    if (!hScm)
        return FALSE;

    // --- Check if the service already exists ---
    LogVerbose(L"DriverInstall: checking if service already exists");
    SC_HANDLE hExist = OpenServiceW(hScm, driverName, SERVICE_QUERY_STATUS);
    if (hExist)
    {
        CloseServiceHandle(hExist);
        CloseServiceHandle(hScm);
        LogErrorMsg(L"DriverInstall: service '%s' already exists", driverName);
        return FALSE;
    }
    LogVerbose(L"DriverInstall: service does not exist yet — proceeding");

    // --- Create the service ---
    // Equivalent to: sc create <name> type= kernel binPath= <path>
    LogInfo(L"Creating service: %s", driverName);
    SC_HANDLE hSvc = CreateServiceW(
        hScm,
        driverName,
        driverName,
        SERVICE_START | SERVICE_STOP | SERVICE_QUERY_STATUS | DELETE,
        SERVICE_KERNEL_DRIVER,
        SERVICE_DEMAND_START,
        SERVICE_ERROR_NORMAL,
        binPath,
        NULL, NULL, NULL, NULL, NULL
    );

    if (!hSvc)
    {
        LogWinApiError(L"CreateServiceW");
        CloseServiceHandle(hScm);
        return FALSE;
    }
    LogVerbose(L"DriverInstall: service created");

    // --- Start the service ---
    LogInfo(L"Starting service: %s", driverName);
    if (!StartServiceW(hSvc, 0, NULL))
    {
        DWORD err = GetLastError();
        if (err != ERROR_SERVICE_ALREADY_RUNNING)
        {
            SetLastError(err);
            LogWinApiError(L"StartServiceW");
            CloseServiceHandle(hSvc);
            CloseServiceHandle(hScm);
            return FALSE;
        }
        LogVerbose(L"DriverInstall: service was already running");
    }

    // --- Wait until running ---
    if (!WaitForServiceState(hSvc, SERVICE_RUNNING, 5000))
    {
        CloseServiceHandle(hSvc);
        CloseServiceHandle(hScm);
        return FALSE;
    }

    CloseServiceHandle(hSvc);
    CloseServiceHandle(hScm);

    LogMinimal(L"Driver '%s' installed and started successfully.", driverName);
    return TRUE;
}

// ---------------------------------------------------------------
// UNINSTALL
// ---------------------------------------------------------------
BOOL DriverUninstall(const WCHAR* driverName)
{
    if (!driverName || driverName[0] == L'\0')
    {
        LogErrorMsg(L"DriverUninstall: driver name is empty");
        return FALSE;
    }

    LogInfo(L"Uninstalling driver: %s", driverName);

    // --- Open SCM ---
    SC_HANDLE hScm = OpenSCM(SC_MANAGER_CONNECT);
    if (!hScm)
        return FALSE;

    // --- Open the service ---
    LogVerbose(L"DriverUninstall: opening service handle");
    SC_HANDLE hSvc = OpenServiceW(
        hScm,
        driverName,
        SERVICE_QUERY_CONFIG | SERVICE_QUERY_STATUS | SERVICE_STOP | DELETE
    );

    if (!hSvc)
    {
        DWORD err = GetLastError();
        CloseServiceHandle(hScm);

        if (err == ERROR_SERVICE_DOES_NOT_EXIST)
            LogErrorMsg(L"DriverUninstall: service '%s' does not exist", driverName);
        else
        {
            SetLastError(err);
            LogWinApiError(L"OpenServiceW");
        }
        return FALSE;
    }
    LogVerbose(L"DriverUninstall: service handle acquired");

    // --- Read binary path from service config ---
    DWORD needed = 0;
    QueryServiceConfigW(hSvc, NULL, 0, &needed);

    QUERY_SERVICE_CONFIGW* pCfg =
        (QUERY_SERVICE_CONFIGW*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, needed);

    if (!pCfg)
    {
        LogErrorMsg(L"DriverUninstall: HeapAlloc failed for service config buffer");
        CloseServiceHandle(hSvc);
        CloseServiceHandle(hScm);
        return FALSE;
    }

    DWORD returned = 0;
    if (!QueryServiceConfigW(hSvc, pCfg, needed, &returned))
    {
        LogWinApiError(L"QueryServiceConfigW");
        HeapFree(GetProcessHeap(), 0, pCfg);
        CloseServiceHandle(hSvc);
        CloseServiceHandle(hScm);
        return FALSE;
    }

    WCHAR sysPath[MAX_PATH];
    if (lstrlenW(pCfg->lpBinaryPathName) >= MAX_PATH)
    {
        LogErrorMsg(L"DriverUninstall: binary path in service config is too long");
        HeapFree(GetProcessHeap(), 0, pCfg);
        CloseServiceHandle(hSvc);
        CloseServiceHandle(hScm);
        return FALSE;
    }
    lstrcpyW(sysPath, pCfg->lpBinaryPathName);
    HeapFree(GetProcessHeap(), 0, pCfg);
    LogVerbose(L"DriverUninstall: service binary path = %s", sysPath);

    // --- Query current service state ---
    SERVICE_STATUS ss = { 0 };
    if (!QueryServiceStatus(hSvc, &ss))
    {
        LogWinApiError(L"QueryServiceStatus");
        CloseServiceHandle(hSvc);
        CloseServiceHandle(hScm);
        return FALSE;
    }
    LogVerbose(L"DriverUninstall: current service state = %u", ss.dwCurrentState);

    // --- Stop the service if needed ---
    if (ss.dwCurrentState != SERVICE_STOPPED &&
        ss.dwCurrentState != SERVICE_STOP_PENDING)
    {
        LogInfo(L"Stopping service: %s", driverName);
        SERVICE_STATUS ssSend = { 0 };
        if (!ControlService(hSvc, SERVICE_CONTROL_STOP, &ssSend))
        {
            DWORD err = GetLastError();
            if (err != ERROR_SERVICE_NOT_ACTIVE)
            {
                SetLastError(err);
                LogWinApiError(L"ControlService (STOP)");
                CloseServiceHandle(hSvc);
                CloseServiceHandle(hScm);
                return FALSE;
            }
            LogVerbose(L"DriverUninstall: service was not active");
        }

        if (!WaitForServiceState(hSvc, SERVICE_STOPPED, 10000))
        {
            CloseServiceHandle(hSvc);
            CloseServiceHandle(hScm);
            return FALSE;
        }
        LogVerbose(L"DriverUninstall: service stopped");
    }
    else
    {
        LogVerbose(L"DriverUninstall: service already stopped");
    }

    // --- Delete the service ---
    LogInfo(L"Deleting service: %s", driverName);
    if (!DeleteService(hSvc))
    {
        LogWinApiError(L"DeleteService");
        CloseServiceHandle(hSvc);
        CloseServiceHandle(hScm);
        return FALSE;
    }
    LogVerbose(L"DriverUninstall: service deleted");

    CloseServiceHandle(hSvc);
    CloseServiceHandle(hScm);

    // --- Delete the .sys file ---
    LogInfo(L"Deleting file: %s", sysPath);
    DWORD fileAttr = GetFileAttributesW(sysPath);
    if (fileAttr == INVALID_FILE_ATTRIBUTES || (fileAttr & FILE_ATTRIBUTE_DIRECTORY))
    {
        // Not fatal — file may have been removed manually
        LogErrorMsg(L"DriverUninstall: .sys file not found (already deleted?): %s", sysPath);
    }
    else
    {
        if (!DeleteFileW(sysPath))
        {
            LogWinApiError(L"DeleteFileW");
            return FALSE;
        }
        LogVerbose(L"DriverUninstall: file deleted");
    }

    LogMinimal(L"Driver '%s' stopped, service deleted, file removed.", driverName);
    return TRUE;
}