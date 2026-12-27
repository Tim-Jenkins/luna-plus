// Runs the 4DyuchiGXGeometry functions that have both assembly and C versions, and prints what
// they do. Built as GeometryCompare_asm and GeometryCompare_c (with LUNA_NO_INLINE_ASM); the two,
// and GeometryCompare_c in the 64-bit build, must print the same. CI compares them (#84,
// docs/64-bit.md).
//
// Not here: the __asm int 3 and nop that became __debugbreak() and __nop(), the same instructions.
#include "geometry_asm.h"
#include "CheckClock.h"
#include <stdio.h>
#include <string.h>

// MultipyColor writes 4 bytes; the guards either side must stay.
static void Colour(DWORD c1, DWORD c2)
{
	DWORD buf[3] = { 0xa5a5a5a5, 0x5a5a5a5a, 0xa5a5a5a5 };
	MultipyColor(&buf[1], c1, c2);
	printf(" %08lx&%08lx=%08lx%s", c1, c2, buf[1],
		(buf[0] == 0xa5a5a5a5 && buf[2] == 0xa5a5a5a5) ? "" : "(GUARD WRITTEN)");
}

// Render functions record what they were called with, as offsets into these buffers.
static char g_geometry[64];
static char g_items[256];
static int g_calls;
static char g_log[512];
static int Offset(const void* p, const char* base) { return p ? int((const char*)p - base) : -1; }

static BOOL __stdcall RenderA(CoGeometry* pGeometry, char* pItem)
{
	g_calls++;
	sprintf(g_log + strlen(g_log), " A(%d,%d)", Offset(pGeometry, g_geometry), Offset(pItem, g_items));
	return TRUE;
}
static BOOL __stdcall RenderB(CoGeometry* pGeometry, char* pItem)
{
	g_calls++;
	sprintf(g_log + strlen(g_log), " B(%d,%d,%d)", Offset(pGeometry, g_geometry), Offset(pItem, g_items), pItem[0]);
	return FALSE;
}

static int Run()
{
	// Colours: identities, single bytes and mixed patterns.
	printf("colour:");
	const DWORD colours[][2] = {
		{ 0, 0 }, { 0xffffffff, 0xffffffff }, { 0xffffffff, 0 }, { 0, 0xffffffff },
		{ 0x12345678, 0x9abcdef0 }, { 0xff808080, 0xff7f7f7f }, { 0x80ff00ff, 0xffffffff },
		{ 0xdeadbeef, 0xff000000 }, { 0x000000ff, 0x00ff00ff }, { 0xa5a5a5a5, 0x5a5a5a5a },
		{ 0xfedcba98, 0x76543210 }, { 0x01020408, 0x10204080 },
	};
	for (int i = 0; i < int(sizeof(colours) / sizeof(colours[0])); i++)
		Colour(colours[i][0], colours[i][1]);
	printf("\n");

	// Three passes of the same pattern of calls, so a stack left unbalanced would show (or crash).
	for (int i = 0; i < int(sizeof(g_items)); i++) g_items[i] = char(i & 0x7f);
	for (int pass = 0; pass < 3; pass++)
	{
		CallRenderFunc((void*)RenderA, (CoGeometry*)g_geometry, g_items);
		CallRenderFunc((void*)RenderB, (CoGeometry*)(g_geometry + 8), g_items + 40);
		CallRenderFunc((void*)RenderA, (CoGeometry*)(g_geometry + 16), g_items + 255);
		CallRenderFunc((void*)RenderB, (CoGeometry*)g_geometry, g_items + 100);
	}
	CallRenderFunc((void*)RenderA, 0, 0);	// null arguments go through as they are (printed as -1)
	printf("render: calls %d,%s\n", g_calls, g_log);

	// Low 32 bits of the time stamp counter: two readings must differ, by a plausible amount.
	unsigned int t0 = GetLowClock();
	Sleep(20);
	unsigned int t1 = GetLowClock();
	unsigned int d = t1 - t0;	// wraps correctly with unsigned arithmetic
	printf("clock: %s\n", (d > 1000 && d < 0x80000000u) ? "advances" : "WRONG");
	return 0;
}
int main()
{
	setvbuf(stdout, 0, _IONBF, 0);	// keep what was printed if a version crashes
	return Run();
}
