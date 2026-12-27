// The functions in [Lib]BaseNetwork that were written in inline assembly and aren't in
// create_index.cpp, each with a C version (#84, docs/64-bit.md). They're in their own file so
// tools/asm-compare/BaseNetworkCompare.cpp can build them without the rest of the library.
#pragma once

// The spin lock around switching the message queue: 0xffffffff when free, 0 when held.
extern DWORD	g_dwSpinFlag;

void SwitchQueEnter();
void SwitchQueLeave();
