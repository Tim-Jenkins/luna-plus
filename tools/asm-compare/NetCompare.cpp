// Runs the 4DyuchiNET_Latest functions that have both assembly and C versions on the same
// pseudo-random input, and prints what they do. Built twice, as NetCompare_asm and NetCompare_c
// (with LUNA_NO_INLINE_ASM), the two must print the same; CI compares them (#10, docs/64-bit.md).
// Pointers are printed as offsets, so a 64-bit build prints the same too.
// COverlappedSend::SendBuffer and SwitchQueThread need sockets and threads: the game tests them.
#include "que.h"
#include "read_memory_handle.h"
#include "write_memory_handle.h"
#include "memory_object.h"
#include "create_index.h"
#include <stdio.h>

static DWORD g_seed = 12345;
static DWORD Rand(DWORD n)		// 0 .. n-1
{
	g_seed = g_seed * 1103515245 + 12345;
	return (g_seed >> 8) % n;
}

static DWORD Hash(const char* p, DWORD len)
{
	DWORD h = 2166136261u;
	for (DWORD i = 0; i < len; i++) h = (h ^ (BYTE)p[i]) * 16777619u;
	return h;
}

static void IndexCreator()
{
	CIndexCreator ic;
	ic.Initialize(6);
	printf("ic:");
	for (int i = 0; i < 8; i++) printf(" %lu", ICAllocIndex(&ic));
	printf(" n=%lu |", ic.GetIndexNum());
	ICFreeIndex(&ic, 3); ICFreeIndex(&ic, 1); ICFreeIndex(&ic, 3); ICFreeIndex(&ic, 6); ICFreeIndex(&ic, 2);
	printf(" n=%lu |", ic.GetIndexNum());
	for (int i = 0; i < 5; i++) printf(" %lu", ICAllocIndex(&ic));
	printf(" n=%lu\n", ic.GetIndexNum());
}

#define OBJECTS 8
static MEMORY_OBJECT g_objects[OBJECTS];

static long Obj(MEMORY_OBJECT* p) { return p ? long(p - g_objects) : -1L; }

static void DumpWrite(CWriteMemoryHandle& h)
{
	MEMORY_OBJECT* head = h.GetMemoryObject();
	printf(" use=%lu free=%lu head=%ld |", h.GetUsageBytes(), h.GetReservedBytes(), Obj(head));
	for (MEMORY_OBJECT* p = head; p; p = p->m_pNext)
		printf(" %ld<%ld:%u,%u,%u,%u,%08lx", Obj(p->m_pPrv), Obj(p), p->m_bReservedBytes, p->m_bUsageBytes,
			p->m_bReadPosition, p->m_bWritePosition, Hash(p->m_pBuffer + p->m_bReadPosition, p->m_bUsageBytes));
	printf("\n");
}

static void WriteHandle()
{
	CWriteMemoryHandle h;
	h.SetMemory(g_objects, OBJECTS);
	printf("write init:");
	DumpWrite(h);

	char msg[300];
	for (int step = 0; step < 400; step++)
	{
		if (Rand(3))
		{
			DWORD len = Rand(200);
			for (DWORD i = 0; i < len; i++) msg[i] = char(Rand(256));
			BOOL ok = h.Push(msg, len);
			printf("push %lu -> %d", len, ok);
		}
		else
		{
			DWORD sent = h.GetUsageBytes() ? Rand(h.GetUsageBytes()) + 1 : 0;
			if (sent > 64 * 3 && Rand(2)) sent = 64 * 3;
			h.OnWrite(sent);
			printf("sent %lu", sent);
		}
		DumpWrite(h);
	}
}

static void ReadHandle()
{
	char memory[600];
	CReadMemoryHandle h;
	h.SetMemory(memory, sizeof(memory));
	WSABUF bufs[6];

	for (int step = 0; step < 300; step++)
	{
		// Receive some bytes: whole and partial messages, each a 2-byte length then the bytes.
		DWORD room = h.GetReservedBytes();
		DWORD size = room ? Rand(room < 150 ? room : 150) + 1 : 0;
		char* in = h.GetEntryPtr();
		for (DWORD i = 0; i < size; )
		{
			WORD len = WORD(Rand(40));
			for (int b = 0; b < 2 && i < size; b++, i++) in[i] = char(len >> (8 * b));
			for (DWORD k = 0; k < len && i < size; k++, i++) in[i] = char(Rand(256));
		}
		DWORD bufNum = Rand(6) + 1, bytes = 0xdead, num = 0xbeef;
		memset(bufs, 0, sizeof(bufs));
		h.OnRead(size, bufs, bufNum, &bytes, &num);
		printf("read %lu into %lu: bytes=%lu num=%lu free=%lu |", size, bufNum, bytes, num, h.GetReservedBytes());
		for (DWORD i = 0; i < num; i++)
			printf(" %ld:%lu:%08lx", long(bufs[i].buf - memory), bufs[i].len, Hash(bufs[i].buf, bufs[i].len));
		printf("\n");
		h.ResetMemory();
		if (h.GetReservedBytes() < MIN_READ_BYTES / 2)
			h.InitializeMemory();
	}
}

static void MsgQue()
{
	CMsgQue q(700);
	char msg[100];
	WSABUF bufs[4];
	for (int round = 0; round < 40; round++)
	{
		for (;;)
		{
			DWORD n = Rand(4) + 1, total = 0, num = 0xbeef;
			BOOL disconnect = Rand(5) == 0;
			for (DWORD i = 0; i < n; i++)
			{
				bufs[i].len = Rand(60);
				bufs[i].buf = msg + Rand(40);
				total += bufs[i].len;
			}
			for (int i = 0; i < 100; i++) msg[i] = char(Rand(256));
			if (disconnect) { n = 1; total = 0; }
			// Taken in the order MSVC evaluated the arguments of the call, right to left; clang
			// evaluates them left to right (#87).
			const DWORD flag = Rand(5);
			const DWORD index = 0x01000000 | Rand(1000);
			BOOL ok = PushMsg(&q, index, disconnect ? NULL : bufs, n, total, flag, &num);
			printf("push %lu,%lu%s -> %d num=%lu pos=%lu\n", n, total, disconnect ? " (disconnect)" : "", ok, ok ? num : 0, q.GetBufferPosition());
			if (!ok) break;
		}
		printf("get:");
		for (DWORD i = q.GetMsgNum(); i; i--)
		{
			MSG_CONTAINER* c = GetMsgContainer(&q);
			printf(" %08lx/%lu/%lu/%lu/%08lx", c->GetHeader(), c->GetContainerSize(), c->GetMsgLength(), c->GetFromAddr(),
				Hash(c->GetMsg(), c->GetMsgLength()));
		}
		printf("\n");
		q.Clear();
	}
}

static void Chain()
{
	MEMORY_OBJECT objs[5];
	memset(objs, 0xcc, sizeof(objs));
	InitializeMemoryObjectChain(objs, 5);
	printf("chain:");
	for (int i = 0; i < 5; i++)
		printf(" %ld<%d>%ld:%u,%u,%u,%u", objs[i].m_pPrv ? long(objs[i].m_pPrv - objs) : -1L, i,
			objs[i].m_pNext ? long(objs[i].m_pNext - objs) : -1L, objs[i].m_bReservedBytes, objs[i].m_bUsageBytes,
			objs[i].m_bReadPosition, objs[i].m_bWritePosition);
	printf("\n");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);
	InitializeCriticalSection(&g_csWrite);
	IndexCreator();
	Chain();
	WriteHandle();
	ReadHandle();
	MsgQue();
	return 0;
}
