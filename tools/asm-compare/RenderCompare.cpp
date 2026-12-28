// Runs the 4DYUCHIGX_RENDER functions that have both assembly and C versions, and prints what
// they do. Built as RenderCompare_asm and RenderCompare_c (with LUNA_NO_INLINE_ASM); the two, and
// RenderCompare_c in the 64-bit build, must print the same. CI compares them (#84,
// docs/64-bit.md).
//
// Not here: the __asm int 3 and nop that became __debugbreak() and __nop(), the same instructions.
#include "render_asm.h"
#include <stdio.h>
#include <string.h>

static DWORD g_seed = 2024;
static DWORD Rand(DWORD n)		// 0 .. n-1
{
	g_seed = g_seed * 1103515245 + 12345;
	return (g_seed >> 8) % n;
}

static DWORD Hash(const void* p, size_t len)
{
	DWORD h = 2166136261u;
	for (size_t i = 0; i < len; i++) h = (h ^ ((const BYTE*)p)[i]) * 16777619u;
	return h;
}

static void Keys()
{
	// A text-like key followed by bytes that must not count, at every alignment the font cache
	// could pass.
	BYTE buf[64];
	for (int i = 0; i < int(sizeof(buf)); i++) buf[i] = BYTE(0x11 * (i % 15) + 1);
	const DWORD buckets[] = { 1, 7, 64, 1000, 4093, 0x7fffffff, 0xffffffff };

	printf("key:");
	for (DWORD size = 1; size <= 21; size++)
		for (int b = 0; b < int(sizeof(buckets) / sizeof(buckets[0])); b++)
			printf(" %lu/%lu=%lu", size, buckets[b], FontHashKey(buf + (size % 4), size, buckets[b]));
	printf("\n");

	// Real strings, as CFontHash hashes them.
	const char* strings[] = { "a", "OK", "Cancel", "Alker Harbor", "Lv 10", "                ",
		"\xff\xfe\xfd", "Hello, world! 1234567890" };
	printf("key strings:");
	for (int i = 0; i < int(sizeof(strings) / sizeof(strings[0])); i++)
		printf(" %lu", FontHashKey((void*)strings[i], DWORD(strlen(strings[i])), 1021));
	printf("\n");

	// Size 0: the assembly ORs the first DWORD in 2^32 times, so this takes a few seconds.
	printf("key size 0: %lu\n", FontHashKey(buf, 0, 1009));
}

static void TextImages()
{
	// Pixels: 0 (stays 0), values with and without the top bit, and random ones.
	static WORD src[40 * 30];
	static BYTE dest[8 + 100 * 30 + 8];
	const int sizes[][3] = {	// width, height, destination pitch in bytes
		{ 1, 1, 2 }, { 1, 5, 4 }, { 7, 1, 14 }, { 3, 3, 8 }, { 16, 16, 32 }, { 16, 16, 40 },
		{ 40, 30, 100 }, { 33, 7, 96 },
	};
	for (int s = 0; s < int(sizeof(sizes) / sizeof(sizes[0])); s++)
	{
		int w = sizes[s][0], h = sizes[s][1], pitch = sizes[s][2];
		for (int i = 0; i < w * h; i++)
		{
			DWORD r = Rand(6);
			src[i] = r == 0 ? 0 : r == 1 ? 0x8000 : r == 2 ? 0x7fff : r == 3 ? 0xffff : WORD(Rand(0x10000));
		}
		memset(dest, 0xcd, sizeof(dest));
		CopyTextImage((char*)dest + 8, pitch, (char*)src, w, h);
		// Only the pixels are written: the padding at the end of each row and the guards stay.
		int untouched = 1;
		for (int i = 0; i < 8; i++)
			if (dest[i] != 0xcd || dest[8 + pitch * h + i] != 0xcd) untouched = 0;
		for (int y = 0; y < h; y++)
			for (int x = w * 2; x < pitch; x++)
				if (dest[8 + y * pitch + x] != 0xcd) untouched = 0;
		printf("text %dx%d pitch %d: %08lx%s |", w, h, pitch, Hash(dest, sizeof(dest)), untouched ? "" : " (PADDING WRITTEN)");
		for (int i = 0; i < 8 && i < w * h; i++)
			printf(" %04x", ((WORD*)(dest + 8))[i]);
		printf("\n");
	}
}

// Cache items as CIBCache and CVBCache keep them: the int compared is not at the start.
struct ITEM
{
	void*	pOwner;
	int		iCmp;
	DWORD	dwId;
};
static ITEM g_items[2000];
static void* g_order[2000];

static void Sort(const char* name, DWORD num, int pattern)
{
	for (DWORD i = 0; i < num; i++)
	{
		g_items[i].dwId = i;
		switch (pattern)
		{
		case 0: g_items[i].iCmp = int(Rand(1000000)) - 500000; break;	// random
		case 1: g_items[i].iCmp = int(Rand(4)); break;						// many the same
		case 2: g_items[i].iCmp = int(i); break;							// sorted
		case 3: g_items[i].iCmp = int(num - i); break;						// reversed
		case 4: g_items[i].iCmp = 7; break;									// all the same
		case 5: g_items[i].iCmp = (i & 1) ? 0x7fffffff : int(0x80000000u + Rand(3)); break;	// extremes
		case 6: g_items[i].iCmp = int(i % 5) * 1000 - int(i / 5); break;	// saw tooth
		}
		g_order[i] = &g_items[i];
	}
	QSortCacheItems(g_order, num, DWORD(offsetof(ITEM, iCmp)));

	int sorted = 1;
	for (DWORD i = 1; i < num; i++)
		if (((ITEM*)g_order[i - 1])->iCmp > ((ITEM*)g_order[i])->iCmp) sorted = 0;
	DWORD ids[2000];
	for (DWORD i = 0; i < num; i++) ids[i] = ((ITEM*)g_order[i])->dwId;
	printf("sort %s %lu: %s %08lx |", name, num, sorted ? "sorted" : "NOT SORTED", Hash(ids, num * sizeof(DWORD)));
	for (DWORD i = 0; i < num && i < 12; i++) printf(" %lu", ids[i]);
	printf("\n");
}

static int Run()
{
	Keys();
	TextImages();

	const char* names[] = { "random", "few", "sorted", "reversed", "same", "extremes", "saw" };
	const DWORD nums[] = { 0, 1, 2, 3, 4, 5, 8, 17, 100, 2000 };
	for (int p = 0; p < 7; p++)
		for (int n = 0; n < int(sizeof(nums) / sizeof(nums[0])); n++)
			Sort(names[p], nums[n], p);
	return 0;
}
int main()
{
	setvbuf(stdout, 0, _IONBF, 0);	// keep what was printed if a version crashes
	return Run();
}
