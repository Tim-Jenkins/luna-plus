// MouseCursor.h: interface for the CMouseCursor class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_MOUSECURSOR_H__59181BEB_8F90_4C69_BC7C_A4B386585E29__INCLUDED_)
#define AFX_MOUSECURSOR_H__59181BEB_8F90_4C69_BC7C_A4B386585E29__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#define __SYSTEMCURSOR__

enum eCURSOR
{
	eCURSOR_DEFAULT,
	eCURSOR_ATTACK,
	eCURSOR_ITEMSELECT,
	eCURSOR_ITEMDRAGGING,
	eCURSOR_DEALER,//	eCURSOR_ONOBJECT,
	eCURSOR_CANTMOVE,
	eCURSOR_DEFAULTCHEAT,
	eCURSOR_HOUSING_CANNOT_INSTALL,
	eCURSOR_VEHICLE,
	eCURSOR_HOUSING_ACTION_FURNITURE,

//	eCURSOR_ONGROUND,
//	eCURSOR_CARET,
	eCURSOR_MAX,
};

#define CURSOR USINGTON(CMouseCursor)

class CMouseCursor  
{

	// SDL cursors made from the game's .cur files (#85): SDL sets the window's cursor itself.
	SDL_Cursor* m_hCursor[eCURSOR_MAX];
	eCURSOR m_curCursor;

	BOOL	m_bActive;

	BOOL	m_bCheatCursor;

public:

//	//MAKESINGLETON(CMouseCursor)
	CMouseCursor();
	virtual ~CMouseCursor();

	void Init();
	void Release();
	
	void Process();
	
	void SetCursor(eCURSOR cursor);
	eCURSOR GetCursor() { return m_curCursor; }
	
	void SetActive( BOOL bActive );

	void SetCheatMode( BOOL bCheatMode );
};

EXTERNGLOBALTON(CMouseCursor)

#endif // !defined(AFX_MOUSECURSOR_H__59181BEB_8F90_4C69_BC7C_A4B386585E29__INCLUDED_)
