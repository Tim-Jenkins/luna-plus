// LUNA_INLINE_ASM is 1 where the engine's x86 inline assembly can be used: 32-bit x86 builds.
// 64-bit MSVC has no inline assembler, so those builds use the C versions next to each block
// (#10). Define LUNA_NO_INLINE_ASM to use the C versions in a 32-bit build too, to compare them
// with the assembly.
#pragma once

#if defined(_M_IX86) && !defined(LUNA_NO_INLINE_ASM)
#define LUNA_INLINE_ASM 1
#else
#define LUNA_INLINE_ASM 0
#endif

#include <intrin.h>	// __rdtsc and __debugbreak, which the C versions use
