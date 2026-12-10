#pragma once

// All game text is in one code page: string literals in the source, data files, and names and
// chat sent between client and servers. That is 949 (Korean) unless launcher.sav names another.
// Treat text by this code page, never Windows' own, so the game works the same on any Windows
// language and under Wine (#8, docs/adr/0002-game-text-code-page.md).

// The game's code page.
UINT GetGameCodePage();

// Sets the game's code page, and the C runtime's multibyte code page with it, so the _mbs and
// _tcs functions follow it too. Ignores a code page Windows doesn't support.
BOOL SetGameCodePage(UINT codePage);

// Use these instead of IsDBCSLeadByte, CharNext and CharPrev, which follow Windows' code page.
BOOL IsGameLeadByte(BYTE c);
LPSTR GameCharNext(LPCSTR p);
LPSTR GameCharPrev(LPCSTR start, LPCSTR p);
