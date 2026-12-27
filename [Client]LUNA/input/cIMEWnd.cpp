// cIMEWnd.cpp: implementation of the cIMEWnd class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "cIMEWnd.h"
#include "Keyboard.h"
#include "../Interface/cEditBox.h"
#include "../cIMEex.h"
#include "../Interface/cWindowManager.h"
#include "../ClientWindow.h"

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

GLOBALTON(cIMEWnd);

cIMEWnd::cIMEWnd()
{
	m_pDockingEx = NULL;
}

cIMEWnd::~cIMEWnd()
{

}

void cIMEWnd::SetDockingEx(cIMEex * box, BOOL bDock )
{
	if( bDock )
	{
		m_pDockingEx = box;

		// Keys go to the game window, not a web page it shows (cBrowser).
		ClientWindow::TakeKeyboardFocus();
	}
	else
	{
		if( box == m_pDockingEx )
			m_pDockingEx = NULL;
	}
}

void cIMEWnd::OnKeyDown( DWORD dwKey )
{
	if( ! m_pDockingEx )
		return;

	switch( dwKey )
	{
	case KEY_LEFT:
		if( m_pDockingEx->GetValidCheckMethod() != VCM_NUMBER )
			m_pDockingEx->CaretMoveLeft();
		break;

	case KEY_RIGHT:
		m_pDockingEx->CaretMoveRight();
		break;

	case KEY_UP:
		m_pDockingEx->CaretMoveUp();
		break;

	case KEY_DOWN:
		m_pDockingEx->CaretMoveDown();
		break;

	case KEY_HOME:
		if( m_pDockingEx->GetValidCheckMethod() != VCM_NUMBER )
			m_pDockingEx->CaretMoveHome();
		break;

	case KEY_END:
		m_pDockingEx->CaretMoveEnd();
		break;

	case KEY_RETURN:
	case KEY_PADENTER:
		{
			m_pDockingEx->Enter();

			if( m_pDockingEx && m_pDockingEx->GetParentEdit() )
				m_pDockingEx->GetParentEdit()->ExcuteCBFunc( WE_RETURN );
		}
		break;

	case KEY_DELETE:
		m_pDockingEx->DeleteAfter();
		break;

	case KEY_BACK:
		m_pDockingEx->DeleteBefore();
		break;

	case KEY_TAB:
		WINDOWMGR->SetNextEditFocus();
		break;

#ifndef _TL_LOCAL_
	case KEY_V:
		// Ctrl+V pastes (Cmd+V on macOS).
		if( SDL_GetModState() & ( SDL_KMOD_CTRL | SDL_KMOD_GUI ) )
			Paste();
		break;
#endif
	}
}

void cIMEWnd::OnText( const char* text )
{
	if( ! m_pDockingEx )
		return;

	// English only: characters outside ASCII are left out.
	for( const unsigned char* p = (const unsigned char*)text; *p; ++p )
	{
		if( *p >= 0x20 && *p < 0x7F )
			InsertChar( char( *p ) );

		// The edit box's callbacks can take the focus away.
		if( ! m_pDockingEx )
			return;
	}
}

// One single-byte character, as WM_CHAR gave it.
void cIMEWnd::InsertChar( char c )
{
	char szChar[2] = { c, 0 };

	if( m_pDockingEx->IsValidChar( (unsigned char*)szChar ) )
		m_pDockingEx->Insert( szChar );

	m_pDockingEx->SetCompositing( FALSE );

	if( m_pDockingEx->IsChanged() )
	{
		m_pDockingEx->CheckAfterChange();
	}
}

void cIMEWnd::Paste()
{
	char* clipboard = SDL_GetClipboardText();
	if( ! clipboard )
		return;

	// The clipboard is UTF-8: keep its ASCII, as OnText does.
	char* end = clipboard;
	for( const unsigned char* p = (const unsigned char*)clipboard; *p; ++p )
	{
		if( *p >= 0x20 && *p < 0x7F )
			*end++ = char( *p );
	}
	*end = 0;

	if( *clipboard )
		m_pDockingEx->Paste( clipboard );

	SDL_free( clipboard );
}
