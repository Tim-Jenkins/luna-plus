// io.h for the Linux server build (#12): the MSVC low-level file calls the servers and the client use.
#pragma once
#include <unistd.h>

#include <sys/stat.h>

#define _access luna_access	// takes a Windows path; see luna_compat.h

// The size of an open file, or -1.
static inline long _filelength(int fd)
{
	struct stat status;
	return fstat(fd, &status) == 0 ? (long)status.st_size : -1L;
}
#define filelength _filelength
