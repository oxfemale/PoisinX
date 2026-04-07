#pragma once

#include <windows.h>

// Retrieves the directory of the running .exe (with trailing '\')
BOOL GetCurrentDir(WCHAR* outDir, DWORD bufSize);

// Installs a kernel driver service and starts it
// driverName — service/file name without .sys extension
BOOL DriverInstall(const WCHAR* driverName);

// Stops the service, deletes it, and removes the .sys file
// Path to .sys is read from the service configuration
BOOL DriverUninstall(const WCHAR* driverName);