// The kernel objects behind HANDLEs, for the Linux server build (#12): events, semaphores and
// threads (handles.cpp), file mappings, and completion ports (iocp.cpp). CloseHandle drops a
// reference and deletes the object with the last one.
#pragma once

namespace luna_platform
{
	struct Object
	{
		int references = 1;
		virtual ~Object() {}
		virtual bool IsSignaled() const = 0;
		virtual void Consume() {}	// what a successful wait does to it
	};
}
