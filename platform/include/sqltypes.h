// sqltypes.h for the Linux server build (#12): unixODBC's, using windows.h's types rather than its own.
// Left alone, unixODBC defines DWORD as unsigned long (64-bit) and TCHAR as short.
#pragma once
#include "luna_odbc_types.h"
#include_next <sqltypes.h>
