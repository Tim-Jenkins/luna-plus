// Threads, process information and errors for the Linux server build (#12).
#include <windows.h>
#include <process.h>
#include <errno.h>
#include <pthread.h>
#include <unistd.h>
#include <sys/syscall.h>

DWORD GetCurrentThreadId(void) { return DWORD(syscall(SYS_gettid)); }
DWORD GetCurrentProcessId(void) { return DWORD(getpid()); }

// Windows keeps the last error per thread; errno already is.
static thread_local DWORD lastError;
DWORD GetLastError(void) { return lastError ? lastError : DWORD(errno); }
void SetLastError(DWORD error) { lastError = error; }
int WSAGetLastError(void) { return errno; }

void OutputDebugStringA(LPCSTR text) { fputs(text, stderr); }

int MessageBoxA(HWND, LPCSTR text, LPCSTR caption, UINT)
{
	fprintf(stderr, "[%s] %s\n", caption ? caption : "", text ? text : "");
	return IDOK;
}

namespace
{
	struct ThreadStart
	{
		unsigned (*start)(void*);
		void* arg;
	};

	void* RunThread(void* p)
	{
		ThreadStart start = *static_cast<ThreadStart*>(p);
		delete static_cast<ThreadStart*>(p);
		return reinterpret_cast<void*>(uintptr_t(start.start(start.arg)));
	}
}

// Returns a pthread_t as the handle. CREATE_SUSPENDED isn't supported.
uintptr_t _beginthreadex(void*, unsigned stackSize, unsigned (*start)(void*), void* arg, unsigned, unsigned* threadId)
{
	pthread_attr_t attributes;
	pthread_attr_init(&attributes);
	if (stackSize)
		pthread_attr_setstacksize(&attributes, stackSize);
	pthread_t thread;
	const int result = pthread_create(&thread, &attributes, RunThread, new ThreadStart{ start, arg });
	pthread_attr_destroy(&attributes);
	if (result)
		return 0;
	if (threadId)
		*threadId = unsigned(uintptr_t(thread));
	return uintptr_t(thread);
}

void _endthreadex(unsigned code)
{
	pthread_exit(reinterpret_cast<void*>(uintptr_t(code)));
}
