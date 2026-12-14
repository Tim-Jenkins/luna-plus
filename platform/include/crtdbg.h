// crtdbg.h for the Linux server build (#12): the MSVC debug-heap checks become no-ops.
#pragma once
#include <assert.h>
#define _ASSERT(e) assert(e)
#define _ASSERTE(e) assert(e)
#define _CrtCheckMemory() 1
#define _CrtSetDbgFlag(f) 0
#define _CrtDumpMemoryLeaks() 0
#define _CRTDBG_ALLOC_MEM_DF 0x01
#define _CRTDBG_LEAK_CHECK_DF 0x20
