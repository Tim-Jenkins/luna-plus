#ifndef GLOBAL_FUNC_DLL
#define GLOBAL_FUNC_DLL extern "C" __declspec(dllexport)
#endif

#include "global.h"
#include "../4DyuchiGRX_common/InlineAsm.h"

#if LUNA_INLINE_ASM
// The quick sorts keep their stack of ranges on the machine stack; the C versions below keep it
// in a vector (#84).

GLOBAL_FUNC_DLL void __stdcall QSortIntASC(SORT_ITEM_INT* pArray,DWORD dwNum)
{
	int			pivot;
	DWORD		i,j,l,r;
	SORT_ITEM_INT	temp;
	DWORD		stp;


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
		
	pivot = pArray[r].iCmp;
	i = l;
	j = r-1;

	while (1)
	{
		while (pArray[i].iCmp <= pivot)
		{
			if (i == r-1)	// 탈출 조건: i값이 축값까지 가버렸다면 소트가 되어있는 상태이다.그러므로 리턴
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
		while (pArray[j].iCmp > pivot)
		{
			
			if (i >= j)
				goto lb_switch_pivot;
			j--;
		}
lb_switch:
		temp = pArray[i];
		pArray[i] = pArray[j];
		pArray[j] = temp;
		
	}	

lb_switch_pivot:
	temp = pArray[i];
	pArray[i] = pArray[r];
	pArray[r] = temp;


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
GLOBAL_FUNC_DLL void __stdcall QSortIntDSC(SORT_ITEM_INT* pArray,DWORD dwNum)
{
	int			pivot;
	DWORD		i,j,l,r;
	SORT_ITEM_INT	temp;
	DWORD		stp;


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
		
	pivot = pArray[r].iCmp;
	i = l;
	j = r-1;

	while (1)
	{
		while (pArray[i].iCmp >= pivot)
		{
			if (i == r-1)	// 탈출 조건: i값이 축값까지 가버렸다면 소트가 되어있는 상태이다.그러므로 리턴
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
		while (pArray[j].iCmp < pivot)
		{
			
			if (i >= j)
				goto lb_switch_pivot;
			j--;
		}
lb_switch:
		temp = pArray[i];
		pArray[i] = pArray[j];
		pArray[j] = temp;
		
	}	

lb_switch_pivot:
	temp = pArray[i];
	pArray[i] = pArray[r];
	pArray[r] = temp;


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

GLOBAL_FUNC_DLL void __stdcall QSortFloatASC(SORT_ITEM_FLOAT* pArray,DWORD dwNum)
{
	float			pivot;
	DWORD			i,j,l,r;
	SORT_ITEM_FLOAT	temp;
	DWORD			stp;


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
		
	pivot = pArray[r].fCmp;
	i = l;
	j = r-1;

	while (1)
	{
		while (pArray[i].fCmp <= pivot)
		{
			if (i == r-1)	// 탈출 조건: i값이 축값까지 가버렸다면 소트가 되어있는 상태이다.그러므로 리턴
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
		while (pArray[j].fCmp > pivot)
		{
			
			if (i >= j)
				goto lb_switch_pivot;
			j--;
		}
lb_switch:
		temp = pArray[i];
		pArray[i] = pArray[j];
		pArray[j] = temp;
		
	}	

lb_switch_pivot:
	temp = pArray[i];
	pArray[i] = pArray[r];
	pArray[r] = temp;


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
GLOBAL_FUNC_DLL void __stdcall QSortFloatDSC(SORT_ITEM_FLOAT* pArray,DWORD dwNum)
{
	float			pivot;
	DWORD			i,j,l,r;
	SORT_ITEM_FLOAT	temp;
	DWORD			stp;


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
		
	pivot = pArray[r].fCmp;
	i = l;
	j = r-1;

	while (1)
	{
		while (pArray[i].fCmp >= pivot)
		{
			if (i == r-1)	// 탈출 조건: i값이 축값까지 가버렸다면 소트가 되어있는 상태이다.그러므로 리턴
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
		while (pArray[j].fCmp < pivot)
		{
			
			if (i >= j)
				goto lb_switch_pivot;
			j--;
		}
lb_switch:
		temp = pArray[i];
		pArray[i] = pArray[j];
		pArray[j] = temp;
		
	}	

lb_switch_pivot:
	temp = pArray[i];
	pArray[i] = pArray[r];
	pArray[r] = temp;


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

#include <utility>
#include <vector>

// The quick sorts, as the assembly does them: the pivot is the last item of each range, and the
// ranges still to sort are on a stack, so the order of equal items (the sort isn't stable) is the
// same. The assembly pushes r and then l on the machine stack; each range here is (l, r). All the
// index arithmetic is DWORD, as in the assembly: an empty range can have r = l - 1, and an empty
// array starts with r = 0xffffffff.
template <class ITEM, class KEY, KEY ITEM::*pKey, bool bAscending>
static void QuickSort(ITEM* pArray,DWORD dwNum)
{
	std::vector< std::pair<DWORD,DWORD> >	stack;

	stack.push_back(std::make_pair(DWORD(0),dwNum-1));

	while (!stack.empty())
	{
		const DWORD	l = stack.back().first;
		const DWORD	r = stack.back().second;
		stack.pop_back();

		if (r-l+1 <= 1)
			continue;

		const KEY	pivot = pArray[r].*pKey;
		DWORD		i = l;
		DWORD		j = r-1;

		while (1)
		{
			// Ascending: skip items <= pivot from the left, items > pivot from the right.
			while (bAscending ? pArray[i].*pKey <= pivot : pArray[i].*pKey >= pivot)
			{
				// i reached the item before the pivot: the range up to it still needs sorting,
				// and the pivot stays where it is.
				if (i == r-1)
				{
					stack.push_back(std::make_pair(l,i));
					goto lb_next_range;
				}
				i++;
			}
			while (bAscending ? pArray[j].*pKey > pivot : pArray[j].*pKey < pivot)
			{
				if (i >= j)
					goto lb_switch_pivot;
				j--;
			}
			std::swap(pArray[i],pArray[j]);
		}

lb_switch_pivot:
		std::swap(pArray[i],pArray[r]);

		stack.push_back(std::make_pair(i+1,r));
		if (i != 0)
			stack.push_back(std::make_pair(l,i-1));
lb_next_range:
		;
	}
}

GLOBAL_FUNC_DLL void __stdcall QSortIntASC(SORT_ITEM_INT* pArray,DWORD dwNum)
{
	QuickSort<SORT_ITEM_INT,int,&SORT_ITEM_INT::iCmp,true>(pArray,dwNum);
}
GLOBAL_FUNC_DLL void __stdcall QSortIntDSC(SORT_ITEM_INT* pArray,DWORD dwNum)
{
	QuickSort<SORT_ITEM_INT,int,&SORT_ITEM_INT::iCmp,false>(pArray,dwNum);
}
GLOBAL_FUNC_DLL void __stdcall QSortFloatASC(SORT_ITEM_FLOAT* pArray,DWORD dwNum)
{
	QuickSort<SORT_ITEM_FLOAT,float,&SORT_ITEM_FLOAT::fCmp,true>(pArray,dwNum);
}
GLOBAL_FUNC_DLL void __stdcall QSortFloatDSC(SORT_ITEM_FLOAT* pArray,DWORD dwNum)
{
	QuickSort<SORT_ITEM_FLOAT,float,&SORT_ITEM_FLOAT::fCmp,false>(pArray,dwNum);
}

#endif // LUNA_INLINE_ASM
