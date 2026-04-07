#include "proclist.h"
#include "poison.h"
#include "log.h"
#include <tlhelp32.h>

// ---------------------------------------------------------------
// NtQueryInformationProcess dynamic import
// ---------------------------------------------------------------
#define PROCESS_PROTECTION_INFORMATION_CLASS 61

typedef struct _PS_PROTECTION
{
    union
    {
        UCHAR Level;
        struct
        {
            UCHAR Type : 3;
            UCHAR Audit : 1;
            UCHAR Signer : 4;
        };
    };
} PS_PROTECTION;

#define PS_PROTECTED_NONE    0
#define PS_PROTECTED_LIGHT   1
#define PS_PROTECTED_FULL    2

#define PS_SIGNER_NONE          0
#define PS_SIGNER_AUTHENTICODE  1
#define PS_SIGNER_CODE_GEN      2
#define PS_SIGNER_ANTIMALWARE   3
#define PS_SIGNER_LSA           4
#define PS_SIGNER_WINDOWS       5
#define PS_SIGNER_WIN_TCB       6
#define PS_SIGNER_WIN_SYSTEM    7
#define PS_SIGNER_APP           8

typedef NTSTATUS(WINAPI* PFN_NtQueryInformationProcess)(
    HANDLE, ULONG, PVOID, ULONG, PULONG);

static PFN_NtQueryInformationProcess GetNtQueryInformationProcess(void)
{
    static PFN_NtQueryInformationProcess pfn = NULL;
    if (!pfn)
    {
        HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
        if (hNtdll)
            pfn = (PFN_NtQueryInformationProcess)
            GetProcAddress(hNtdll, "NtQueryInformationProcess");
    }
    return pfn;
}

static const WCHAR* SignerName(UCHAR signer)
{
    switch (signer)
    {
    case PS_SIGNER_NONE:         return L"None";
    case PS_SIGNER_AUTHENTICODE: return L"Authenticode";
    case PS_SIGNER_CODE_GEN:     return L"CodeGen";
    case PS_SIGNER_ANTIMALWARE:  return L"Antimalware";
    case PS_SIGNER_LSA:          return L"Lsa";
    case PS_SIGNER_WINDOWS:      return L"Windows";
    case PS_SIGNER_WIN_TCB:      return L"WinTcb";
    case PS_SIGNER_WIN_SYSTEM:   return L"WinSystem";
    case PS_SIGNER_APP:          return L"App";
    default:                     return L"Unknown";
    }
}

static BOOL QueryProtection(HANDLE hProcess, PS_PROTECTION* pProt)
{
    PFN_NtQueryInformationProcess pfn = GetNtQueryInformationProcess();
    if (!pfn)
        return FALSE;

    ULONG    returned = 0;
    NTSTATUS status = pfn(
        hProcess,
        PROCESS_PROTECTION_INFORMATION_CLASS,
        pProt,
        sizeof(*pProt),
        &returned
    );
    return (status == 0);
}

static void BuildProtLabel(DWORD pid, WCHAR* buf, int bufChars)
{
    lstrcpyW(buf, L"---");

    HANDLE hProcess = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProcess)
    {
        LogVerbose(L"BuildProtLabel: OpenProcess failed for PID %u (0x%08X)",
            pid, GetLastError());
        return;
    }

    PS_PROTECTION prot = { 0 };
    if (QueryProtection(hProcess, &prot))
    {
        if (prot.Type == PS_PROTECTED_FULL)
            wsprintfW(buf, L"PP  %s", SignerName(prot.Signer));
        else if (prot.Type == PS_PROTECTED_LIGHT)
            wsprintfW(buf, L"PPL %s", SignerName(prot.Signer));
    }

    CloseHandle(hProcess);
}

// ---------------------------------------------------------------
// Check if a process with the given PID exists
// ---------------------------------------------------------------
BOOL ProcessExists(DWORD pid)
{
    if (pid == 0)
    {
        LogVerbose(L"ProcessExists: PID 0 is a system pseudo-process");
        return FALSE;
    }

    // --- Find process name via snapshot ---
    WCHAR processName[MAX_PATH] = L"<unknown>";

    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap != INVALID_HANDLE_VALUE)
    {
        PROCESSENTRY32W pe = { 0 };
        pe.dwSize = sizeof(pe);

        if (Process32FirstW(hSnap, &pe))
        {
            do
            {
                if (pe.th32ProcessID == pid)
                {
                    lstrcpyW(processName, pe.szExeFile);
                    break;
                }
            } while (Process32NextW(hSnap, &pe));
        }
        CloseHandle(hSnap);
    }

    // --- Check existence via OpenProcess ---
    HANDLE hProcess = OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE,
        FALSE,
        pid
    );

    DWORD err = GetLastError();

    // ERROR_ACCESS_DENIED — process exists but is protected
    BOOL exists = (hProcess != NULL || err == ERROR_ACCESS_DENIED);

    if (!exists)
    {
        LogVerbose(L"ProcessExists: PID %u does not exist (0x%08X)", pid, err);
        return FALSE;
    }

    // --- Query PP/PPL protection ---
    WCHAR protLabel[32] = L"---";

    if (hProcess)
    {
        PS_PROTECTION prot = { 0 };
        if (QueryProtection(hProcess, &prot))
        {
            if (prot.Type == PS_PROTECTED_FULL)
                wsprintfW(protLabel, L"PP  %s", SignerName(prot.Signer));
            else if (prot.Type == PS_PROTECTED_LIGHT)
                wsprintfW(protLabel, L"PPL %s", SignerName(prot.Signer));
        }
        CloseHandle(hProcess);
    }
    else
    {
        // Access denied — we know it's protected but can't read the level
        lstrcpyW(protLabel, L"PP/PPL (access denied)");
    }

    // --- Output process info ---
    LogMinimal(L"  PID        : %u", pid);
    LogMinimal(L"  Name       : %s", processName);
    LogMinimal(L"  Protection : %s", protLabel);

    return TRUE;
}

// ---------------------------------------------------------------
void PrintProcessList(void)
{
    LogInfo(L"Enumerating running processes...");

    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE)
    {
        LogError(L"CreateToolhelp32Snapshot", GetLastError());
        return;
    }

    LogMinimal(L"%-52s  %6s  %s", L"Process", L"PID", L"Protection");
    LogMinimal(L"%-52s  %6s  %s",
        L"----------------------------------------------------",
        L"------",
        L"----------------");

    PROCESSENTRY32W pe = { 0 };
    pe.dwSize = sizeof(pe);

    if (!Process32FirstW(hSnap, &pe))
    {
        LogError(L"Process32FirstW", GetLastError());
        CloseHandle(hSnap);
        return;
    }

    do
    {
        WCHAR protLabel[32] = { 0 };
        BuildProtLabel(pe.th32ProcessID, protLabel, 32);

        LogMinimal(L"%-52s  %6u  %s",
            pe.szExeFile,
            pe.th32ProcessID,
            protLabel);
    } while (Process32NextW(hSnap, &pe));

    CloseHandle(hSnap);
    LogInfo(L"Process enumeration complete.");
}

