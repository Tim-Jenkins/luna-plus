#ifndef ITEM_QUEUE_H
#define ITEM_QUEUE_H

#include "../4DyuchiGRX_common/typedef.h"


struct ITEM_INDEX_BUFFER
{
	DWORD		dwTypeID;
	DWORD		dwIndexNum;
	DWORD		dwMaxIndexNum;
	DWORD		dwItemSize;
	void*		pFunc;
	char**		pIndexBuffer;	// where each item of this type is in the item buffer

};
// Each item in the buffer is its type ID, in a slot the size of a pointer, then the item. In
// 64-bit builds the slot keeps items that hold pointers 8-byte aligned; in 32-bit builds it is
// a DWORD, as before (#84).
#define ITEM_QUEUE_HEADER_SIZE	sizeof(DWORD_PTR)

struct QUEUE_ITEM
{
	DWORD		dwTypeID;
	char		pItem[1];
};

class CItemQueue
{
public:
	DWORD				m_dwMaxTypeNum;
	ITEM_INDEX_BUFFER*	m_pIndexBufferPerItem;
	char*				m_pItemBuffer;
	DWORD				m_dwMaxBufferSize;
	
	DWORD				m_dwCurrentWriteOffset;
	DWORD				m_dwCurrentReadOffset;
	DWORD				m_dwWritedItemNum;
	DWORD				m_dwReadedItemNum;
	CItemQueue();
	~CItemQueue();
};

#endif
