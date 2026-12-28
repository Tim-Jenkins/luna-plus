// Code page conversions for the macOS client (#89): MultiByteToWideChar and WideCharToMultiByte.
//
// The client is English only (#8), so the ANSI code page (CP_ACP) is single-byte text, as on an
// English Windows: each byte is the character with that code (Latin-1). CP_UTF8 is UTF-8. A wide
// character (WCHAR) is a wchar_t, 32 bits here, holding a code point.
#include <windows.h>
#include <string.h>

namespace
{
	// Decodes one UTF-8 sequence at text[*i], advancing *i; U+FFFD for a malformed one.
	unsigned DecodeUtf8(const unsigned char* text, int length, int* i)
	{
		const unsigned c = text[(*i)++];
		if (c < 0x80)
			return c;
		int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : -1;
		if (extra < 0)
			return 0xFFFD;
		unsigned code = c & (0x3F >> extra);
		for (; extra > 0; --extra)
		{
			if (*i >= length || (text[*i] & 0xC0) != 0x80)
				return 0xFFFD;
			code = (code << 6) | (text[(*i)++] & 0x3F);
		}
		return code;
	}

	int EncodeUtf8(unsigned code, char* out)
	{
		if (code < 0x80) { out[0] = char(code); return 1; }
		if (code < 0x800) { out[0] = char(0xC0 | (code >> 6)); out[1] = char(0x80 | (code & 0x3F)); return 2; }
		if (code < 0x10000)
		{
			out[0] = char(0xE0 | (code >> 12)); out[1] = char(0x80 | ((code >> 6) & 0x3F)); out[2] = char(0x80 | (code & 0x3F));
			return 3;
		}
		out[0] = char(0xF0 | (code >> 18)); out[1] = char(0x80 | ((code >> 12) & 0x3F));
		out[2] = char(0x80 | ((code >> 6) & 0x3F)); out[3] = char(0x80 | (code & 0x3F));
		return 4;
	}

	bool Supported(UINT codePage)
	{
		return codePage == CP_ACP || codePage == CP_UTF8;
	}
}

int MultiByteToWideChar(UINT codePage, DWORD, LPCSTR text, int length, LPWSTR wide, int wideSize)
{
	if (!text || !Supported(codePage) || wideSize < 0 || (wideSize > 0 && !wide))
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return 0;
	}
	// A length of -1 means up to and including the terminating zero.
	if (length < 0)
		length = int(strlen(text)) + 1;

	const unsigned char* bytes = (const unsigned char*)text;
	int count = 0;
	for (int i = 0; i < length;)
	{
		const unsigned code = codePage == CP_UTF8 ? DecodeUtf8(bytes, length, &i) : bytes[i++];
		if (wideSize > 0)
		{
			if (count >= wideSize)
			{
				SetLastError(ERROR_INSUFFICIENT_BUFFER);
				return 0;
			}
			wide[count] = WCHAR(code);
		}
		++count;
	}
	return count;
}

int WideCharToMultiByte(UINT codePage, DWORD, LPCWSTR wide, int length, LPSTR text, int size, LPCSTR defaultChar, LPBOOL usedDefault)
{
	if (!wide || !Supported(codePage) || size < 0 || (size > 0 && !text))
	{
		SetLastError(ERROR_INVALID_PARAMETER);
		return 0;
	}
	if (length < 0)
		length = int(wcslen(wide)) + 1;
	if (usedDefault)
		*usedDefault = FALSE;

	int count = 0;
	for (int i = 0; i < length; ++i)
	{
		char encoded[4];
		int n;
		const unsigned code = unsigned(wide[i]);
		if (codePage == CP_UTF8)
			n = EncodeUtf8(code, encoded);
		else if (code < 0x100)
		{
			encoded[0] = char(code);
			n = 1;
		}
		else
		{
			// Not in the code page: the default character, as Windows does.
			encoded[0] = defaultChar ? *defaultChar : '?';
			n = 1;
			if (usedDefault)
				*usedDefault = TRUE;
		}
		if (size > 0)
		{
			if (count + n > size)
			{
				SetLastError(ERROR_INSUFFICIENT_BUFFER);
				return 0;
			}
			memcpy(text + count, encoded, n);
		}
		count += n;
	}
	return count;
}
