#pragma once
#include <windows.h>

#define DEVICE_PATH L"\\\\.\\{F8284233-48F4-4680-ADDD-F8284233}"
#define IOCTL_KILL  0x22E010

// Sends IOCTL_KILL to the driver for the given PID
// Returns 0 on success, 1 on failure
DWORD poison(DWORD pid);

// Calls poison(pid) and logs the result
BOOL PoisonPid(int pid);

DWORD TryOpenDriver();
