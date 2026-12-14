// Checks the Linux stand-ins for Win32 calls behave as the servers expect (#12).
// Prints each check and exits non-zero if any fails.
#include <windows.h>
#include <process.h>
#include <mmsystem.h>
#include <tchar.h>
#include <pthread.h>

static int failures;

#define CHECK(expression) \
	do { \
		const bool ok = (expression); \
		printf("%s %s\n", ok ? "ok  " : "FAIL", #expression); \
		if (!ok) ++failures; \
	} while (0)

static CRITICAL_SECTION section;
static LONG counter;

static unsigned Worker(void*)
{
	for (int i = 0; i < 100000; ++i)
	{
		EnterCriticalSection(&section);
		EnterCriticalSection(&section);	// recursive, as on Windows
		++counter;
		LeaveCriticalSection(&section);
		LeaveCriticalSection(&section);
	}
	return 0;
}

int main()
{
	// Critical sections and threads
	InitializeCriticalSection(&section);
	uintptr_t threads[4];
	for (int i = 0; i < 4; ++i)
		threads[i] = _beginthreadex(NULL, 0, Worker, NULL, 0, NULL);
	for (int i = 0; i < 4; ++i)
		CHECK(threads[i] != 0);
	Sleep(10);
	for (int i = 0; i < 4; ++i)
		pthread_join(pthread_t(threads[i]), NULL);
	CHECK(counter == 400000);
	DeleteCriticalSection(&section);

	// Interlocked: Increment and Decrement return the new value, the others the old one
	LONG value = 5;
	CHECK(InterlockedIncrement(&value) == 6);
	CHECK(InterlockedDecrement(&value) == 5);
	CHECK(InterlockedExchange(&value, 9) == 5 && value == 9);
	CHECK(InterlockedExchangeAdd(&value, 3) == 9 && value == 12);
	CHECK(InterlockedCompareExchange(&value, 1, 12) == 12 && value == 1);
	CHECK(InterlockedCompareExchange(&value, 7, 12) == 1 && value == 1);

	// Time
	const DWORD start = GetTickCount();
	Sleep(50);
	const DWORD elapsed = GetTickCount() - start;
	CHECK(elapsed >= 50 && elapsed < 1000);
	CHECK(timeGetTime() - start >= 50);
	SYSTEMTIME now;
	GetLocalTime(&now);
	CHECK(now.wYear >= 2024 && now.wMonth >= 1 && now.wMonth <= 12 && now.wDay >= 1 && now.wDay <= 31);
	CHECK(now.wDayOfWeek <= 6 && now.wHour <= 23 && now.wMilliseconds <= 999);

	// Macros and CRT names
	CHECK(MAKELONG(0x1234, 0x5678) == 0x56781234);
	CHECK(LOWORD(0x56781234) == 0x1234 && HIWORD(0x56781234) == 0x5678);
	CHECK(MAKEWORD(0x12, 0x34) == 0x3412 && LOBYTE(0x3412) == 0x12 && HIBYTE(0x3412) == 0x34);
	CHECK(max(3, 7.5) == 7.5 && min(3, 7.5) == 3);
	CHECK(stricmp("Hello", "hELLO") == 0 && strnicmp("abcX", "ABCy", 3) == 0);
	char buffer[40];
	CHECK(strcmp(_itoa(-42, buffer, 10), "-42") == 0);
	CHECK(strcmp(_itoa(255, buffer, 16), "ff") == 0);
	strcpy(buffer, "MiXed");
	CHECK(strcmp(_strupr(buffer), "MIXED") == 0 && strcmp(_strlwr(buffer), "mixed") == 0);
	CHECK(_tcslen(_T("abc")) == 3 && _countof(buffer) == 40);

	// Message boxes don't block
	CHECK(MessageBox(NULL, "platform_test: this message is expected", "test", MB_OK) == IDOK);

	printf("%s\n", failures ? "FAILED" : "all passed");
	return failures ? 1 : 0;
}
