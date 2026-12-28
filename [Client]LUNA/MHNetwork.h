// MHNetwork.h: interface for the CMHNetwork class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_MHNETWORK_H__E93C75BD_70FA_4330_B63C_2B5A6A57132A__INCLUDED_)
#define AFX_MHNETWORK_H__E93C75BD_70FA_4330_B63C_2B5A6A57132A__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include "../[Lib]BaseNetwork/BaseNetworkInterface.h"
#include "Crypt.h"
class CGameState;

#define NETWORK USINGTON(CMHNetwork)

// Declared here too: standard C++ finds a function first declared as a friend only through its
// arguments, so the code that passes it as a callback needs this declaration (#89).
void OnCon(DWORD dwConIndex);
void OnDisCon(DWORD dwConIndex);
void OnRecv(DWORD dwConIndex,char* pMsg,DWORD msglen);

class CMHNetwork  
{
public:
	BOOL m_bDisconnecting;
private:
	CGameState* m_pCurState;

	ISC_BaseNetwork* m_pBaseNetwork;
	DWORD m_ConnectionIndex;
	
	BYTE m_CheckSum;
	CCrypt m_crypt;

	DWORD m_RecvedDataSize;		// 메세지를 얼마나 받는지 태스트 하기 위해서
	DWORD m_RecvCount;

#ifdef _DEBUG
	DWORD m_MsgIn[MP_MAX];
	DWORD m_MsgOut[MP_MAX];
	void AddMsgIn(BYTE Category,DWORD length)	{	m_MsgIn[Category] += length;	}
	void AddMsgOut(BYTE Category,DWORD length)	{	m_MsgOut[Category] += length;	}
public:
	DWORD GetMsgIn(BYTE Category)	{	return m_MsgIn[Category];	}
	DWORD GetMsgOut(BYTE Category)	{	return m_MsgOut[Category];	}
	DWORD GetTotalMsgIn()
	{
		DWORD total = 0;
		for(int n=0;n<MP_MAX;++n)
			total += m_MsgIn[n];
		return total;
	}
	DWORD GetTotalMsgOut()
	{
		DWORD total = 0;
		for(int n=0;n<MP_MAX;++n)
			total += m_MsgIn[n];
		return total;
	}
#endif

public:
//	//MAKESINGLETON(CMHNetwork);

	CMHNetwork();
	virtual ~CMHNetwork();
	
	BOOL Init();
	void Release();
	// Handles what has arrived from the server since the last call: the main loop calls it once
	// a frame (#87).
	void Process();

	BOOL ConnectToServer(char* ip,WORD port);
	void Disconnect();

	void SetCurState(CGameState* pState);
	
	void Send(MSGROOT* pMsg,int MsgLen);

	BOOL IsConnected()	{	return m_ConnectionIndex ? TRUE : FALSE;	}
	
	void SetCheckSum(BYTE CS)	{	m_CheckSum = CS;	}
	void SetKey( HselInit eninit, HselInit deinit ) {	m_crypt.Init(eninit, deinit); }
	void ReleaseKey()	{ m_crypt.Release(); }


	friend void OnCon(DWORD dwConIndex);
	friend void OnDisCon(DWORD dwConIndex);
	friend void OnRecv(DWORD dwConIndex,char* pMsg,DWORD msglen);
};

EXTERNGLOBALTON(CMHNetwork)
#endif // !defined(AFX_MHNETWORK_H__E93C75BD_70FA_4330_B63C_2B5A6A57132A__INCLUDED_)
