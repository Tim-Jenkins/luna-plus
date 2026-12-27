// The functions in 4DYUCHIGXEXECUTIVE that were written in inline assembly, each with a C version
// (#84, docs/64-bit.md). They're in their own file so tools/asm-compare/ExecutiveCompare.cpp can
// build them without the rest of the library.
#pragma once

// GX objects, lights and decals come from memory pools, not new, so they have no vtable until
// this copies the first pointer of a dummy made with new (its vtable pointer) into one.
void CopyVTable(void* pDest,void* pSrc);
