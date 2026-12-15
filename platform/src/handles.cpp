// Win32 kernel objects for the Linux server build (#12): events, semaphores and threads behind
// HANDLEs, with WaitForSingleObject, WaitForMultipleObjects and CloseHandle.
//
// One lock and one condition variable serve every object. A wait sleeps until any object
// changes, then checks its own again. Simple, and fast enough for the servers' few waits.
#include <windows.h>
#include "objects.h"
#include <process.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <pthread.h>
#include <errno.h>
#include <fcntl.h>
#include <string>
#include <unordered_set>
#include <sys/file.h>
#include <unistd.h>

namespace
{
	std::mutex lock;
	std::condition_variable changed;

	using luna_platform::Object;

	struct Event : Object
	{
		bool manualReset;
		bool signaled;
		Event(bool manual, bool initial) : manualReset(manual), signaled(initial) {}
		bool IsSignaled() const override { return signaled; }
		void Consume() override { if (!manualReset) signaled = false; }
	};

	struct Semaphore : Object
	{
		LONG count;
		LONG maximum;
		Semaphore(LONG initial, LONG max) : count(initial), maximum(max) {}
		bool IsSignaled() const override { return count > 0; }
		void Consume() override { --count; }
	};

	struct Thread : Object
	{
		bool finished = false;
		DWORD exitCode = STILL_ACTIVE;
		unsigned (*start)(void*) = nullptr;
		void* arg = nullptr;
		bool IsSignaled() const override { return finished; }
	};

	// A named file mapping, used only to keep a second copy of a server from starting: the lock
	// on its file lasts as long as the descriptor stays open.
	struct FileMapping : Object
	{
		int file = -1;
		~FileMapping() override { if (file >= 0) close(file); }
		bool IsSignaled() const override { return false; }
	};

	std::unordered_set<HANDLE> openHandles;	// with the lock

	Object* ToObject(HANDLE handle)	// with the lock held
	{
		if (!openHandles.count(handle))
		{
			SetLastError(ERROR_INVALID_HANDLE);
			return nullptr;
		}
		return static_cast<Object*>(handle);
	}

	void Release(Object* object)	// with the lock held
	{
		if (--object->references == 0)
			delete object;
	}

	thread_local Thread* currentThread = nullptr;	// the _beginthreadex thread running here

	void FinishThread(Thread* thread, unsigned code)
	{
		std::lock_guard<std::mutex> hold(lock);
		thread->finished = true;
		thread->exitCode = code;
		changed.notify_all();
		Release(thread);
	}

	void* RunThread(void* p)
	{
		Thread* thread = static_cast<Thread*>(p);
		currentThread = thread;
		FinishThread(thread, thread->start(thread->arg));
		return nullptr;
	}

	// Waits until wanted() is true or the timeout passes; returns false on timeout.
	template<class Wanted>
	bool WaitUntil(std::unique_lock<std::mutex>& held, DWORD milliseconds, Wanted wanted)
	{
		if (milliseconds == INFINITE)
		{
			changed.wait(held, wanted);
			return true;
		}
		return changed.wait_for(held, std::chrono::milliseconds(milliseconds), wanted);
	}
}

HANDLE CreateEventA(LPSECURITY_ATTRIBUTES, BOOL manualReset, BOOL initialState, LPCSTR)
{
	return luna_platform::OpenHandle(new Event(manualReset != FALSE, initialState != FALSE));
}

BOOL SetEvent(HANDLE handle)
{
	std::lock_guard<std::mutex> hold(lock);
	Event* event = dynamic_cast<Event*>(ToObject(handle));
	if (!event)
		return FALSE;
	event->signaled = true;
	changed.notify_all();
	return TRUE;
}

BOOL ResetEvent(HANDLE handle)
{
	std::lock_guard<std::mutex> hold(lock);
	Event* event = dynamic_cast<Event*>(ToObject(handle));
	if (!event)
		return FALSE;
	event->signaled = false;
	return TRUE;
}

HANDLE CreateSemaphoreA(LPSECURITY_ATTRIBUTES, LONG initialCount, LONG maximumCount, LPCSTR)
{
	return luna_platform::OpenHandle(new Semaphore(initialCount, maximumCount));
}

BOOL ReleaseSemaphore(HANDLE handle, LONG releaseCount, LPLONG previousCount)
{
	std::lock_guard<std::mutex> hold(lock);
	Semaphore* semaphore = dynamic_cast<Semaphore*>(ToObject(handle));
	if (!semaphore || releaseCount <= 0 || semaphore->count + releaseCount > semaphore->maximum)
		return FALSE;
	if (previousCount)
		*previousCount = semaphore->count;
	semaphore->count += releaseCount;
	changed.notify_all();
	return TRUE;
}

HANDLE CreateFileMappingA(HANDLE file, LPSECURITY_ATTRIBUTES, DWORD, DWORD, DWORD, LPCSTR name)
{
	if (file != INVALID_HANDLE_VALUE || !name || !*name)
	{
		SetLastError(ERROR_NOT_SUPPORTED);
		return NULL;
	}

	std::string path = "/tmp/luna-";
	for (const char* c = name; *c; ++c)
		path += (*c == '/') ? '_' : *c;
	path += ".lock";

	const int descriptor = open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0666);
	if (descriptor < 0)
		return NULL;

	FileMapping* mapping = new FileMapping;
	if (flock(descriptor, LOCK_EX | LOCK_NB) == 0)
	{
		mapping->file = descriptor;
		SetLastError(ERROR_SUCCESS);
	}
	else
	{
		close(descriptor);
		SetLastError(ERROR_ALREADY_EXISTS);
	}
	const DWORD error = GetLastError();
	HANDLE handle = luna_platform::OpenHandle(mapping);
	SetLastError(error);	// the caller checks it for ERROR_ALREADY_EXISTS
	return handle;
}

HANDLE luna_platform::OpenHandle(Object* object)
{
	std::lock_guard<std::mutex> hold(lock);
	openHandles.insert(object);
	return object;
}

Object* luna_platform::FindHandle(HANDLE handle)
{
	std::lock_guard<std::mutex> hold(lock);
	return ToObject(handle);
}

BOOL CloseHandle(HANDLE handle)
{
	std::lock_guard<std::mutex> hold(lock);
	Object* object = ToObject(handle);
	if (!object)
		return FALSE;
	openHandles.erase(handle);
	Release(object);
	return TRUE;
}

DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds)
{
	std::unique_lock<std::mutex> held(lock);
	Object* object = ToObject(handle);
	if (!object)
		return WAIT_FAILED;
	if (!WaitUntil(held, milliseconds, [object] { return object->IsSignaled(); }))
		return WAIT_TIMEOUT;
	object->Consume();
	return WAIT_OBJECT_0;
}

DWORD WaitForMultipleObjects(DWORD count, const HANDLE* handles, BOOL waitAll, DWORD milliseconds)
{
	std::unique_lock<std::mutex> held(lock);
	for (DWORD i = 0; i < count; ++i)
		if (!ToObject(handles[i]))
			return WAIT_FAILED;
	DWORD first = 0;
	auto ready = [&] {
		if (waitAll)
		{
			for (DWORD i = 0; i < count; ++i)
				if (!ToObject(handles[i])->IsSignaled())
					return false;
			return true;
		}
		for (DWORD i = 0; i < count; ++i)
			if (ToObject(handles[i])->IsSignaled())
			{
				first = i;	// the lowest index wins, as on Windows
				return true;
			}
		return false;
	};
	if (!WaitUntil(held, milliseconds, ready))
		return WAIT_TIMEOUT;
	if (waitAll)
	{
		for (DWORD i = 0; i < count; ++i)
			ToObject(handles[i])->Consume();
		return WAIT_OBJECT_0;
	}
	ToObject(handles[first])->Consume();
	return WAIT_OBJECT_0 + first;
}

// The handle is the thread object; the new thread holds its own reference until it ends.
// CREATE_SUSPENDED isn't supported.
uintptr_t _beginthreadex(void*, unsigned stackSize, unsigned (*start)(void*), void* arg, unsigned, unsigned* threadId)
{
	Thread* thread = new Thread;
	thread->start = start;
	thread->arg = arg;
	thread->references = 2;

	pthread_attr_t attributes;
	pthread_attr_init(&attributes);
	pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
	if (stackSize)
		pthread_attr_setstacksize(&attributes, stackSize);
	pthread_t id;
	const int result = pthread_create(&id, &attributes, RunThread, thread);
	pthread_attr_destroy(&attributes);
	if (result)
	{
		delete thread;
		return 0;
	}
	if (threadId)
		*threadId = unsigned(uintptr_t(id));
	return uintptr_t(luna_platform::OpenHandle(thread));
}

void _endthreadex(unsigned code)
{
	// Ends the thread as its function returning would, so its handle gets the exit code. Like
	// ExitThread, it doesn't return. (pthread_exit unwinds the stack; glibc runs destructors.)
	Thread* thread = currentThread;
	currentThread = nullptr;
	if (thread)
		FinishThread(thread, code);
	pthread_exit(nullptr);
}

namespace
{
	struct PlainStart
	{
		void (*start)(void*);
		void* arg;
	};

	unsigned RunPlain(void* p)
	{
		PlainStart start = *static_cast<PlainStart*>(p);
		delete static_cast<PlainStart*>(p);
		start.start(start.arg);
		return 0;
	}

	struct ApiStart
	{
		LPTHREAD_START_ROUTINE start;
		void* arg;
	};

	unsigned RunApi(void* p)
	{
		ApiStart start = *static_cast<ApiStart*>(p);
		delete static_cast<ApiStart*>(p);
		return unsigned(start.start(start.arg));
	}
}

// _beginthread's handle closes itself when the thread ends, as on Windows.
uintptr_t _beginthread(void (*start)(void*), unsigned stackSize, void* arg)
{
	const uintptr_t handle = _beginthreadex(nullptr, stackSize, RunPlain, new PlainStart{ start, arg }, 0, nullptr);
	if (!handle)
		return uintptr_t(-1);
	CloseHandle(HANDLE(handle));
	return handle;
}

void _endthread(void)
{
	_endthreadex(0);
}

HANDLE CreateThread(LPSECURITY_ATTRIBUTES, SIZE_T stackSize, LPTHREAD_START_ROUTINE start, LPVOID arg, DWORD, LPDWORD threadId)
{
	unsigned id = 0;
	const uintptr_t handle = _beginthreadex(nullptr, unsigned(stackSize), RunApi, new ApiStart{ start, arg }, 0, &id);
	if (threadId)
		*threadId = id;
	return HANDLE(handle);
}

BOOL GetExitCodeThread(HANDLE handle, LPDWORD exitCode)
{
	std::lock_guard<std::mutex> hold(lock);
	Thread* thread = dynamic_cast<Thread*>(ToObject(handle));
	if (!thread)
		return FALSE;
	*exitCode = thread->exitCode;
	return TRUE;
}
