// The functions in 4DYUCHIGX_RENDER that were written in inline assembly, each with a C version
// (#84, docs/64-bit.md). They're in their own file so tools/asm-compare/RenderCompare.cpp can
// build them without the rest of the renderer.
#pragma once

#include <windows.h>
#include <stddef.h>	// offsetof, for QSortCacheItems' callers

// The old GDI font cache's hash key (FontHash.cpp, removed in #89; named apart from 4DyuchiGXGFunc's
// CreateKey, which the renderer also links): the bytes of pData ORed together as an odd byte, then a WORD, then a DWORD
// (see render_asm.cpp for exactly which), modulo dwBucketNum.
DWORD __stdcall FontHashKey(void* pData,DWORD dwSize,DWORD dwBucketNum);

// Copies a 16-bit text image into a locked texture, flipping it upside down (the source's last
// row becomes the destination's first). Each pixel gets the top (alpha) bit set, except 0, which
// stays 0 (transparent). iWidth and iHeight must be above 0.
void CopyTextImage(char* pDest,int iDestPitch,char* pSrc,int iWidth,int iHeight);

// Sorts an array of pointers to cache items by the int at dwCmpOffset in each item, ascending
// (CIBCache and CVBCache use it to find their least recently used items). A quick sort, not a
// stable one: items with the same value come out in the order the assembly put them.
void __stdcall QSortCacheItems(void** ppArray,DWORD dwNum,DWORD dwCmpOffset);
