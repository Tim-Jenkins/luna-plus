// process.h for the Linux server build (#12): _beginthreadex and _endthreadex.
#pragma once
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
uintptr_t _beginthreadex(void* security, unsigned stackSize, unsigned (*start)(void*), void* arg, unsigned flags, unsigned* threadId);
void _endthreadex(unsigned code);
uintptr_t _beginthread(void (*start)(void*), unsigned stackSize, void* arg);
void _endthread(void);
#ifdef __cplusplus
}
#endif
