// Writes a pack file with 4DyuchiFileStorage, prints its bytes, then reads the files back from it
// and prints what it reads. Built as PackFileCompare_asm and PackFileCompare_c (with
// LUNA_NO_INLINE_ASM); the two, and PackFileCompare_c in the 64-bit build, must print the same,
// so a 64-bit build writes the same pack files as the 32-bit one and reads them the same (#84,
// docs/64-bit.md). CI compares them.
//
// The files are made up here, so no game data is needed. Everything goes in a folder of its own
// under the temporary folder, which is removed at the end.
#include "CoStorage.h"
#include <stdio.h>
#include <string.h>

LONG g_lComponent = 0;	// dllmain.cpp's, which CoStorage counts itself in

static char g_szDir[MAX_PATH];

static void Path(char* szPath, const char* szName)
{
	wsprintf(szPath, "%s\\%s", g_szDir, szName);
}

static void WriteSource(const char* szName, const void* pData, DWORD dwSize)
{
	char szPath[MAX_PATH];
	Path(szPath, szName);
	FILE* fp = fopen(szPath, "wb");
	if (!fp)
	{
		printf("can't write %s\n", szName);
		return;
	}
	fwrite(pData, 1, dwSize, fp);
	fclose(fp);
}

static void PrintBytes(const char* szWhat, const unsigned char* p, DWORD dwSize)
{
	printf("%s: %lu bytes\n", szWhat, dwSize);
	for (DWORD i = 0; i < dwSize; i += 16)
	{
		printf("  %04lx:", i);
		for (DWORD j = i; j < i + 16 && j < dwSize; j++)
			printf(" %02x", p[j]);
		printf("\n");
	}
}

static void DumpPack(const char* szPack)
{
	char szPath[MAX_PATH];
	Path(szPath, szPack);
	FILE* fp = fopen(szPath, "rb");
	if (!fp)
	{
		printf("pack: NOT FOUND\n");
		return;
	}
	static unsigned char buffer[65536];
	DWORD dwSize = (DWORD)fread(buffer, 1, sizeof(buffer), fp);
	fclose(fp);
	PrintBytes("pack", buffer, dwSize);
}

static DWORD __stdcall Progress(DWORD dwCurCount, DWORD dwTotalCount, void* pArg)
{
	printf("  progress %lu/%lu%s\n", dwCurCount, dwTotalCount, pArg ? " (arg)" : "");
	return 0;
}

static CoStorage* NewStorage()
{
	CoStorage* pStorage = new CoStorage;
	pStorage->AddRef();
	pStorage->Initialize(64, 8, 256, FILE_ACCESS_METHOD_ONLY_PACK);
	return pStorage;
}

static void ReadBinary(I4DyuchiFileStorage* pStorage, const char* szName)
{
	void* pFP = pStorage->FSOpenFile((char*)szName, FSFILE_ACCESSMODE_BINARY);
	if (!pFP)
	{
		printf("read %s: NOT FOUND\n", szName);
		return;
	}
	unsigned char data[1024];
	DWORD dwTotal = 0;
	for (;;)
	{
		DWORD dwRead = pStorage->FSRead(pFP, data + dwTotal, 7);	// in pieces, to move the offset
		if (!dwRead)
			break;
		dwTotal += dwRead;
		if (dwTotal + 7 > sizeof(data))
			break;
	}
	char szWhat[300];
	wsprintf(szWhat, "read %s", szName);
	PrintBytes(szWhat, data, dwTotal);

	// Seeks, each followed by a read of up to 4 bytes.
	const struct { DWORD dwOffset; FSFILE_SEEK base; } seeks[] = {
		{ 3, FSFILE_SEEK_SET }, { 2, FSFILE_SEEK_CUR }, { 5, FSFILE_SEEK_END },
		{ 0, FSFILE_SEEK_END }, { 100000, FSFILE_SEEK_SET }, { 1, FSFILE_SEEK_SET },
	};
	for (int i = 0; i < int(sizeof(seeks) / sizeof(seeks[0])); i++)
	{
		DWORD dwPos = pStorage->FSSeek(pFP, seeks[i].dwOffset, seeks[i].base);
		unsigned char b[4] = { 0, 0, 0, 0 };
		DWORD dwRead = pStorage->FSRead(pFP, b, 4);
		printf("  seek %lu/%d: at %lu, read %lu: %02x %02x %02x %02x\n",
			seeks[i].dwOffset, int(seeks[i].base), dwPos, dwRead, b[0], b[1], b[2], b[3]);
	}
	pStorage->FSCloseFile(pFP);
}

static void ReadText(I4DyuchiFileStorage* pStorage, const char* szName)
{
	void* pFP = pStorage->FSOpenFile((char*)szName, FSFILE_ACCESSMODE_TEXT);
	if (!pFP)
	{
		printf("text %s: NOT FOUND\n", szName);
		return;
	}
	char szWord[64];
	int iValue;
	for (int i = 0; i < 10; i++)
	{
		strcpy(szWord, "-");
		iValue = -7;
		int r = pStorage->FSScanf(pFP, "%s %d", szWord, &iValue);
		printf("text %s: %d [%s] %d\n", szName, r, szWord, iValue);
		if (r == EOF)
			break;
	}
	pStorage->FSCloseFile(pFP);
}

static void ReadPack(const char* szPack, const char* const* pszNames, int iNameNum)
{
	CoStorage* pStorage = NewStorage();
	char szPath[MAX_PATH];
	Path(szPath, szPack);
	void* hPack = pStorage->MapPackFile(szPath);
	printf("map: %s\n", hPack ? "ok" : "FAILED");
	if (!hPack)
	{
		pStorage->Release();
		return;
	}

	FSPACK_FILE_INFO info;
	memset(&info, 0, sizeof(info));
	pStorage->GetPackFileInfo(hPack, &info);
	printf("info: version %lu, %lu files, flag %lu\n", info.dwVersion, info.dwFileItemNum, info.dwFlag);
	printf("files: %lu\n", pStorage->GetFileNum(hPack));

	FSFILE_ATOM_INFO* pList = NULL;
	DWORD dwNum = pStorage->CreateFileInfoList(hPack, &pList, 64);
	for (DWORD i = 0; i < dwNum; i++)
	{
		printf("  %s: total %lu, at %lu, size %lu, name length %lu\n", pList[i].pszFileName,
			pList[i].dwTotalSize, pList[i].dwPositionInPackFile, pList[i].dwRealFileSize, pList[i].dwFileNameLen);
	}
	pStorage->DeleteFileInfoList(hPack, pList);

	for (int i = 0; i < iNameNum; i++)
	{
		printf("exists %s: %d\n", pszNames[i], pStorage->IsExistInFileStorage((char*)pszNames[i]));
		ReadBinary(pStorage, pszNames[i]);
	}
	ReadText(pStorage, "data\\SCRIPT.txt");
	pStorage->Release();
}

static int Run()
{
	char szTemp[MAX_PATH];
	GetTempPath(MAX_PATH, szTemp);
	wsprintf(g_szDir, "%sluna-packfile-compare-%lu", szTemp, GetCurrentProcessId());
	if (!CreateDirectory(g_szDir, NULL))
	{
		printf("can't make the folder\n");
		return 1;
	}

	// Files of a few sizes, with every byte value, an empty one and a text one.
	unsigned char all[256];
	for (int i = 0; i < 256; i++)
		all[i] = (unsigned char)i;
	// It ends right after a number: once a scan starts at the end of the text, the assembly moves
	// on by an argument's address, and the C version doesn't (see VSScanf in storage_asm.cpp).
	const char script[] = "alpha 1\r\nbeta -22\r\n\tgamma 333\r\nlast 4444";
	WriteSource("Model.MOD", all, 256);
	WriteSource("tiny.anm", "xyz", 3);
	WriteSource("empty.mtl", "", 0);
	WriteSource("script.txt", script, sizeof(script) - 1);
	WriteSource("Texture.TGA", all + 100, 45);

	// A new pack.
	const char* szPack = "test.pak";
	{
		CoStorage* pStorage = NewStorage();
		char szPath[MAX_PATH];
		Path(szPath, szPack);
		void* hPack = pStorage->MapPackFile(szPath);
		printf("create: %s\n", hPack ? "ok" : "FAILED");
		if (hPack)
		{
			pStorage->LockPackFile(hPack, 0);
			const char* szNames[] = { "Model.MOD", "tiny.anm", "empty.mtl", "script.txt" };
			for (int i = 0; i < 4; i++)
			{
				Path(szPath, szNames[i]);
				printf("insert %s: %d\n", szNames[i], pStorage->InsertFileToPackFile(hPack, szPath));
			}
			printf("unlock: %d\n", pStorage->UnlockPackFile(hPack, Progress));
		}
		pStorage->Release();
	}
	DumpPack(szPack);
	const char* szNames[] = { "model.mod", "C:\\anywhere\\TINY.ANM", "empty.mtl", "texture.tga", "missing.bin" };
	ReadPack(szPack, szNames, 5);

	// Change it: a new file, a file replaced with other data, and a file deleted. The files left
	// are copied from the old pack.
	WriteSource("tiny.anm", "a longer replacement", 20);
	{
		CoStorage* pStorage = NewStorage();
		char szPath[MAX_PATH];
		Path(szPath, szPack);
		void* hPack = pStorage->MapPackFile(szPath);
		printf("reopen: %s\n", hPack ? "ok" : "FAILED");
		if (hPack)
		{
			pStorage->LockPackFile(hPack, 0);
			Path(szPath, "Texture.TGA");
			printf("insert Texture.TGA: %d\n", pStorage->InsertFileToPackFile(hPack, szPath));
			Path(szPath, "tiny.anm");
			printf("insert tiny.anm: %d\n", pStorage->InsertFileToPackFile(hPack, szPath));
			printf("delete empty.mtl: %d\n", pStorage->DeleteFileFromPackFile((char*)"empty.mtl"));
			printf("unlock: %d\n", pStorage->UnlockPackFile(hPack, NULL));
		}
		pStorage->Release();
	}
	DumpPack(szPack);
	ReadPack(szPack, szNames, 5);

	const char* szAll[] = { "Model.MOD", "tiny.anm", "empty.mtl", "script.txt", "Texture.TGA", "test.pak" };
	for (int i = 0; i < 6; i++)
	{
		char szPath[MAX_PATH];
		Path(szPath, szAll[i]);
		DeleteFile(szPath);
	}
	RemoveDirectory(g_szDir);
	return 0;
}

int main()
{
	setvbuf(stdout, 0, _IONBF, 0);	// keep what was printed if a version crashes
	return Run();
}
