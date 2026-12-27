// cIMEWnd.h: interface for the cIMEWnd class.
//
// Takes the window's keys and text to the edit box that has the focus (the docked cIMEex). Until
// #85 it read the Win32 messages (WM_KEYDOWN, WM_CHAR, the WM_IME_* ones); it now takes the SDL
// window's key and text input events. Text is ASCII only: the client is English only.
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_CIMEWND_H__73C6ABA6_B6AB_41DB_B801_31DFB4DF7A99__INCLUDED_)
#define AFX_CIMEWND_H__73C6ABA6_B6AB_41DB_B801_31DFB4DF7A99__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#define CIMEWND	USINGTON(cIMEWnd)

class cIMEex;

class cIMEWnd  
{
public:
	cIMEWnd();
	virtual ~cIMEWnd();

	// A key going down, auto-repeat included (KEY_*), and text typed (UTF-8). Both do nothing
	// unless an edit box has the focus.
	void OnKeyDown( DWORD dwKey );
	void OnText( const char* text );

	void SetDockingEx(cIMEex * box, BOOL bDock);
	BOOL IsDocking() { return m_pDockingEx ? TRUE : FALSE; }
	cIMEex* GetDockingEx() { return m_pDockingEx; }

private:
	void InsertChar( char c );
	void Paste();

	cIMEex*	m_pDockingEx;
};

EXTERNGLOBALTON(cIMEWnd);

#endif // !defined(AFX_CIMEWND_H__73C6ABA6_B6AB_41DB_B801_31DFB4DF7A99__INCLUDED_)
