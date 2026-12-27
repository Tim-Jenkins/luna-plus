#pragma once

#include "type.h"
#include "look_aside_list.h"

// Keys and items are pointer-sized: callers key on pointers and keep pointers (#84).
struct QB_BUCKET
{
	DWORD_PTR				m_dwKey;
	DWORD_PTR				m_dwItem;
	QB_BUCKET*				m_pPrv;
	QB_BUCKET*				m_pNext;
	
};
// sizeof(QB_BUCKET) in 32-bit builds, for the assembly.
#define		QB_BUCKET_SIZE	16
#if !defined(_WIN64) && !defined(__LP64__)
static_assert(sizeof(QB_BUCKET) == QB_BUCKET_SIZE, "the assembly's bucket layout");
#endif

class CQuadBytesHashTable
{
public:
	DWORD					m_dwRefCount;
	QB_BUCKET*				m_pBucketTable;		// 4
	DWORD					m_dwMaxBucketNum;	// 8
	STMPOOL_HANDLE			m_pStaticMemoryPool;	// 12
	CQuadBytesHashTable();
};

