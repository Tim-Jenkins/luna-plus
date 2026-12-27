// The network's I/O thread (#87).
//
// Each connection's socket is attached to one completion port. The thread waits on the port for
// receives and sends to finish, and for commands from the other threads, which come as packets
// with no OVERLAPPED. It puts what the caller must hear of (a message, a new connection, a
// disconnection) in the message queue (main_msg_que.cpp), which the caller empties when it calls
// SocketEventProc (msgproc.cpp).
//
// It used to wait on an event for each receive and send (WaitForMultipleObjects), and a second
// thread posted a window message to the client when the queue had something in it. Completion
// ports are what the platform layer provides on Linux and macOS (platform/src/iocp.cpp), as
// 4DyuchiNET uses them.
#include "stdafx.h"
#include "worker.h"
#include "define.h"
#include "overlapped_recv.h"
#include "overlapped_send.h"
#include "main_msg_que.h"
#include "basenetwork_asm.h"

namespace
{
	// Commands, as the byte count of a packet with no OVERLAPPED; the key carries the argument.
	enum IE_COMMAND_TYPE
	{
		IE_COMMAND_COMPULSIVE_DISCONNECT = 1,	// key: the connection index
		IE_COMMAND_ACCEPT = 2,					// key: the accepted socket
		IE_COMMAND_DESTROY = 3
	};

	// Connection indexes run from 1 to 30 (CNetwork).
	const DWORD MAX_CONNECTION_INDEX = 30;

	// A socket's completion key: its connection index, and the connection's serial number. An
	// index is used again as soon as it is free, so the serial tells a closed connection's late
	// completions from a new one's.
	ULONG_PTR MakeKey(DWORD dwIndex, DWORD dwSerial)
	{
		return (ULONG_PTR(dwSerial) << 8) | dwIndex;
	}

	// The connections the thread watches, by index. A free entry has INVALID_SOCKET. The lock is
	// held while a completion is handled, so a connection isn't deleted while the thread uses it.
	OVL_INFO			g_ovlInfo[MAX_CONNECTION_INDEX+1];
	CRITICAL_SECTION	g_csOvlInfo;

	HANDLE				g_hCompletionPort = NULL;
	HANDLE				g_hWorkerThread = NULL;

	// Stops watching a connection (with g_csOvlInfo held). FALSE if it wasn't watched.
	BOOL Forget(DWORD dwIndex)
	{
		if (dwIndex > MAX_CONNECTION_INDEX || g_ovlInfo[dwIndex].m_socket == INVALID_SOCKET)
			return FALSE;

		g_ovlInfo[dwIndex].m_socket = INVALID_SOCKET;
		g_ovlInfo[dwIndex].m_pOvlRead = NULL;
		g_ovlInfo[dwIndex].m_pOvlWrite = NULL;
		return TRUE;
	}

	void PushEvent(DWORD dwIndex, DWORD dwType, WSABUF* pBuf = NULL, DWORD dwNum = 0, DWORD dwSize = 0)
	{
		SwitchQueEnter();
		g_pMsgQue->PushMsg(dwIndex,dwType,pBuf,dwNum,dwSize);
		SwitchQueLeave();
	}

	// The connection is broken, or the caller asked to disconnect it (with g_csOvlInfo held). The
	// caller hears of it once, and closes it then (msgproc.cpp).
	void Disconnected(DWORD dwIndex)
	{
		if (Forget(dwIndex))
			PushEvent(dwIndex,MSG_TYPE_DISCONNECT);
	}

	// A receive or a send has finished, or failed (with g_csOvlInfo held).
	void OnCompletion(BOOL bResult, DWORD dwTransferredBytes, ULONG_PTR key, OVERLAPPED* pOvl, WSABUF* wsabuf, DWORD dwMaxBufNum)
	{
		const DWORD dwIndex = DWORD(key & 0xff);
		const DWORD dwSerial = DWORD(key >> 8);
		if (dwIndex > MAX_CONNECTION_INDEX)
			return;

		OVL_INFO& info = g_ovlInfo[dwIndex];
		// A connection closed since: what was pending on it finishes when its socket closes.
		if (info.m_socket == INVALID_SOCKET || info.m_dwSerial != dwSerial)
			return;
		if (pOvl != info.m_pOvlRead && pOvl != info.m_pOvlWrite)
			return;

		if (!bResult || !dwTransferredBytes)
		{
			Disconnected(dwIndex);
			return;
		}

		if (pOvl == info.m_pOvlRead)
		{
			COverlappedRecv* const pRecv = (COverlappedRecv*)pOvl;
			DWORD dwSize = 0;
			const DWORD dwCount = pRecv->OnRead(wsabuf,dwMaxBufNum,dwTransferredBytes,&dwSize);
			if (dwCount)
				PushEvent(dwIndex,MSG_TYPE_TCP,wsabuf,dwCount,dwSize);

			if (!pRecv->PrepareRead())
				Disconnected(dwIndex);
			return;
		}

		COverlappedSend* const pSend = (COverlappedSend*)pOvl;
		pSend->Lock();
		pSend->OnSend(dwTransferredBytes);
		pSend->Unlock();
	}
}

unsigned int WINAPI WorkerThread(LPVOID lpVoid);

BOOL StartWorkerThread()
{
	unsigned int	dwThreadID;

	for (DWORD i=0; i<=MAX_CONNECTION_INDEX; i++)
	{
		memset(g_ovlInfo+i,0,sizeof(OVL_INFO));
		g_ovlInfo[i].m_socket = INVALID_SOCKET;
	}
	InitializeCriticalSection(&g_csOvlInfo);

	g_pMsgQue = new CMsgQue;
	g_pMsgQue->Initialize(MAX_MAIN_MSG_QUE_SIZE);

	g_hCompletionPort = CreateIoCompletionPort(INVALID_HANDLE_VALUE,NULL,0,1);
	if (!g_hCompletionPort)
		return FALSE;

	g_hWorkerThread = (HANDLE)_beginthreadex( NULL, 0, WorkerThread, NULL, 0, &dwThreadID );

	return TRUE;
}

// After every connection is closed (CNetwork::~CNetwork): a socket must not outlive the port
// it's attached to.
void EndWorkerThread()
{
	if (g_hWorkerThread)
	{
		PostQueuedCompletionStatus(g_hCompletionPort,IE_COMMAND_DESTROY,0,NULL);

		OutputDebugString( "Waiting WorkerThread...\n" );
		WaitForSingleObject( g_hWorkerThread, INFINITE );
		OutputDebugString( "WorkerThread Ok\n" );

		CloseHandle( g_hWorkerThread );
		g_hWorkerThread = NULL;
	}

	if (g_hCompletionPort)
	{
		CloseHandle( g_hCompletionPort );
		g_hCompletionPort = NULL;
	}

	DeleteCriticalSection(&g_csOvlInfo);
}

BOOL IEAddConnection(OVL_INFO* pInfo)
{
	if (pInfo->m_dwIndex > MAX_CONNECTION_INDEX)
		return FALSE;

	EnterCriticalSection(&g_csOvlInfo);
	const BOOL bResult = NULL != CreateIoCompletionPort((HANDLE)pInfo->m_socket,g_hCompletionPort,MakeKey(pInfo->m_dwIndex,pInfo->m_dwSerial),0);
	if (bResult)
		g_ovlInfo[pInfo->m_dwIndex] = *pInfo;
	LeaveCriticalSection(&g_csOvlInfo);

	return bResult;
}

void IERemoveConnection(DWORD dwIndex)
{
	EnterCriticalSection(&g_csOvlInfo);
	Forget(dwIndex);
	LeaveCriticalSection(&g_csOvlInfo);
}

void ReleaseMsgQue()
{
	if (g_pMsgQue)
	{
		delete g_pMsgQue;
		g_pMsgQue = NULL;
	}
}

unsigned int WINAPI WorkerThread( void *pVoid )
{
	static WSABUF	wsabuf[2000];
	DWORD			dwTransferredBytes;
	ULONG_PTR		key;
	OVERLAPPED*		pOvl;
	BOOL			bResult;

	while(1)
	{
		dwTransferredBytes = 0;
		key = 0;
		pOvl = NULL;
		bResult = GetQueuedCompletionStatus(g_hCompletionPort,&dwTransferredBytes,&key,&pOvl,INFINITE);

		if (pOvl)
		{
			EnterCriticalSection(&g_csOvlInfo);
			OnCompletion(bResult,dwTransferredBytes,key,pOvl,wsabuf,2000);
			LeaveCriticalSection(&g_csOvlInfo);
			continue;
		}

		if (!bResult)
			break;	// the port is gone

		switch (dwTransferredBytes)
		{
		case IE_COMMAND_DESTROY:
			goto lb_return;

		case IE_COMMAND_COMPULSIVE_DISCONNECT:
			EnterCriticalSection(&g_csOvlInfo);
			Disconnected(DWORD(key));
			LeaveCriticalSection(&g_csOvlInfo);
			break;

		case IE_COMMAND_ACCEPT:
			// The accepted socket goes through the message queue as a DWORD connection index, and
			// msgproc.cpp turns it back into a SOCKET. A socket is a kernel handle, which keeps only
			// 32 significant bits in 64-bit Windows, so the cast loses nothing (#84).
			PushEvent(DWORD(key),MSG_TYPE_ACCEPT);
			break;
		}
	}
lb_return:
	return 0;
}

void IEPostDisconnectEvent(DWORD dwIndex)
{
	PostQueuedCompletionStatus(g_hCompletionPort,IE_COMMAND_COMPULSIVE_DISCONNECT,dwIndex,NULL);
}

void IEPostConnectEvent(SOCKET s)
{
	PostQueuedCompletionStatus(g_hCompletionPort,IE_COMMAND_ACCEPT,(ULONG_PTR)s,NULL);
}
