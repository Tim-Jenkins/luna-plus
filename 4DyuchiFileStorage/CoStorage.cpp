#include <intrin.h>	// __debugbreak and __nop, which replace __asm int 3 and nop (#84)
#include "CoStorage.h"
#include "PackFile.h"
#include <crtdbg.h>
#include "storage_asm.h"




//DWORD g_dwPackCount = 0;
//CPackFile*	g_pPack[100];
extern LONG			g_lComponent;


// g_pMemLast, IsSpace, the Search functions and SScanf are in storage_asm.cpp (#84).

STDMETHODIMP CoStorage::QueryInterface(REFIID refiid, PPVOID ppv)
{
	if (IID_IUnknown == refiid)
		*ppv = this;
	else if (IID_4DyuchiFileStorage == refiid)
		*ppv = (I4DyuchiFileStorage*)this;
	else 
	{
		*ppv = NULL;
		return E_NOINTERFACE;
	}
	((IUnknown*)(*ppv))->AddRef();
	return NOERROR;
	
}
STDMETHODIMP_(ULONG) CoStorage::AddRef(void)
{
	m_dwRefCount++;
	return 0;
}
STDMETHODIMP_(ULONG) CoStorage::Release(void)
{
	m_dwRefCount--;
	if (!m_dwRefCount)
		delete this;

	return 0;
}

CoStorage::CoStorage()
{
	InterlockedIncrement( &g_lComponent);
	
	m_dwRefCount = 0;
	
	m_pFileItemNameHash = NULL;
	m_pPackFileNameHash = NULL;
	m_pFileDescPool = NULL;
	m_dwClusterSize = 8192;

	m_dwMaxFileNum = 0;

	m_dwMaxFileNameLen = 0;
	m_dwMaxInsertedFileNameLen = 0;
	
	m_fpLog = NULL;

#ifdef _DEBUG
	int	flag = _CRTDBG_ALLOC_MEM_DF |_CRTDBG_LEAK_CHECK_DF;

	_CrtSetDbgFlag(flag);
#endif
}
BOOL __stdcall CoStorage::Initialize(DWORD dwMaxFileNum,DWORD dwMaxFileHandleNumAtSameTime,DWORD dwMaxFileNameLen,FILE_ACCESS_METHOD accessMethod)
{
	m_dwMaxFileNameLen = dwMaxFileNameLen;
	m_dwMaxFileNum = dwMaxFileNum;


	m_pFileDescPool = CreateStaticMemoryPool();
	InitializeStaticMemoryPool(m_pFileDescPool,sizeof(FSFILE_DESC),m_dwMaxFileNum/16+1,m_dwMaxFileNum);

	m_pFileItemNameHash = VBHCreate();
	VBHInitialize(m_pFileItemNameHash,m_dwMaxFileNum / 4 + 4,m_dwMaxFileNameLen,m_dwMaxFileNum);

	m_pPackFileNameHash = VBHCreate();
	VBHInitialize(m_pPackFileNameHash,MAX_PACK_FILE_NUM / 4 + 4,_MAX_PATH,MAX_PACK_FILE_NUM);

	m_pFileHandlePool = CreateStaticMemoryPool();
	InitializeStaticMemoryPool(m_pFileHandlePool,sizeof(FSFILE_POINTER),dwMaxFileHandleNumAtSameTime/4+1,dwMaxFileHandleNumAtSameTime);

	m_fileAccessMethod = accessMethod;
	return TRUE;
}
BOOL __stdcall CoStorage::BeginLogging(char* szFileName,DWORD dwFlag)
{

	BOOL	bResult = FALSE;
	m_fpLog = fopen(szFileName,"wt");
	if (!m_fpLog)
		goto lb_return;

	bResult = TRUE;
lb_return:
	return bResult;

}
BOOL __stdcall CoStorage::EndLogging()
{
	BOOL		bResult = FALSE;

	if (!m_fpLog)
		goto lb_return;
	
	fclose(m_fpLog);
	bResult = TRUE;

lb_return:
	return bResult;
}
DWORD __stdcall CoStorage::GetFileNum(void* pPackFileHandle)
{
	DWORD dwNum = 0;

	// 핸들체크 한번 해주자..
	//
	//////////////////////////
	CPackFile*	pPackFile = (CPackFile*)pPackFileHandle;
	dwNum = pPackFile->GetFileNum();
	return dwNum;
}
DWORD __stdcall CoStorage::CreateFileInfoList(void* pPackFileHandle,FSFILE_ATOM_INFO** ppInfoList,DWORD dwMaxNum)
{
	DWORD	dwFileNum = 0;
	CPackFile*	pPackFile = (CPackFile*)pPackFileHandle;
	dwFileNum = pPackFile->CreateFileInfoList(ppInfoList,dwMaxNum);
	return dwFileNum;
}

void __stdcall CoStorage::DeleteFileInfoList(void* pPackFileHandle,FSFILE_ATOM_INFO* pInfoList)
{
	CPackFile*	pPackFile = (CPackFile*)pPackFileHandle;
	pPackFile->DeleteFileInfoList(pInfoList);
}
// 090831 ShinJS --- Pack파일 Create/Load 시 Share Mode 설정 추가하여 멀티 클라이언트 가능토록 함.
void* __stdcall CoStorage::MapPackFile(char* szPackFileName, BOOL bFileShareMode)
{
	CPackFile*	pPackFile = NULL;

	BOOL	bResult = FALSE;
	
	
	char	szSearchPackFileName[256];
	DWORD	dwSearchPackFileLen;
	memset(szSearchPackFileName,0,sizeof(szSearchPackFileName));

	dwSearchPackFileLen = GetSearchFileName(szSearchPackFileName,szPackFileName);


	if (VBHSelect(m_pPackFileNameHash,(DWORD_PTR*)&pPackFile,1,szSearchPackFileName,dwSearchPackFileLen))
	{
		pPackFile = NULL;
		goto lb_return;
	}
	pPackFile = new CPackFile;
	bResult = pPackFile->Initialize(this,m_pFileItemNameHash,szPackFileName,bFileShareMode);
	
	


	void*	pHashHandle;
	pHashHandle = VBHInsert(m_pPackFileNameHash,(DWORD_PTR)pPackFile,szSearchPackFileName,dwSearchPackFileLen);
	if (!pHashHandle)
	{
		delete pPackFile;
		pPackFile = NULL;
		goto lb_return;
	}
	pPackFile->m_pSearchHandle = pHashHandle;

lb_return:
	return pPackFile;
}
void __stdcall CoStorage::UnmapPackFile(void* pPackFileHandle)
{
	CPackFile*	pPackFile = (CPackFile*)pPackFileHandle;

	

 	VBHDelete(m_pPackFileNameHash,pPackFile->m_pSearchHandle);
	delete pPackFile;
}
/*
BOOL __stdcall CoStorage::LockPackFile(char* szPackFileName,DWORD dwFlag)
{
	BOOL	bResult = FALSE;

	char	szSearchPackFileName[256];
	DWORD	dwSearchPackFileLen;
	memset(szSearchPackFileName,0,sizeof(szSearchPackFileName));

	dwSearchPackFileLen = GetSearchFileName(szSearchPackFileName,szPackFileName);


	CPackFile*	pPackFile;
	if (!VBHSelect(m_pPackFileNameHash,(DWORD_PTR*)&pPackFile,1,szSearchPackFileName,dwSearchPackFileLen))
	{
		goto lb_return;
	}
	bResult = pPackFile->BeginCreatePackFile(dwFlag);
	
lb_return:
	return bResult;
}
*/
BOOL __stdcall CoStorage::LockPackFile(void* pPackFileHandle,DWORD dwFlag)
{
	BOOL	bResult = FALSE;

	CPackFile*	pPackFile = (CPackFile*)pPackFileHandle;
	bResult = pPackFile->BeginCreatePackFile(dwFlag);
	
lb_return:
	return bResult;
}

BOOL __stdcall CoStorage::UnlockPackFile(void* pPackFileHandle,LOAD_CALLBACK_FUNC pCallBackFunc)
{
	BOOL	bResult = FALSE;

	CPackFile*	pPackFile = (CPackFile*)pPackFileHandle;
	bResult = pPackFile->EndCreatePackFile(pCallBackFunc);
	
	
lb_return:
	return bResult;
}

BOOL __stdcall CoStorage::GetPackFileInfo(void* pPackFileHandle,FSPACK_FILE_INFO* pFileInfo)
{
	CPackFile* pPackFile = (CPackFile*)pPackFileHandle;
	pPackFile->GetInfo(pFileInfo);
	return TRUE;
}

BOOL __stdcall CoStorage::IsExistInFileStorage(char* szFileName)
{
	BOOL	bResult = FALSE;

	char	szSearchFileItemName[256];
	DWORD	dwSearchFileItemLen;
	memset(szSearchFileItemName,0,sizeof(szSearchFileItemName));


	dwSearchFileItemLen = GetSearchFileName(szSearchFileItemName,szFileName);

	FSFILE_DESC*	pOldDesc;
	if (VBHSelect(m_pFileItemNameHash,(DWORD_PTR*)&pOldDesc,1,szSearchFileItemName,dwSearchFileItemLen))
	{
		bResult = TRUE;
	}
lb_return:
	return bResult;
}
BOOL __stdcall CoStorage::InsertFileToPackFile(void* pPackFileHandle,char* szFileName)
{
	

	BOOL	bResult = FALSE;

	CPackFile*	pPackFile = (CPackFile*)pPackFileHandle;
	bResult = AddFileToPackFile(pPackFile,szFileName,NULL);
lb_return:
	return bResult;
}



// 이것은 팩파일 클래스쪽에서 역으로 호출하는 함수이다. 
// 이 함수가 호출될 시점에서 add행위는 이미 결정되어있다.
// 같은 이름의 파일이 존재하면 덮어버린다.
BOOL CoStorage::AddFileToPackFile(CPackFile* pPackFile,char* szFileName,FSFILE_HEADER* pfsHeader)
{


	BOOL	bResult = FALSE;

	char	szSearchFileItemName[256];
	DWORD	dwSearchFileItemLen;
	memset(szSearchFileItemName,0,sizeof(szSearchFileItemName));


	dwSearchFileItemLen = GetSearchFileName(szSearchFileItemName,szFileName);

	FSFILE_DESC*	pNewDesc;
	pNewDesc = (FSFILE_DESC*)LALAlloc(m_pFileDescPool);

	if (!pNewDesc)
		goto lb_return;

	memset(pNewDesc,0,sizeof(FSFILE_DESC));

	FSFILE_DESC*	pOldDesc;
	if (VBHSelect(m_pFileItemNameHash,(DWORD_PTR*)&pOldDesc,1,szSearchFileItemName,dwSearchFileItemLen))
	{

		// 팩 파일에서 삭제한다.
		pOldDesc->pOwnerPackFile->DeleteFileItem(pOldDesc);
		
		// 기존파일 디스크립터를 삭제한다.
		VBHDelete(m_pFileItemNameHash,pOldDesc->pHashHandle);
		LALFree(m_pFileDescPool,pOldDesc);


	}

	// 해쉬에다 넣는다.
	void*	pHashHandle;
	pHashHandle = VBHInsert(m_pFileItemNameHash,(DWORD_PTR)pNewDesc,szSearchFileItemName,dwSearchFileItemLen);
	if (!pHashHandle)
	{
		memset(pNewDesc,0,sizeof(FSFILE_DESC));
		LALFree(m_pFileDescPool,pNewDesc);
		pNewDesc = NULL;
		goto lb_return;
	}


	// 팩파일에도 넣는다.
	pNewDesc->pHashHandle = pHashHandle;
	
	
	char*	pszFileName;
	pszFileName = (char*)VBHGetKeyPtr(pNewDesc->pHashHandle);

	if (pfsHeader)
	{
		pNewDesc->bSourceFromPackFile = TRUE;
		pNewDesc->dwTotalSize = pfsHeader->dwTotalSize;
		pNewDesc->dwRealFileSize = pfsHeader->dwRealFileSize;
		pNewDesc->dwPositionInPackFile = pfsHeader->dwFileDataOffset;
	}
		
	pPackFile->AddFileItem(szFileName,szSearchFileItemName,dwSearchFileItemLen,pNewDesc);

	DWORD	dwFileNameLen;

	dwFileNameLen = lstrlen(szSearchFileItemName);
	if (m_dwMaxInsertedFileNameLen < dwFileNameLen)
		m_dwMaxInsertedFileNameLen = dwFileNameLen;

	bResult = TRUE;

lb_return:
	return bResult;
}

BOOL __stdcall CoStorage::DeleteFileFromPackFile(char* szFileName)
{

	BOOL	bResult = FALSE;

	char	szSearchFileItemName[256];
	DWORD	dwSearchFileItemLen;
	memset(szSearchFileItemName,0,sizeof(szSearchFileItemName));
	
	dwSearchFileItemLen = GetSearchFileName(szSearchFileItemName,szFileName);

	FSFILE_DESC*	pDelDesc;
	if (!VBHSelect(m_pFileItemNameHash,(DWORD_PTR*)&pDelDesc,1,szSearchFileItemName,dwSearchFileItemLen))
		goto lb_return;

	bResult = RemoveFileFromPackFile(pDelDesc);

lb_return:
	return bResult;
}
BOOL __stdcall CoStorage::ExtractAllFiles()
{
	FSFILE_DESC**	ppDescList = new FSFILE_DESC*[m_dwMaxFileNum];
	
	DWORD dwNum = VBHGetAllItem(m_pFileItemNameHash,(DWORD_PTR*)ppDescList,m_dwMaxFileNum);

	for (DWORD i=0; i<dwNum; i++)
	{
		ppDescList[i]->pOwnerPackFile->ExtractFile(ppDescList[i]);
	}
	delete [] ppDescList;

	return TRUE;
}
BOOL __stdcall CoStorage::ExtractFile(char* szFileName)
{
	BOOL	bResult = FALSE;

	char	szSearchFileItemName[256];
	DWORD	dwSearchFileItemLen;
	memset(szSearchFileItemName,0,sizeof(szSearchFileItemName));
	
	dwSearchFileItemLen = GetSearchFileName(szSearchFileItemName,szFileName);

	FSFILE_DESC*	pDesc;
	if (!VBHSelect(m_pFileItemNameHash,(DWORD_PTR*)&pDesc,1,szSearchFileItemName,dwSearchFileItemLen))
		goto lb_return;

	bResult = pDesc->pOwnerPackFile->ExtractFile(pDesc);

lb_return:
	return bResult;
}
DWORD __stdcall CoStorage::ExtractAllFilesFromPackFile(void* pPackFileHandle)
{
	BOOL	bResult = FALSE;

	CPackFile*		pPackFile = (CPackFile*)pPackFileHandle;
	bResult = pPackFile->ExtractAllFiles();
	return bResult;

}
BOOL CoStorage::RemoveFileFromPackFile(FSFILE_DESC* pDelDesc)
{

	BOOL	bResult = FALSE;
	
	CPackFile*	pPackFile;

	pPackFile = pDelDesc->pOwnerPackFile;
	if (!pPackFile)
		__debugbreak();

	pPackFile->DeleteFileItem(pDelDesc);
	

	// 기존파일 디스크립터를 삭제한다.
	VBHDelete(m_pFileItemNameHash,pDelDesc->pHashHandle);
	LALFree(m_pFileDescPool,pDelDesc);

	bResult = TRUE;


lb_return:
	return bResult;
}

void* __stdcall	CoStorage::FSOpenFile(char* szFileName,DWORD dwAccessMode)
{
	FSFILE_POINTER*	pFP = NULL;
	BOOL	bResult = FALSE;
	FILE*	fp = NULL;
	FSFILE_DESC*	pDesc = NULL;

	pFP = (FSFILE_POINTER*)LALAlloc(m_pFileHandlePool);
	if (!pFP)
		goto lb_return;

	memset(pFP,0,sizeof(FSFILE_POINTER));

		
	if (m_fileAccessMethod == FILE_ACCESS_METHOD_ONLY_FILE)
		goto lb_create_file;


	char	szSearchFileItemName[256];
	DWORD	dwSearchFileItemLen;
	memset(szSearchFileItemName,0,sizeof(szSearchFileItemName));


	dwSearchFileItemLen = GetSearchFileName(szSearchFileItemName,szFileName);
	
	
	if (VBHSelect(m_pFileItemNameHash,(DWORD_PTR*)&pDesc,1,szSearchFileItemName,dwSearchFileItemLen))
	{
		pFP->bFromPack = TRUE;
		pFP->pFSDesc = pDesc;
		if (dwAccessMode == FSFILE_ACCESSMODE_TEXT)
		{
			// 팩 파일에 들어있는데 텍스트 모드로 열었을 경우..
			if (!pDesc->pEntryInMemory)
			{
#ifdef _DEBUG
				if (pDesc->dwOpenCount)
					__debugbreak();
#endif

				pDesc->pEntryInMemory = new char[pDesc->dwRealFileSize + 1];
				pDesc->pOwnerPackFile->PFReadFile(pDesc->pEntryInMemory,pDesc,0,pDesc->dwRealFileSize);			
				pDesc->pEntryInMemory[pDesc->dwRealFileSize] = 0;
			}
		}
		pDesc->dwOpenCount++;
		goto lb_return;
	}

	if (m_fileAccessMethod == FILE_ACCESS_METHOD_FILE_OR_PACK)
	{
lb_create_file:
		char* pAccessText = "rt";
		char* pAccessBin = "rb";
		char*	pAccessStr;
		if (dwAccessMode == FSFILE_ACCESSMODE_TEXT)
			pAccessStr = pAccessText;
		else
			pAccessStr = pAccessBin;
		pFP->fp = fopen(szFileName,pAccessStr);
		if (!pFP->fp)
			goto lb_fail;

		pFP->bFromPack = FALSE;
		goto lb_return;
		
	}

lb_fail:
	// 여기까지 왔으면 파일을 여는데 실패했다.
	LALFree(m_pFileHandlePool,pFP);
	pFP = NULL;
	if (m_fpLog)
	{
		WriteFileNotFoundLog(szFileName);
	}

lb_return:

	return pFP;
}
void CoStorage::WriteFileNotFoundLog(char* szFileName)
{
	fprintf(m_fpLog,"File Not Found : %s \n",szFileName);
}
DWORD __stdcall CoStorage::FSRead(void* pFP,void* pDest,DWORD dwLen)
{

	FSFILE_POINTER*	pScanFP = (FSFILE_POINTER*)pFP;
	DWORD	dwReadBytes = 0;
	if (pScanFP->bFromPack)
	{
#ifdef _DEBUG
		if (!pScanFP->pFSDesc)
			__debugbreak();

		if (!pScanFP->pFSDesc->pOwnerPackFile)
			__debugbreak();

#endif
		dwReadBytes = pScanFP->pFSDesc->pOwnerPackFile->PFReadFile((char*)pDest,pScanFP->pFSDesc,pScanFP->dwOffset,dwLen);
		pScanFP->dwOffset += dwReadBytes;
	}
	else
	{
#ifdef _DEBUG
		if (!pScanFP->fp)
			__debugbreak();
#endif
		dwReadBytes = (DWORD)fread(pDest,sizeof(char),dwLen,pScanFP->fp);
	}
	return dwReadBytes;
}

DWORD __stdcall CoStorage::FSSeek(void* pFP,DWORD dwOffset,FSFILE_SEEK seekBase)
{


	DWORD	dwCurOffset;
	FSFILE_POINTER*	pScanFP = (FSFILE_POINTER*)pFP;

	if (pScanFP->bFromPack)
	{
		if (dwOffset > pScanFP->pFSDesc->dwRealFileSize)
			dwOffset = pScanFP->pFSDesc->dwRealFileSize;

		if (seekBase == FSFILE_SEEK_SET)
		{
			pScanFP->dwOffset = dwOffset;
		} 
		else if (seekBase == FSFILE_SEEK_CUR)
		{
			pScanFP->dwOffset += dwOffset;
		}
		else if (seekBase == FSFILE_SEEK_END)
		{
			pScanFP->dwOffset = pScanFP->pFSDesc->dwRealFileSize - dwOffset;
		}

		if (pScanFP->dwOffset > pScanFP->pFSDesc->dwRealFileSize)
			pScanFP->dwOffset = pScanFP->pFSDesc->dwRealFileSize;


		dwCurOffset = pScanFP->dwOffset;
	}
	else
	{
#ifdef _DEBUG
		if (!pScanFP->fp)
			__debugbreak();
#endif
		dwCurOffset = fseek(pScanFP->fp,dwOffset,seekBase);

	}
	return dwCurOffset;
}


int __stdcall CoStorage::FSScanf(void* pFP,char* szFormat, ...)
{



	int iResult = EOF;
	FSFILE_POINTER*	pScanFP = (FSFILE_POINTER*)pFP;

	va_list argptr;
		
	// 세번째 인자의 주소를 얻어온다
	va_start(argptr,szFormat);

	BOOL		bFromPack = pScanFP->bFromPack;
	
	void*		pFilePtr;

	char*	pMemLastPos = NULL;
	char*	pMem = NULL;
	

	DWORD	dwOffset = 0;		// 팩파일일때 이동해야할 옵셋을 누적시킨다.
	if (bFromPack)
	{
		pMem = (char*)pScanFP->pFSDesc->pEntryInMemory + pScanFP->dwOffset;
		pMemLastPos = pScanFP->pFSDesc->pEntryInMemory + pScanFP->pFSDesc->dwRealFileSize;

		if (pMem >= pMemLastPos)
			goto lb_return;


		pFilePtr = pMem;
		g_pMemLast = pMemLastPos;
	}
	else
	{
		pFilePtr = pScanFP->fp;

	}
	// Calls SScanf or fscanf with this function's arguments: in storage_asm.cpp, with a C version (#84).
	iResult = ScanWithArgs(bFromPack,pFilePtr,szFormat,argptr);
	if (iResult == EOF)		// no % in the format (neither was called), or fscanf's end of file
		goto lb_return;
	dwOffset = (DWORD)iResult;	// from a pack file, SScanf returns how far it read

	// 팩파일인 경우에 파일포인터 이동시키기
	if (bFromPack)
	{
		pScanFP->dwOffset += dwOffset;
		if (pScanFP->dwOffset > pScanFP->pFSDesc->dwRealFileSize)
		{
			pScanFP->dwOffset = pScanFP->pFSDesc->dwRealFileSize;
	//		iResult = EOF;
		}
	}

lb_return:
	va_end(argptr);

	return iResult;

}
BOOL CoStorage::FSCloseFile(void* pFP)
{


	FSFILE_POINTER*	pDelFP = (FSFILE_POINTER*)pFP;

	if (pDelFP->bFromPack)
	{
		pDelFP->pFSDesc->dwOpenCount--;
		if (!pDelFP->pFSDesc->dwOpenCount)
		{
			if (pDelFP->pFSDesc->pEntryInMemory)
			{
				delete [] pDelFP->pFSDesc->pEntryInMemory;
				pDelFP->pFSDesc->pEntryInMemory = NULL;
			}
		}
	}
	else
	{
#ifdef _DEBUG
		if (!pDelFP->fp)
			__debugbreak();
#endif	
		fclose(pDelFP->fp);
	}

	LALFree(m_pFileHandlePool,pFP);

	return TRUE;
}

void CoStorage::Cleanup()
{
	if (m_fpLog)
	{
		fclose(m_fpLog);
		m_fpLog = NULL;
	}

	CPackFile*		pPackFile[MAX_PACK_FILE_NUM];
	DWORD dwNum = VBHGetAllItem(m_pPackFileNameHash,(DWORD_PTR*)pPackFile,MAX_PACK_FILE_NUM);

	for (DWORD i=0; i<dwNum; i++)
	{
		delete pPackFile[i];
	}




	if (m_pFileItemNameHash)
	{
		VBHRelease(m_pFileItemNameHash);
		m_pFileItemNameHash = NULL;

	}
	if (m_pPackFileNameHash)
	{
		VBHRelease(m_pPackFileNameHash);
		m_pPackFileNameHash = NULL;
	}
	if (m_pFileDescPool)
	{
		ReleaseStaticMemoryPool(m_pFileDescPool);
		m_pFileDescPool = NULL;
	}
	if (m_pFileHandlePool)
	{
		ReleaseStaticMemoryPool(m_pFileHandlePool);
		m_pFileHandlePool = NULL;
	}

}

CoStorage::~CoStorage()
{
#ifdef _DEBUG
	char	szDebugString[]	=	"CoStorage::~CoStorage()\n";
	OutputDebugString( szDebugString);
#endif

	Cleanup();
#ifdef _DEBUG
	_ASSERT(_CrtCheckMemory());
#endif
	InterlockedDecrement( &g_lComponent);

}