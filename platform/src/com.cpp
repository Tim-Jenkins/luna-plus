// The COM interface IDs the servers' libraries use in QueryInterface, and CoCreateGuid, for the
// Linux and macOS builds (#12, #84).
#include <objbase.h>
#include <sys/random.h>
#include <unistd.h>

extern "C" const IID IID_IUnknown = { 0x00000000, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
extern "C" const IID IID_IClassFactory = { 0x00000001, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };

HRESULT CoCreateGuid(GUID* guid)
{
	if (!guid)
		return E_INVALIDARG;
	if (getentropy(guid, sizeof(*guid)) != 0)	// Linux and macOS both have it
		return E_FAIL;
	guid->Data3 = WORD((guid->Data3 & 0x0FFF) | 0x4000);	// version 4
	guid->Data4[0] = BYTE((guid->Data4[0] & 0x3F) | 0x80);	// RFC 4122 variant
	return S_OK;
}
