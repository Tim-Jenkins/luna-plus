#include "stdafx.h"
#include "GameCodePage.h"
#include <mbctype.h>

// Run the default below before the program's own global constructors, some of which read text.
#pragma warning(disable: 4073)
#pragma init_seg(lib)

namespace
{
	UINT gameCodePage = 949;

	// Before any other global constructor reads text: the C runtime starts on Windows' code page.
	struct ApplyDefaultCodePage
	{
		ApplyDefaultCodePage()
		{
			_setmbcp(gameCodePage);
		}
	} applyDefaultCodePage;
}

UINT GetGameCodePage()
{
	return gameCodePage;
}

BOOL SetGameCodePage(UINT codePage)
{
	if(! IsValidCodePage(codePage))
	{
		return FALSE;
	}

	gameCodePage = codePage;
	_setmbcp(int(codePage));
	return TRUE;
}

BOOL IsGameLeadByte(BYTE c)
{
	return IsDBCSLeadByteEx(gameCodePage, c);
}

LPSTR GameCharNext(LPCSTR p)
{
	return CharNextExA(WORD(gameCodePage), p, 0);
}

LPSTR GameCharPrev(LPCSTR start, LPCSTR p)
{
	return CharPrevExA(WORD(gameCodePage), start, p, 0);
}
