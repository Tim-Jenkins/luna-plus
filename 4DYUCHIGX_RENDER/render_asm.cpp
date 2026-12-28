#include "render_asm.h"
#include "../4DyuchiGRX_common/InlineAsm.h"
#include <stdlib.h>
#include <string.h>

// From FontHash.cpp.
#if LUNA_INLINE_ASM
DWORD __declspec(naked) __stdcall FontHashKey(void* pData,DWORD dwSize,DWORD dwBucketNum)
{
	__asm
	{
		push		ebx
		push		ecx
		push		edx
		push		esi


		xor			eax,eax

		mov			esi,dword ptr[esp+4+4*4]	; pData
		mov			ecx,dword ptr[esp+8+4*4]	; dwSize
lb_1:
		test		ecx,1
		jz			lb_2

		mov			dl,byte ptr[esi]
		or			al,dl
		inc			esi
		dec			ecx
		jz			lb_end

lb_2:
		test		ecx,2
		jz			lb_4

		mov			dx,word ptr[esi]
		or			ax,dx
		add			esi,2
		sub			ecx,2
		jz			lb_end

lb_4:
		shr			ecx,2
lb_4_loop:
		mov			edx,dword ptr[esi]
		or			eax,edx
		loop		lb_4_loop

lb_end:
		mov			ebx,dword ptr[esp+12+4*4]	; dwMaxBucketNum
		xor			edx,edx
		div			ebx

		mov			eax,edx

		pop			esi
		pop			edx
		pop			ecx
		pop			ebx

		ret			4*3
	}
}
#else
DWORD __stdcall FontHashKey(void* pData,DWORD dwSize,DWORD dwBucketNum)
{
	const BYTE*	p = (const BYTE*)pData;
	DWORD		dwKey = 0;

	// An odd byte, then a WORD if two more are left over a multiple of 4.
	if (dwSize & 1)
	{
		dwKey |= *p;
		p++;
		dwSize--;
		if (!dwSize)
			goto lb_end;
	}
	if (dwSize & 2)
	{
		WORD	w;
		memcpy(&w,p,sizeof(w));
		dwKey |= w;
		p += 2;
		dwSize -= 2;
		if (!dwSize)
			goto lb_end;
	}
	// Then the assembly ORs in the DWORD at p once for each 4 bytes left (2^32 times for a dwSize
	// of 0), without moving p: so only that one DWORD counts.
	{
		DWORD	dw;
		memcpy(&dw,p,sizeof(dw));
		dwKey |= dw;
	}
lb_end:
	return dwKey % dwBucketNum;
}
#endif

// From CFontCache in FontCache.cpp.
void CopyTextImage(char* pDest,int iDestPitch,char* pSrc,int iWidth,int iHeight)
{
#if LUNA_INLINE_ASM
	int		iImagePitch;
	iImagePitch = iWidth*2;

	__asm
	{
		mov		esi,dword ptr[pSrc]
		mov		edi,dword ptr[pDest]

		mov		eax,dword ptr[iHeight]
		mov		ecx,dword ptr[iWidth]		; iWidth
		dec		eax							; iHeight-1
		mul		ecx
		shl		eax,1						; iWidth*(iHeight-1)*2
		add		esi,eax

		mov		eax,dword ptr[iHeight]		; iHeight

		xor		edx,edx

lb_height:
		mov		ecx,dword ptr[iWidth]
lb_width:
		xor		ebx,ebx
		mov		dx,word ptr[esi]

		cmp		dx,1
		sbb		ebx,ebx
		inc		ebx
		and		dx,0x7fff			; xRGB
		shl		ebx,15
		or		dx,bx

		mov		word ptr[edi],dx

		add		esi,2
		add		edi,2
		loop	lb_width


		dec		eax
		jz		lb_exit

		add		edi,dword ptr[iDestPitch]
		sub		edi,dword ptr[iImagePitch]

		sub		esi,dword ptr[iImagePitch]
		sub		esi,dword ptr[iImagePitch]


		jmp		lb_height;
lb_exit:
	}
#else
	// The assembly never stops for a width or height of 0; this copies nothing.
	for (int y = 0; y < iHeight; y++)
	{
		const WORD*	pSrcRow = (const WORD*)(pSrc + (size_t)iWidth*2*(iHeight-1-y));
		WORD*		pDestRow = (WORD*)(pDest + (ptrdiff_t)iDestPitch*y);
		for (int x = 0; x < iWidth; x++)
		{
			WORD	wPixel = pSrcRow[x];
			pDestRow[x] = wPixel ? (WORD)(wPixel | 0x8000) : (WORD)0;
		}
	}
#endif
}

// QSortIntASC from IBCache.cpp and VBCache.cpp, which were the same but for the item type. The
// assembly keeps the ranges still to sort on the machine stack; the C version keeps them in an
// array, and pops them in the same order.
#define CACHE_ITEM_CMP(index)	(*(int*)((char*)ppArray[index] + dwCmpOffset))

#if LUNA_INLINE_ASM
void __stdcall QSortCacheItems(void** ppArray,DWORD dwNum,DWORD dwCmpOffset)
{
	int					pivot;
	DWORD				i,j,l,r;
	void*				temp;
	DWORD				stp;


	l = 0;
	r = dwNum-1;

	__asm
	{
		mov			dword ptr[stp],esp

		push		dword ptr[r]
		push		dword ptr[l]

	}


lb_loop:
	__asm
	{
		pop			eax
		mov			dword ptr[l],eax
		pop			eax
		mov			dword ptr[r],eax
	}

	if (r-l+1 <= 1)
		goto lb_next_part;

	pivot = CACHE_ITEM_CMP(r);
	i = l;
	j = r-1;

	while (1)
	{
		while (CACHE_ITEM_CMP(i) <= pivot)
		{
			if (i == r-1)	// everything before the pivot is at most the pivot: sort them without it
			{
				__asm
				{
					push		dword ptr[i]
					push		dword ptr[l]
					jmp			lb_loop
				}
			}

			i++;
		}
lb_check_j:
		while (CACHE_ITEM_CMP(j) > pivot)
		{

			if (i >= j)
				goto lb_switch_pivot;
			j--;
		}
lb_switch:
		temp = ppArray[i];
		ppArray[i] = ppArray[j];
		ppArray[j] = temp;

	}

lb_switch_pivot:
	temp = ppArray[i];
	ppArray[i] = ppArray[r];
	ppArray[r] = temp;




lb_exit:

	__asm
	{
		push		dword ptr[r]			; push r
		mov			eax,dword ptr[i]
		inc			eax
		push		eax						; push i+1

		dec			eax
		jz			lb_skip_partition

		dec			eax
		push		eax						; push	i-1
		push		dword ptr[l]
lb_skip_partition:
	}

lb_next_part:

	__asm
	{
		cmp			esp,dword ptr[stp]
		jnz			lb_loop
	}

lb_return:

	return;

}
#else
void __stdcall QSortCacheItems(void** ppArray,DWORD dwNum,DWORD dwCmpOffset)
{
	if (dwNum <= 1)
		return;

	// Each range sorted takes one item out and adds at most one range, so dwNum+1 ranges are
	// enough. Pairs of l, r.
	DWORD*	pStack = (DWORD*)malloc(sizeof(DWORD)*2*(dwNum+2));
	if (!pStack)
		return;
	DWORD	dwTop = 0;

#define PUSH_RANGE(left,right)	{ pStack[dwTop*2] = (left); pStack[dwTop*2+1] = (right); dwTop++; }

	PUSH_RANGE(0,dwNum-1);
	while (dwTop)
	{
		dwTop--;
		DWORD	l = pStack[dwTop*2];
		DWORD	r = pStack[dwTop*2+1];
		if (r-l+1 <= 1)
			continue;

		int		pivot = CACHE_ITEM_CMP(r);
		DWORD	i = l;
		DWORD	j = r-1;
		void*	temp;

		while (1)
		{
			while (CACHE_ITEM_CMP(i) <= pivot)
			{
				if (i == r-1)
				{
					// Everything up to the pivot is at most the pivot: sort the range without it.
					PUSH_RANGE(l,i);
					goto lb_next_range;
				}
				i++;
			}
			while (CACHE_ITEM_CMP(j) > pivot)
			{
				if (i >= j)
					goto lb_switch_pivot;
				j--;
			}
			temp = ppArray[i];
			ppArray[i] = ppArray[j];
			ppArray[j] = temp;
		}

lb_switch_pivot:
		temp = ppArray[i];
		ppArray[i] = ppArray[r];
		ppArray[r] = temp;

		PUSH_RANGE(i+1,r);
		if (i != 0)
			PUSH_RANGE(l,i-1);		// on top, so the left part is sorted first
lb_next_range:
		;
	}
#undef PUSH_RANGE

	free(pStack);
}
#endif
