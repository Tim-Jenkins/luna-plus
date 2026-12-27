// Runs the 4DyuchiFileStorage functions that have both assembly and C versions, and prints what
// they do. Built as StorageCompare_asm and StorageCompare_c (with LUNA_NO_INLINE_ASM); the two,
// and StorageCompare_c in the 64-bit build, must print the same. CI compares them (#84,
// docs/64-bit.md).
//
// Not here: SScanf with a field left to read once it's at the end of the memory. The assembly then
// moves on by the field's address (docs/64-bit.md), which differs from build to build.
#include "storage_asm.h"
#include <string.h>

static void Spaces()
{
	printf("space:");
	for (int c = 0; c < 256; c++)
		if (IsSpace(c)) printf(" %02x", c);
	const int others[] = { 0x100, 0x109, 0x120, 0x141, -1, int(0x80000020) };
	for (int i = 0; i < int(sizeof(others) / sizeof(others[0])); i++)
		printf(" %x=%d", others[i], IsSpace(others[i]));
	printf("\n");
}

// The memory SScanf reads, ending at g_pMemLast, with something after it that must not be read.
static char g_mem[256];
static char* Mem(const char* text)
{
	size_t len = strlen(text);
	memcpy(g_mem, text, len);
	memcpy(g_mem + len, "\0!!NOT READ!!", 14);
	g_pMemLast = g_mem + len;
	return g_mem;
}

static void Scans()
{
	char s1[64], s2[64];
	int i1, i2, x1;
	DWORD u1;
	float f1, f2;

#define CLEAR() (strcpy(s1, "-"), strcpy(s2, "-"), i1 = i2 = x1 = -7, u1 = 7, f1 = f2 = -7.0f)
	int r;

	CLEAR(); r = SScanf(Mem("  hello 123 -45 3.25 ff\n"), "%s %d %d %f %x", s1, &i1, &i2, &f1, &x1);
	printf("scan 1: %d [%s] %d %d %.9g %x\n", r, s1, i1, i2, f1, x1);

	CLEAR(); r = SScanf(Mem("\t\tModelName\r\nNext"), "%s", s1);
	printf("scan 2: %d [%s]\n", r, s1);

	CLEAR(); r = SScanf(Mem("4294967295 1A2b"), "%u %x", &u1, &x1);
	printf("scan 3: %d %lu %x\n", r, u1, x1);

	CLEAR(); r = SScanf(Mem("1e3 -0.5"), "%f%f", &f1, &f2);
	printf("scan 4: %d %.9g %.9g\n", r, f1, f2);

	// Text and spaces around the fields are not compared with the format.
	CLEAR(); r = SScanf(Mem("x=10 y=20"), "x=%s y=%s", s1, s2);
	printf("scan 5: %d [%s] [%s]\n", r, s1, s2);

	// Spaces up to the end: the second field reads nothing.
	CLEAR(); r = SScanf(Mem("last    "), "%s %s", s1, s2);
	printf("scan 6: %d [%s] [%s]\n", r, s1, s2);

	CLEAR(); r = SScanf(Mem("   "), "%d", &i1);
	printf("scan 7: %d %d\n", r, i1);

	CLEAR(); r = SScanf(Mem("abc"), "no fields");
	printf("scan 8: %d\n", r);

	CLEAR(); r = SScanf(Mem("7fffffff 80000000 0 FFFFFFFF"), "%x %x %x %x", &x1, &i1, &i2, &u1);
	printf("scan 9: %d %x %x %x %lx\n", r, x1, i1, i2, u1);

	CLEAR(); r = SScanf(Mem("-2147483648 2147483647 99999999999"), "%d %d %u", &i1, &i2, &u1);
	printf("scan 10: %d %d %d %lu\n", r, i1, i2, u1);

	// A long word.
	char big[200], out[256];
	memset(big, 'w', sizeof(big) - 1);
	big[sizeof(big) - 1] = 0;
	r = SScanf(Mem(big), "%s", out);
	printf("scan 11: %d %d\n", r, int(strlen(out)));
#undef CLEAR
}

static int Scan(BOOL bFromPack, void* pFile, char* szFormat, ...)
{
	va_list args;
	va_start(args, szFormat);
	int r = ScanWithArgs(bFromPack, pFile, szFormat, args);
	va_end(args);
	return r;
}

static void Forwarding()
{
	char s1[64];
	int i1;
	float f1;

	// From pack memory, through SScanf.
	strcpy(s1, "-"); i1 = -7; f1 = -7.0f;
	int r = Scan(TRUE, Mem(" name 42 0.125 "), "%s %d %f", s1, &i1, &f1);
	printf("pack: %d [%s] %d %.9g\n", r, s1, i1, f1);
	r = Scan(TRUE, Mem("abc"), "nothing");
	printf("pack none: %d\n", r);

	// From a file, through fscanf.
	FILE* fp = tmpfile();
	if (!fp)
	{
		printf("file: NO TEMPORARY FILE\n");
		return;
	}
	fputs("total 7\n12 34 56 78\n1.5 word\n", fp);
	rewind(fp);
	int a = -7, b = -7, c = -7, d = -7;
	strcpy(s1, "-"); i1 = -7;
	r = Scan(FALSE, fp, "%s %d", s1, &i1);
	printf("file 1: %d [%s] %d\n", r, s1, i1);
	r = Scan(FALSE, fp, "%d %d %d %d", &a, &b, &c, &d);
	printf("file 2: %d %d %d %d %d\n", r, a, b, c, d);
	r = Scan(FALSE, fp, "no fields");
	printf("file none: %d at %ld\n", r, ftell(fp));
	r = Scan(FALSE, fp, "%f %s", &f1, s1);
	printf("file 3: %d %.9g [%s]\n", r, f1, s1);
	r = Scan(FALSE, fp, "%s", s1);
	printf("file end: %d\n", r);
	fclose(fp);
}

static int Run()
{
	Spaces();
	Scans();
	Forwarding();
	return 0;
}
int main()
{
	setvbuf(stdout, 0, _IONBF, 0);	// keep what was printed if a version crashes
	return Run();
}
