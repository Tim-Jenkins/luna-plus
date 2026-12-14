// Virtual memory for the Linux server build (#12): VirtualAlloc and VirtualFree on mmap.
//
// A reservation is an inaccessible mapping; committing pages makes them readable and writable,
// decommitting gives them back to the system. Releasing frees a whole reservation, so its size
// is kept here, as Windows keeps it.
#include <windows.h>
#include <map>
#include <mutex>
#include <sys/mman.h>
#include <unistd.h>

namespace
{
	std::mutex lock;
	std::map<char*, size_t> reservations;	// start -> size

	size_t PageSize()
	{
		static const size_t size = size_t(sysconf(_SC_PAGESIZE));
		return size;
	}

	int Protection(DWORD protect)
	{
		if (protect == PAGE_NOACCESS)
			return PROT_NONE;
		if (protect == PAGE_READONLY)
			return PROT_READ;
		return PROT_READ | PROT_WRITE;
	}

	// The pages from address to address + size, widened to whole pages.
	void PageRange(LPVOID address, SIZE_T size, char** start, size_t* length)
	{
		const uintptr_t page = PageSize();
		const uintptr_t first = uintptr_t(address) & ~(page - 1);
		const uintptr_t end = (uintptr_t(address) + size + page - 1) & ~(page - 1);
		*start = (char*)first;
		*length = size_t(end - first);
	}
}

LPVOID VirtualAlloc(LPVOID address, SIZE_T size, DWORD type, DWORD protect)
{
	if (size == 0)
		return NULL;

	if (!address || (type & MEM_RESERVE))
	{
		// A new reservation, committed at once with MEM_COMMIT. (A reservation at a given
		// address isn't used by the servers.)
		if (address)
			return NULL;
		const int access = (type & MEM_COMMIT) ? Protection(protect) : PROT_NONE;
		void* memory = mmap(NULL, size, access, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
		if (memory == MAP_FAILED)
			return NULL;
		std::lock_guard<std::mutex> hold(lock);
		reservations[(char*)memory] = size;
		return memory;
	}

	if (type & MEM_COMMIT)
	{
		char* start;
		size_t length;
		PageRange(address, size, &start, &length);
		if (mprotect(start, length, Protection(protect)) != 0)
			return NULL;
		return address;
	}

	return NULL;
}

BOOL VirtualFree(LPVOID address, SIZE_T size, DWORD type)
{
	if (!address)
		return FALSE;

	if (type & MEM_RELEASE)
	{
		std::lock_guard<std::mutex> hold(lock);
		const auto reservation = reservations.find((char*)address);
		if (size != 0 || reservation == reservations.end())
			return FALSE;
		munmap(reservation->first, reservation->second);
		reservations.erase(reservation);
		return TRUE;
	}

	if (type & MEM_DECOMMIT)
	{
		char* start;
		size_t length;
		PageRange(address, size, &start, &length);
		madvise(start, length, MADV_DONTNEED);
		return mprotect(start, length, PROT_NONE) == 0;
	}

	return FALSE;
}
