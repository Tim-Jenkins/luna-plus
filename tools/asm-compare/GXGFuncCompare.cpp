// Runs the 4DyuchiGXGFunc functions that have both assembly and C versions, and prints what they
// do. Built twice, as GXGFuncCompare_asm and GXGFuncCompare_c (with LUNA_NO_INLINE_ASM), the two
// must print the same; CI compares them (#10, docs/64-bit.md).
#define GLOBAL_FUNC_DLL extern "C" __declspec(dllexport)
#include "global.h"
#include <stdio.h>

static int Run()
{
	// Index creator: alloc all, free some in an order, alloc again.
	INDEXCR_HANDLE ic = ICCreate();
	ICInitialize(ic, 6);
	printf("ic:");
	DWORD got[8];
	for (int i = 0; i < 8; i++) { got[i] = ICAllocIndex(ic); printf(" %lu", got[i]); }
	printf(" n=%lu |", ICGetIndexNum(ic));
	ICFreeIndex(ic, 3); ICFreeIndex(ic, 1); ICFreeIndex(ic, 3); ICFreeIndex(ic, 6); ICFreeIndex(ic, 2);
	printf(" n=%lu |", ICGetIndexNum(ic));
	for (int i = 0; i < 5; i++) printf(" %lu", ICAllocIndex(ic));
	printf(" n=%lu\n", ICGetIndexNum(ic));
	ICRelease(ic);

	// Memory pool: allocations as block numbers from the pool start, frees, reuse, growth.
	STMPOOL_HANDLE pool = CreateStaticMemoryPool();
	InitializeStaticMemoryPool(pool, 20, 3, 10);
	char* base = 0; char* p[12];
	printf("lal:");
	for (int i = 0; i < 12; i++)
	{
		p[i] = (char*)LALAlloc(pool);
		if (!base) base = p[i];
		printf(" %ld", p[i] ? long((p[i] - base) / (20 + sizeof(void*))) : -1L);
		if (p[i]) memset(p[i], i, 20);
	}
	printf(" n=%lu |", LALGetAllocatedNum(pool));
	LALFree(pool, p[4]); LALFree(pool, p[0]); LALFree(pool, 0); LALFree(pool, p[7]);
	printf(" n=%lu |", LALGetAllocatedNum(pool));
	for (int i = 0; i < 4; i++) { char* q = (char*)LALAlloc(pool); printf(" %ld", q ? long((q - base) / (20 + sizeof(void*))) : -1L); }
	printf(" n=%lu intact=%d\n", LALGetAllocatedNum(pool), p[5][19] == 5 && p[8][0] == 8);
	ReleaseStaticMemoryPool(pool);

	// Lowercasing: only A..Z change; the destination's other bytes stay.
	char src[] = "AbZ[@\xC1\xB0 Mixed CASE 09", dst[sizeof(src)];
	memset(dst, '#', sizeof(dst)); dst[sizeof(dst) - 1] = 0;
	CharToSmallASCII(dst, src, 10); printf("lower: [%s]", dst);
	memset(dst, '#', sizeof(dst)); dst[sizeof(dst) - 1] = 0;
	CharToSmallASCIILen(dst, src); printf(" [%s]", dst);
	memset(dst, '#', sizeof(dst)); dst[sizeof(dst) - 1] = 0;
	CharToSmallASCII(dst, src, 0); printf(" [%s]\n", dst);

	// Validity checks.
	DWORD bad = 0xffc00000; float fbad = *(float*)&bad;
	VECTOR3 v[2] = { { 1, 2, 3 }, { 4, fbad, 6 } };
	VECTOR3 w[2] = { { fbad, 2, 3 }, { 4, 5, 6 } };
	// (Not IsValidVector3(v, 2): the assembly only ever checks the first float, the C version all.)
	printf("valid: %d %d %d | v3 %d %d\n", IsValidFloat(1.5f), IsValidFloat(fbad), IsValidFloat(-0.0f),
		IsValidVector3(v, 1), IsValidVector3(w, 2));

	// Frame counter: frames counted per second.
	PERFORMANCE_CONTEXT ctx = {};
	ctx.dwPrvTick = GetTickCount();
	int seconds = 0;
	BeginAnalyze(&ctx);
	DWORD start = GetTickCount();
	while (GetTickCount() - start < 2100)
	{
		BeginAnalyze(&ctx);
		Sleep(10);
		seconds += EndAnalyze(&ctx);
	}
	// Timing varies, so only whether the counts are plausible. A busy CI runner can stretch
	// Sleep(10) well past 10 ms, so the lower bound is loose (macOS run 52204032174).
	printf("perf: seconds %s, frames per second %s\n", seconds >= 1 ? "counted" : "NOT COUNTED",
		(ctx.dwAvgFrame >= 5 && ctx.dwAvgFrame < 120) ? "plausible" : "WRONG");

	DWORD eip = 0; GetEIP(&eip); printf("eip: %s\n", eip ? "set" : "zero");
	return 0;
}
int main()
{
	setvbuf(stdout, 0, _IONBF, 0);	// keep what was printed if a version crashes
	return Run();
}
