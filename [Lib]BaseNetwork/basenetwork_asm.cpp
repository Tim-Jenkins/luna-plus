#include "stdafx.h"
#include "basenetwork_asm.h"
#include "../4DyuchiGRX_common/InlineAsm.h"

// From switch_que.cpp (removed in #87): a spin lock, free when 0xffffffff and held when 0.
DWORD	g_dwSpinFlag = 0xffffffff;

#if LUNA_INLINE_ASM
__declspec(naked) void	SwitchQueEnter()
{
	__asm
	{	
		push		eax
		push		ebx
		push		edx
		push		esi
		push		edi
		

		xor			eax,eax
		xor			edx,edx
			
lb_enter:
		dec			eax
		lock		cmpxchg		dword ptr[g_dwSpinFlag],edx
		jnz			lb_enter

		pop			edi
		pop			esi
		pop			edx
		pop			ebx
		pop			eax

		ret
	}
}
__declspec(naked) void SwitchQueLeave()
{
	__asm
	{
		lock		dec			dword ptr[g_dwSpinFlag]
		ret
	}
}
#else
void SwitchQueEnter()
{
	// Wait until the lock is free (0xffffffff), and take it (0).
	while (InterlockedCompareExchange((volatile LONG*)&g_dwSpinFlag,0,(LONG)0xffffffff) != (LONG)0xffffffff)
		;
}
void SwitchQueLeave()
{
	InterlockedDecrement((volatile LONG*)&g_dwSpinFlag);
}
#endif
