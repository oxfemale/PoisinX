#pragma once

#include <windows.h>



// ---------------------------------------------------------------
// Resource table — add new resources here only
// ---------------------------------------------------------------
extern const int          g_ids[];
extern const WCHAR* const g_names[];
extern const WCHAR* const g_names_try[];
extern const int          g_count;



// Retrieves the directory of the running .exe (with trailing '\')
// outDir  — output buffer
// bufSize — buffer size in characters (MAX_PATH recommended)
BOOL GetExeDir(WCHAR* outDir, DWORD bufSize);

// Extracts a single resource by numeric ID (type TEXTFILE) next to the .exe
// resourceId — numeric resource ID (e.g. IDR_INFO1)
// fileName   — output file name   (e.g. L"info1.txt")
BOOL ExtractResource(int resourceId, const WCHAR* fileName);

// Extracts a list of resources in one call
// ids       — array of numeric resource IDs
// fileNames — array of output file names (parallel to ids)
// count     — number of elements
BOOL ExtractResourceList(
    const int*          ids,
    const WCHAR* const* fileNames,
    int                 count
);
