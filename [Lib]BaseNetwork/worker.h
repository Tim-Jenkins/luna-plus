#pragma once

#include <winsock2.h>

// The network's I/O thread (worker.cpp). Each connection's socket is attached to one completion
// port, where its receives and sends finish (#87).
struct OVL_INFO
{
	DWORD			m_dwIndex;
	OVERLAPPED*		m_pOvlWrite;
	OVERLAPPED*		m_pOvlRead;
	SOCKET			m_socket;
	DWORD			m_dwFlag;
	DWORD			m_dwSerial;		// a number for this connection alone, as its completion key
};
BOOL StartWorkerThread();
void EndWorkerThread();
// From the caller's thread: a new connection's socket goes to the completion port, and a closed
// one's completions are ignored from then on.
BOOL IEAddConnection(OVL_INFO* pInfo);
void IERemoveConnection(DWORD dwIndex);
void IEPostDisconnectEvent(DWORD dwIndex);
// From the accept thread.
void IEPostConnectEvent(SOCKET s);
void ReleaseMsgQue();
