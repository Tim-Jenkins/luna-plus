#include "storage_asm.h"
#include "../4DyuchiGRX_common/InlineAsm.h"
#include <stdlib.h>

char*	g_pMemLast = NULL;

BOOL IsSpace(int c)
{
	//0x09 ? 0x0D or 0x20
	BOOL	bResult;
#if LUNA_INLINE_ASM
	__asm 
	{
		xor		eax,eax

		

		mov		edx,dword ptr[c]

		cmp		dl,0x00
		jz		lb_true

		cmp		dl,0x20
		jz		lb_true

		cmp		dl,0x09
		jb		lb_exit

		cmp		dl,0x0d
		ja		lb_exit

lb_true:
		inc		eax
		
lb_exit:
		mov		dword ptr[bResult],eax
	}
#else
	// The assembly looks only at the low byte.
	BYTE	b = (BYTE)c;
	bResult = (b == 0x00 || b == 0x20 || (b >= 0x09 && b <= 0x0d));
#endif
	return bResult;

	
}

int ConvertHexToBin(char* pResult4BinArray,char cHexCode)
{
	int		iCount,iResult,i;
	char	decimal;
	char	div_value;
	char	mod_value;


	iResult = -1;
	
	
	if (cHexCode >= 'a' && cHexCode <= 'z')
	{
		decimal = cHexCode - 'a' + 10;
		goto lb_convert;
	}

	if (cHexCode >= 'A' && cHexCode <= 'Z')
	{
		decimal = cHexCode - 'A' + 10;
		goto lb_convert;
	}
	if (cHexCode >= '0' && cHexCode <= '9')
	{
		decimal = cHexCode - '0';
		goto lb_convert;
	}

	goto lb_return;

lb_convert:
	pResult4BinArray[0] = 0;
	pResult4BinArray[1] = 0;
	pResult4BinArray[2] = 0;
	pResult4BinArray[3] = 0;

	iCount = 0;
	for (i=0; i<4; i++)
	{
//	while (decimal)
//	{
		div_value = decimal >> 1;
		mod_value = decimal - (div_value<<1);
		decimal = div_value;
		pResult4BinArray[iCount] = mod_value;
		iCount++;
	}
lb_return:
	return iResult;
}
int ConvertHexToInt(char* pStr)
{
	char		pBin[4];
	int	iChrNum;
	
	iChrNum = lstrlen(pStr);
	int	pow = 1;

	int			iResult = 0;
	for (int i=0; i<iChrNum; i++)
	{
		ConvertHexToBin(pBin,pStr[iChrNum-i-1]);
		for (int j=0; j<4; j++)
		{
			int	temp = (int)pBin[j];
			iResult += ( (~(temp - 1)) & pow);
			pow = pow << 1;

		}
	}
	
	return iResult;

}

////////////////////////////////////////////////////////////////////////////////////////////

int __stdcall SearchFloat(BYTE* pMem,float* pFloat)
{
#ifdef _DEBUG
	if (pMem >= (BYTE*)g_pMemLast)
		__debugbreak();
#endif

	BYTE*	p = pMem;

	BYTE	temp[64];
	temp[63] = 0;
	
	int		iOffset;
	DWORD	dwCount = 0;

	// 공백문자가 아닌 문자가 나올때까지 옵셋 이동
	while (IsSpace(*p))
	{
		if (p >= (BYTE*)g_pMemLast)
			goto lb_return;
		p++;
	};

	if (NULL == *p)
		goto lb_return;

	while (!IsSpace(*p))
	{
		
#ifdef _DEBUG
		if (dwCount >= 63)
			__debugbreak();
#endif	

		temp[dwCount] = *p;
		p++;
		dwCount++;
	}
	temp[dwCount] = 0;
	*pFloat = atof((char*)temp);

lb_return:
	iOffset = (int)(p - pMem);

	return iOffset;
}

int __stdcall SearchInt(BYTE* pMem,int* pInt)
{
#ifdef _DEBUG
	if (pMem >= (BYTE*)g_pMemLast)
		__debugbreak();
#endif


	BYTE*	p = pMem;

	BYTE	temp[16];
	temp[15] = 0;
	
	int		iOffset;
	DWORD	dwCount = 0;
	
	// 공백문자가 아닌 문자가 나올때까지 옵셋 이동
	while (IsSpace(*p))
	{		
		if (p >= (BYTE*)g_pMemLast)
			goto lb_return;

		p++;
	};


	if (NULL == *p)
		goto lb_return;

	while (!IsSpace(*p))
	{
		
#ifdef _DEBUG
		if (dwCount >= 15)
			__debugbreak();
#endif

		temp[dwCount] = *p;
		p++;
		dwCount++;
	}
	temp[dwCount] = 0;
	*pInt = atoi((char*)temp);

lb_return:
	iOffset = (int)(p - pMem);

	return iOffset;
}

int __stdcall SearchHex(BYTE* pMem,int* pHex)
{
#ifdef _DEBUG
	if (pMem >= (BYTE*)g_pMemLast)
		__debugbreak();
#endif

	BYTE*	p = pMem;

	BYTE	temp[9];
	temp[8] = 0;
	
	int		iOffset;
	DWORD	dwCount = 0;
	
	// 공백문자가 아닌 문자가 나올때까지 옵셋 이동
	while (IsSpace(*p))
	{
		if (p >= (BYTE*)g_pMemLast)
			goto lb_return;
		p++;
	};

	if (NULL == *p)
		goto lb_return;

	while (!IsSpace(*p))
	{
		
#ifdef _DEBUG
		if (dwCount >= 8)
			__debugbreak();
#endif
		temp[dwCount] = *p;
		p++;
		dwCount++;
	}
	temp[dwCount] = 0;
	*pHex = ConvertHexToInt((char*)temp);

lb_return:
	iOffset = (int)(p - pMem);

	
	return iOffset;
}
int __stdcall SearchString(BYTE* pMem,BYTE* pStr)
{

//	if ((DWORD)pMem == 0x018be009)
//		__debugbreak();
#ifdef _DEBUG
	if (pMem >= (BYTE*)g_pMemLast)
		__debugbreak();
#endif

	int		iOffset;
	DWORD	dwCount = 0;

	BYTE*	p = pMem;
	*pStr = NULL;


	// 공백문자가 아닌 문자가 나올때까지 옵셋 이동
	while (IsSpace(*p))
	{
		if (p >= (BYTE*)g_pMemLast)
			goto lb_return;
		p++;
	};

	if (NULL == *p)
		goto lb_return;

	while (!IsSpace(*p))
	{
		
#ifdef _DEBUG
		if (dwCount >= 4096)
			__debugbreak();
#endif
		pStr[dwCount] = *p;
		p++;
		dwCount++;
	}
	

lb_return:
	pStr[dwCount] = 0;
	iOffset = (int)(p - pMem);
	return iOffset;
}

/////////////////////////////////////////////////////////////////////////////////////////////





#if LUNA_INLINE_ASM
int __cdecl SScanf(char* pMem,char* szFormat, ...)
{
	// 이 함수에서 처리 가능한 포맷은 
	// %s %d %u %x %f 이다.이외의 포맷은 지원하지 않는다.
	int	iResult;
	va_list argptr;
	DWORD	dwArgCount = 0;

#define SearchString_INDEX		0
#define SearchFloat_INDEX		1
#define SearchInt_INDEX			2
#define SearchHex_INDEX			3

	char*		pError = "Fail to SScanf(),처리불가한 포맷입니다.";
	void*		pSearchFunc[8];
	pSearchFunc[SearchString_INDEX] = SearchString;
	pSearchFunc[SearchFloat_INDEX] = SearchFloat;
	pSearchFunc[SearchInt_INDEX] = SearchInt;
	pSearchFunc[SearchHex_INDEX] = SearchHex;
	pSearchFunc[4] = 0;
	pSearchFunc[5] = 0;
	pSearchFunc[6] = 0;
	pSearchFunc[7] = 0;

		
	// 세번째 인자의 주소를 얻어온다
	argptr = (va_list)&szFormat + _INTSIZEOF(szFormat);
	__asm
	{
		xor			ecx,ecx		
		mov			esi,dword ptr[szFormat]
		mov			edi,dword ptr[argptr]
		mov			ebx,dword ptr[pMem]
		
lb_begin_count_arg:

		mov			al,byte ptr[esi]
		or			al,al
		jz			lb_exit_count;

		cmp			al,'%'
		jnz			lb_loop_count_arg



		inc			esi
		mov			al,byte ptr[esi]	; %f 또는 %d등등...
		inc			ecx					; 파라미터 개수 증가



lb_check_string:


		cmp			al,'s'
		jnz			lb_check_float

		; string 이면..
		mov			edx,SearchString_INDEX
		jmp			lb_call_searchfunc
		

lb_check_float:
		cmp			al,'f'
		jnz			lb_check_int

		; float면 
		mov			edx,SearchFloat_INDEX
		jmp			lb_call_searchfunc

		
lb_check_int:
		cmp			al,'d'
		jnz			lb_check_dword
		jmp			lb_detect_int

lb_check_dword:

		cmp			al,'u'
		jnz			lb_check_hex

lb_detect_int:
		; int 이면..
		mov			edx,SearchInt_INDEX
		jmp			lb_call_searchfunc

lb_check_hex:
		cmp			al,'x'
		jnz			lb_check_invalid

		; hex 이면..
		mov			edx,SearchHex_INDEX
		jmp			lb_call_searchfunc

lb_check_invalid:
		; 여기까지 왔으면 처리불가..
		mov			eax,dword ptr[pError]
		push		eax
		call		dword ptr[OutputDebugString]
		int			3
		int			3
		int			3
		jmp			lb_return;
		
		
lb_call_searchfunc:
		mov			eax,dword ptr[edi]

		; 레지스터 백업
		push		esi
		push		edi
		push		ebx
		push		ecx

		; 함수 호출 


		// 버그체크
		mov			ecx,dword ptr[g_pMemLast]
		cmp			ecx,ebx
		jg			lb_valid
#ifdef _DEBUG
		// 디버그모드면 인터럽트 걸고..
		int			3
#else
		jmp			lb_skip_call
#endif
		// 버그체크
lb_valid:
		push		eax
		push		ebx

		; 함수포인터 로드 
		lea			ebx,pSearchFunc
		shl			edx,2
		add			edx,ebx
		mov			ebx,dword ptr[edx]

		call		ebx

lb_skip_call:
		; 레지스터 복원 
		pop			ecx
		pop			ebx
		pop			edi
		pop			esi

		add			ebx,eax				; 리턴된 오프셋만큼 메모리 포인터를 이동시킨다.
		add			edi,4

lb_loop_count_arg:
		inc			esi
		jmp			lb_begin_count_arg


lb_exit_count:
		mov			dword ptr[dwArgCount],ecx	
		sub			ebx,dword ptr[pMem]

		; 이동한 메모리 오프셋,즉 결과 저장
		mov			dword ptr[iResult],ebx
	}
lb_return:
	return iResult;

}
#else
int VSScanf(char* pMem,char* szFormat,va_list argptr)
{
	typedef int (__stdcall *SEARCH_FUNC)(BYTE* pMem,void* pOut);
	char*	pError = "Fail to SScanf(),처리불가한 포맷입니다.";
	char*	pPos = pMem;

	for (char* pFormat = szFormat; *pFormat; pFormat++)
	{
		if (*pFormat != '%')
			continue;
		pFormat++;

		SEARCH_FUNC	pSearch;
		switch (*pFormat)
		{
		case 's':	pSearch = (SEARCH_FUNC)SearchString;	break;
		case 'f':	pSearch = (SEARCH_FUNC)SearchFloat;		break;
		case 'd':
		case 'u':	pSearch = (SEARCH_FUNC)SearchInt;		break;
		case 'x':	pSearch = (SEARCH_FUNC)SearchHex;		break;
		default:
			// The assembly stops here too, and returns nothing in particular.
			OutputDebugString(pError);
			__debugbreak();
			__debugbreak();
			__debugbreak();
			return 0;
		}
		void*	pArg = va_arg(argptr,void*);

		if (pPos < g_pMemLast)
			pPos += pSearch((BYTE*)pPos,pArg);
		else
		{
			// Already at the end of the file. The assembly's release build skipped the search but
			// then moved on by the argument's address, well past the end, which FSScanf clamps
			// to the end; this stays at the end.
#ifdef _DEBUG
			__debugbreak();
			pPos += pSearch((BYTE*)pPos,pArg);
#endif
		}
	}
	return (int)(pPos - pMem);
}

int __cdecl SScanf(char* pMem,char* szFormat, ...)
{
	va_list	argptr;
	va_start(argptr,szFormat);
	int		iResult = VSScanf(pMem,szFormat,argptr);
	va_end(argptr);
	return iResult;
}
#endif

// From CoStorage::FSScanf.
int ScanWithArgs(BOOL bFromPack,void* pFilePtr,char* szFormat,va_list argptr)
{
	int		iResult = EOF;
#if LUNA_INLINE_ASM
	void*	pScanFuncPtr = bFromPack ? (void*)SScanf : (void*)fscanf;
	// Push the arguments
	DWORD	dwArgCount;
	__asm
	{
		xor			ecx,ecx		
		mov			esi,dword ptr[szFormat]
		
lb_begin_count_arg:
		mov			al,byte ptr[esi]
		or			al,al
		jz			lb_exit_count;

		cmp			al,'%'
		jnz			lb_loop_count_arg

		inc			ecx

lb_loop_count_arg:
		inc			esi
		jmp			lb_begin_count_arg


lb_exit_count:
		mov			dword ptr[dwArgCount],ecx	

lb_call:		
		or			ecx,ecx
		jz			lb_return;
		
		mov			esi,dword ptr[argptr]
		mov			ebx,ecx
		dec			ebx
		shl			ebx,2
		add			esi,ebx
		
		add			ebx,4+(4+4)					; 함수호출 후 esp + 인자 개수*4하기 위해.

lb_loop_push_arg:
		mov			eax,dword ptr[esi]
		push		eax
		sub			esi,4

		loop		lb_loop_push_arg
		// 실제적으로 함수 호출하기
		
		mov			edx,dword ptr[szFormat]
		mov			eax,dword ptr[pFilePtr]
		
		push		edx
		push		eax
		
		//call		sscanf
		call		dword ptr[pScanFuncPtr]
		mov			dword ptr[iResult],eax	; return value
		add			esp,ebx
	}
lb_return:
#else
	DWORD	dwArgCount = 0;
	for (char* p = szFormat; *p; p++)
		if (*p == '%')
			dwArgCount++;
	if (dwArgCount)
		iResult = bFromPack ? VSScanf((char*)pFilePtr,szFormat,argptr) : vfscanf((FILE*)pFilePtr,szFormat,argptr);
#endif
	return iResult;
}
