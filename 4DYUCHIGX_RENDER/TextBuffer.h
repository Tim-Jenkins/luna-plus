//--------------------------------------------------
//	TextBuffer.h
//	[8/27/2009 LeHide]
//
//	
//
//	Version		:	1.0.2009827
//--------------------------------------------------

#pragma once


#include <d3dx9.h>
#include "../4DyuchiGRX_Common/IRenderer.h"
#include "VariableBuffer.h"
#include "../4DyuchiGXGFunc/global.h"

class CoD3DDevice;

struct FONT_ITEM
{
	DWORD				dwItemSize;
	IDIFontObject*		pFont;
	DWORD				dwLen;
	RECT				rect;
	DWORD				dwColor;
	CHAR_CODE_TYPE		type;
	DWORD				dwFlag;
	TCHAR				pStr[1];
};

// The string starts here: 40 bytes in a 32-bit build, 48 in a 64-bit one (pFont is 8 bytes and
// aligned). It was a hardcoded 40, so in the 64-bit build each item ran 8 bytes into the next
// one, whose header then overwrote part of the string (#84).
#define FONT_ITEM_HEADER_SIZE	offsetof(FONT_ITEM,pStr)
#if !defined(_WIN64) && !defined(__LP64__)
static_assert(FONT_ITEM_HEADER_SIZE == 40, "FONT_ITEM header changed");
#endif
class CTextBuffer
{
	CVariableBuffer		m_Buffer;
	DWORD				m_dwCurrentItemNum;

	LPD3DXSPRITE        m_pSprite;
	LPD3DXSPRITE        m_pSpriteTemp;

public:
	BOOL				Initialize(DWORD dwMaxBufferSize,CoD3DDevice* pRenderer);
	BOOL				PushTextItem(DPCQ_HANDLE pDPCQ,IDIFontObject* pFont,TCHAR* str,DWORD dwLen,RECT* pRect,DWORD dwColor,CHAR_CODE_TYPE type,int iZOrder,DWORD dwFlag);
	void				Process();
	BOOL				Render(FONT_ITEM* pFontItem);
	void				Clear() {m_Buffer.Clear();}

	void	__stdcall	OnLostDevice();
	void	__stdcall	Reset();

	CTextBuffer();
	~CTextBuffer();
};


