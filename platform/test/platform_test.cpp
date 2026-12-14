// Checks the Linux stand-ins for Win32 calls behave as the servers expect (#12).
// Prints each check and exits non-zero if any fails.
#include <windows.h>
#include <process.h>
#include <mmsystem.h>
#include <tchar.h>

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
	CHECK(WaitForMultipleObjects(4, (HANDLE*)threads, TRUE, 10000) == WAIT_OBJECT_0);
	CHECK(counter == 400000);
	for (int i = 0; i < 4; ++i)
		CHECK(CloseHandle(HANDLE(threads[i])));

	// Events: auto-reset ones are consumed by a wait; manual-reset ones stay set
	HANDLE autoEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
	HANDLE manualEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
	CHECK(WaitForSingleObject(autoEvent, 20) == WAIT_TIMEOUT);
	CHECK(SetEvent(autoEvent) && WaitForSingleObject(autoEvent, 0) == WAIT_OBJECT_0);
	CHECK(WaitForSingleObject(autoEvent, 0) == WAIT_TIMEOUT);
	CHECK(SetEvent(manualEvent) && WaitForSingleObject(manualEvent, 0) == WAIT_OBJECT_0);
	CHECK(WaitForSingleObject(manualEvent, 0) == WAIT_OBJECT_0);
	CHECK(ResetEvent(manualEvent) && WaitForSingleObject(manualEvent, 0) == WAIT_TIMEOUT);
	HANDLE both[2] = { autoEvent, manualEvent };
	SetEvent(manualEvent);
	CHECK(WaitForMultipleObjects(2, both, FALSE, 0) == WAIT_OBJECT_0 + 1);
	SetEvent(autoEvent);
	CHECK(WaitForMultipleObjects(2, both, FALSE, 0) == WAIT_OBJECT_0);
	CHECK(CloseHandle(autoEvent) && CloseHandle(manualEvent));

	// A thread waiting on an event set by another
	static HANDLE ping;
	ping = CreateEvent(NULL, FALSE, FALSE, NULL);
	struct Setter { static unsigned Run(void*) { Sleep(30); SetEvent(ping); return 7; } };
	HANDLE setter = HANDLE(_beginthreadex(NULL, 0, Setter::Run, NULL, 0, NULL));
	CHECK(WaitForSingleObject(ping, 5000) == WAIT_OBJECT_0);
	CHECK(WaitForSingleObject(setter, 5000) == WAIT_OBJECT_0);
	DWORD exitCode = 0;
	CHECK(GetExitCodeThread(setter, &exitCode) && exitCode == 7);
	CHECK(CloseHandle(setter) && CloseHandle(ping));

	// Semaphores
	HANDLE semaphore = CreateSemaphore(NULL, 1, 2, NULL);
	CHECK(WaitForSingleObject(semaphore, 0) == WAIT_OBJECT_0 && WaitForSingleObject(semaphore, 0) == WAIT_TIMEOUT);
	LONG previous = -1;
	CHECK(ReleaseSemaphore(semaphore, 2, &previous) && previous == 0);
	CHECK(!ReleaseSemaphore(semaphore, 1, NULL));
	CHECK(CloseHandle(semaphore));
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
