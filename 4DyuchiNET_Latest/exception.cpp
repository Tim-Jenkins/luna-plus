#include "exception.h"

BOOL DumpException(LPEXCEPTION_POINTERS lpExcep,char* szOutMsg)
{
	if (!lpExcep)
		return FALSE;

	BOOL		result = TRUE;
	SYSTEMTIME time;
	FILE*		fp = NULL;

	DWORD_PTR	dwExceptionAddress = (DWORD_PTR)lpExcep->ExceptionRecord->ExceptionAddress;
	DWORD		dwExceptionCode = lpExcep->ExceptionRecord->ExceptionCode;
	DWORD		dwExceptionFlags = lpExcep->ExceptionRecord->ExceptionFlags;
	DWORD		dwNumberParameters = lpExcep->ExceptionRecord->NumberParameters;
	DWORD_PTR	dwDr0 = (DWORD_PTR)lpExcep->ContextRecord->Dr0;
	DWORD_PTR	dwDr1 = (DWORD_PTR)lpExcep->ContextRecord->Dr1;
	DWORD_PTR	dwDr2 = (DWORD_PTR)lpExcep->ContextRecord->Dr2;
	DWORD_PTR	dwDr3 = (DWORD_PTR)lpExcep->ContextRecord->Dr3;
	DWORD_PTR	dwDr6 = (DWORD_PTR)lpExcep->ContextRecord->Dr6;
	DWORD_PTR	dwDr7 = (DWORD_PTR)lpExcep->ContextRecord->Dr7;
	DWORD		dwSegGs = lpExcep->ContextRecord->SegGs;
	DWORD		dwSegFs = lpExcep->ContextRecord->SegFs;
	DWORD		dwSegEs = lpExcep->ContextRecord->SegEs;
	DWORD		dwEFlags = lpExcep->ContextRecord->EFlags;

#ifdef _WIN64
	DWORD_PTR	dwEsi = lpExcep->ContextRecord->Rsi;
	DWORD_PTR	dwEdi = lpExcep->ContextRecord->Rdi;
	DWORD_PTR	dwEbp = lpExcep->ContextRecord->Rbp;
	DWORD_PTR	dwEsp = lpExcep->ContextRecord->Rsp;
	DWORD_PTR	dwEip = lpExcep->ContextRecord->Rip;

	DWORD_PTR	dwEax = lpExcep->ContextRecord->Rax;
	DWORD_PTR	dwEbx = lpExcep->ContextRecord->Rbx;
	DWORD_PTR	dwEcx = lpExcep->ContextRecord->Rcx;
	DWORD_PTR	dwEdx = lpExcep->ContextRecord->Rdx;
#else
	DWORD_PTR	dwEsi = lpExcep->ContextRecord->Esi;
	DWORD_PTR	dwEdi = lpExcep->ContextRecord->Edi;
	DWORD_PTR	dwEbp = lpExcep->ContextRecord->Ebp;
	DWORD_PTR	dwEsp = lpExcep->ContextRecord->Esp;
	DWORD_PTR	dwEip = lpExcep->ContextRecord->Eip;

	DWORD_PTR	dwEax = lpExcep->ContextRecord->Eax;
	DWORD_PTR	dwEbx = lpExcep->ContextRecord->Ebx;
	DWORD_PTR	dwEcx = lpExcep->ContextRecord->Ecx;
	DWORD_PTR	dwEdx = lpExcep->ContextRecord->Edx;
#endif
	

	GetLocalTime(&time);
	fp = fopen("exception.dump","at");

	fprintf(fp,"%d year, %d month, %d day,%d hour, %d minute, %d second\n",
		time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond);
	
	fprintf(fp,"%s\n",szOutMsg);
	fprintf(fp,"Crashed address %Ixh \n",dwExceptionAddress);
	fprintf(fp,"Exception Code %u \n",dwExceptionCode);
	fprintf(fp,"Exception Flag %xh \n",dwExceptionFlags);
	fprintf(fp,"NumberParameters %d \n",dwNumberParameters);
	fprintf(fp,"Dr0 %Ixh \n",dwDr0);
	fprintf(fp,"Dr1 %Ixh \n",dwDr1);
	fprintf(fp,"Dr2 %Ixh \n",dwDr2);
	fprintf(fp,"Dr3 %Ixh \n",dwDr3);
	fprintf(fp,"Dr6 %Ixh \n",dwDr6);
	fprintf(fp,"Dr7 %Ixh \n",dwDr7);
	
	fprintf(fp,"SegGs %xh \n",dwSegGs);
	fprintf(fp,"SegFs %xh \n",dwSegFs);
	fprintf(fp,"SegEs %xh \n",dwSegEs);
	fprintf(fp,"EFlags %xh \n",dwEFlags);
	
	fprintf(fp,"Esi %Ixh \n",dwEsi);
	fprintf(fp,"Edi %Ixh \n",dwEdi);
	fprintf(fp,"Ebp %Ixh \n",dwEbp);
	fprintf(fp,"Esp %Ixh \n",dwEsp);
	fprintf(fp,"Eip %Ixh \n",dwEip);
	

	fprintf(fp,"Eax %Ixh \n",dwEax);
	fprintf(fp,"Ebx %Ixh \n",dwEbx);
	fprintf(fp,"Ecx %Ixh \n",dwEcx);
	fprintf(fp,"Edx %Ixh \n",dwEdx);

	fprintf(fp,"\n\n");

	fclose(fp);
	fp = NULL;

	MessageBox(NULL,"Exception Occured.Reference exception.dump file","Exception",MB_OK);

	return result;

}