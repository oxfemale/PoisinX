#pragma once

#include <windows.h>

// Returns TRUE if a process with the given PID is currently running
BOOL ProcessExists(DWORD pid);

// Prints all running processes as:
// <ProcessName> : <PID> [ PP/PPL <type> <signer> | unprotected ]
void PrintProcessList(void);

