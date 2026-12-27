#include "executive_asm.h"
#include "../4DyuchiGRX_common/InlineAsm.h"

// From CoExecutive::CreateGXObject, CreateGXLight and CreateGXDecal, which each had this block.
void CopyVTable(void* pDest,void* pSrc)
{
#if LUNA_INLINE_ASM
	__asm
	{
		; copy the vtable pointer from the dummy instance made with new
		mov		esi,dword ptr[pSrc]
		mov		edi,dword ptr[pDest]
		movsd		
	}
#else
	// movsd copied 4 bytes: one pointer in a 32-bit build.
	*(void**)pDest = *(void**)pSrc;
#endif
}
