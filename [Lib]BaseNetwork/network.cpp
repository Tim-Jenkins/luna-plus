#include <intrin.h>	// __debugbreak and __nop, which replace __asm int 3 and nop (#84)
#include "stdafx.h"
#include "network.h"
#include "define.h"
#include "create_index.h"
#include "worker.h"
#include "accept.h"
#include "connection.h"
#include <ws2tcpip.h>

CNetwork* g_pNetwork = NULL;
void CNetwork::InitSocket()
{
//	WSACleanup();
	WORD Version;
	WSADATA wsaData;
	
	Version = MAKEWORD(2, 2);
	WSAStartup(Version, &wsaData);

}
void CNetwork::ReleaseSocket()
{
	if( WSACleanup() == SOCKET_ERROR )
	{
		__debugbreak();
	}

}
CNetwork::CNetwork(DWORD dwMaxConnectionNum)
{
	InitSocket();
	m_socketListen = INVALID_SOCKET;	
	m_dwConnectionNum = 0;
	m_dwMaxConnectionNum = 30;
	m_wPort = 0;
	m_dwNextSerial = 0;
	memset(&m_sckadrAdress,0,sizeof(sockaddr_in));
	m_pIndexCreator = new CIndexCreator;
	m_pIndexCreator->Initialize(30);

	// Indexes run from 1 to m_dwMaxConnectionNum (CIndexCreator), so the table needs one entry
	// more; the last index was written past its end.
	m_ppConnectionTable = new CConnection*[m_dwMaxConnectionNum+1];
	memset(m_ppConnectionTable,0,sizeof(CConnection*)*(m_dwMaxConnectionNum+1));
	StartWorkerThread();

	
}
BOOL CNetwork::Send(DWORD dwConnectionIndex,char* msg,DWORD length)
{
	BOOL	bResult = FALSE;

	CConnection* con = GetConnection(dwConnectionIndex);

	if (!con)
	{
//		printf("Error : Invalid ConnectionIndex\n");
		goto lb_return;
	}
	
	bResult = con->Send(msg,length);

lb_return:
	return bResult;

}
void CNetwork::CompulsiveDisconnect(DWORD dwIndex)
{
	IEPostDisconnectEvent(dwIndex);
}
BOOL CNetwork::StartServer(char* ip,WORD port)
{
	m_socketListen = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

	if(m_socketListen == INVALID_SOCKET )
	{
//		MessageBox(GetActiveWindow(),"Fail to create socket","Error",MB_OK);
		return FALSE;
	}

#ifndef _WIN32
	// As 4DyuchiNET does: Windows lets a listening socket bind a port whose old connections wait
	// out TIME_WAIT; Linux and macOS need SO_REUSEADDR for that.
	int reuse = 1;
	setsockopt(m_socketListen, SOL_SOCKET, SO_REUSEADDR, (char*)&reuse, sizeof(reuse));
#endif

	m_sckadrAdress.sin_family = AF_INET;
	m_sckadrAdress.sin_port = htons(port);
	
	m_sckadrAdress.sin_addr.s_addr = inet_addr(ip);
	//m_sckadrAdress.sin_addr.s_addr = htons(INADDR_ANY);
	if(bind(m_socketListen, (struct sockaddr *)&m_sckadrAdress, sizeof(m_sckadrAdress)) < 0) 
	{
//		char txt[256];
//		memset(txt,0,256);
//		wsprintf(txt,"Fail to socket bind with port %d",port);
//		MessageBox(GetActiveWindow(),txt,"Error",MB_OK);
		closesocket(m_socketListen);
		m_socketListen = INVALID_SOCKET;
		return FALSE;
	}
	
	if(listen(m_socketListen, DEFAULT_QUEUE_NUM) == INVALID_SOCKET) 
	{
//		MessageBox(GetActiveWindow(),"Socket Listen Fail","Error",MB_OK);
		closesocket(m_socketListen);
		m_socketListen = INVALID_SOCKET;
		
		return FALSE;
	}

	StartAcceptThread(m_socketListen);
	// start accept thread

	return TRUE;
}



void CNetwork::CloseAllConnection()
{

	for (DWORD i=0; i<=m_dwMaxConnectionNum; i++)
	{
		if (m_ppConnectionTable[i])
			CloseConnection(i);
	}
}


void CNetwork::CloseConnection(DWORD dwIndex)
{
	if (dwIndex > m_dwMaxConnectionNum)
		return;

	if (m_ppConnectionTable[dwIndex])
	{
		// The I/O thread ignores what is still to complete on the socket from now on.
		IERemoveConnection(dwIndex);

		m_ppConnectionTable[dwIndex]->CloseSocket();
		delete m_ppConnectionTable[dwIndex];
		m_ppConnectionTable[dwIndex]= NULL;
		
		m_dwConnectionNum--;

		ICFreeIndex(m_pIndexCreator,dwIndex);
	}
}

DWORD CNetwork::AddConnection(SOCKET s)
{
	DWORD			dwBytes = 0;
	tcp_keepalive	keep_alive;
	BOOL			alive = TRUE;
	DWORD			dwIndex = 0;
	CConnection*	pCon = NULL;

	OVL_INFO		ovlInfo;
			
	if (m_dwConnectionNum >=m_dwMaxConnectionNum)
		goto lb_return;

	dwIndex = ICAllocIndex(m_pIndexCreator);
	if (!dwIndex)
		goto lb_return;


	
	 pCon = new CConnection;
	 if (!pCon->Initialize(dwIndex,s,DEFAULT_BUFFER_SIZE))
	 {
		delete pCon;
		pCon = NULL;
		ICFreeIndex(m_pIndexCreator,dwIndex);
		dwIndex = 0;
		goto lb_return;
	 }

	// keep alive segment ¼¼ÆÃ
	setsockopt(s,SOL_SOCKET,SO_KEEPALIVE,(char*)&alive,4);

	keep_alive.onoff = 1;
	keep_alive.keepalivetime = 3000;
	keep_alive.keepaliveinterval = 1000;

	WSAIoctl(s,SIO_KEEPALIVE_VALS,(void*)&keep_alive,sizeof(keep_alive),(void*)&keep_alive,sizeof(keep_alive),
		&dwBytes,NULL,NULL);

	ovlInfo.m_pOvlWrite = pCon->GetOverlappedSend();
	ovlInfo.m_pOvlRead = pCon->GetOverlappedRecv();
	ovlInfo.m_dwIndex = pCon->GetIndex();
	ovlInfo.m_socket = pCon->GetSocket();
	ovlInfo.m_dwFlag = NULL;
	ovlInfo.m_dwSerial = ++m_dwNextSerial;
	if (!IEAddConnection(&ovlInfo))
	{
		delete pCon;	// closes the socket
		pCon = NULL;
		ICFreeIndex(m_pIndexCreator,dwIndex);
		dwIndex = 0;
		goto lb_return;
	}

	m_ppConnectionTable[dwIndex] = pCon;
	m_dwConnectionNum++;

lb_return:
	return dwIndex;

}
BOOL CNetwork::PrepareRead(DWORD	dwIndex)
{
	CConnection* pCon = GetConnection(dwIndex);
	if (pCon)
	{
		return pCon->PrepareRead();
	}
	return FALSE;
}
CConnection* CNetwork::GetConnection(DWORD dwConnectionIndex)
{
	if (dwConnectionIndex > m_dwMaxConnectionNum)
		return NULL;

	return m_ppConnectionTable[dwConnectionIndex];
}
DWORD CNetwork::ConnectToServer(char* szIP,WORD port)
{
	sockaddr_in addr;
	SOCKET csock;
	DWORD	dwIndex;

	

	csock = socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
	
	if(csock == INVALID_SOCKET )
	{
//		MessageBox(GetActiveWindow(),"Fail to create socket","Error",MB_OK);
		return NULL;
	}

	addr.sin_family = AF_INET;
	addr.sin_port   = htons(port);
	addr.sin_addr.s_addr = inet_addr(szIP);

	// Not a dotted IPv4 address: look it up as a host name (IPv4 only).
	if(INADDR_NONE == addr.sin_addr.s_addr)
	{
		addrinfo hints = {0};
		hints.ai_family = AF_INET;
		hints.ai_socktype = SOCK_STREAM;
		hints.ai_protocol = IPPROTO_TCP;

		addrinfo* result = NULL;

		if(0 != getaddrinfo(szIP, NULL, &hints, &result) || NULL == result)
		{
			closesocket(csock);
			return NULL;
		}

		addr.sin_addr = ((sockaddr_in*)result->ai_addr)->sin_addr;
		freeaddrinfo(result);
	}
	
	if(connect(csock, (LPSOCKADDR)&addr, sizeof(addr)) < 0)
	{
//		MessageBox(GetActiveWindow(),"Fail to connect","Error",MB_OK);
	
		closesocket(csock);
		csock = 0;
		return NULL;
	}
	dwIndex = AddConnection(csock);

	if (dwIndex && !PrepareRead(dwIndex))
	{
		CloseConnection(dwIndex);
		dwIndex = 0;
	}

	return dwIndex;
}

CNetwork::~CNetwork()
{	
	if( !_CrtCheckMemory() )
	{
		__debugbreak();
	}
	if (m_socketListen != INVALID_SOCKET)
		closesocket(m_socketListen);

	EndAcceptThread();
	
	// The connections first: their sockets are attached to the I/O thread's completion port.
	CloseAllConnection();
	EndWorkerThread();

	if( !_CrtCheckMemory() )
	{
		__debugbreak();
	}
	
	if (m_ppConnectionTable)
	{
		delete [] m_ppConnectionTable;
		m_ppConnectionTable = NULL;
	}

	if (m_pIndexCreator)
	{
		delete m_pIndexCreator;
		m_pIndexCreator = NULL;
	}
	if( !_CrtCheckMemory() )
	{
		__debugbreak();
	}

	ReleaseSocket();
	ReleaseMsgQue();

	if( !_CrtCheckMemory() )
	{
		__debugbreak();
	}

}

DWORD CNetwork::GetConnectionIndex(CConnection* pCon)
{
	return pCon ? pCon->GetIndex() : 0;
}