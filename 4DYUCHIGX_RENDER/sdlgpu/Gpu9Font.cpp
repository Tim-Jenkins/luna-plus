// ID3DXFont on FreeType, for the SDL GPU device (#88).
//
// D3DX draws text with GDI's glyphs. To come close, glyphs are rasterized the way GDI does for
// TrueType fonts: hinted with the classic (v35) interpreter, the font's gasp table deciding
// between gray and monochrome at each size, and its embedded bitmaps used where it has them.
// Bold for a face without a bold style is GDI's: one pixel of overstrike and one more of advance.
// Line metrics are the OS/2 table's Windows ascent and descent, as GDI's tmAscent and tmDescent.
//
// The font file comes from the game's data (Data/Interface/Windows/<face>.ttf, which the client
// registers with GDI), from GDI (any font the process can use, on Windows), from the system's font
// folders (on macOS, which has Windows' common faces such as Arial and Tahoma; the app bundle's
// Liberation Sans comes first for Arial), or else Liberation Sans, or Arial. Glyphs are kept in
// atlas textures and drawn with the ID3DXSprite.

#include "Gpu9Internal.h"
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H
#include FT_MODULE_H
#include FT_DRIVER_H
#include FT_GASP_H
#include <string.h>
#include <stdio.h>
#include <map>
#include <memory>

using namespace gpu9;

namespace
{

const UINT kAtlasSize = 512;

struct Glyph
{
	int page;			// atlas texture, -1 for no pixels
	RECT rect;			// in the atlas
	int left, top;		// bitmap offset from the pen position on the baseline (top: up)
	int advance;
};


// Direct3D 9's D3DX font has GDI draw the glyphs, and GDI's grayscale anti-aliasing puts the
// coverage through a gamma: its edges are about coverage^(1/2.3) (measured on the reference
// scenes' text against FreeType's coverage of the same glyphs). LUNA_GPU_FONT_GAMMA=<g> changes
// the 2.3; 1 leaves FreeType's coverage as it is.
static const uint8_t* CoverageGamma()
{
	static uint8_t table[256];
	static bool made = false;
	if (!made)
	{
		const char* env = SDL_getenv("LUNA_GPU_FONT_GAMMA");
		double gamma = env ? SDL_atof(env) : 2.3;
		if (gamma <= 0.0)
			gamma = 1.0;
		for (int i = 0; i < 256; i++)
			table[i] = (uint8_t)SDL_lround(255.0 * SDL_pow(i / 255.0, 1.0 / gamma));
		made = true;
	}
	return table;
}

static bool ReadFile(const char* path, std::vector<uint8_t>& out)
{
	FILE* f = fopen(path, "rb");
	if (!f)
		return false;
	fseek(f, 0, SEEK_END);
	long size = ftell(f);
	fseek(f, 0, SEEK_SET);
	out.resize(size > 0 ? (size_t)size : 0);
	bool ok = size > 0 && fread(out.data(), 1, out.size(), f) == out.size();
	fclose(f);
	return ok;
}

static bool FontBytes(const D3DXFONT_DESC& desc, std::vector<uint8_t>& out)
{
	const char* dir = SDL_getenv("LUNA_FONT_DIR");
	char path[MAX_PATH * 2];
	if (dir && *dir)
	{
		snprintf(path, sizeof(path), "%s/%s.ttf", dir, desc.FaceName);
		if (ReadFile(path, out))
			return true;
	}
	snprintf(path, sizeof(path), "Data/Interface/Windows/%s.ttf", desc.FaceName);
	if (ReadFile(path, out))
		return true;
#ifdef _WIN32
	// Whatever GDI has under that name.
	{
		LOGFONTA lf;
		memset(&lf, 0, sizeof(lf));
		lf.lfHeight = desc.Height;
		lf.lfWeight = desc.Weight;
		lf.lfCharSet = desc.CharSet;
		lstrcpynA(lf.lfFaceName, desc.FaceName, LF_FACESIZE);
		HDC dc = CreateCompatibleDC(NULL);
		HFONT font = CreateFontIndirectA(&lf);
		HGDIOBJ old = SelectObject(dc, font);
		char face[LF_FACESIZE] = "";
		GetTextFaceA(dc, LF_FACESIZE, face);
		bool ok = false;
		if (!lstrcmpiA(face, desc.FaceName))
		{
			DWORD size = GetFontData(dc, 0, 0, NULL, 0);
			if (size != GDI_ERROR && size > 0)
			{
				out.resize(size);
				ok = GetFontData(dc, 0, 0, out.data(), size) == size;
			}
		}
		SelectObject(dc, old);
		DeleteObject(font);
		DeleteDC(dc);
		if (ok)
			return true;
	}
#endif
#ifdef __APPLE__
	// Arial is Liberation Sans, which has Arial's metrics, from the app bundle's Resources/fonts
	// (SDL's base path is Resources in a bundle) (#83, #89). Outside a bundle, the system's Arial.
	const char* const base = SDL_GetBasePath();
	if (base && !SDL_strcasecmp(desc.FaceName, "Arial"))
	{
		snprintf(path, sizeof(path), "%sfonts/LiberationSans-Regular.ttf", base);
		if (ReadFile(path, out))
			return true;
	}
	// The system's fonts of that name (#89).
	static const char* folders[] = { "/Library/Fonts", "/System/Library/Fonts/Supplemental", "/System/Library/Fonts" };
	for (const char* folder : folders)
	{
		snprintf(path, sizeof(path), "%s/%s.ttf", folder, desc.FaceName);
		if (ReadFile(path, out))
			return true;
	}
	// Any other face the system lacks: the bundle's Liberation Sans first.
	if (base)
	{
		snprintf(path, sizeof(path), "%sfonts/LiberationSans-Regular.ttf", base);
		if (ReadFile(path, out))
			return true;
	}
#endif
	static const char* fallbacks[] = {
		"Data/Interface/Windows/LiberationSans-Regular.ttf",
		"LiberationSans-Regular.ttf",
		"/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
		"/usr/share/fonts/liberation/LiberationSans-Regular.ttf",
#ifdef __APPLE__
		"/System/Library/Fonts/Supplemental/Arial.ttf",
#endif
	};
	for (const char* f : fallbacks)
		if (ReadFile(f, out))
			return true;
#ifdef _WIN32
	char windir[MAX_PATH];
	if (GetWindowsDirectoryA(windir, MAX_PATH))
	{
		snprintf(path, sizeof(path), "%s\\Fonts\\arial.ttf", windir);
		if (ReadFile(path, out))
			return true;
	}
#endif
	return false;
}

static FT_Library Library()
{
	static FT_Library library = NULL;
	if (!library && FT_Init_FreeType(&library) == 0)
	{
		FT_UInt v35 = TT_INTERPRETER_VERSION_35;
		FT_Property_Set(library, "truetype", "interpreter-version", &v35);
	}
	return library;
}

}	// namespace

struct ID3DXFont::Impl
{
	IDirect3DDevice9* device;
	D3DXFONT_DESC desc;
	std::vector<uint8_t> bytes;
	FT_Face face;
	int ppem;
	int ascent, descent;
	bool bold;				// synthetic bold
	FT_Int32 loadFlags;
	FT_Render_Mode renderMode;
	std::map<uint32_t, Glyph> glyphs;
	std::vector<IDirect3DTexture9*> pages;
	UINT penX, penY, rowHeight;	// where the next glyph goes in the last page

	bool Open();
	const Glyph* GetGlyph(uint32_t c);
	bool Place(UINT w, UINT h, int& page, UINT& x, UINT& y);
	INT Draw(LPD3DXSPRITE sprite, const std::vector<uint32_t>& text, LPRECT rect, DWORD format, D3DCOLOR color);
};

bool ID3DXFont::Impl::Open()
{
	face = NULL;
	if (!FontBytes(desc, bytes) || !Library())
		return false;
	if (FT_New_Memory_Face(Library(), bytes.data(), (FT_Long)bytes.size(), 0, &face) != 0)
		return false;
	FT_Select_Charmap(face, FT_ENCODING_UNICODE);
	TT_OS2* os2 = (TT_OS2*)FT_Get_Sfnt_Table(face, FT_SFNT_OS2);
	int upem = face->units_per_EM ? face->units_per_EM : 1000;
	int winAscent = os2 ? os2->usWinAscent : face->ascender;
	int winDescent = os2 ? os2->usWinDescent : -face->descender;
	int avgWidth = os2 && os2->xAvgCharWidth ? os2->xAvgCharWidth : upem / 2;
	// Like LOGFONT: a negative height is the em size, a positive one the cell height.
	if (desc.Height < 0)
		ppem = -desc.Height;
	else if (desc.Height > 0)
		ppem = (desc.Height * upem + (winAscent + winDescent) / 2) / (winAscent + winDescent);
	else
		ppem = 12;
	if (ppem < 1)
		ppem = 1;
	// A width is the average character width GDI scales the face to.
	int xppem = ppem;
	if (desc.Width > 0)
		xppem = (int)((desc.Width * upem + avgWidth / 2) / avgWidth);
	FT_Set_Pixel_Sizes(face, xppem, ppem);
	ascent = (winAscent * ppem + upem / 2) / upem;
	descent = (winDescent * ppem + upem / 2) / upem;
	bold = desc.Weight >= FW_SEMIBOLD && !(face->style_flags & FT_STYLE_FLAG_BOLD);

	FT_Int gasp = FT_Get_Gasp(face, (FT_UInt)ppem);
	bool gray = true, gridfit = true;
	if (gasp != FT_GASP_NO_TABLE)
	{
		gray = (gasp & FT_GASP_DO_GRAY) != 0;
		gridfit = (gasp & FT_GASP_DO_GRIDFIT) != 0;
	}
	if (desc.Quality == NONANTIALIASED_QUALITY)
		gray = false;
	const char* mode = SDL_getenv("LUNA_GPU_FONT_AA");
	if (mode && !SDL_strcmp(mode, "gray"))
		gray = true;
	else if (mode && !SDL_strcmp(mode, "mono"))
		gray = false;
	loadFlags = FT_LOAD_DEFAULT;
	if (!gridfit)
		loadFlags |= FT_LOAD_NO_HINTING;
	if (gray)
	{
		loadFlags |= FT_LOAD_TARGET_NORMAL;
		renderMode = FT_RENDER_MODE_NORMAL;
	}
	else
	{
		loadFlags |= FT_LOAD_TARGET_MONO;
		renderMode = FT_RENDER_MODE_MONO;
	}
	if (SDL_getenv("LUNA_GPU_FONT_NO_BITMAPS"))
		loadFlags |= FT_LOAD_NO_BITMAP;
	penX = penY = rowHeight = 0;
	return true;
}

bool ID3DXFont::Impl::Place(UINT w, UINT h, int& page, UINT& x, UINT& y)
{
	if (w + 1 > kAtlasSize || h + 1 > kAtlasSize)
		return false;
	if (!pages.empty() && penX + w + 1 > kAtlasSize)
	{
		penX = 0;
		penY += rowHeight;
		rowHeight = 0;
	}
	if (pages.empty() || penY + h + 1 > kAtlasSize)
	{
		IDirect3DTexture9* tex = NULL;
		if (device->CreateTexture(kAtlasSize, kAtlasSize, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &tex, NULL) != D3D_OK)
			return false;
		// White, clear.
		D3DLOCKED_RECT lr;
		tex->LockRect(0, &lr, NULL, 0);
		for (UINT row = 0; row < kAtlasSize; row++)
		{
			uint32_t* p = (uint32_t*)((uint8_t*)lr.pBits + row * lr.Pitch);
			for (UINT i = 0; i < kAtlasSize; i++)
				p[i] = 0x00ffffffu;
		}
		tex->UnlockRect(0);
		pages.push_back(tex);
		penX = penY = rowHeight = 0;
	}
	page = (int)pages.size() - 1;
	x = penX;
	y = penY;
	penX += w + 1;
	rowHeight = SDL_max(rowHeight, h + 1);
	return true;
}

const Glyph* ID3DXFont::Impl::GetGlyph(uint32_t c)
{
	auto it = glyphs.find(c);
	if (it != glyphs.end())
		return &it->second;
	Glyph g;
	memset(&g, 0, sizeof(g));
	g.page = -1;
	if (face)
	{
		FT_UInt index = FT_Get_Char_Index(face, c);
		if (FT_Load_Glyph(face, index, loadFlags) == 0)
		{
			FT_GlyphSlot slot = face->glyph;
			if (slot->format != FT_GLYPH_FORMAT_BITMAP)
				FT_Render_Glyph(slot, renderMode);
			const FT_Bitmap& bm = slot->bitmap;
			g.advance = (int)((slot->advance.x + 32) >> 6);
			g.left = slot->bitmap_left;
			g.top = slot->bitmap_top;
			UINT w = bm.width + (bold ? 1 : 0), h = bm.rows;
			if (bold)
				g.advance += 1;
			int page;
			UINT x, y;
			if (bm.width > 0 && h > 0 && Place(w, h, page, x, y))
			{
				IDirect3DTexture9* tex = pages[page];
				RECT r = { (LONG)x, (LONG)y, (LONG)(x + w), (LONG)(y + h) };
				D3DLOCKED_RECT lr;
				if (tex->LockRect(0, &lr, &r, 0) == D3D_OK)
				{
					for (UINT row = 0; row < h; row++)
					{
						const uint8_t* src = bm.buffer + (ptrdiff_t)row * bm.pitch;
						uint32_t* dst = (uint32_t*)((uint8_t*)lr.pBits + row * lr.Pitch);
						for (UINT col = 0; col < w; col++)
						{
							auto coverage = [&](int cx) -> uint32_t
							{
								if (cx < 0 || cx >= (int)bm.width)
									return 0;
								if (bm.pixel_mode == FT_PIXEL_MODE_MONO)
									return (src[cx >> 3] & (0x80 >> (cx & 7))) ? 255 : 0;
								if (bm.pixel_mode == FT_PIXEL_MODE_GRAY)
									return bm.num_grays == 256 || bm.num_grays == 0 ? src[cx] : src[cx] * 255 / (bm.num_grays - 1);
								return 0;
							};
							uint32_t a = coverage((int)col);
							if (bold)
								a = SDL_max(a, coverage((int)col - 1));
							dst[col] = ((uint32_t)CoverageGamma()[a] << 24) | 0x00ffffffu;
						}
					}
					tex->UnlockRect(0);
					g.page = page;
					g.rect = r;
				}
			}
		}
	}
	return &(glyphs[c] = g);
}

INT ID3DXFont::Impl::Draw(LPD3DXSPRITE sprite, const std::vector<uint32_t>& text, LPRECT rect, DWORD format, D3DCOLOR color)
{
	if (!rect)
		return 0;
	int lineHeight = ascent + descent;
	int x = rect->left, y = rect->top;
	int lines = 1;
	bool own = sprite == NULL && !(format & DT_CALCRECT);	// measuring draws nothing
	if (own)
	{
		sprite = new ID3DXSprite(device);
		sprite->Begin(D3DXSPRITE_ALPHABLEND);
	}
	bool singleLine = (format & DT_SINGLELINE) != 0;
	for (size_t i = 0; i < text.size(); i++)
	{
		uint32_t c = text[i];
		if (c == '\r')
			continue;
		if (c == '\n')
		{
			if (singleLine)
				continue;
			x = rect->left;
			y += lineHeight;
			lines++;
			continue;
		}
		const Glyph* g = GetGlyph(c);
		if (g->page >= 0 && !(format & DT_CALCRECT))
		{
			D3DXVECTOR3 pos((float)(x + g->left), (float)(y + ascent - g->top), 0.0f);
			sprite->Draw(pages[g->page], &g->rect, NULL, &pos, color);
		}
		x += g->advance;
	}
	if (own)
	{
		sprite->End();
		sprite->Release();
	}
	if (format & DT_CALCRECT)
	{
		rect->right = x;
		rect->bottom = rect->top + lines * lineHeight;
	}
	return lines * lineHeight;
}

ID3DXFont::ID3DXFont(IDirect3DDevice9* device, const D3DXFONT_DESC& desc) : m_impl(new Impl())
{
	m_impl->device = device;
	m_impl->desc = desc;
	m_impl->face = NULL;
	device->AddRef();
}

ID3DXFont::~ID3DXFont()
{
	for (IDirect3DTexture9* t : m_impl->pages)
		t->Release();
	if (m_impl->face)
		FT_Done_Face(m_impl->face);
	m_impl->device->Release();
	delete m_impl;
}

INT ID3DXFont::DrawTextA(LPD3DXSPRITE pSprite, LPCSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color)
{
	if (!pString)
		return 0;
	int n = Count < 0 ? (int)strlen(pString) : Count;
	std::vector<uint32_t> text;
#ifdef _WIN32
	std::vector<wchar_t> wide(n + 1);
	int m = MultiByteToWideChar(CP_ACP, 0, pString, n, wide.data(), n + 1);
	for (int i = 0; i < m; i++)
		text.push_back(wide[i]);
#else
	for (int i = 0; i < n; i++)
		text.push_back((uint8_t)pString[i]);
#endif
	return m_impl->Draw(pSprite, text, pRect, Format, Color);
}

INT ID3DXFont::DrawTextW(LPD3DXSPRITE pSprite, LPCWSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color)
{
	if (!pString)
		return 0;
	int n = Count;
	if (n < 0)
		for (n = 0; pString[n]; n++) {}
	std::vector<uint32_t> text;
	for (int i = 0; i < n; i++)
	{
		uint32_t c = pString[i];
		if (c >= 0xd800 && c < 0xdc00 && i + 1 < n && pString[i + 1] >= 0xdc00 && pString[i + 1] < 0xe000)
		{
			c = 0x10000 + ((c - 0xd800) << 10) + (pString[i + 1] - 0xdc00);
			i++;
		}
		text.push_back(c);
	}
	return m_impl->Draw(pSprite, text, pRect, Format, Color);
}

HRESULT ID3DXFont::GetDescA(D3DXFONT_DESCA* pDesc)
{
	*pDesc = m_impl->desc;
	return D3D_OK;
}

HRESULT WINAPI D3DXCreateFontIndirect(LPDIRECT3DDEVICE9 pDevice, const D3DXFONT_DESC* pDesc, LPD3DXFONT* ppFont)
{
	ID3DXFont* font = new ID3DXFont(pDevice, *pDesc);
	if (!font->m_impl->Open())
	{
		SDL_Log("Renderer: no font file for \"%s\"", pDesc->FaceName);
		font->Release();
		*ppFont = NULL;
		return D3DERR_NOTAVAILABLE;
	}
	*ppFont = font;
	return D3D_OK;
}
