// windows.h for the Linux server build (#12): the Win32 types and calls the servers use, no more.
//
// Sizes follow Windows, not Linux: DWORD and LONG are 32-bit even though long is 64-bit here,
// so structures sent over the network or saved to disk keep their layout. Each call is declared
// here and implemented in platform/src. Add to it as the servers need more.
#pragma once

#ifndef _WIN32

#include "luna_compat.h"

#include <stdint.h>
#include <stddef.h>

// Calling conventions and annotations: meaningless on x86-64 Linux
#define WINAPI
#define APIENTRY
#define CALLBACK
#define WINAPIV
#define __stdcall
#define __cdecl
#define _cdecl
#define __fastcall
#define PASCAL
#define FAR
#define NEAR
#define far
#define near
#define IN
#define OUT
#define OPTIONAL
#define CONST const
#define VOID void

typedef int BOOL;
typedef unsigned char BYTE;
typedef unsigned char BOOLEAN;
typedef unsigned short WORD;
typedef uint32_t DWORD;
typedef uint32_t UINT;
typedef int32_t INT;
typedef int32_t LONG;
typedef uint32_t ULONG;
typedef short SHORT;
typedef unsigned short USHORT;
typedef char CHAR;
typedef char* PCHAR;
typedef unsigned char UCHAR;
typedef UCHAR* PUCHAR;
typedef wchar_t WCHAR;
typedef float FLOAT;
typedef double DOUBLE;
typedef int64_t LONGLONG;
typedef uint64_t ULONGLONG;
typedef uint64_t DWORDLONG;
typedef int64_t INT64;
typedef uint64_t UINT64;
typedef uint64_t DWORD64;
typedef int32_t INT32;
typedef uint32_t UINT32;
typedef int16_t INT16;
typedef uint16_t UINT16;
typedef int8_t INT8;
typedef uint8_t UINT8;

typedef intptr_t INT_PTR;
typedef uintptr_t UINT_PTR;
typedef intptr_t LONG_PTR;
typedef uintptr_t ULONG_PTR;
typedef ULONG_PTR* PULONG_PTR;
typedef uintptr_t DWORD_PTR;
typedef size_t SIZE_T;
typedef intptr_t SSIZE_T;

typedef void* PVOID;
typedef void* LPVOID;
typedef const void* LPCVOID;
typedef BOOL* PBOOL;
typedef BOOL* LPBOOL;
typedef BYTE* PBYTE;
typedef BYTE* LPBYTE;
typedef WORD* PWORD;
typedef WORD* LPWORD;
typedef DWORD* PDWORD;
typedef DWORD* LPDWORD;
typedef LONG* PLONG;
typedef LONG* LPLONG;
typedef INT* PINT;
typedef INT* LPINT;
typedef UINT* PUINT;
typedef ULONG* PULONG;
typedef char* PSTR;
typedef char* LPSTR;
typedef const char* PCSTR;
typedef const char* LPCSTR;
typedef WCHAR* LPWSTR;
typedef const WCHAR* LPCWSTR;
typedef char TCHAR;
typedef char _TCHAR;
typedef char* LPTSTR;
typedef const char* LPCTSTR;
typedef char* PTSTR;
typedef const char* PCTSTR;

typedef LONG HRESULT;
typedef void* HANDLE;
typedef HANDLE* PHANDLE;
typedef HANDLE* LPHANDLE;
typedef struct HWND__* HWND;
typedef struct HINSTANCE__* HINSTANCE;
typedef HINSTANCE HMODULE;
typedef struct HKEY__* HKEY;
typedef struct HDC__* HDC;
typedef UINT_PTR WPARAM;
typedef LONG_PTR LPARAM;
typedef LONG_PTR LRESULT;
typedef WORD ATOM;
typedef DWORD COLORREF;
typedef unsigned char byte;
typedef struct HFONT__* HFONT;
typedef struct HMENU__* HMENU;
typedef struct HBRUSH__* HBRUSH;
typedef struct tagLOGFONTA LOGFONTA, LOGFONT, *LPLOGFONTA, *LPLOGFONT;	// only pointed to

typedef union _LARGE_INTEGER {
	struct { DWORD LowPart; LONG HighPart; };
	struct { DWORD LowPart; LONG HighPart; } u;
	LONGLONG QuadPart;
} LARGE_INTEGER, *PLARGE_INTEGER;

typedef union _ULARGE_INTEGER {
	struct { DWORD LowPart; DWORD HighPart; };
	struct { DWORD LowPart; DWORD HighPart; } u;
	ULONGLONG QuadPart;
} ULARGE_INTEGER, *PULARGE_INTEGER;

typedef struct _FILETIME {
	DWORD dwLowDateTime;
	DWORD dwHighDateTime;
} FILETIME, *PFILETIME, *LPFILETIME;

typedef struct _SYSTEMTIME {
	WORD wYear;
	WORD wMonth;
	WORD wDayOfWeek;
	WORD wDay;
	WORD wHour;
	WORD wMinute;
	WORD wSecond;
	WORD wMilliseconds;
} SYSTEMTIME, *PSYSTEMTIME, *LPSYSTEMTIME;

typedef struct tagPOINT { LONG x; LONG y; } POINT, *PPOINT, *LPPOINT;
typedef struct tagRECT { LONG left; LONG top; LONG right; LONG bottom; } RECT, *PRECT, *LPRECT;

#ifdef __cplusplus
// Structures the servers send or save use these; they must keep Windows' sizes.
static_assert(sizeof(BOOL) == 4 && sizeof(WORD) == 2 && sizeof(DWORD) == 4 && sizeof(LONG) == 4, "Win32 sizes");
static_assert(sizeof(LONGLONG) == 8 && sizeof(SYSTEMTIME) == 16 && sizeof(LARGE_INTEGER) == 8, "Win32 sizes");
#endif

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#define MAX_PATH 260
#define INFINITE 0xFFFFFFFF
#define INVALID_HANDLE_VALUE ((HANDLE)(LONG_PTR)-1)
#define WAIT_OBJECT_0 0x00000000L
#define WAIT_ABANDONED 0x00000080L
#define WAIT_TIMEOUT 258L
#define WAIT_FAILED ((DWORD)0xFFFFFFFF)

#define S_OK ((HRESULT)0L)
#define S_FALSE ((HRESULT)1L)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define E_INVALIDARG ((HRESULT)0x80070057L)
#define NOERROR 0
#define MAKE_HRESULT(severity, facility, code) ((HRESULT)(((unsigned long)(severity) << 31) | ((unsigned long)(facility) << 16) | ((unsigned long)(code))))
#define SEVERITY_SUCCESS 0
#define SEVERITY_ERROR 1
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#define FAILED(hr) (((HRESULT)(hr)) < 0)

#define MAKEWORD(a, b) ((WORD)(((BYTE)(((DWORD_PTR)(a)) & 0xff)) | ((WORD)((BYTE)(((DWORD_PTR)(b)) & 0xff))) << 8))
#define RGB(r, g, b) ((COLORREF)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
#define MAKELPARAM(l, h) ((LPARAM)(DWORD)MAKELONG(l, h))
#define MAKELONG(a, b) ((LONG)(((WORD)(((DWORD_PTR)(a)) & 0xffff)) | ((DWORD)((WORD)(((DWORD_PTR)(b)) & 0xffff))) << 16))
#define LOWORD(l) ((WORD)(((DWORD_PTR)(l)) & 0xffff))
#define HIWORD(l) ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#define LOBYTE(w) ((BYTE)(((DWORD_PTR)(w)) & 0xff))
#define HIBYTE(w) ((BYTE)((((DWORD_PTR)(w)) >> 8) & 0xff))

// windows.h defines min and max as macros, which would break the C++ library's std::min and
// std::max here. Functions in the global namespace do the same job, with mixed argument types
// as the macros allowed. They return a value of the type the macro's ?: has: decltype of the
// ?: itself would be a reference to a parameter, gone on return, and the compiler may drop
// whatever uses it (a loop in the Map server's CollisionLine never ended).
#ifdef __cplusplus
#include <type_traits>
template<class A, class B> inline typename std::common_type<A, B>::type max(A a, B b) { return a > b ? a : b; }
template<class A, class B> inline typename std::common_type<A, B>::type min(A a, B b) { return a < b ? a : b; }
#endif

// Rectangles and integer arithmetic (user32's and kernel32's, but pure computation)
#ifdef __cplusplus
static inline BOOL SetRect(LPRECT r, int left, int top, int right, int bottom)
{
	if (!r) return FALSE;
	r->left = left; r->top = top; r->right = right; r->bottom = bottom;
	return TRUE;
}
static inline BOOL SetRectEmpty(LPRECT r) { return SetRect(r, 0, 0, 0, 0); }
static inline BOOL CopyRect(LPRECT d, const RECT* s) { if (!d || !s) return FALSE; *d = *s; return TRUE; }
static inline BOOL OffsetRect(LPRECT r, int dx, int dy)
{
	if (!r) return FALSE;
	r->left += dx; r->right += dx; r->top += dy; r->bottom += dy;
	return TRUE;
}
static inline BOOL InflateRect(LPRECT r, int dx, int dy)
{
	if (!r) return FALSE;
	r->left -= dx; r->right += dx; r->top -= dy; r->bottom += dy;
	return TRUE;
}
static inline BOOL IsRectEmpty(const RECT* r) { return !r || r->right <= r->left || r->bottom <= r->top; }
static inline BOOL PtInRect(const RECT* r, POINT p) { return r && p.x >= r->left && p.x < r->right && p.y >= r->top && p.y < r->bottom; }
static inline BOOL IntersectRect(LPRECT d, const RECT* a, const RECT* b)
{
	if (!d || !a || !b) return FALSE;
	RECT r;
	r.left = a->left > b->left ? a->left : b->left;
	r.top = a->top > b->top ? a->top : b->top;
	r.right = a->right < b->right ? a->right : b->right;
	r.bottom = a->bottom < b->bottom ? a->bottom : b->bottom;
	if (IsRectEmpty(&r)) { SetRectEmpty(d); return FALSE; }
	*d = r;
	return TRUE;
}
static inline BOOL UnionRect(LPRECT d, const RECT* a, const RECT* b)
{
	if (!d || !a || !b) return FALSE;
	if (IsRectEmpty(a)) { if (IsRectEmpty(b)) { SetRectEmpty(d); return FALSE; } *d = *b; return TRUE; }
	if (IsRectEmpty(b)) { *d = *a; return TRUE; }
	d->left = a->left < b->left ? a->left : b->left;
	d->top = a->top < b->top ? a->top : b->top;
	d->right = a->right > b->right ? a->right : b->right;
	d->bottom = a->bottom > b->bottom ? a->bottom : b->bottom;
	return TRUE;
}
// a * b / c, rounded to the nearest, with a 64-bit product; -1 if c is 0.
static inline int MulDiv(int a, int b, int c)
{
	if (c == 0) return -1;
	const long long product = (long long)a * b;
	const long long half = (c > 0) == (product >= 0) ? c / 2 : -c / 2;
	return (int)((product + half) / c);
}
#endif

#define ZeroMemory(p, n) ((void)memset((p), 0, (n)))	// void, as MSVC lets it mix with void in ?:
#define FillMemory(p, n, v) memset((p), (v), (n))
#define CopyMemory(d, s, n) memcpy((d), (s), (n))
#define MoveMemory(d, s, n) memmove((d), (s), (n))
#define UNREFERENCED_PARAMETER(p) (void)(p)

#ifdef __cplusplus
extern "C" {
#endif

// Critical sections: a recursive mutex, as Windows' are
typedef struct _CRITICAL_SECTION {
	void* mutex;
} CRITICAL_SECTION, *LPCRITICAL_SECTION, *PCRITICAL_SECTION;

void InitializeCriticalSection(LPCRITICAL_SECTION section);
BOOL InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION section, DWORD spinCount);
void DeleteCriticalSection(LPCRITICAL_SECTION section);
void EnterCriticalSection(LPCRITICAL_SECTION section);
BOOL TryEnterCriticalSection(LPCRITICAL_SECTION section);
void LeaveCriticalSection(LPCRITICAL_SECTION section);

// Kernel objects: events, semaphores and threads, closed with CloseHandle
typedef struct _SECURITY_ATTRIBUTES {
	DWORD nLength;
	LPVOID lpSecurityDescriptor;
	BOOL bInheritHandle;
} SECURITY_ATTRIBUTES, *PSECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);
#define STILL_ACTIVE 259
HANDLE CreateEventA(LPSECURITY_ATTRIBUTES attributes, BOOL manualReset, BOOL initialState, LPCSTR name);
#define CreateEvent CreateEventA
BOOL SetEvent(HANDLE event);
BOOL ResetEvent(HANDLE event);
HANDLE CreateSemaphoreA(LPSECURITY_ATTRIBUTES attributes, LONG initialCount, LONG maximumCount, LPCSTR name);
#define CreateSemaphore CreateSemaphoreA
BOOL ReleaseSemaphore(HANDLE semaphore, LONG releaseCount, LPLONG previousCount);
HANDLE CreateThread(LPSECURITY_ATTRIBUTES attributes, SIZE_T stackSize, LPTHREAD_START_ROUTINE start, LPVOID arg, DWORD flags, LPDWORD threadId);
BOOL GetExitCodeThread(HANDLE thread, LPDWORD exitCode);
BOOL CloseHandle(HANDLE handle);
DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds);
DWORD WaitForMultipleObjects(DWORD count, const HANDLE* handles, BOOL waitAll, DWORD milliseconds);

// Time
DWORD GetTickCount(void);
ULONGLONG GetTickCount64(void);
void Sleep(DWORD milliseconds);
void GetLocalTime(LPSYSTEMTIME time);
void GetSystemTime(LPSYSTEMTIME time);
BOOL QueryPerformanceCounter(LARGE_INTEGER* count);
BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency);

// Interlocked operations
LONG InterlockedIncrement(LONG volatile* value);
LONG InterlockedDecrement(LONG volatile* value);
LONG InterlockedExchange(LONG volatile* target, LONG value);
LONG InterlockedExchangeAdd(LONG volatile* target, LONG value);
LONG InterlockedCompareExchange(LONG volatile* target, LONG exchange, LONG comparand);

// Process and errors
DWORD GetCurrentThreadId(void);
DWORD GetCurrentProcessId(void);
DWORD GetLastError(void);
void SetLastError(DWORD error);
void OutputDebugStringA(LPCSTR text);
#define OutputDebugString OutputDebugStringA

// Message boxes: there's no desktop, so the text goes to stderr and the box "returns" OK.
#define MB_OK 0x00000000L
#define MB_OKCANCEL 0x00000001L
#define MB_YESNO 0x00000004L
#define MB_ICONERROR 0x00000010L
#define MB_ICONSTOP MB_ICONERROR
#define MB_ICONWARNING 0x00000030L
#define MB_ICONINFORMATION 0x00000040L
#define MB_TOPMOST 0x00040000L
#define IDOK 1
#define IDCANCEL 2
#define IDYES 6
#define IDNO 7
int MessageBoxA(HWND window, LPCSTR text, LPCSTR caption, UINT type);
#define MessageBox MessageBoxA

// Windows: there are none. GetActiveWindow() names the server's console, and messages posted or
// sent to any window go into one queue, which the console reads with GetMessageA (see
// [CC]ServerModule/ConsoleTerminal.cpp). Nothing is dispatched to a window procedure, so
// SendMessageA only posts and returns 0. That covers what the servers do: post WM_CLOSE to quit.
#define WM_DESTROY 0x0002
#define WM_CLOSE 0x0010
#define WM_QUIT 0x0012
#define WM_USER 0x0400
// The key flags in a mouse message's wParam
#define MK_LBUTTON 0x0001
#define MK_RBUTTON 0x0002
#define MK_SHIFT 0x0004
#define MK_CONTROL 0x0008
#define MK_MBUTTON 0x0010
typedef struct tagMSG {
	HWND hwnd;
	UINT message;
	WPARAM wParam;
	LPARAM lParam;
	DWORD time;
	POINT pt;
} MSG, *PMSG, *LPMSG;
HWND GetActiveWindow(void);
BOOL PostMessageA(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
#define PostMessage PostMessageA
LRESULT SendMessageA(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
#define SendMessage SendMessageA
void PostQuitMessage(int exitCode);
// Waits for the next message; returns FALSE for WM_QUIT.
BOOL GetMessageA(LPMSG message, HWND window, UINT filterMin, UINT filterMax);
#define GetMessage GetMessageA
// Sets the terminal's title when the output is a terminal; GetWindowTextA reads it back.
BOOL SetWindowTextA(HWND window, LPCSTR text);
#define SetWindowText SetWindowTextA
int GetWindowTextA(HWND window, LPSTR text, int size);
#define GetWindowText GetWindowTextA

// Debug consoles: the servers can open a console window for their debug output. Here that
// output (OutputDebugString) always goes to stderr, so there is no console to open, and
// GetStdHandle finds none to write to.
#define STD_INPUT_HANDLE ((DWORD)-10)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
#define STD_ERROR_HANDLE ((DWORD)-12)
static inline BOOL AllocConsole(void) { return TRUE; }
static inline BOOL FreeConsole(void) { return TRUE; }
static inline BOOL SetConsoleTitleA(LPCSTR) { return TRUE; }
#define SetConsoleTitle SetConsoleTitleA
static inline HANDLE GetStdHandle(DWORD) { return NULL; }
static inline BOOL WriteConsoleA(HANDLE, const void*, DWORD, LPDWORD, LPVOID) { return FALSE; }
#define WriteConsole WriteConsoleA

// Threads: priorities are left to the system.
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_TIME_CRITICAL 15
static inline BOOL SetThreadPriority(HANDLE, int) { return TRUE; }

typedef struct _SYSTEM_INFO {
	WORD wProcessorArchitecture;
	WORD wReserved;
	DWORD dwPageSize;
	LPVOID lpMinimumApplicationAddress;
	LPVOID lpMaximumApplicationAddress;
	DWORD_PTR dwActiveProcessorMask;
	DWORD dwNumberOfProcessors;
	DWORD dwProcessorType;
	DWORD dwAllocationGranularity;
	WORD wProcessorLevel;
	WORD wProcessorRevision;
} SYSTEM_INFO, *LPSYSTEM_INFO;
void GetSystemInfo(LPSYSTEM_INFO info);

// Completion ports, for sockets only: see platform/src/iocp.cpp and the overlapped socket calls
// in winsock2.h. A completion for a failed operation makes GetQueuedCompletionStatus return
// FALSE with the OVERLAPPED set, and GetLastError gives ERROR_NETNAME_DELETED (the connection
// broke) or ERROR_OPERATION_ABORTED (the socket was closed), as on Windows.
typedef struct _OVERLAPPED {
	ULONG_PTR Internal;
	ULONG_PTR InternalHigh;
	union {
		struct { DWORD Offset; DWORD OffsetHigh; };
		PVOID Pointer;
	};
	HANDLE hEvent;
} OVERLAPPED, *LPOVERLAPPED;
#define ERROR_NETNAME_DELETED 64L
#define ERROR_OPERATION_ABORTED 995L
#define ERROR_IO_PENDING 997L
#define ERROR_INVALID_HANDLE 6L
#define ERROR_INVALID_PARAMETER 87L
HANDLE CreateIoCompletionPort(HANDLE file, HANDLE port, ULONG_PTR key, DWORD threads);
BOOL GetQueuedCompletionStatus(HANDLE port, LPDWORD bytes, PULONG_PTR key, LPOVERLAPPED* overlapped, DWORD milliseconds);
BOOL PostQueuedCompletionStatus(HANDLE port, DWORD bytes, ULONG_PTR key, LPOVERLAPPED overlapped);

// Virtual memory: reserve, commit, decommit and release, as the memory pools use them
#define MEM_COMMIT 0x00001000
#define MEM_RESERVE 0x00002000
#define MEM_DECOMMIT 0x00004000
#define MEM_RELEASE 0x00008000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
LPVOID VirtualAlloc(LPVOID address, SIZE_T size, DWORD type, DWORD protect);
BOOL VirtualFree(LPVOID address, SIZE_T size, DWORD type);

// Files: paths are Windows paths (see luna_resolve_path in files.cpp). Reads and writes are
// synchronous; the servers never pass an OVERLAPPED.
#define GENERIC_READ 0x80000000
#define GENERIC_WRITE 0x40000000
#define FILE_SHARE_READ 0x00000001
#define FILE_SHARE_WRITE 0x00000002
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define FILE_ATTRIBUTE_READONLY 0x00000001
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010
#define FILE_ATTRIBUTE_NORMAL 0x00000080
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define INVALID_FILE_SIZE ((DWORD)0xFFFFFFFF)
#define ERROR_FILE_NOT_FOUND 2L
#define ERROR_PATH_NOT_FOUND 3L
#define ERROR_FILE_EXISTS 80L
#define ERROR_ACCESS_DENIED 5L
#define ERROR_NEGATIVE_SEEK 131L
#define ERROR_DIR_NOT_EMPTY 145L
BOOL CreateDirectoryA(LPCSTR path, LPSECURITY_ATTRIBUTES attributes);
#define CreateDirectory CreateDirectoryA
HANDLE CreateFileA(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES attributes,
	DWORD disposition, DWORD flags, HANDLE templateFile);
#define CreateFile CreateFileA
BOOL ReadFile(HANDLE file, LPVOID buffer, DWORD size, LPDWORD read, LPOVERLAPPED overlapped);
BOOL WriteFile(HANDLE file, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED overlapped);
DWORD GetFileSize(HANDLE file, LPDWORD sizeHigh);
BOOL DeleteFileA(LPCSTR path);
DWORD GetFileAttributesA(LPCSTR path);	// FILE_ATTRIBUTE_DIRECTORY or _NORMAL (and _READONLY)
#define GetFileAttributes GetFileAttributesA
#define DeleteFile DeleteFileA
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
DWORD SetFilePointer(HANDLE file, LONG distance, PLONG distanceHigh, DWORD method);
BOOL MoveFileA(LPCSTR existing, LPCSTR newName);	// fails if newName exists, as on Windows
#define MoveFile MoveFileA
BOOL RemoveDirectoryA(LPCSTR path);
#define RemoveDirectory RemoveDirectoryA
DWORD GetTempPathA(DWORD size, LPSTR buffer);	// $TMPDIR or /tmp, ending in a slash
#define GetTempPath GetTempPathA
DWORD GetCurrentDirectoryA(DWORD size, LPSTR buffer);
#define GetCurrentDirectory GetCurrentDirectoryA
BOOL SetCurrentDirectoryA(LPCSTR path);
#define SetCurrentDirectory SetCurrentDirectoryA

// Bitmap file headers, as the auto-note manager reads its pictures
#pragma pack(push, 2)
typedef struct tagBITMAPFILEHEADER {
	WORD bfType;
	DWORD bfSize;
	WORD bfReserved1;
	WORD bfReserved2;
	DWORD bfOffBits;
} BITMAPFILEHEADER;
#pragma pack(pop)
typedef struct tagBITMAPINFOHEADER {
	DWORD biSize;
	LONG biWidth;
	LONG biHeight;
	WORD biPlanes;
	WORD biBitCount;
	DWORD biCompression;
	DWORD biSizeImage;
	LONG biXPelsPerMeter;
	LONG biYPelsPerMeter;
	DWORD biClrUsed;
	DWORD biClrImportant;
} BITMAPINFOHEADER;

// Named file mappings: the servers make one only to see whether another copy of the same
// server is running. Here that is a lock on a file in /tmp, held until CloseHandle; the second
// copy gets a handle and ERROR_ALREADY_EXISTS, as on Windows. The mapping has no memory.
#define PAGE_READWRITE 0x04
#define ERROR_SUCCESS 0L
#define ERROR_NOT_SUPPORTED 50L
#define ERROR_ALREADY_EXISTS 183L
HANDLE CreateFileMappingA(HANDLE file, LPSECURITY_ATTRIBUTES attributes, DWORD protect,
	DWORD maximumSizeHigh, DWORD maximumSizeLow, LPCSTR name);
#define CreateFileMapping CreateFileMappingA

// Code pages (platform/src/text.cpp): CP_ACP is single-byte text, as on an English Windows (the
// client is English only), and CP_UTF8 is UTF-8. A WCHAR holds a code point.
#define CP_ACP 0
#define CP_UTF8 65001
#define ERROR_INSUFFICIENT_BUFFER 122L
int MultiByteToWideChar(UINT codePage, DWORD flags, LPCSTR text, int length, LPWSTR wide, int wideSize);
int WideCharToMultiByte(UINT codePage, DWORD flags, LPCWSTR wide, int length, LPSTR text, int size, LPCSTR defaultChar, LPBOOL usedDefault);

// Text: the servers only handle English text (single-byte), as on an English Windows.
static inline BOOL IsDBCSLeadByte(BYTE) { return FALSE; }
static inline LPSTR CharNextA(LPCSTR p) { return (LPSTR)(*p ? p + 1 : p); }
static inline LPSTR CharPrevA(LPCSTR start, LPCSTR p) { return (LPSTR)(p > start ? p - 1 : start); }
#define CharNext CharNextA
#define CharPrev CharPrevA

// Libraries loaded at run time (platform/src/module.cpp): the client loads the engine's libraries
// by their Windows names ("Executive.dll"), and LoadLibraryA finds them as shared libraries next
// to the program, under the platform's names: libExecutive.dylib on macOS, libExecutive.so on
// Linux. A name with a folder in it, or another extension, is passed to dlopen as it is.
// GetLastError gives ERROR_MOD_NOT_FOUND or ERROR_PROC_NOT_FOUND, and dlerror() says why.
#define ERROR_MOD_NOT_FOUND 126L
#define ERROR_PROC_NOT_FOUND 127L
typedef int (*FARPROC)(void);
HMODULE LoadLibraryA(LPCSTR name);
#define LoadLibrary LoadLibraryA
FARPROC GetProcAddress(HMODULE module, LPCSTR name);
BOOL FreeLibrary(HMODULE module);
// The program's own path (module NULL); for a library it fails with ERROR_NOT_SUPPORTED.
DWORD GetModuleFileNameA(HMODULE module, LPSTR path, DWORD size);
#define GetModuleFileName GetModuleFileNameA

// The entry point: platform's main() calls the server's WinMain with the command line.
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR commandLine, int show);

#define wsprintf sprintf
#define wsprintfA sprintf

#ifdef __cplusplus
}
#endif

#include <wingdi.h>

#endif // !_WIN32
