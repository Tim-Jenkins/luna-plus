// The functions in 4DyuchiGXGeometry that were written in inline assembly, each with a C version
// (#84, docs/64-bit.md). They're in their own file so tools/asm-compare/GeometryCompare.cpp can
// build them without the rest of the library.
#pragma once

#include <windows.h>

class CoGeometry;

// Each byte of *pdwResult is the AND of the bytes of the two colours. (The name says multiply; the
// multiply in the assembly was commented out.)
void __stdcall MultipyColor(DWORD* pdwResult,DWORD dwColor1,DWORD dwColor2);

// Calls a render queue item's function, a BOOL __stdcall (CoGeometry*, item*), as
// CoGeometry::EndRender does for each item. Its result is ignored.
void CallRenderFunc(void* pFunc,CoGeometry* pGeometry,char* pItem);
