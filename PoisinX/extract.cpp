#include "extract.h"
#include "resource.h"
#include "log.h"

 const int g_ids[] = {
    IDR_INFO1,
    IDR_INFO2,
    IDR_INFO3,
    IDR_INFO4,
    IDR_INFO5,
    IDR_INFO6,
    IDR_INFO7,
    IDR_INFO8,
    IDR_INFO9,
    IDR_INFO10,
    IDR_INFO11,
    IDR_INFO12,
    IDR_INFO13,
    IDR_INFO14,
    IDR_INFO15,
    IDR_INFO16,
    IDR_INFO17,
    IDR_INFO18
};

 const WCHAR* const g_names[] = {
    L"PoisonX1.sys",
    L"PoisonX2.sys",
    L"PoisonX3.sys",
    L"PoisonX4.sys",
    L"PoisonX5.sys",
    L"PoisonX6.sys",
    L"PoisonX7.sys",
    L"PoisonX8.sys",
    L"PoisonX9.sys",
    L"PoisonX10.sys",
    L"PoisonX11.sys",
    L"PoisonX12.sys",
    L"PoisonX13.sys",
    L"PoisonX14.sys",
    L"PoisonX15.sys",
    L"PoisonX16.sys",
    L"PoisonX17.sys",
    L"PoisonX18.sys"

};

 const WCHAR* const g_names_try[] = {
   //L"PoisonX0",
   L"PoisonX1",
   L"PoisonX2",
   L"PoisonX3",
   L"PoisonX4",
   L"PoisonX5",
   L"PoisonX6",
   L"PoisonX7",
   L"PoisonX8",
   L"PoisonX9",
   L"PoisonX10",
   L"PoisonX11",
   L"PoisonX12",
   L"PoisonX13",
   L"PoisonX14",
   L"PoisonX15",
   L"PoisonX16",
   L"PoisonX17",
   L"PoisonX18"

 };


 const int          g_count = sizeof(g_ids) / sizeof(g_ids[0]);

// ---------------------------------------------------------------
BOOL GetExeDir(WCHAR* outDir, DWORD bufSize)
{
    if (!outDir || bufSize == 0)
    {
        LogErrorMsg(L"GetExeDir: invalid arguments (null buffer or zero size)");
        return FALSE;
    }

    DWORD len = GetModuleFileNameW(NULL, outDir, bufSize);
    if (len == 0 || len >= bufSize)
    {
        LogError(L"GetModuleFileNameW", GetLastError());
        return FALSE;
    }
    LogVerbose(L"GetExeDir: full exe path = %s", outDir);

    // Trim the string at the last path separator, keeping the trailing '\'
    WCHAR* lastSlash = NULL;
    for (WCHAR* p = outDir; *p; ++p)
        if (*p == L'\\' || *p == L'/')
            lastSlash = p;

    if (!lastSlash)
    {
        LogErrorMsg(L"GetExeDir: unexpected path format — no separator found");
        return FALSE;
    }

    *(lastSlash + 1) = L'\0';
    LogVerbose(L"GetExeDir: exe directory = %s", outDir);
    return TRUE;
}

// ---------------------------------------------------------------
BOOL ExtractResource(int resourceId, const WCHAR* fileName)
{
    if (!fileName)
    {
        LogErrorMsg(L"ExtractResource: fileName is NULL");
        return FALSE;
    }

    LogVerbose(L"ExtractResource: locating resource id=%d", resourceId);

    // --- Locate the resource inside the module ---
    HRSRC hRes = FindResourceW(
        NULL,
        MAKEINTRESOURCEW(resourceId),
        MAKEINTRESOURCEW(TEXTFILE)
    );
    if (!hRes)
    {
        LogError(L"FindResourceW: resource not found", GetLastError());
        return FALSE;
    }
    LogVerbose(L"ExtractResource: resource located");

    HGLOBAL hGlobal = LoadResource(NULL, hRes);
    if (!hGlobal)
    {
        LogError(L"LoadResource: failed to load resource", GetLastError());
        return FALSE;
    }

    DWORD size = SizeofResource(NULL, hRes);
    const BYTE* data = (const BYTE*)LockResource(hGlobal);
    if (!data || size == 0)
    {
        LogErrorMsg(L"ExtractResource: LockResource returned empty resource (id=%d)", resourceId);
        return FALSE;
    }
    LogVerbose(L"ExtractResource: resource locked, size = %u bytes", size);

    // --- Build the full output path: <exeDir>\<fileName> ---
    WCHAR exeDir[MAX_PATH];
    if (!GetExeDir(exeDir, MAX_PATH))
        return FALSE; // GetExeDir already logged the error

    if (lstrlenW(exeDir) + lstrlenW(fileName) >= MAX_PATH)
    {
        LogErrorMsg(L"ExtractResource: resulting path is too long for '%s'", fileName);
        return FALSE;
    }

    WCHAR outPath[MAX_PATH];
    lstrcpyW(outPath, exeDir);
    lstrcatW(outPath, fileName);
    LogVerbose(L"ExtractResource: output path = %s", outPath);

    // --- Create the output file and write resource data ---
    HANDLE hFile = CreateFileW(
        outPath,
        GENERIC_WRITE,
        0,
        NULL,
        CREATE_ALWAYS,          // Overwrites if the file already exists
        FILE_ATTRIBUTE_NORMAL,
        NULL
    );
    if (hFile == INVALID_HANDLE_VALUE)
    {
        LogError(L"CreateFileW: failed to create output file", GetLastError());
        return FALSE;
    }

    DWORD written = 0;
    BOOL  ok = WriteFile(hFile, data, size, &written, NULL);
    DWORD writeErr = GetLastError(); // Capture before CloseHandle resets it
    CloseHandle(hFile);

    if (!ok || written != size)
    {
        LogError(L"WriteFile: write error", writeErr);
        return FALSE;
    }

    LogInfo(L"Extracted resource id=%d -> %s (%u bytes)", resourceId, outPath, written);
    return TRUE;
}

// ---------------------------------------------------------------
BOOL ExtractResourceList(
    const int* ids,
    const WCHAR* const* fileNames,
    int                 count
)
{
    if (!ids || !fileNames || count <= 0)
    {
        LogErrorMsg(L"ExtractResourceList: invalid arguments (null array or count <= 0)");
        return FALSE;
    }

    LogInfo(L"Extracting %d resource(s)...", count);

    for (int i = 0; i < count; ++i)
    {
        LogVerbose(L"ExtractResourceList: processing entry %d/%d (id=%d, name=%s)",
            i + 1, count, ids[i], fileNames[i]);

        if (!ExtractResource(ids[i], fileNames[i]))
        {
            LogErrorMsg(L"ExtractResourceList: failed on entry %d (id=%d, name=%s)",
                i, ids[i], fileNames[i]);
            return FALSE;
        }
    }

    LogMinimal(L"All %d resource(s) extracted successfully.", count);
    return TRUE;
}