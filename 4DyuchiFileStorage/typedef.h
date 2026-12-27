#pragma once

#include "../4DyuchiGRX_Common/IFileStorage.h"
#include <stddef.h>

#define CURRENT_VERSION		0x00000001
class CPackFile;


struct FSFILE_DESC
{
	DWORD			dwTotalSize;
	DWORD			dwPositionInPackFile;

	DWORD			dwRealFileSize;
			
	BOOL			bSourceFromPackFile;	// TRUE이면 팩파일로부터 생성한 디스크립터, FALSE이면 낱개의 파일로부터 생성한 디스크립터.
	FSFILE_DESC*	pPrvInPackFile;
	FSFILE_DESC*	pNextInPackFile;

	char*			pEntryInMemory;
	DWORD			dwOpenCount;


	void*			pHashHandle;
	CPackFile*		pOwnerPackFile;

	char*			pszFileName;				// full path 파일명 
	DWORD			dwFileNameLen;			// full path 파일명 길이
};
struct FSFILE_POINTER
{
	BOOL			bFromPack;
	FILE*			fp;
	DWORD			dwSize;
	DWORD			dwOffset;
	FSFILE_DESC*	pFSDesc;
	
};

struct FSFILE_HEADER
{
	DWORD	dwTotalSize;
	DWORD	dwRealFileSize;
	DWORD	dwFileNameLen;
	DWORD	dwFileDataOffset;
	DWORD	dwFlag1;
	DWORD	dwFlag2;
	DWORD	dwFlag3;
	DWORD	dwFlag4;

	char	szFileName[4];
};

#define FSFILE_HEADER_SIZE	32

struct PACK_FILE_HEADER
{
	DWORD	dwVersion;
	DWORD	dwFileItemNum;
	DWORD	dwFlag;
	DWORD	dwCRC[4];
	DWORD	dwReserved[16];
};

// A pack file is a PACK_FILE_HEADER, then for each file an FSFILE_HEADER (up to szFileName), the
// file's name with a 0 after it, and its data. These are their sizes on disk, which 64-bit builds
// must keep (#84): tools/asm-compare/PackFileCompare checks a pack written and read by each build.
static_assert(sizeof(PACK_FILE_HEADER) == 92, "PACK_FILE_HEADER is 92 bytes in a pack file");
static_assert(offsetof(FSFILE_HEADER, szFileName) == FSFILE_HEADER_SIZE, "FSFILE_HEADER is 32 bytes in a pack file");


