// mmsystem.h for the Linux server build (#12): everything it needs is in windows.h.
#pragma once
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
DWORD timeGetTime(void);
#ifdef __cplusplus
}
#endif
