#include "memory_object.h"
#include "../4DyuchiGRX_common/InlineAsm.h"

#ifdef _NEED_CONFIRM
	void (*InitializeMemoryObjectChain)(MEMORY_OBJECT* pMemory,DWORD dwNum);
#else
void InitializeMemoryObjectChain(MEMORY_OBJECT* pMemory,DWORD dwNum)
{
//	MEMORY_OBJECT*		m_pNext;
//	MEMORY_OBJECT*		m_pPrv;
//	BYTE				m_bReservedBytes;
//	BYTE				m_bUsageBytes;
//	BYTE				m_bReadPosition;		// WSABUF에 넣을때 사용할 엔트리 포지션 인덱스.메모리 오브젝트 헤드만 해당.
//	BYTE				m_bWritePosition;
//	char				m_pBuffer[MEMORY_BLOCK_SIZE];

#if LUNA_INLINE_ASM
	__asm
	{
		xor			esi,esi
				
		mov			ebx,dword ptr[pMemory]
		mov			ecx,dword ptr[dwNum]
		mov			eax,MASK_INIT_NULL
		mov			edx,ebx
			
		
lb_loop:
		mov			dword ptr[ebx+4],esi		; write prv ptr
		add			edx,SIZE_MEMORY_OBJECT

		mov			dword ptr[ebx],edx			; write next ptr
		mov			esi,ebx						; bakcup cur ptr
		mov			dword ptr[ebx+8],eax		; clear value
		add			ebx,SIZE_MEMORY_OBJECT

		loop		lb_loop

		sub			ebx,SIZE_MEMORY_OBJECT
		mov			dword ptr[ebx],0
		
	}
#else
	// Link the objects into a list, each empty with 64 bytes free.
	for (DWORD i = 0; i < dwNum; i++)
	{
		pMemory[i].m_pPrv = (i ? pMemory + i - 1 : NULL);
		pMemory[i].m_pNext = (i + 1 < dwNum ? pMemory + i + 1 : NULL);
		pMemory[i].m_bReservedBytes = MEMORY_BLOCK_SIZE;
		pMemory[i].m_bUsageBytes = 0;
		pMemory[i].m_bReadPosition = 0;
		pMemory[i].m_bWritePosition = 0;
	}
#endif
	
}
#endif
