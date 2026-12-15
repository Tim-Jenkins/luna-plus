#pragma once

#include "../4DYUCHINET_COMMON/typedef.h"

class CNetwork;

#pragma pack (push,1)

struct CONNECT_ITEM
{	
	SOCKET				socket;
	CNetwork*			pNetwork;

	CONNECTSUCCESSFUNC	SuccessConnect;
	CONNECTFAILFUNC		FailConnect;
	void*				pExt;

	SOCKADDR_IN		addr;
	
};
#pragma pack(pop)


// The fields a PRE_CONNECT shares with a CONNECT_ITEM: everything before addr. Five pointer-sized
// fields, so 20 bytes in 32-bit builds and 40 in 64-bit ones.
#define CONNECT_ATOM_SIZE			offsetof(CONNECT_ITEM, addr)
#if !defined(_WIN64) && !defined(__LP64__)
static_assert(CONNECT_ATOM_SIZE == 20, "CONNECT_ITEM changed");
#endif

class CConnectQue
{
	CONNECT_ITEM*		m_pItemBuffer;
	DWORD				m_dwItemNum;
	DWORD				m_dwMaxItemNum;
public:
	BOOL				Initialize(DWORD dwMaxConnectAtSameTime);
	BOOL				PushConnectItem(CONNECT_ITEM* pItem);
	CONNECT_ITEM*		GetConnectItem(DWORD index);
	DWORD				GetConnectItemNum()	{return m_dwItemNum;}
	void				Clear()		{ m_dwItemNum = 0;}
	CConnectQue();
	~CConnectQue();
};

