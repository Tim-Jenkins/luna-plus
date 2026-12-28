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
#include <type_traits>
#include <sys/stat.h>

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
	__time64_t seconds = 0;
	CHECK(_time64(&seconds) == seconds && seconds > 1700000000);
	struct tm* local = _localtime64(&seconds);
	CHECK(local && _mktime64(local) == seconds);

	// Macros and CRT names
	CHECK(MAKELONG(0x1234, 0x5678) == 0x56781234);
	CHECK(LOWORD(0x56781234) == 0x1234 && HIWORD(0x56781234) == 0x5678);
	CHECK(MAKEWORD(0x12, 0x34) == 0x3412 && LOBYTE(0x3412) == 0x12 && HIBYTE(0x3412) == 0x34);
	CHECK(max(3, 7.5) == 7.5 && min(3, 7.5) == 3);
	// a value, as the macros give, never a reference to a parameter that is gone on return
	static_assert(std::is_same<decltype(max(1, 2)), int>::value, "max returns a value");
	static_assert(std::is_same<decltype(min(1u, 2)), unsigned>::value, "min converts as ?: does");
	int big = 9, small = 1;
	CHECK(max(big, small) == 9 && min(big, small) == 1);
	CHECK(RGB(1, 2, 3) == 0x030201 && MAKELPARAM(0x1234, 0x5678) == 0x56781234);
	const char letters[] = "ab";
	CHECK(CharNext(letters) == letters + 1 && CharPrev(letters, letters + 1) == letters && CharPrev(letters, letters) == letters);
	CHECK(sizeof(BITMAPFILEHEADER) == 14 && sizeof(BITMAPINFOHEADER) == 40);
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
	struct stat status;
	struct _tstat tstatus;
	CHECK(stat(windowsPath, &status) == 0 && status.st_size == 4);
	CHECK(_tstat(windowsPath, &tstatus) == 0 && tstatus.st_size == 4);

	// Win32 file handles, as the Map server reads its tile maps
	HANDLE handle = CreateFile(windowsPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	DWORD got = 0, high = 1;
	char bytes[16] = {0};
	CHECK(handle != INVALID_HANDLE_VALUE && GetFileSize(handle, &high) == 4 && high == 0);
	CHECK(ReadFile(handle, bytes, sizeof(bytes), &got, NULL) && got == 4 && memcmp(bytes, "item", 4) == 0);
	CHECK(ReadFile(handle, bytes, sizeof(bytes), &got, NULL) && got == 0);	// the end is no error
	CHECK(CloseHandle(handle) && !ReadFile(handle, bytes, 1, &got, NULL));
	sprintf(windowsPath, "%s\\system\\resource\\Out.bin", directory);
	handle = CreateFile(windowsPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	CHECK(handle != INVALID_HANDLE_VALUE && WriteFile(handle, "abc", 3, &got, NULL) && got == 3);
	CloseHandle(handle);
	CHECK(CreateFile(windowsPath, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL) == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_EXISTS);
	sprintf(file, "%s/System/RESOURCE/Out.bin", directory);
	CHECK(stat(file, &status) == 0 && status.st_size == 3);
	CHECK(DeleteFile(windowsPath) && access(file, 0) != 0);
	CHECK(!DeleteFile(windowsPath) && GetLastError() == ERROR_FILE_NOT_FOUND);
	// Seeking, moving and removing, as 4DyuchiFileStorage writes and reads its pack files
	handle = CreateFile(windowsPath, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
	CHECK(handle != INVALID_HANDLE_VALUE && WriteFile(handle, "abcdef", 6, &got, NULL));
	CHECK(SetFilePointer(handle, 1, NULL, FILE_BEGIN) == 1 && ReadFile(handle, bytes, 2, &got, NULL) && got == 2 && memcmp(bytes, "bc", 2) == 0);
	CHECK(SetFilePointer(handle, 1, NULL, FILE_CURRENT) == 4 && SetFilePointer(handle, -1, NULL, FILE_END) == 5);
	CHECK(SetFilePointer(handle, -10, NULL, FILE_BEGIN) == INVALID_SET_FILE_POINTER && GetLastError() == ERROR_NEGATIVE_SEEK);
	CHECK(CloseHandle(handle));
	char moved[128];
	sprintf(moved, "%s\\SYSTEM\\resource\\Moved.bin", directory);
	CHECK(MoveFile(windowsPath, moved) && _access(windowsPath, 0) != 0 && _access(moved, 0) == 0);
	handle = CreateFile(windowsPath, GENERIC_WRITE, 0, NULL, CREATE_NEW, 0, NULL);
	CHECK(handle != INVALID_HANDLE_VALUE && CloseHandle(handle));
	CHECK(!MoveFile(moved, windowsPath) && GetLastError() == ERROR_ALREADY_EXISTS);	// no replacing
	CHECK(DeleteFile(moved) && DeleteFile(windowsPath));
	sprintf(moved, "%s\\SYSTEM", directory);
	CHECK(!RemoveDirectory(moved) && GetLastError() == ERROR_DIR_NOT_EMPTY);
	char temp[MAX_PATH];
	const DWORD tempLength = GetTempPath(sizeof(temp), temp);
	CHECK(tempLength > 0 && tempLength == strlen(temp) && temp[tempLength - 1] == '/' && _access(temp, 0) == 0);
	CHECK(GetTempPath(1, temp) == tempLength + 1);
	char before[MAX_PATH], current[MAX_PATH];
	CHECK(GetCurrentDirectory(sizeof(before), before) == strlen(before) && GetCurrentDirectory(1, current) == strlen(before) + 1);
	sprintf(moved, "%s\\SYSTEM", directory);
	CHECK(SetCurrentDirectory(moved) && GetCurrentDirectory(sizeof(current), current) && strstr(current, "/System") != NULL);
	CHECK(SetCurrentDirectory(before) && !SetCurrentDirectory("/no/such/folder"));
	CHECK(CreateFile("/no/such/file", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_NOT_FOUND);
	CHECK(CreateFile(directory, GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL) == INVALID_HANDLE_VALUE);	// not a folder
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
	CHECK(RemoveDirectory(directory) && _access(directory, 0) != 0);
	char path[_MAX_PATH];
	CHECK(_fullpath(path, "/a/./b/../c//serverset/1/serverlist.txt", sizeof(path)) && strcmp(path, "/a/c/serverset/1/serverlist.txt") == 0);
	char drive[_MAX_DRIVE], folder[_MAX_DIR], name[_MAX_FNAME], extension[_MAX_EXT];
	_splitpath(path, drive, folder, name, extension);
	CHECK(drive[0] == 0 && strcmp(folder, "/a/c/serverset/1/") == 0 && strcmp(name, "serverlist") == 0 && strcmp(extension, ".txt") == 0);
	char cwd[_MAX_PATH], expected[_MAX_PATH + 16];
	CHECK(getcwd(cwd, sizeof(cwd)) && _fullpath(path, "x.txt", sizeof(path)));
	sprintf(expected, "%s/x.txt", strcmp(cwd, "/") ? cwd : "");
	CHECK(strcmp(path, expected) == 0);
	CHECK(GetFileAttributes("/no/such/file") == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND);
	CHECK(GetFileAttributes(cwd) != INVALID_FILE_ATTRIBUTES && (GetFileAttributes(cwd) & FILE_ATTRIBUTE_DIRECTORY));

	// Code pages: CP_ACP is single-byte (Latin-1), as on an English Windows; CP_UTF8 is UTF-8
	WCHAR wide[8];
	char narrow[8];
	CHECK(MultiByteToWideChar(CP_ACP, 0, "A\xE9", -1, NULL, 0) == 3);
	CHECK(MultiByteToWideChar(CP_ACP, 0, "A\xE9", -1, wide, 8) == 3 && wide[0] == 'A' && wide[1] == 0xE9 && wide[2] == 0);
	CHECK(WideCharToMultiByte(CP_ACP, 0, wide, -1, narrow, 8, NULL, NULL) == 3 && strcmp(narrow, "A\xE9") == 0);
	CHECK(MultiByteToWideChar(CP_UTF8, 0, "\xC3\xA9\xE4\xB8\xAD", 5, wide, 8) == 2 && wide[0] == 0xE9 && wide[1] == 0x4E2D);
	CHECK(WideCharToMultiByte(CP_UTF8, 0, wide, 2, narrow, 8, NULL, NULL) == 5 && memcmp(narrow, "\xC3\xA9\xE4\xB8\xAD", 5) == 0);
	BOOL usedDefault = FALSE;
	CHECK(WideCharToMultiByte(CP_ACP, 0, wide, 2, narrow, 8, NULL, &usedDefault) == 2 && narrow[1] == '?' && usedDefault);
	CHECK(MultiByteToWideChar(CP_ACP, 0, "abc", 3, wide, 2) == 0 && GetLastError() == ERROR_INSUFFICIENT_BUFFER);

	// Libraries: "X.dll" is libX.dylib (libX.so on Linux) in the program's folder
	CHECK(LoadLibrary("NoSuchLibrary.dll") == NULL && GetLastError() == ERROR_MOD_NOT_FOUND);
	HMODULE platform = LoadLibrary("luna_platform.dll");
	CHECK(platform != NULL && GetProcAddress(platform, "GetFileAttributesA") == (FARPROC)&GetFileAttributesA);
	CHECK(GetProcAddress(platform, "NoSuchFunction") == NULL && GetLastError() == ERROR_PROC_NOT_FOUND);
	CHECK(FreeLibrary(platform));
	char program[MAX_PATH];
	CHECK(GetModuleFileName(NULL, program, sizeof(program)) > 0 && program[0] == '/' && strstr(program, "platform_test") != NULL);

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

	CHECK(atoi("-42") == -42 && atoi(" 17x") == 17 && atoi("99999999999") == INT_MAX && atoi("-99999999999") == INT_MIN);	// as MSVC's
	CHECK(_atoi64("-9000000000") == -9000000000LL && !IsDBCSLeadByte(0xB0));

	// Message boxes don't block
	CHECK(MessageBox(NULL, "platform_test: this message is expected", "test", MB_OK) == IDOK);

	printf("%s\n", failures ? "FAILED" : "all passed");
	return failures ? 1 : 0;
}
