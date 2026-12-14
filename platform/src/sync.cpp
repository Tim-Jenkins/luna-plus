// Critical sections and interlocked operations for the Linux server build (#12).
#include <windows.h>
#include <mutex>

void InitializeCriticalSection(LPCRITICAL_SECTION section)
{
	section->mutex = new std::recursive_mutex;
}

BOOL InitializeCriticalSectionAndSpinCount(LPCRITICAL_SECTION section, DWORD)
{
	InitializeCriticalSection(section);
	return TRUE;
}

void DeleteCriticalSection(LPCRITICAL_SECTION section)
{
	delete static_cast<std::recursive_mutex*>(section->mutex);
	section->mutex = nullptr;
}

void EnterCriticalSection(LPCRITICAL_SECTION section)
{
	static_cast<std::recursive_mutex*>(section->mutex)->lock();
}

BOOL TryEnterCriticalSection(LPCRITICAL_SECTION section)
{
	return static_cast<std::recursive_mutex*>(section->mutex)->try_lock() ? TRUE : FALSE;
}

void LeaveCriticalSection(LPCRITICAL_SECTION section)
{
	static_cast<std::recursive_mutex*>(section->mutex)->unlock();
}

// Windows' Interlocked calls return the new value for Increment and Decrement and the old one
// for the others, and are full barriers.
LONG InterlockedIncrement(LONG volatile* value) { return __sync_add_and_fetch(value, 1); }
LONG InterlockedDecrement(LONG volatile* value) { return __sync_sub_and_fetch(value, 1); }
LONG InterlockedExchange(LONG volatile* target, LONG value) { return __sync_lock_test_and_set(target, value); }
LONG InterlockedExchangeAdd(LONG volatile* target, LONG value) { return __sync_fetch_and_add(target, value); }
LONG InterlockedCompareExchange(LONG volatile* target, LONG exchange, LONG comparand)
{
	return __sync_val_compare_and_swap(target, comparand, exchange);
}
