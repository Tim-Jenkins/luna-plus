// The functions in 4DyuchiFileStorage that were written in inline assembly, each with a C version
// (#84, docs/64-bit.md), and the text scanning they use. They're in their own file so
// tools/asm-compare/StorageCompare.cpp can build them without the rest of the library.
#pragma once

#include <windows.h>
#include <stdio.h>
#include <stdarg.h>

// The end of the pack file entry SScanf is reading.
extern char*	g_pMemLast;

// TRUE for 0, space and 0x09 to 0x0d (tab to carriage return), looking at the low byte of c.
BOOL IsSpace(int c);

// sscanf for a file in a pack file, up to g_pMemLast. Handles only %s, %f, %d, %u and %x, each
// reading one word. Returns how many bytes it read, not how many fields.
int __cdecl SScanf(char* pMem,char* szFormat, ...);

// What CoStorage::FSScanf does with its arguments: calls SScanf on the pack file memory at
// pFilePtr (bFromPack) or fscanf on the FILE* pFilePtr, with the arguments in argptr. Returns
// EOF without calling either if szFormat has no %.
int ScanWithArgs(BOOL bFromPack,void* pFilePtr,char* szFormat,va_list argptr);
