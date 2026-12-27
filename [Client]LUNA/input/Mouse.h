// Mouse.h: interface for the CMouse class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_MOUSE_H__6F329A10_CF6A_4820_88D7_E4DAA766BCED__INCLUDED_)
#define AFX_MOUSE_H__6F329A10_CF6A_4820_88D7_E4DAA766BCED__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000



struct sMOUSEINFO
{
	int nX;
	int nY;
	int nEvent;
	int nKey;
};


//que¸¦ yhlibrary·Î?
#define MAX_QUESIZE 32

enum eMouseEvent
{
	eME_LDOWN,
	eME_RDOWN,
	eME_MDOWN,
	eME_LUP,
	eME_RUP,
	eME_MUP,
	eME_LDBL,
	eME_RDBL,
	eME_MDBL,
	eME_COUNT,
};

// The keys held with a mouse event (sMOUSEINFO::nKey), as Win32's MK_CONTROL and MK_SHIFT were.
enum eMouseKey
{
	eMK_CONTROL	= 0x01,
	eMK_SHIFT	= 0x02,
};

// What one notch of the wheel gives (GetWheel), as Win32's WHEEL_DELTA.
#define MOUSE_WHEEL_DELTA 120




class CMouse  
{
//que
	//sMOUSEINFO*	m_pMouseInfo;
	sMOUSEINFO	m_pMouseInfo[ MAX_QUESIZE ];
	sMOUSEINFO	m_CurMouseInfo;
	int			m_nHead;
	int			m_nTail;
	int			m_nQueSize;
//	
	BOOL		m_bMouseEvent[eME_COUNT];

	BOOL		m_bLBtnPress;
	BOOL		m_bRBtnPress;
	BOOL		m_bMBtnPress;
	BOOL		m_bLBtnDrag;
	BOOL		m_bRBtnDrag;
	BOOL		m_bMBtnDrag;

	int			m_nMouseX;
	int			m_nMouseY;
	int			m_nMouseOldX;
	int			m_nMouseOldY;
	int			m_nMouseEventX;
	int			m_nMouseEventY;

	int			m_nMouseAxisX;
	int			m_nMouseAxisY;

	int			m_nWheelMsg;
	int			m_nWheel;

	int			m_nCombineKey;

	// The cursor's position, from the window's events.
	int			m_nCursorX;
	int			m_nCursorY;

protected:

	void RecordMouseEvent( int nEvent, int nX, int nY, int nKey );
	void ParseCurMouseEvent( sMOUSEINFO* pMouseInfo );
	BOOL PushMouseInfo( sMOUSEINFO* pIn );
	BOOL PopMouseInfo( sMOUSEINFO* pOut );


public:
	CMouse();
	virtual ~CMouse();

	void Init();
	void Release();

	// The SDL window's mouse events (#85), in the game's pixels. nClicks is SDL's click count: the
	// second press of a double click is a double click, as the Win32 window class (CS_DBLCLKS)
	// gave it, not a press.
	void OnButtonEvent( int nButton, BOOL bDown, int nClicks, int nX, int nY, int nKey );
	void OnMotion( int nX, int nY );
	void OnWheel( int nDelta );
	void GetNextMouseEvent();
	BOOL IsEmptyMouseEvent() { return m_nTail == m_nHead ? TRUE : FALSE; }

//Inline
	int		GetMouseX()				{ return m_nMouseX;					}
	int		GetMouseY()				{ return m_nMouseY;					}
	BOOL	LButtonDown()			{ return m_bMouseEvent[eME_LDOWN];	}
	BOOL	RButtonDown()			{ return m_bMouseEvent[eME_RDOWN];	}
	BOOL	MButtonDown()			{ return m_bMouseEvent[eME_MDOWN];	}
	BOOL	LButtonUp()				{ return m_bMouseEvent[eME_LUP];	}
	BOOL	RButtonUp()				{ return m_bMouseEvent[eME_RUP];	}
	BOOL	MButtonUp()				{ return m_bMouseEvent[eME_MUP];	}
	BOOL	LButtonDoubleClick()	{ return m_bMouseEvent[eME_LDBL];	}
	BOOL	RButtonDoubleClick()	{ return m_bMouseEvent[eME_RDBL];	}
	BOOL	MButtonDoubleClick()	{ return m_bMouseEvent[eME_MDBL];	}
	int		GetMouseEventX()		{ return m_nMouseEventX;			}
	int		GetMouseEventY()		{ return m_nMouseEventY;			}
	int		GetMouseAxisX()			{ return m_nMouseAxisX;				}
	int		GetMouseAxisY()			{ return m_nMouseAxisY;				}
	BOOL	LButtonPressed()		{ return m_bLBtnPress;				}
	BOOL	RButtonPressed()		{ return m_bRBtnPress;				}
	BOOL	MButtonPressed()		{ return m_bMBtnPress;				}
	BOOL	LButtonDrag()			{ return m_bLBtnDrag;				}
	BOOL	RButtonDrag()			{ return m_bRBtnDrag;				}
	BOOL	MButtonDrag()			{ return m_bMBtnDrag;				}
	int		GetWheel()				{ return m_nWheel;					}

//	keyboard¿¡¼­ ¾ò¾î¿Ã¼öµµ ÀÖÀ¸³ª ¸¶¿ì½º¿Í ¿¬µ¿ÇÏ¿© Á¤È®ÇÑ Å¸ÀÌ¹ÖÀÌ ¿ä±¸µÇ¸é ¾Æ·¡ ÇÔ¼ö¸¦ »ç¿ëÇÏ½Ã¿À.
	BOOL	ControlPressed()		{ return m_nCombineKey & eMK_CONTROL; }
	BOOL	ShiftPressed()			{ return m_nCombineKey & eMK_SHIFT;	}
};


#endif // !defined(AFX_MOUSE_H__6F329A10_CF6A_4820_88D7_E4DAA766BCED__INCLUDED_)
