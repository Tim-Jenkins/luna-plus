// The kernel objects behind HANDLEs, for the Linux server build (#12): events, semaphores and
// threads (handles.cpp), file mappings, and completion ports (iocp.cpp). CloseHandle drops a
// reference and deletes the object with the last one.
//
// A HANDLE is the object's address, and handles.cpp keeps the set of open ones. As on Windows, a
// call on a closed handle fails instead of reaching a deleted object: 4DyuchiNET's timer thread,
// for one, resets an event its owner has already closed.
#pragma once

typedef void* HANDLE;

namespace luna_platform
{
	struct Object
	{
		int references = 1;
		virtual ~Object() {}
		virtual bool IsSignaled() const = 0;
		virtual void Consume() {}	// what a successful wait does to it
	};

	HANDLE OpenHandle(Object* object);	// a new object's handle
	Object* FindHandle(HANDLE handle);	// the object behind an open handle, or nullptr
}
