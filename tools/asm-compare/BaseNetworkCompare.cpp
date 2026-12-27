// Runs the [Lib]BaseNetwork functions that have both assembly and C versions, and prints what
// they do. Built as BaseNetworkCompare_asm and BaseNetworkCompare_c (with LUNA_NO_INLINE_ASM); the
// two, and BaseNetworkCompare_c in the 64-bit build, must print the same. CI compares them (#84,
// docs/64-bit.md).
//
// Not here: an index creator of 1, which the assembly's InitializeIndexDesc never finishes.
#include "stdafx.h"
#include "create_index.h"
#include "basenetwork_asm.h"
#include <stdio.h>

static DWORD g_seed = 777;
static DWORD Rand(DWORD n)		// 0 .. n-1
{
	g_seed = g_seed * 1103515245 + 12345;
	return (g_seed >> 8) % n;
}

static void IndexCreator(DWORD dwMax)
{
	CIndexCreator ic;
	ic.Initialize(dwMax);
	printf("ic %lu:", dwMax);
	for (DWORD i = 0; i < dwMax + 2; i++) printf(" %lu", ICAllocIndex(&ic));	// past the last: 0
	printf(" n=%lu |", ic.GetIndexNum());
	// Frees, including one twice and index 0 (never allocated): those do nothing.
	ICFreeIndex(&ic, 2); ICFreeIndex(&ic, 1); ICFreeIndex(&ic, 2); ICFreeIndex(&ic, dwMax); ICFreeIndex(&ic, 0);
	printf(" n=%lu |", ic.GetIndexNum());
	for (int i = 0; i < 5; i++) printf(" %lu", ICAllocIndex(&ic));
	printf(" n=%lu\n", ic.GetIndexNum());
}

static void IndexCreatorRandom()
{
	// The client's network uses 30.
	CIndexCreator ic;
	ic.Initialize(30);
	BOOL used[31] = { 0 };
	printf("ic random:");
	for (int step = 0; step < 300; step++)
	{
		if (Rand(2))
		{
			DWORD index = ICAllocIndex(&ic);
			if (index) used[index] = TRUE;
			printf(" +%lu", index);
		}
		else
		{
			DWORD index = Rand(31);
			ICFreeIndex(&ic, index);
			printf(" -%lu%s", index, used[index] ? "" : "!");
			used[index] = FALSE;
		}
	}
	printf(" n=%lu\n", ic.GetIndexNum());
}

// Threads add to a counter with no other protection than the spin lock.
static volatile DWORD g_counter;
static unsigned int WINAPI Adder(void*)
{
	for (int i = 0; i < 200000; i++)
	{
		SwitchQueEnter();
		DWORD v = g_counter;
		g_counter = v + 1;
		SwitchQueLeave();
	}
	return 0;
}

static void SpinLock()
{
	printf("lock: %08lx", g_dwSpinFlag);
	SwitchQueEnter();
	printf(" held %08lx", g_dwSpinFlag);
	SwitchQueLeave();
	printf(" free %08lx", g_dwSpinFlag);

	HANDLE threads[4];
	for (int i = 0; i < 4; i++)
		threads[i] = (HANDLE)_beginthreadex(NULL, 0, Adder, NULL, 0, NULL);
	WaitForMultipleObjects(4, threads, TRUE, INFINITE);
	for (int i = 0; i < 4; i++) CloseHandle(threads[i]);
	printf(" | 4 threads: %lu, %08lx\n", g_counter, g_dwSpinFlag);
}

static int Run()
{
	const DWORD sizes[] = { 2, 3, 6, 30 };
	for (int i = 0; i < 4; i++) IndexCreator(sizes[i]);
	IndexCreatorRandom();
	SpinLock();
	return 0;
}
int main()
{
	setvbuf(stdout, 0, _IONBF, 0);	// keep what was printed if a version crashes
	return Run();
}
