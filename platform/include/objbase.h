// objbase.h for the Linux server build (#12): the bits of COM the servers' interfaces use.
// The DLLs are created through their factory exports (Create4DyuchiNET, CreateDBThread), so
// there's no registry; GUIDs only serve QueryInterface.
#pragma once
#include <windows.h>

typedef struct _GUID {
	DWORD Data1;
	WORD Data2;
	WORD Data3;
	BYTE Data4[8];
} GUID, IID, CLSID;
typedef GUID* LPGUID;
typedef IID* LPIID;
typedef CLSID* LPCLSID;
#ifdef __cplusplus
#define REFGUID const GUID&
#define REFIID const IID&
#define REFCLSID const IID&
static inline bool operator==(REFGUID a, REFGUID b) { return memcmp(&a, &b, sizeof(GUID)) == 0; }
static inline bool operator!=(REFGUID a, REFGUID b) { return !(a == b); }
#define IsEqualGUID(a, b) ((a) == (b))
#endif

#undef DEFINE_GUID
#define DEFINE_GUID(name, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) \
	extern "C" __attribute__((weak)) const GUID name = { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }

#define interface struct
#define STDMETHODCALLTYPE
#define STDMETHOD(method) virtual HRESULT method
#define STDMETHOD_(type, method) virtual type method
#define STDMETHODIMP HRESULT
// Exported, as a DLL's .def file exports its STDAPI functions (DllCreateInstance).
#define STDAPI extern "C" __attribute__((visibility("default"))) HRESULT
#define STDAPI_(type) extern "C" __attribute__((visibility("default"))) type
#define STDMETHODIMP_(type) type
#define PURE = 0
#define THIS_
#define THIS void
typedef void** PPVOID;

#define CLASS_E_NOAGGREGATION ((HRESULT)0x80040110L)
#define CLASS_E_CLASSNOTAVAILABLE ((HRESULT)0x80040111L)
#define REGDB_E_CLASSNOTREG ((HRESULT)0x80040154L)
#define CLSCTX_INPROC_SERVER 0x1

#ifdef __cplusplus
struct IUnknown {
	virtual HRESULT QueryInterface(REFIID riid, void** ppv) = 0;
	virtual ULONG AddRef() = 0;
	virtual ULONG Release() = 0;
	virtual ~IUnknown() {}
};
typedef IUnknown* LPUNKNOWN;
struct IClassFactory : public IUnknown {
	virtual HRESULT CreateInstance(IUnknown* outer, REFIID riid, void** ppv) = 0;
	virtual HRESULT LockServer(BOOL lock) = 0;
};
extern "C" const IID IID_IUnknown;
extern "C" const IID IID_IClassFactory;
#endif
static inline HRESULT CoInitialize(void* reserved) { (void)reserved; return S_OK; }
static inline void CoUninitialize(void) {}
static inline void CoFreeUnusedLibraries(void) {}
// A random (version 4) GUID.
HRESULT CoCreateGuid(GUID* guid);
#ifdef __cplusplus
// There is no registry of COM classes: CoCreateInstance always fails with REGDB_E_CLASSNOTREG.
// The engine's libraries are created through their DllCreateInstance exports instead
// (IExecutive's InitializeWithoutRegistry and InitializeFileStorageWithoutRegistry).
static inline HRESULT CoCreateInstance(REFCLSID, LPUNKNOWN, DWORD, REFIID, void** ppv)
{
	if (ppv)
		*ppv = NULL;
	return REGDB_E_CLASSNOTREG;
}
#endif
