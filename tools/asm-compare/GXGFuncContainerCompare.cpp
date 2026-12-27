// Runs 4DyuchiGXGFunc's containers and the other functions the engine uses that were 32-bit only
// (#84): the item queue, the two hash tables, DPCQ, the quick sorts, the 2-bit image functions
// and the resource pool. Prints what they do, so the 32-bit assembly, the 32-bit C versions, the
// 64-bit C versions and the Linux build can be compared (docs/64-bit.md). Nothing here needs
// Windows.
//
// Pointer-sized values are stored with their high half set in 64-bit builds, as a pointer above
// 4 GB has, and printed as their low half plus "!CUT" if the high half didn't come back, so every
// build prints the same. Addresses themselves are never printed.
#define GLOBAL_FUNC_DLL extern "C" __declspec(dllexport)
#include "global.h"
#include <stdio.h>
#include <string.h>

static const unsigned long long HIGH = 0xA5C3F00Dull;

// In 64-bit builds: HIGH in the high half. In 32-bit builds: just lo.
static DWORD_PTR Big(DWORD lo)
{
	return (DWORD_PTR)((HIGH << 32) | lo);
}
static const char* Cut(DWORD_PTR v)
{
	if (sizeof(v) == 8 && ((unsigned long long)v >> 32) != HIGH)
		return "!CUT";
	return "";
}
static unsigned Lo(DWORD_PTR v)
{
	return (unsigned)(v & 0xffffffff);
}

static DWORD g_dwSeed = 12345;
static DWORD Rand()
{
	g_dwSeed = g_dwSeed * 1103515245 + 12345;
	return (g_dwSeed >> 16) & 0x7fff;
}

static void PrintHex(const char* szName,const void* p,DWORD dwSize)
{
	printf("%s:",szName);
	for (DWORD i=0; i<dwSize; i++)
		printf("%s%02x",(i % 8) ? "" : " ",((const BYTE*)p)[i]);
	printf("\n");
}

// --- quick sorts -------------------------------------------------------------------------------

static void PrintSortInt(const char* szName,SORT_ITEM_INT* p,DWORD dwNum)
{
	printf("%s:",szName);
	for (DWORD i=0; i<dwNum; i++)
		printf(" %d/%u%s",p[i].iCmp,Lo((DWORD_PTR)p[i].pItem),Cut((DWORD_PTR)p[i].pItem));
	printf("\n");
}
static void PrintSortFloat(const char* szName,SORT_ITEM_FLOAT* p,DWORD dwNum)
{
	printf("%s:",szName);
	for (DWORD i=0; i<dwNum; i++)
		printf(" %.2f/%u%s",p[i].fCmp,Lo((DWORD_PTR)p[i].pItem),Cut((DWORD_PTR)p[i].pItem));
	printf("\n");
}
static void Sorts()
{
	SORT_ITEM_INT	ai[200];
	SORT_ITEM_FLOAT	af[200];
	const DWORD		dwSizes[] = { 0, 1, 2, 3, 7, 40 };

	for (DWORD s=0; s<sizeof(dwSizes)/sizeof(dwSizes[0]); s++)
	{
		const DWORD	n = dwSizes[s];
		char		szName[64];

		for (int dir=0; dir<2; dir++)
		{
			for (DWORD i=0; i<n; i++)
			{
				ai[i].iCmp = int(Rand() % 10) - 3;		// repeats, so the order of equal items shows
				ai[i].pItem = (void*)Big(i);
			}
			dir ? QSortIntDSC(ai,n) : QSortIntASC(ai,n);
			sprintf(szName,"qsort int %s %u",dir ? "dsc" : "asc",(unsigned)n);
			PrintSortInt(szName,ai,n);

			for (DWORD i=0; i<n; i++)
			{
				af[i].fCmp = float(Rand() % 12) / 4.0f - 1.0f;
				af[i].pItem = (void*)Big(i);
			}
			if (n > 2)
				af[1].fCmp = -0.0f;
			dir ? QSortFloatDSC(af,n) : QSortFloatASC(af,n);
			sprintf(szName,"qsort float %s %u",dir ? "dsc" : "asc",(unsigned)n);
			PrintSortFloat(szName,af,n);
		}
	}

	// Already sorted, reversed, all equal, and a long random array (as a checksum).
	for (DWORD i=0; i<12; i++) { ai[i].iCmp = int(i); ai[i].pItem = (void*)Big(i); }
	QSortIntASC(ai,12); PrintSortInt("qsort sorted",ai,12);
	QSortIntDSC(ai,12); PrintSortInt("qsort reversed",ai,12);
	for (DWORD i=0; i<12; i++) { ai[i].iCmp = 5; ai[i].pItem = (void*)Big(i); }
	QSortIntASC(ai,12); PrintSortInt("qsort equal asc",ai,12);
	QSortIntDSC(ai,12); PrintSortInt("qsort equal dsc",ai,12);

	for (DWORD i=0; i<200; i++) { ai[i].iCmp = int(Rand()) - 16384; ai[i].pItem = (void*)Big(i); }
	QSortIntASC(ai,200);
	DWORD	dwSum = 0;
	BOOL	bOrdered = TRUE;
	for (DWORD i=0; i<200; i++)
	{
		dwSum = dwSum * 31 + Lo((DWORD_PTR)ai[i].pItem);
		if (i && ai[i-1].iCmp > ai[i].iCmp)
			bOrdered = FALSE;
	}
	printf("qsort 200: %s %08x\n",bOrdered ? "ordered" : "NOT ORDERED",(unsigned)dwSum);
}

// --- DPCQ --------------------------------------------------------------------------------------

static char	g_szLog[4096];

static void Log(const char* szName,int iArgs,const DWORD_PTR* a)
{
	char	szCall[256];
	int		n = sprintf(szCall," %s(",szName);
	for (int i=0; i<iArgs; i++)
		n += sprintf(szCall + n,"%s%u%s",i ? "," : "",Lo(a[i]),Cut(a[i]));
	sprintf(szCall + n,")");
	strcat(g_szLog,szCall);
}
static int __stdcall F0()
{
	Log("f0",0,NULL);
	return 100;
}
static int __stdcall F1(DWORD_PTR a0)
{
	DWORD_PTR a[] = { a0 };
	Log("f1",1,a);
	return 101;
}
static int __stdcall F2(DWORD_PTR a0,DWORD_PTR a1)
{
	DWORD_PTR a[] = { a0, a1 };
	Log("f2",2,a);
	return 102;
}
static int __stdcall F3(DWORD_PTR a0,DWORD_PTR a1,DWORD_PTR a2)
{
	DWORD_PTR a[] = { a0, a1, a2 };
	Log("f3",3,a);
	return 103;
}
static int __stdcall F5(DWORD_PTR a0,DWORD_PTR a1,DWORD_PTR a2,DWORD_PTR a3,DWORD_PTR a4)
{
	DWORD_PTR a[] = { a0, a1, a2, a3, a4 };
	Log("f5",5,a);
	return 105;
}
static int __stdcall F8(DWORD_PTR a0,DWORD_PTR a1,DWORD_PTR a2,DWORD_PTR a3,DWORD_PTR a4,DWORD_PTR a5,DWORD_PTR a6,DWORD_PTR a7)
{
	DWORD_PTR a[] = { a0, a1, a2, a3, a4, a5, a6, a7 };
	Log("f8",8,a);
	return 108;
}
static void Dpcq()
{
	DWORD_PTR	args[8];
	for (DWORD i=0; i<8; i++)
		args[i] = Big(0x10 + i);
	int			ret[6];

	DPCQ_HANDLE	q = DPCQCreate();
	DPCQInitialize(q,512);
	for (int pass=0; pass<2; pass++)
	{
		for (int i=0; i<6; i++)
			ret[i] = -1;
		printf("dpcq push:");
		printf(" %d",DPCQPushDPC(q,(void*)F2,2,args,&ret[0],5));
		printf(" %d",DPCQPushDPC(q,(void*)F0,0,args,&ret[1],-1));
		printf(" %d",DPCQPushDPC(q,(void*)F8,8,args,&ret[2],5));
		printf(" %d",DPCQPushDPC(q,(void*)F1,1,args + 3,NULL,5));
		printf(" %d",DPCQPushDPC(q,(void*)F3,3,args + 2,&ret[3],2));
		printf(" %d",DPCQPushDPC(q,(void*)F5,5,args + 1,&ret[4],0));
		printf(" %d\n",DPCQPushDPC(q,(void*)F2,2,args + 6,&ret[5],5));

		g_szLog[0] = 0;
		pass ? DPCQProcessWithAscSort(q) : DPCQProcess(q);
		printf("dpcq %s:%s\n",pass ? "sorted" : "in order",g_szLog);
		printf("dpcq returns: %d %d %d %d %d %d\n",ret[0],ret[1],ret[2],ret[3],ret[4],ret[5]);
		DPCQClear(q);
	}
	DPCQRelease(q);

	// A small queue: 64 bytes, so 2 items by count; an 8-argument item and a 2-argument one fill
	// the buffer exactly.
	q = DPCQCreate();
	DPCQInitialize(q,64);
	printf("dpcq full:");
	printf(" %d",DPCQPushDPC(q,(void*)F8,8,args,NULL,0));
	printf(" %d",DPCQPushDPC(q,(void*)F2,2,args,NULL,0));
	printf(" %d",DPCQPushDPC(q,(void*)F0,0,args,NULL,0));
	DPCQClear(q);
	printf(" | %d",DPCQPushDPC(q,(void*)F8,8,args,NULL,0));
	printf(" %d",DPCQPushDPC(q,(void*)F3,3,args,NULL,0));
	g_szLog[0] = 0;
	DPCQProcess(q);
	printf(" |%s\n",g_szLog);
	DPCQRelease(q);
}

// --- ItemQueue ---------------------------------------------------------------------------------

struct ITEM_A { DWORD_PTR p; DWORD n; };
struct ITEM_B { DWORD a, b, c; };
struct ITEM_C { char s[5]; };

static void PrintQueueItem(DWORD dwType,char* pItem,void* pFunc)
{
	printf(" [%u f=%x%s ",(unsigned)dwType,Lo((DWORD_PTR)pFunc),Cut((DWORD_PTR)pFunc));
	if (dwType == 0)
	{
		ITEM_A	a;
		memcpy(&a,pItem,sizeof(a));
		printf("A %x%s %u]",Lo(a.p),Cut(a.p),(unsigned)a.n);
	}
	else if (dwType == 1)
	{
		ITEM_B	b;
		memcpy(&b,pItem,sizeof(b));
		printf("B %u %u %u]",(unsigned)b.a,(unsigned)b.b,(unsigned)b.c);
	}
	else
	{
		ITEM_C	c;
		memcpy(&c,pItem,sizeof(c));
		printf("C %.5s]",c.s);
	}
}
static void PrintQueue(const char* szName,ITEMQ_HANDLE q)
{
	char*	pItem;
	DWORD	dwType;
	void*	pFunc;

	printf("%s: n=%u (%u %u %u)",szName,(unsigned)GetItemNum(q),(unsigned)GetItemNumWithType(q,0),
		(unsigned)GetItemNumWithType(q,1),(unsigned)GetItemNumWithType(q,2));
	while ((pItem = GetItemSeq(q,&dwType,&pFunc)) != NULL)
		PrintQueueItem(dwType,pItem,pFunc);
	printf("\n");
}
static BOOL PushA(ITEMQ_HANDLE q,DWORD i)
{
	ITEM_A	a = { Big(0xA000 + i), i };
	return PushItem(q,0,(char*)&a);
}
static BOOL PushB(ITEMQ_HANDLE q,DWORD i)
{
	ITEM_B	b = { i, i * 2, 0xffffffff - i };
	return PushItem(q,1,(char*)&b);
}
static BOOL PushC(ITEMQ_HANDLE q,const char* sz)
{
	ITEM_C	c;
	memcpy(c.s,sz,5);
	return PushItem(q,2,(char*)&c);
}
static void ItemQueue()
{
	ITEMQ_HANDLE	q = CreateItemQueue();
	BeginInitialize(q,3);
	// (One call per statement: the order arguments are evaluated in differs between compilers.)
	printf("itemq types:");
	printf(" %d",SetType(q,0,sizeof(ITEM_A),(void*)Big(0xF0),4));
	printf(" %d",SetType(q,1,sizeof(ITEM_B),(void*)Big(0xF1),2));
	printf(" %d",SetType(q,2,sizeof(ITEM_C),(void*)Big(0xF2),3));
	printf(" %d\n",SetType(q,3,4,(void*)Big(0xF3),3));		// past the number of types: refused
	EndInitialize(q);

	printf("itemq push:");
	printf(" %d",PushA(q,0));
	printf(" %d",PushB(q,0));
	printf(" %d",PushC(q,"abcde"));
	printf(" %d",PushA(q,1));
	printf(" %d",PushB(q,1));
	printf(" %d",PushB(q,2));		// a third B: refused
	printf(" %d",PushA(q,2));
	printf(" %d",PushC(q,"fghij"));
	printf(" %d",PushA(q,3));
	printf(" %d\n",PushA(q,4));		// a fifth A: refused
	PrintQueue("itemq",q);
	printf("itemq after the end: %s\n",GetItemSeq(q,NULL,NULL) ? "AN ITEM" : "none");

	// By type and index: the same items, at the addresses the sequential read gave.
	ResetReadPosition(q);
	printf("itemq by type:");
	for (DWORD t=0; t<3; t++)
	{
		for (DWORD i=0; i<GetItemNumWithType(q,t); i++)
		{
			void*	pFunc;
			char*	pItem = GetItem(q,&pFunc,t,i);
			PrintQueueItem(t,pItem,pFunc);

			// It must be one of the items the sequential read returns.
			char*	pSeq;
			DWORD	dwType;
			void*	pSeqFunc;
			BOOL	bFound = FALSE;
			ResetReadPosition(q);
			while ((pSeq = GetItemSeq(q,&dwType,&pSeqFunc)) != NULL)
				bFound |= (pSeq == pItem && dwType == t);
			if (!bFound)
				printf("(NOT IN THE QUEUE)");
		}
	}
	printf("\n");

	ResetReadPosition(q);
	PrintQueue("itemq again",q);

	Clear(q);
	PrintQueue("itemq cleared",q);
	printf("itemq push:");
	printf(" %d",PushC(q,"klmno"));
	printf(" %d",PushA(q,5));
	printf(" %d\n",PushB(q,5));
	PrintQueue("itemq",q);
	ReleaseItemQueue(q);
}

// --- VBH ---------------------------------------------------------------------------------------

static DWORD	g_dwDeleted;
static void DelFuncCount(void* pVoid)
{
	g_dwDeleted = g_dwDeleted * 10 + (Lo((DWORD_PTR)pVoid) & 0xff);
	if (*Cut((DWORD_PTR)pVoid))
		g_dwDeleted = 0xdead;
}
static void PrintVBHSelect(VBHASH_HANDLE h,const void* pKey,DWORD dwSize,DWORD dwMax)
{
	DWORD_PTR	items[8];
	DWORD		n = VBHSelect(h,items,dwMax,(void*)pKey,dwSize);
	printf(" ");
	for (DWORD i=0; i<dwSize; i++)
	{
		const BYTE	c = ((const BYTE*)pKey)[i];
		printf(c >= 0x20 && c < 0x7f ? "%c" : "\\x%02x",c);
	}
	printf(":");
	for (DWORD i=0; i<n; i++)
		printf("%s%x%s",i ? "," : "",Lo(items[i]),Cut(items[i]));
	if (!n)
		printf("-");
}
static void Vbh()
{
	VBHASH_HANDLE	h = VBHCreate();
	VBHInitialize(h,7,12,16);

	// Keys of 1 to 12 bytes, so every path of the key function and the compare runs.
	const char*	szKeys[] = { "a", "ab", "abc", "abcd", "abcde", "abcdef", "abcdefg", "abcdefgh",
		"abcdefghi", "zyxwvutsrqpo", "A", "b\xe9", "AB" };
	const DWORD	dwKeyNum = sizeof(szKeys) / sizeof(szKeys[0]);

	printf("vbh insert:");
	for (DWORD i=0; i<dwKeyNum; i++)
		printf(" %d",VBHInsert(h,Big(0x100 + i),(void*)szKeys[i],(DWORD)strlen(szKeys[i])) != NULL);
	printf(" | too long %d",VBHInsert(h,Big(0x1ff),(void*)"0123456789abc",13) != NULL);
	printf(" | again %d",VBHInsert(h,Big(0x200),(void*)"abcd",4) != NULL);
	printf(" %d",VBHInsert(h,Big(0x201),(void*)"abcd",4) != NULL);
	printf(" | full %d",VBHInsert(h,Big(0x202),(void*)"q",1) != NULL);
	printf(" %d\n",VBHInsert(h,Big(0x203),(void*)"r",1) != NULL);

	printf("vbh select:");
	for (DWORD i=0; i<dwKeyNum; i++)
		PrintVBHSelect(h,szKeys[i],(DWORD)strlen(szKeys[i]),8);
	PrintVBHSelect(h,"abcd",4,2);
	PrintVBHSelect(h,"abcd",4,0);
	PrintVBHSelect(h,"abce",4,8);
	PrintVBHSelect(h,"abc",2,8);
	PrintVBHSelect(h,"zyxwvutsrqpx",12,8);
	printf("\n");

	DWORD_PTR	all[32];
	DWORD		n = VBHGetAllItem(h,all,32);
	printf("vbh all (%u):",(unsigned)n);
	for (DWORD i=0; i<n; i++)
		printf(" %x%s",Lo(all[i]),Cut(all[i]));
	printf(" | first 3: %u\n",(unsigned)VBHGetAllItem(h,all,3));

	// A search handle is the newest matching bucket; its key follows it.
	void*	pHandle = VBHGetSearchHandle(h,(void*)"abcdefg",7);
	void*	pMissing = VBHGetSearchHandle(h,(void*)"abcdefx",7);
	printf("vbh handle: %s key %.7s, missing %s\n",pHandle ? "found" : "NONE",
		pHandle ? (char*)VBHGetKeyPtr(pHandle) : "",pMissing ? "FOUND" : "none");
	VBHDelete(h,pHandle);
	printf("vbh deleted:");
	PrintVBHSelect(h,"abcdefg",7,8);
	g_dwDeleted = 0;
	DWORD	dwDeleted = VBHDeleteWithKey(h,(void*)"abcd",4,DelFuncCount);
	printf(" | with key %u called %u",(unsigned)dwDeleted,(unsigned)g_dwDeleted);
	PrintVBHSelect(h,"abcd",4,8);
	printf(" | insert %d",VBHInsert(h,Big(0x204),(void*)"q",1) != NULL);
	PrintVBHSelect(h,"q",1,8);
	printf("\n");
	VBHRelease(h);
}

// --- QBH ---------------------------------------------------------------------------------------

static void PrintQBHSelect(QBHASH_HANDLE h,DWORD_PTR dwKey,DWORD dwMax)
{
	DWORD_PTR	items[8];
	void*		pHandle = NULL;
	DWORD		n = QBHSelect(h,&pHandle,items,dwMax,dwKey);
	printf(" %u:",Lo(dwKey));
	for (DWORD i=0; i<n; i++)
		printf("%s%x%s",i ? "," : "",Lo(items[i]),Cut(items[i]));
	if (!n)
		printf("-");
	if (n && !pHandle)
		printf("(NO HANDLE)");
}
static void Qbh()
{
	QBHASH_HANDLE	h = QBHCreate();
	QBHInitialize(h,5,10);

	const DWORD	dwKeys[] = { 3, 8, 13, 3, 100, 0, 0xffffffff, 7, 12 };
	const DWORD	dwKeyNum = sizeof(dwKeys) / sizeof(dwKeys[0]);
	void*		pHandles[16];

	printf("qbh insert:");
	for (DWORD i=0; i<dwKeyNum; i++)
	{
		pHandles[i] = QBHInsert(h,Big(0x300 + i),dwKeys[i]);
		printf(" %d",pHandles[i] != NULL);
	}
	printf(" | full %d",QBHInsert(h,Big(0x3fe),42) != NULL);
	printf(" %d\n",QBHInsert(h,Big(0x3ff),43) != NULL);

	printf("qbh select:");
	for (DWORD i=0; i<dwKeyNum; i++)
		PrintQBHSelect(h,dwKeys[i],8);
	PrintQBHSelect(h,3,1);
	PrintQBHSelect(h,3,0);
	PrintQBHSelect(h,18,8);
	printf("\n");

	DWORD_PTR	all[32];
	DWORD		n = QBHGetAllItem(h,all,32);
	printf("qbh all (%u):",(unsigned)n);
	for (DWORD i=0; i<n; i++)
		printf(" %x%s",Lo(all[i]),Cut(all[i]));
	printf("\n");

	// The handle QBHSelect gives is the last match: deleting it leaves the other.
	DWORD_PTR	item[8];
	void*		pHandle = NULL;
	QBHSelect(h,&pHandle,item,8,3);
	QBHDelete(h,pHandle);
	QBHDelete(h,pHandles[1]);
	printf("qbh deleted:");
	PrintQBHSelect(h,3,8);
	PrintQBHSelect(h,8,8);
	printf(" | insert %d",QBHInsert(h,Big(0x3fd),8) != NULL);
	PrintQBHSelect(h,8,8);
	printf("\n");
	QBHRelease(h);

	// Keys that differ only above 4 GB are different keys (64-bit builds only).
#if defined(_WIN64) || defined(__LP64__)
	h = QBHCreate();
	QBHInitialize(h,5,10);
	QBHInsert(h,Big(1),(DWORD_PTR)7);
	QBHInsert(h,Big(2),Big(7));
	QBHInsert(h,Big(3),Big(7) + ((DWORD_PTR)1 << 40));
	void*	pH;
	BOOL	bDistinct = QBHSelect(h,&pH,item,8,Big(7)) == 1 && item[0] == Big(2);
	bDistinct &= QBHSelect(h,&pH,item,8,7) == 1 && item[0] == Big(1);
	printf("qbh keys above 4 GB: %s\n",bDistinct ? "distinct" : "MIXED UP");
	QBHRelease(h);
#else
	printf("qbh keys above 4 GB: distinct\n");	// there are none in 32-bit builds
#endif
}

// --- 2-bit images ------------------------------------------------------------------------------

static void Images()
{
	BYTE	src8[32], img2[8 + 2], img8[32 + 2], img16[3 * 24 + 4];

	for (DWORD i=0; i<32; i++)
		src8[i] = BYTE(Rand());
	memset(img2,0xee,sizeof(img2));
	Convert8BitTo2BitImage((char*)img2,(char*)src8,8,4);
	PrintHex("8 to 2",img2,sizeof(img2));

	memset(img8,0xee,sizeof(img8));
	Convert2BitTo8BitImage((char*)img8,(char*)img2,8,4);
	PrintHex("2 to 8",img8,sizeof(img8));

	memset(img16,0xee,sizeof(img16));
	Convert2BitTo16BitImageWithPitch((char*)img16,(char*)img2,8,3,24);
	PrintHex("2 to 16 (8x3, pitch 24)",img16,sizeof(img16));

	// A width that isn't a multiple of 4: each row starts 4 bytes short of the pitch.
	memset(img16,0xee,sizeof(img16));
	Convert2BitTo16BitImageWithPitch((char*)img16,(char*)img2,6,3,16);
	PrintHex("2 to 16 (6x3, pitch 16)",img16,40);

	// Pixels in a 6-wide image: the bit position comes from x alone.
	BYTE	px[8];
	memset(px,0,sizeof(px));
	const DWORD	ops[][4] = {
		// op (0 set, 1 sub, 2 add), x, y, colour
		{ 0, 0, 0, 3 }, { 0, 1, 0, 2 }, { 0, 2, 0, 1 }, { 0, 3, 0, 7 }, { 0, 1, 1, 3 }, { 0, 5, 2, 2 },
		{ 1, 0, 0, 1 }, { 1, 2, 0, 2 }, { 1, 1, 1, 3 }, { 1, 5, 2, 9 },
		{ 2, 0, 0, 1 }, { 2, 1, 0, 2 }, { 2, 4, 3, 1 }, { 2, 4, 3, 3 }, { 2, 3, 3, 6 },
		{ 0, 2, 3, 0 }, { 2, 2, 3, 0 }, { 1, 3, 0, 0 },
	};
	printf("pixels:");
	for (DWORD i=0; i<sizeof(ops)/sizeof(ops[0]); i++)
	{
		if (ops[i][0] == 0) SetPixel2BitImage((char*)px,ops[i][1],ops[i][2],6,4,ops[i][3]);
		else if (ops[i][0] == 1) SubPixel2BitImage((char*)px,ops[i][1],ops[i][2],6,4,ops[i][3]);
		else AddPixel2BitImage((char*)px,ops[i][1],ops[i][2],6,4,ops[i][3]);
		printf(" ");
		for (DWORD b=0; b<6; b++)
			printf("%02x",px[b]);
	}
	printf("\n");
}

// --- resource pool -----------------------------------------------------------------------------

static DWORD	g_dwAllocs;
static void* TestAllocResource(void* pArg1,void* pArg2,void* pArg3,DWORD dwSize)
{
	printf(" alloc(%x%s,%x%s,%x%s,%u)",Lo((DWORD_PTR)pArg1),Cut((DWORD_PTR)pArg1),Lo((DWORD_PTR)pArg2),
		Cut((DWORD_PTR)pArg2),Lo((DWORD_PTR)pArg3),Cut((DWORD_PTR)pArg3),(unsigned)dwSize);
	return (void*)Big(0x500 + g_dwAllocs++);
}
static void TestFreeResource(void* pResource)
{
	printf(" free(%x%s)",Lo((DWORD_PTR)pResource),Cut((DWORD_PTR)pResource));
}
static void ResourcePool()
{
	STRCPOOL_HANDLE	h = CreateResourcePool();
	RCPInitialize(h,3,TestAllocResource,TestFreeResource);

	BOOL		bEnable[4];
	DWORD_PTR	dwHandle[4];
	BOOL		bHandlesMatch = TRUE;
	printf("rcp:");
	for (DWORD i=0; i<4; i++)
	{
		bEnable[i] = TRUE;
		void*	pItem = RCPAlloc(h,&bEnable[i],&dwHandle[i],(void*)Big(i),(void*)Big(0x10 + i),(void*)Big(0x20 + i),i);
		bHandlesMatch &= pItem && dwHandle[i] == (DWORD_PTR)pItem;
	}
	// The fourth alloc freed the newest (the list's head) to make room.
	printf(" | enabled %d %d %d %d, handles %s |",bEnable[0],bEnable[1],bEnable[2],bEnable[3],
		bHandlesMatch ? "match" : "DIFFER");
	RCPFree(h,dwHandle[0]);
	RCPFree(h,dwHandle[1]);
	RCPFree(h,dwHandle[3]);
	printf(" | enabled %d %d %d %d\n",bEnable[0],bEnable[1],bEnable[2],bEnable[3]);
	RCPRelease(h);
}

int main()
{
	setvbuf(stdout,0,_IONBF,0);	// keep what was printed if a version crashes
	Sorts();
	Dpcq();
	ItemQueue();
	Vbh();
	Qbh();
	Images();
	ResourcePool();
	return 0;
}
