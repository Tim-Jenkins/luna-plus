#include "stdafx.h"
#include "network.h"
#include "define.h"
#include "main_msg_que.h"
#include "basenetwork_asm.h"

// The caller's events: called from the caller's thread, once a frame by the client (#87). The
// I/O thread fills one of the two queues; this takes the full one and gives it the other, which
// is empty, then calls the caller's functions for what is in it.
void SocketEventProc1()
{
	DWORD			dwConnectionIndex;
	CConnection*	pCon;

	// A function called below that came back here would take the queue being read.
	static BOOL		bInProgress = FALSE;
	if (bInProgress)
		return;

	SwitchQueEnter();
	CMsgQue* const pQue = g_pMsgQue;
	if (!pQue->GetMsgNum())
	{
		SwitchQueLeave();
		return;
	}
	g_pMsgQue = pQue->m_pNext;
	SwitchQueLeave();

	bInProgress = TRUE;

	MSG_CONTAINER*	pMsg;
	for (DWORD i=0; i<pQue->GetMsgNum(); i++)
	{
		pMsg = pQue->DispatchMsg();

		// 080924 LUJ, 유효하지 않은 주소가 전달되었음
		if( ! pMsg )
		{
			break;
		}

		if (pMsg->m_dwType == MSG_TYPE_DISCONNECT)
		{
			pCon = g_pNetwork->GetConnection(pMsg->m_dwConnectionIndex);
			if (pCon)
			{
				g_pNetwork->OnDisconnect(pMsg->m_dwConnectionIndex);
				g_pNetwork->CloseConnection(pMsg->m_dwConnectionIndex);
			}
			continue;
		}
		if (pMsg->m_dwType == MSG_TYPE_ACCEPT)
		{
			// The accepted socket, cut to 32 bits by IEPostConnectEvent (worker.cpp).
			dwConnectionIndex = g_pNetwork->AddConnection((SOCKET)pMsg->m_dwConnectionIndex);

			if (dwConnectionIndex)
			{
				pCon = g_pNetwork->GetConnection(dwConnectionIndex);
				g_pNetwork->OnConnect(dwConnectionIndex);
				g_pNetwork->PrepareRead(dwConnectionIndex);
			}
			continue;
		}
		if (pMsg->m_dwType == MSG_TYPE_TCP)
		{
			pCon = g_pNetwork->GetConnection(pMsg->m_dwConnectionIndex);
//			printf("\n Dll 디버그 정보 11 : CallBack : dwLen = %d\n", pMsg->m_dwSize);
			
			if (pCon)
				g_pNetwork->ReceivedMsg(pMsg->m_dwConnectionIndex,pMsg->m_pBuffer,pMsg->m_dwSize);
			
			continue;
		}
	}
	pQue->ClearBuffer();
	bInProgress = FALSE;
}
