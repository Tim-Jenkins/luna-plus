#include "CheckClock.h"
#include "../4DyuchiGRX_common/InlineAsm.h"

/*
	unsigned int	iHigh, iLow;
	_asm 
	{
		rdtsc
		mov dword ptr[iHigh],edx
		mov dword ptr[iLow],eax
	}

	m_Clipper.ClipWithViewVolume( vv);

	_asm 
	{
		rdtsc
		sub		eax,dword ptr[iLow]
		sub		edx,dword ptr[iHigh]

	}
*/

void CheckClockBegin( unsigned int* iLow, unsigned int* iHigh)
{
	return ;
}

void CheckClockEnd( unsigned int* iLow, unsigned int* iHigh)
{
	return ;
}

unsigned int GetLowClock(void)
{
	unsigned int	iLowClock;
#if LUNA_INLINE_ASM
	_asm
	{
		rdtsc
		mov		dword ptr[iLowClock], eax
	}
#else
	iLowClock = (unsigned int)__rdtsc();	// the low 32 bits of the time stamp counter
#endif
	return iLowClock;
}
