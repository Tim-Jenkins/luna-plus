#include "geometry_asm.h"
#include "../4DyuchiGRX_common/InlineAsm.h"

#if LUNA_INLINE_ASM
void __declspec(naked) __stdcall MultipyColor(DWORD* pdwResult,DWORD dwColor1,DWORD dwColor2)
{
	__asm
	{
		push	edi
		push	esi
		push	ecx
		push	ebx
		push	eax

		
		mov		esi,esp
		mov		edi,dword ptr[esp+4+5*4]

		add		esi,8+5*4
				
		mov		ecx,4

lb_loop:
		movzx	eax,byte ptr[esi]
		movzx	ebx,byte ptr[esi+4]
		and		al,bl
		//		mul		bx

	//	or		ah,ah
	//	jz		lb_write
		
//		xor		eax,eax
//		dec		eax

lb_write:
		mov		byte ptr[edi],al
		add		esi,1
		add		edi,1

		loop	lb_loop
				
		pop		eax
		pop		ebx
		pop		ecx
		pop		esi
		pop		edi

		ret		4*3
	}
}
#else
void __stdcall MultipyColor(DWORD* pdwResult,DWORD dwColor1,DWORD dwColor2)
{
	// The assembly ANDs the colours a byte at a time, which is the same as ANDing them whole.
	*pdwResult = dwColor1 & dwColor2;
}
#endif

void CallRenderFunc(void* pFunc,CoGeometry* pGeometry,char* pItem)
{
#if LUNA_INLINE_ASM
	// From CoGeometry::EndRender, where it pushed this.
	__asm
	{
		mov			eax,pItem
		push		eax
		mov			eax,pGeometry
		push		eax		
		call		pFunc
	}
#else
	typedef BOOL (__stdcall *RENDER_FUNC)(CoGeometry*,char*);
	((RENDER_FUNC)pFunc)(pGeometry,pItem);
#endif
}
