#include "log.h"

static int    g_logLevel = LOG_LEVEL_INFO;
static HANDLE g_hStdOut = INVALID_HANDLE_VALUE;
static HANDLE g_hStdErr = INVALID_HANDLE_VALUE;
static HANDLE g_hLogFile = INVALID_HANDLE_VALUE;

// ---------------------------------------------------------------
// Internal: write wide string to a handle (console or redirected)
// ---------------------------------------------------------------
static void WriteToHandle(HANDLE hOut, const WCHAR* text, DWORD charCount)
{
    if (hOut == INVALID_HANDLE_VALUE || !text || charCount == 0)
        return;

    DWORD mode = 0;
    if (GetConsoleMode(hOut, &mode))
    {
        DWORD written = 0;
        WriteConsoleW(hOut, text, charCount, &written, NULL);
    }
    else
    {
        int utf8Len = WideCharToMultiByte(CP_UTF8, 0, text, (int)charCount,
            NULL, 0, NULL, NULL);
        if (utf8Len <= 0)
            return;

        char* utf8 = (char*)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)utf8Len);
        if (!utf8)
            return;

        WideCharToMultiByte(CP_UTF8, 0, text, (int)charCount,
            utf8, utf8Len, NULL, NULL);
        DWORD bytesWritten = 0;
        WriteFile(hOut, utf8, (DWORD)utf8Len, &bytesWritten, NULL);
        HeapFree(GetProcessHeap(), 0, utf8);
    }
}

// ---------------------------------------------------------------
// Internal: write line to log file (UTF-8)
// ---------------------------------------------------------------
static void WriteToFile(const WCHAR* text, DWORD charCount)
{
    if (g_hLogFile == INVALID_HANDLE_VALUE || !text || charCount == 0)
        return;

    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, text, (int)charCount,
        NULL, 0, NULL, NULL);
    if (utf8Len <= 0)
        return;

    char* utf8 = (char*)HeapAlloc(GetProcessHeap(), 0, (SIZE_T)utf8Len);
    if (!utf8)
        return;

    WideCharToMultiByte(CP_UTF8, 0, text, (int)charCount,
        utf8, utf8Len, NULL, NULL);
    DWORD bytesWritten = 0;
    WriteFile(g_hLogFile, utf8, (DWORD)utf8Len, &bytesWritten, NULL);
    HeapFree(GetProcessHeap(), 0, utf8);
}

// ---------------------------------------------------------------
// Internal: format and emit a line to a handle + file
// ---------------------------------------------------------------
static void EmitLine(HANDLE hOut, const WCHAR* prefix,
    const WCHAR* fmt, va_list args)
{
    WCHAR body[1024];
    wvsprintfW(body, fmt, args);

    WCHAR line[1200];
    if (prefix && prefix[0] != L'\0')
    {
        lstrcpyW(line, prefix);
        lstrcatW(line, body);
    }
    else
    {
        lstrcpyW(line, body);
    }
    lstrcatW(line, L"\r\n");

    DWORD len = (DWORD)lstrlenW(line);
    WriteToHandle(hOut, line, len);
    WriteToFile(line, len);
}

// ---------------------------------------------------------------
// Public API
// ---------------------------------------------------------------
void LogInit(int level, const WCHAR* logFile)
{
    g_logLevel = level;
    g_hStdOut = GetStdHandle(STD_OUTPUT_HANDLE);
    g_hStdErr = GetStdHandle(STD_ERROR_HANDLE);

    if (logFile && logFile[0] != L'\0')
    {
        g_hLogFile = CreateFileW(
            logFile,
            GENERIC_WRITE,
            FILE_SHARE_READ,
            NULL,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            NULL
        );
        // Write UTF-8 BOM so editors open the file correctly
        if (g_hLogFile != INVALID_HANDLE_VALUE)
        {
            DWORD bw = 0;
            const BYTE bom[] = { 0xEF, 0xBB, 0xBF };
            WriteFile(g_hLogFile, bom, sizeof(bom), &bw, NULL);
        }
    }
}

void LogClose(void)
{
    if (g_hLogFile != INVALID_HANDLE_VALUE)
    {
        CloseHandle(g_hLogFile);
        g_hLogFile = INVALID_HANDLE_VALUE;
    }
}

int LogGetLevel(void) { return g_logLevel; }

void LogMinimal(const WCHAR* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    EmitLine(g_hStdOut, L"", fmt, args);
    va_end(args);
}

void LogInfo(const WCHAR* fmt, ...)
{
    if (g_logLevel < LOG_LEVEL_INFO) return;
    va_list args;
    va_start(args, fmt);
    EmitLine(g_hStdOut, L"[INFO]  ", fmt, args);
    va_end(args);
}

void LogError(const WCHAR* context, DWORD errorCode)
{
    if (g_logLevel < LOG_LEVEL_ERROR) return;

    WCHAR line[512];
    wsprintfW(line, L"[ERROR] %s\r\n", context);
    DWORD len = (DWORD)lstrlenW(line);
    WriteToHandle(g_hStdErr, line, len);
    WriteToFile(line, len);

    if (errorCode != 0)
    {
        WCHAR* sysMsg = NULL;
        FormatMessageW(
            FORMAT_MESSAGE_ALLOCATE_BUFFER |
            FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL, errorCode,
            MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US),
            (LPWSTR)&sysMsg, 0, NULL
        );

        WCHAR errLine[768];
        if (sysMsg)
        {
            wsprintfW(errLine, L"        Code 0x%08X: %s", errorCode, sysMsg);
            LocalFree(sysMsg);
        }
        else
        {
            wsprintfW(errLine, L"        Code 0x%08X: (no description)", errorCode);
        }

        // Strip trailing whitespace added by FormatMessage
        int elen = lstrlenW(errLine);
        while (elen > 0 && (errLine[elen - 1] == L'\r' ||
            errLine[elen - 1] == L'\n' ||
            errLine[elen - 1] == L' '))
            errLine[--elen] = L'\0';
        lstrcatW(errLine, L"\r\n");

        DWORD elen2 = (DWORD)lstrlenW(errLine);
        WriteToHandle(g_hStdErr, errLine, elen2);
        WriteToFile(errLine, elen2);
    }
}

void LogErrorMsg(const WCHAR* fmt, ...)
{
    if (g_logLevel < LOG_LEVEL_ERROR) return;
    va_list args;
    va_start(args, fmt);
    EmitLine(g_hStdErr, L"[ERROR] ", fmt, args);
    va_end(args);
}

void LogVerbose(const WCHAR* fmt, ...)
{
    if (g_logLevel < LOG_LEVEL_VERBOSE) return;
    va_list args;
    va_start(args, fmt);
    EmitLine(g_hStdOut, L"[VERB]  ", fmt, args);
    va_end(args);
}