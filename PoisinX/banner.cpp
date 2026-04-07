#include "banner.h"
#include <windows.h>

// ---------------------------------------------------------------
// Internal: set console foreground color (preserves background)
// ---------------------------------------------------------------
static void SetColor(HANDLE hOut, WORD color)
{
    CONSOLE_SCREEN_BUFFER_INFO csbi = { 0 };
    GetConsoleScreenBufferInfo(hOut, &csbi);
    WORD bg = csbi.wAttributes & 0x00F0; // Keep background bits
    SetConsoleTextAttribute(hOut, bg | color);
}

static void ResetColor(HANDLE hOut)
{
    SetConsoleTextAttribute(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}

// ---------------------------------------------------------------
// Internal: write a wide string to the console
// ---------------------------------------------------------------
static void ConWrite(HANDLE hOut, const WCHAR* text)
{
    DWORD written = 0;
    WriteConsoleW(hOut, text, (DWORD)lstrlenW(text), &written, NULL);
}

// ---------------------------------------------------------------
void PrintBanner(void)
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);

    // Dark red  = FOREGROUND_RED
    // Bright red = FOREGROUND_RED | FOREGROUND_INTENSITY
    // White      = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY
    // Gray       = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE
    // Dark gray  = FOREGROUND_INTENSITY (dark)

    // ---- Line 1: separator ----
    SetColor(hOut, FOREGROUND_RED);
    ConWrite(hOut, L"\r\n");
    ConWrite(hOut, L"  ================================================================"
        L"==============\r\n");

    // ---- Line 2: tool name ----
    ConWrite(hOut, L"  ");

    SetColor(hOut, FOREGROUND_RED | FOREGROUND_INTENSITY);
    ConWrite(hOut, L"Poison");

    SetColor(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    ConWrite(hOut, L"X");

    SetColor(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    ConWrite(hOut, L" - ");

    SetColor(hOut, FOREGROUND_RED | FOREGROUND_INTENSITY);
    ConWrite(hOut, L"PP/PPL");

    SetColor(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    ConWrite(hOut, L" Process Termination via ");

    SetColor(hOut, FOREGROUND_RED | FOREGROUND_INTENSITY);
    ConWrite(hOut, L"GUID Device Driver");

    ConWrite(hOut, L"\r\n");

    // ---- Line 3: separator ----
    SetColor(hOut, FOREGROUND_RED);
    ConWrite(hOut, L"  ================================================================"
        L"==============\r\n");

    // ---- Line 4: author ----
    ConWrite(hOut, L"  ");
    SetColor(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    ConWrite(hOut, L"Coded by ");
    SetColor(hOut, FOREGROUND_RED | FOREGROUND_INTENSITY);
    ConWrite(hOut, L"Eleven Red Pandas");
    ConWrite(hOut, L"\r\n");

    // ---- Line 5: github ----
    ConWrite(hOut, L"  ");
    SetColor(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    ConWrite(hOut, L"GitHub  : ");
    SetColor(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
    ConWrite(hOut, L"https://github.com/oxfemale");
    ConWrite(hOut, L"\r\n");

    // ---- Line 6: twitter ----
    ConWrite(hOut, L"  ");
    SetColor(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    ConWrite(hOut, L"X       : ");
    SetColor(hOut, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
    ConWrite(hOut, L"https://x.com/bytecodevm");
    ConWrite(hOut, L"\r\n");

    // ---- Line 7: closing separator ----
    SetColor(hOut, FOREGROUND_RED);
    ConWrite(hOut, L"  ================================================================"
        L"==============\r\n");

    ConWrite(hOut, L"\r\n");

    ResetColor(hOut);
}
