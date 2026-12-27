#pragma once

#include "type.h"
#include "look_aside_list.h"

// A bucket, followed by its key's bytes.
struct VB_BUCKET
{
	DWORD_PTR			m_dwItem;
	VB_BUCKET*			m_pPrv;
	VB_BUCKET*			m_pNext;
	DWORD				m_dwSize;
};
// sizeof(VB_BUCKET) in 32-bit builds, for the assembly; C code uses sizeof (#84).
#define VB_BUCKET_DEFAULT_SIZE		16
#if !defined(_WIN64) && !defined(__LP64__)
static_assert(sizeof(VB_BUCKET) == VB_BUCKET_DEFAULT_SIZE, "the assembly's bucket layout");
#endif



class CVariousBytesHashTable
{
public:
	DWORD				m_dwRefCount;
	VB_BUCKET*			m_pBucketTable;
	DWORD				m_dwMaxBucketNum;
	DWORD				m_dwMaxKeyDataSize;
	STMPOOL_HANDLE		m_pStaticMemoryPool;
	CVariousBytesHashTable();
};


