#pragma once

#include <windows.h>

#define LOG_LEVEL_MINIMAL  0
#define LOG_LEVEL_INFO     1
#define LOG_LEVEL_ERROR    2
#define LOG_LEVEL_VERBOSE  3

// Call once at startup before any logging
// logFile — optional path to a log file, NULL to disable file logging
void LogInit(int level, const WCHAR* logFile);

int  LogGetLevel(void);

void LogMinimal(const WCHAR* fmt, ...);
void LogInfo(const WCHAR* fmt, ...);
void LogError(const WCHAR* context, DWORD errorCode);
void LogErrorMsg(const WCHAR* fmt, ...);
void LogVerbose(const WCHAR* fmt, ...);

// Flush and close the log file (call at exit)
void LogClose(void);