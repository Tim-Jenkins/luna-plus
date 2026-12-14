// Clocks for the Linux server build (#12).
#include <windows.h>
#include <mmsystem.h>
#include <time.h>
#include <sys/time.h>

static ULONGLONG MonotonicMilliseconds()
{
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	return ULONGLONG(now.tv_sec) * 1000 + now.tv_nsec / 1000000;
}

// Like Windows, wraps every 49.7 days.
DWORD GetTickCount(void) { return DWORD(MonotonicMilliseconds()); }
ULONGLONG GetTickCount64(void) { return MonotonicMilliseconds(); }

void Sleep(DWORD milliseconds)
{
	timespec delay = { time_t(milliseconds / 1000), long(milliseconds % 1000) * 1000000 };
	while (nanosleep(&delay, &delay) == -1) {}
}

static void ToSystemTime(const tm& t, long microseconds, LPSYSTEMTIME out)
{
	out->wYear = WORD(t.tm_year + 1900);
	out->wMonth = WORD(t.tm_mon + 1);
	out->wDayOfWeek = WORD(t.tm_wday);
	out->wDay = WORD(t.tm_mday);
	out->wHour = WORD(t.tm_hour);
	out->wMinute = WORD(t.tm_min);
	out->wSecond = WORD(t.tm_sec);
	out->wMilliseconds = WORD(microseconds / 1000);
}

void GetLocalTime(LPSYSTEMTIME out)
{
	timeval now;
	gettimeofday(&now, nullptr);
	tm t;
	localtime_r(&now.tv_sec, &t);
	ToSystemTime(t, now.tv_usec, out);
}

void GetSystemTime(LPSYSTEMTIME out)
{
	timeval now;
	gettimeofday(&now, nullptr);
	tm t;
	gmtime_r(&now.tv_sec, &t);
	ToSystemTime(t, now.tv_usec, out);
}

BOOL QueryPerformanceCounter(LARGE_INTEGER* count)
{
	timespec now;
	clock_gettime(CLOCK_MONOTONIC, &now);
	count->QuadPart = LONGLONG(now.tv_sec) * 1000000000 + now.tv_nsec;
	return TRUE;
}

BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency)
{
	frequency->QuadPart = 1000000000;
	return TRUE;
}

DWORD timeGetTime(void) { return GetTickCount(); }
