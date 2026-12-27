// Mouse.cpp: implementation of the CMouse class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "Mouse.h"
#include "../ClientWindow.h"


//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CMouse::CMouse()
{
	//m_pMouseInfo	= NULL;
	m_nWheelMsg		= 0;
}

CMouse::~CMouse()
{

}

//init들어오기전에 마우스 이벤트가 나올수 있다. 고치잣! confirm
void CMouse::Init()
{
//Init que	
	//m_pMouseInfo	= new sMOUSEINFO[MAX_QUESIZE];
	m_nHead = 0;
	m_nTail = 0;
//

//Init Mouse
	float x = 0;
	float y = 0;
	SDL_GetMouseState( &x, &y );
	ClientWindow::ToPixels( x, y, m_nCursorX, m_nCursorY );
	m_nMouseOldX = m_nMouseX = m_nCursorX;
	m_nMouseOldY = m_nMouseY = m_nCursorY;
	m_nMouseEventX = 0;
	m_nMouseEventY = 0;

	m_nWheelMsg		= 0;
	m_nCombineKey	= 0;
//
}

void CMouse::Release()
{
	// 오류임: 배열을 그냥 지우고 있음
	//SAFE_DELETE( m_pMouseInfo );
}

void CMouse::OnButtonEvent( int nButton, BOOL bDown, int nClicks, int nX, int nY, int nKey )
{
	int nEvent = -1;
	const BOOL bDouble = bDown && nClicks > 0 && nClicks % 2 == 0;

	switch( nButton )
	{
	case SDL_BUTTON_LEFT:	nEvent = bDown ? ( bDouble ? eME_LDBL : eME_LDOWN ) : eME_LUP;	break;
	case SDL_BUTTON_RIGHT:	nEvent = bDown ? ( bDouble ? eME_RDBL : eME_RDOWN ) : eME_RUP;	break;
	case SDL_BUTTON_MIDDLE:	nEvent = bDown ? ( bDouble ? eME_MDBL : eME_MDOWN ) : eME_MUP;	break;
	default:				return;
	}

	// SDL captures the mouse while a button is down (SetCapture before #85).
	m_nCursorX = nX;
	m_nCursorY = nY;
	RecordMouseEvent( nEvent, nX, nY, nKey );
}

void CMouse::OnMotion( int nX, int nY )
{
	m_nCursorX = nX;
	m_nCursorY = nY;
}

void CMouse::OnWheel( int nDelta )
{
	// The last notch counts, as with WM_MOUSEWHEEL.
	m_nWheelMsg = nDelta;
}

void CMouse::RecordMouseEvent( int nEvent, int nX, int nY, int nKey )
{
	sMOUSEINFO MouseInfo;

	MouseInfo.nEvent	= nEvent;
	MouseInfo.nX		= nX;
	MouseInfo.nY		= nY;
	MouseInfo.nKey		= nKey;

	PushMouseInfo( &MouseInfo );
}



void CMouse::GetNextMouseEvent()
{
	m_nMouseX	= m_nCursorX;
	m_nMouseY	= m_nCursorY;

	m_nMouseAxisX	= m_nMouseOldX - m_nMouseX;
	m_nMouseAxisY	= m_nMouseOldY - m_nMouseY;

	m_nMouseOldX	= m_nMouseX;
	m_nMouseOldY	= m_nMouseY;

	m_nWheel		= m_nWheelMsg;
	m_nWheelMsg		= 0;

	for( int i = 0 ; i < eME_COUNT ; ++i )
		m_bMouseEvent[i] = FALSE;

	sMOUSEINFO MouseInfo;
	if( PopMouseInfo( &MouseInfo ) == TRUE )
	{
		ParseCurMouseEvent( &MouseInfo );
	}

	if( m_nMouseAxisX || m_nMouseAxisY )
	{
		if( LButtonPressed() )
			m_bLBtnDrag = TRUE;
		if( RButtonPressed() )	m_bRBtnDrag = TRUE;
		if( MButtonPressed() )	m_bMBtnDrag = TRUE;
	}
}

void CMouse::ParseCurMouseEvent( sMOUSEINFO* pMouseInfo )
{
	m_bMouseEvent[pMouseInfo->nEvent] = TRUE;
	
	switch( pMouseInfo->nEvent )
	{
	case eME_LDOWN:		m_bLBtnPress	= TRUE;		break;
	case eME_RDOWN:		m_bRBtnPress	= TRUE;		break;
	case eME_MDOWN:		m_bMBtnPress	= TRUE;		break;
	case eME_LUP:		m_bLBtnPress	= FALSE;	m_bLBtnDrag = FALSE;	break;
	case eME_RUP:		m_bRBtnPress	= FALSE;	m_bRBtnDrag = FALSE;	break;
	case eME_MUP:		m_bMBtnPress	= FALSE;	m_bMBtnDrag = FALSE;	break;
	case eME_LDBL:		break;
	case eME_RDBL:		break;
	case eME_MDBL:		break;
	}

	m_nMouseEventX	= pMouseInfo->nX;
	m_nMouseEventY	= pMouseInfo->nY;
	m_nCombineKey	= pMouseInfo->nKey;
}

BOOL CMouse::PushMouseInfo( sMOUSEINFO* pIn )
{
	int nTail = ( m_nTail + 1 ) % MAX_QUESIZE;

	if( nTail == m_nHead ) return FALSE;

	m_pMouseInfo[m_nTail] = *pIn;
	m_nTail = nTail;

	return TRUE;
}

BOOL CMouse::PopMouseInfo( sMOUSEINFO* pOut )
{
	if( m_nTail == m_nHead ) return FALSE;

	*pOut = m_pMouseInfo[m_nHead];

	m_nHead = ( m_nHead + 1 ) % MAX_QUESIZE;

	return TRUE;
}
