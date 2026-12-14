// Threads, process information and errors for the Linux server build (#12).
#include <windows.h>
#include <process.h>
#include <errno.h>
#include <unistd.h>
#include <sys/syscall.h>

DWORD GetCurrentThreadId(void) { return DWORD(syscall(SYS_gettid)); }
DWORD GetCurrentProcessId(void) { return DWORD(getpid()); }

// Windows keeps the last error per thread; errno already is.
static thread_local DWORD lastError;
DWORD GetLastError(void) { return lastError ? lastError : DWORD(errno); }
void SetLastError(DWORD error)
{
	lastError = error;
	if (error == 0)
		errno = 0;	// or GetLastError would report a stale errno
}
int WSAGetLastError(void) { return errno; }

void OutputDebugStringA(LPCSTR text) { fputs(text, stderr); }

int MessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT)
{
	fprintf(stderr, "[%s] %s\n", caption ? caption : "", text ? text : "");
	return IDOK;
}
