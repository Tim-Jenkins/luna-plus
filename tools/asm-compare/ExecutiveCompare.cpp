// Runs the 4DYUCHIGXEXECUTIVE functions that have both assembly and C versions, and prints what
// they do. Built as ExecutiveCompare_asm and ExecutiveCompare_c (with LUNA_NO_INLINE_ASM); the two,
// and ExecutiveCompare_c in the 64-bit build, must print the same. CI compares them (#84,
// docs/64-bit.md).
//
// Not here: the __asm int 3 and nop that became __debugbreak() and __nop(), the same instructions.
#include "executive_asm.h"
#include <stdio.h>
#include <string.h>

// Classes with vtables, as CoGXObject, CoGXLight and CGXDecal have.
struct Base
{
	int		m_iValue;
	Base() : m_iValue(0) {}
	virtual ~Base() {}
	virtual const char* Name() { return "base"; }
	virtual int Value() { return m_iValue; }
};
struct Light : Base
{
	virtual const char* Name() { return "light"; }
	virtual int Value() { return m_iValue * 10; }
};
struct Decal : Base
{
	virtual const char* Name() { return "decal"; }
	virtual int Value() { return -m_iValue; }
};

// Memory as a pool hands it out: no constructor has run, then the members are set.
template <class T> static void Pooled(const char* label, int value)
{
	T* pDummy = new T;
	union { char bytes[sizeof(T) + 16]; void* align; } pool;
	memset(pool.bytes, 0xab, sizeof(pool.bytes));
	T* pObj = (T*)pool.bytes;
	pObj->m_iValue = value;
	CopyVTable(pObj, pDummy);

	// Only the vtable pointer is copied: the members and the bytes after the object stay.
	int untouched = 1;
	for (size_t i = sizeof(T); i < sizeof(pool.bytes); i++)
		if ((unsigned char)pool.bytes[i] != 0xab) untouched = 0;
	printf("%s: %s %d same=%d%s\n", label, pObj->Name(), pObj->Value(),
		memcmp(pObj, pDummy, sizeof(void*)) == 0, untouched ? "" : " (MORE WRITTEN)");
	delete pDummy;
}

static int Run()
{
	Pooled<Base>("object", 5);
	Pooled<Light>("light", 7);
	Pooled<Decal>("decal", 9);
	Pooled<Light>("light again", -3);
	return 0;
}
int main()
{
	setvbuf(stdout, 0, _IONBF, 0);	// keep what was printed if a version crashes
	return Run();
}
