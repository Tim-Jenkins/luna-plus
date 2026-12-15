// Checks the Linux stand-ins for Win32 calls behave as the servers expect (#12).
// Prints each check and exits non-zero if any fails.
#include <windows.h>
#include <process.h>
#include <mmsystem.h>
#include <tchar.h>
#include <objbase.h>
#include <io.h>
#include <hash_map>
#include <hash_set>
#include <unistd.h>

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

	// A closed handle fails, as on Windows, instead of reaching a deleted object
	CHECK(!SetEvent(autoEvent) && GetLastError() == ERROR_INVALID_HANDLE);
	CHECK(!ResetEvent(manualEvent) && !CloseHandle(manualEvent));
	CHECK(WaitForSingleObject(autoEvent, 0) == WAIT_FAILED);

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

	// A thread ending itself with _endthreadex, as 4DyuchiNET's accept thread does
	struct Ender { static unsigned Run(void*) { _endthreadex(9); return 1; } };
	HANDLE ender = HANDLE(_beginthreadex(NULL, 0, Ender::Run, NULL, 0, NULL));
	CHECK(WaitForSingleObject(ender, 5000) == WAIT_OBJECT_0);
	CHECK(GetExitCodeThread(ender, &exitCode) && exitCode == 9);
	CHECK(CloseHandle(ender));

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

	// Window messages: one queue, read in order; WM_QUIT ends GetMessage
	HWND window = GetActiveWindow();
	CHECK(window != NULL);
	CHECK(PostMessage(window, WM_USER + 1, 7, 8));
	SendMessage(window, WM_CLOSE, 0, 0);
	PostQuitMessage(3);
	MSG message;
	CHECK(GetMessage(&message, NULL, 0, 0) && message.message == WM_USER + 1 && message.wParam == 7 && message.lParam == 8);
	CHECK(GetMessage(&message, NULL, 0, 0) && message.message == WM_CLOSE);
	CHECK(!GetMessage(&message, NULL, 0, 0) && message.message == WM_QUIT && message.wParam == 3);
	SetWindowText(window, "Distribute Server_1");
	char title[8];
	CHECK(GetWindowText(window, title, sizeof(title)) == 7 && strcmp(title, "Distrib") == 0);

	// A named file mapping keeps a second copy of a server out until the first closes it
	char mappingName[64];
	sprintf(mappingName, "platform_test_%u", unsigned(GetCurrentProcessId()));
	HANDLE first = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 1024, mappingName);
	CHECK(first != NULL && GetLastError() != ERROR_ALREADY_EXISTS);
	HANDLE second = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 1024, mappingName);
	CHECK(second != NULL && GetLastError() == ERROR_ALREADY_EXISTS);
	CloseHandle(second);
	CloseHandle(first);
	HANDLE third = CreateFileMapping(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, 1024, mappingName);
	CHECK(third != NULL && GetLastError() != ERROR_ALREADY_EXISTS);
	CloseHandle(third);
	char lockFile[96];
	sprintf(lockFile, "/tmp/luna-%s.lock", mappingName);
	unlink(lockFile);

	// Files and paths
	char directory[64];
	sprintf(directory, "/tmp/platform_test_%u", unsigned(GetCurrentProcessId()));
	CHECK(CreateDirectory(directory, NULL) && _access(directory, 0) == 0);
	CHECK(!CreateDirectory(directory, NULL) && GetLastError() == ERROR_ALREADY_EXISTS);

	// Windows paths: backslashes, and names in any case, as the servers write them
	char windowsPath[128], file[128];
	sprintf(file, "%s/System", directory);
	CHECK(CreateDirectory(file, NULL));
	sprintf(windowsPath, "%s\\system\\RESOURCE", directory);
	CHECK(CreateDirectory(windowsPath, NULL));	// System/RESOURCE
	sprintf(file, "%s/System/RESOURCE/Item.bin", directory);
	FILE* written = fopen(file, "w");
	CHECK(written && fputs("item", written) >= 0 && fclose(written) == 0);
	sprintf(windowsPath, "%s\\system\\resource\\item.BIN", directory);
	FILE* read = fopen(windowsPath, "r");
	char text[8] = {0};
	CHECK(read && fgets(text, sizeof(text), read) && strcmp(text, "item") == 0);
	if (read)
		fclose(read);
	CHECK(_access(windowsPath, 0) == 0);
	sprintf(windowsPath, "%s/SYSTEM/resource/New.txt", directory);	// a new file keeps its name
	written = fopen(windowsPath, "w");
	CHECK(written != NULL);
	if (written)
		fclose(written);
	sprintf(file, "%s/System/RESOURCE/New.txt", directory);
	CHECK(access(file, 0) == 0);
	sprintf(windowsPath, "%s/system/missing/x.txt", directory);
	CHECK(fopen(windowsPath, "r") == NULL && _access(windowsPath, 0) == -1);
	unlink(file);
	sprintf(file, "%s/System/RESOURCE/Item.bin", directory);
	unlink(file);
	sprintf(file, "%s/System/RESOURCE", directory);
	rmdir(file);
	sprintf(file, "%s/System", directory);
	rmdir(file);
	rmdir(directory);
	char path[_MAX_PATH];
	CHECK(_fullpath(path, "/a/./b/../c//serverset/1/serverlist.txt", sizeof(path)) && strcmp(path, "/a/c/serverset/1/serverlist.txt") == 0);
	char drive[_MAX_DRIVE], folder[_MAX_DIR], name[_MAX_FNAME], extension[_MAX_EXT];
	_splitpath(path, drive, folder, name, extension);
	CHECK(drive[0] == 0 && strcmp(folder, "/a/c/serverset/1/") == 0 && strcmp(name, "serverlist") == 0 && strcmp(extension, ".txt") == 0);
	char cwd[_MAX_PATH], expected[_MAX_PATH + 16];
	CHECK(getcwd(cwd, sizeof(cwd)) && _fullpath(path, "x.txt", sizeof(path)));
	sprintf(expected, "%s/x.txt", strcmp(cwd, "/") ? cwd : "");
	CHECK(strcmp(path, expected) == 0);

	// Virtual memory: reserve, commit a part, use it, decommit, release
	const SIZE_T reserved = 1 << 20;
	char* memory = (char*)VirtualAlloc(NULL, reserved, MEM_RESERVE, PAGE_READWRITE);
	CHECK(memory != NULL);
	CHECK(VirtualAlloc(memory + 65536, 4096, MEM_COMMIT, PAGE_READWRITE) == memory + 65536);
	memory[65536] = 1;
	memory[65536 + 4095] = 2;
	CHECK(memory[65536] == 1 && memory[65536 + 4095] == 2);
	CHECK(VirtualFree(memory + 65536, 4096, MEM_DECOMMIT));
	CHECK(VirtualFree(memory, 0, MEM_RELEASE));
	CHECK(!VirtualFree(memory, 0, MEM_RELEASE));
	char* committed = (char*)VirtualAlloc(NULL, 8192, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	CHECK(committed != NULL);
	committed[8191] = 3;
	CHECK(VirtualFree(committed, 0, MEM_RELEASE));

	// GUIDs are random, version 4
	GUID a, b;
	CHECK(CoCreateGuid(&a) == S_OK && CoCreateGuid(&b) == S_OK && a != b);
	CHECK((a.Data3 >> 12) == 4 && (a.Data4[0] & 0xC0) == 0x80);

	// stdext hash containers
	stdext::hash_map<DWORD, int> map;
	map[5] = 50;
	stdext::hash_set<LONGLONG> set;
	set.insert(9);
	CHECK(map.find(5)->second == 50 && set.count(9) == 1 && set.count(8) == 0);

	CHECK(_atoi64("-9000000000") == -9000000000LL && !IsDBCSLeadByte(0xB0));

	// Message boxes don't block
	CHECK(MessageBox(NULL, "platform_test: this message is expected", "test", MB_OK) == IDOK);

	printf("%s\n", failures ? "FAILED" : "all passed");
	return failures ? 1 : 0;
}
