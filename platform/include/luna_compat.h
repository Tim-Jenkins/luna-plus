// luna_compat.h: MSVC C runtime names for the Linux server build (#12).
//
// Force-included into every non-Windows compile (-include luna_compat.h), because MSVC's own
// <string.h>, <stdio.h> and <stdlib.h> declare these and the code uses them without windows.h.
// Windows builds never see this file.
#pragma once

#ifndef _WIN32

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <wchar.h>
#include <signal.h>
#include <limits.h>
#include <stdarg.h>
#include <time.h>
#include <sys/stat.h>

#ifdef __cplusplus
extern "C" {
#endif

// Windows paths: the code writes them with backslashes and in any case ("system\\resource",
// "./System/Resource", "./log" beside "Log"). luna_fopen and luna_access take them as Windows
// would (platform/src/files.cpp): see luna_resolve_path.
FILE* luna_fopen(const char* path, const char* mode);
int luna_access(const char* path, int mode);
#define fopen(path, mode) luna_fopen(path, mode)
int luna_stat(const char* path, struct stat* status);
#define stat(path, status) luna_stat(path, status)	// the function; struct stat is unchanged

// char is signed, as with MSVC (cmake/LunaPosix.cmake builds with -fsigned-char)
_Static_assert((char)-1 < 0, "char must be signed: build with -fsigned-char");

// MSVC keywords and built-ins
#ifndef __forceinline
#define __forceinline inline __attribute__((always_inline))
#endif
#define __debugbreak() raise(SIGTRAP)
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#define _MAX_PATH 260

// MSVC's <time.h> type for 64-bit times
typedef int64_t __time64_t;
static inline __time64_t _time64(__time64_t* result)
{
	const time_t now = time(NULL);
	if (result)
		*result = now;
	return now;
}
static inline struct tm* _localtime64(const __time64_t* t) { const time_t value = (time_t)*t; return localtime(&value); }
static inline __time64_t _mktime64(struct tm* t) { return mktime(t); }
#define _MAX_FNAME 256
#define _MAX_EXT 256
#define _MAX_DIR 256
#define _MAX_DRIVE 3

// String functions
#define stricmp strcasecmp
#define _stricmp strcasecmp
#define strcmpi strcasecmp
#define _strcmpi strcasecmp
#define strnicmp strncasecmp
#define _strnicmp strncasecmp
#define _snprintf snprintf
#define _vsnprintf vsnprintf
#define _strdup strdup

static inline char* _strupr(char* s) { for (char* p = s; *p; ++p) *p = (char)toupper((unsigned char)*p); return s; }
static inline char* _strlwr(char* s) { for (char* p = s; *p; ++p) *p = (char)tolower((unsigned char)*p); return s; }
#define strupr _strupr
#define strlwr _strlwr

static inline char* _itoa(int value, char* buffer, int radix)
{
	if (radix == 10) { sprintf(buffer, "%d", value); return buffer; }
	char digits[33]; int n = 0; unsigned int v = (unsigned int)value;
	do { int d = (int)(v % (unsigned)radix); digits[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= (unsigned)radix; } while (v);
	for (int i = 0; i < n; ++i) buffer[i] = digits[n - 1 - i];
	buffer[n] = 0;
	return buffer;
}
static inline char* _ltoa(long value, char* buffer, int radix) { return _itoa((int)value, buffer, radix); }
static inline char* _ultoa(unsigned long value, char* buffer, int radix)
{
	if (radix == 10) { sprintf(buffer, "%lu", value); return buffer; }
	return _itoa((int)value, buffer, radix);
}
#define itoa _itoa
#define _atoi64 atoll
static inline char* _i64toa(long long value, char* buffer, int radix)
{
	if (radix == 10) { sprintf(buffer, "%lld", value); return buffer; }
	return _itoa((int)value, buffer, radix);
}
static inline char* _ui64toa(unsigned long long value, char* buffer, int radix)
{
	if (radix == 10) { sprintf(buffer, "%llu", value); return buffer; }
	return _itoa((int)value, buffer, radix);
}
#define _unlink unlink

// MSVC's atoi gives INT_MAX or INT_MIN for a number out of range; glibc's and macOS's keep the
// low 32 bits. 4DyuchiFileStorage's SScanf reads numbers with it (tools/asm-compare/StorageCompare).
static inline int luna_atoi(const char* s)
{
	const long long value = strtoll(s, NULL, 10);
	return value > INT_MAX ? INT_MAX : value < INT_MIN ? INT_MIN : (int)value;
}
#define atoi luna_atoi

// <stdlib.h> path names. The drive is always empty here.
#define _MAX_DRIVE 3
#define _MAX_DIR 256
#define _MAX_FNAME 256
#define _MAX_EXT 256
// The absolute form of path, with "." and ".." resolved; the file need not exist.
char* _fullpath(char* absolutePath, const char* path, size_t size);
void _splitpath(const char* path, char* drive, char* directory, char* fileName, char* extension);
#define ltoa _ltoa
#define ultoa _ultoa

// <tchar.h> names for a multi-byte (_MBCS) build: TCHAR is char. MSVC's _tcsinc and _tcsdec
// step over double-byte characters; these step one byte, which is right for the ASCII text the
// servers parse.
#define _T(x) x
#define _TEXT(x) x
#define TEXT(x) x
#define _tcslen strlen
#define _itot _itoa
#define _tcscpy strcpy
#define _tcsncpy strncpy
#define _tcscat strcat
#define _tcsncat strncat
#define _tcscmp strcmp
#define _tcsncmp strncmp
#define _tcsicmp strcasecmp
#define _tcsnicmp strncasecmp
#define _tcschr strchr
#define _tcsrchr strrchr
#define _tcsstr strstr
#define _tcsspn strspn
#define _tcscspn strcspn
#define _tcspbrk strpbrk
#define _tcstok strtok
#define _tcsdup strdup
#define _tcsupr _strupr
#define _tcslwr _strlwr
#define _tcstol strtol
#define _tcstoul strtoul
#define _tcstod strtod
#define _ttoi atoi
#define _tfullpath _fullpath
#define _tsplitpath _splitpath
#define _ttol atol
#define _tstoi atoi
#define _tstof atof
#define _stprintf sprintf
#define _sntprintf snprintf
#define _vstprintf vsprintf
#define _tprintf printf
#define _tcprintf printf
#define _ftprintf fprintf
#define _stscanf sscanf
#define _tfopen fopen
#define _istdigit isdigit
#define _istspace isspace
#define _istalpha isalpha
#define _istalnum isalnum
#define _istupper isupper
#define _istlower islower
#define _totupper toupper
#define _totlower tolower
static inline char* _tcsinc(const char* p) { return (char*)p + 1; }
static inline unsigned char* _mbsinc(const unsigned char* p) { return (unsigned char*)p + 1; }	// single-byte text
// The multi-byte string calls, for single-byte text as on an English Windows (the client is
// English only, #8): a character is a byte.
static inline size_t _mbslen(const unsigned char* s) { return strlen((const char*)s); }
static inline unsigned char* _mbsnbcpy(unsigned char* d, const unsigned char* s, size_t n) { return (unsigned char*)strncpy((char*)d, (const char*)s, n); }
static inline unsigned char* _mbsncpy(unsigned char* d, const unsigned char* s, size_t n) { return (unsigned char*)strncpy((char*)d, (const char*)s, n); }
static inline char* _tcsdec(const char* start, const char* p) { return p > start ? (char*)p - 1 : 0; }
#define _tcsnextc(p) ((unsigned int)(unsigned char)*(p))
#define lstrlen strlen
#define lstrlenA strlen
#define lstrcpy strcpy
#define lstrcpyA strcpy
#define lstrcpyn(d, s, n) (strncpy((d), (s), (n) - 1), (d)[(n) - 1] = 0, (d))
#define lstrcpynA lstrcpyn
#define lstrcat strcat
#define lstrcmp strcmp
#define lstrcmpi strcasecmp

#ifdef __cplusplus
}
#endif

#endif // !_WIN32
