#pragma once

#include <windows.h>

// Returns TRUE if the current process token has the Administrators group enabled
BOOL IsRunningAsAdmin(void);

// Attempts to enable SeDebugPrivilege on the current process token
// Returns TRUE if the privilege was successfully enabled
BOOL EnableDebugPrivilege(void);