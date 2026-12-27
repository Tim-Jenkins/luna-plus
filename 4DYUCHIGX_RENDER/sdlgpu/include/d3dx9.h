#pragma once

// The parts of D3DX 9 the renderer's code uses, for the renderer on SDL3's GPU API (#88). The
// font draws with FreeType instead of GDI (sdlgpu/Gpu9Font.cpp); the rest is in sdlgpu/Gpu9Dx.cpp.

#include "d3d9.h"
#include <limits.h>

#define D3DX_DEFAULT          ((UINT) -1)
#define D3DX_DEFAULT_NONPOW2  ((UINT) -2)
#define D3DX_FILTER_NONE      (1 << 0)
#define D3DX_FILTER_POINT     (2 << 0)
#define D3DX_FILTER_LINEAR    (3 << 0)
#define D3DX_FILTER_TRIANGLE  (4 << 0)
#define D3DX_FILTER_BOX       (5 << 0)
#define D3DX_CHANNEL_RED      (1 << 0)
#define D3DX_CHANNEL_BLUE     (1 << 1)
#define D3DX_CHANNEL_GREEN    (1 << 2)
#define D3DX_CHANNEL_ALPHA    (1 << 3)
#define D3DX_CHANNEL_LUMINANCE (1 << 4)

#define D3DXSPRITE_DONOTSAVESTATE          (1 << 0)
#define D3DXSPRITE_DONOTMODIFY_RENDERSTATE (1 << 1)
#define D3DXSPRITE_OBJECTSPACE             (1 << 2)
#define D3DXSPRITE_BILLBOARD               (1 << 3)
#define D3DXSPRITE_ALPHABLEND              (1 << 4)
#define D3DXSPRITE_SORT_TEXTURE            (1 << 5)
#define D3DXSPRITE_SORT_DEPTH_FRONTTOBACK  (1 << 6)
#define D3DXSPRITE_SORT_DEPTH_BACKTOFRONT  (1 << 7)

typedef enum _D3DXIMAGE_FILEFORMAT {
	D3DXIFF_BMP = 0, D3DXIFF_JPG = 1, D3DXIFF_TGA = 2, D3DXIFF_PNG = 3, D3DXIFF_DDS = 4,
	D3DXIFF_FORCE_DWORD = 0x7fffffff
} D3DXIMAGE_FILEFORMAT;

struct D3DXMATRIX : public D3DMATRIX
{
	D3DXMATRIX() {}
	D3DXMATRIX(const D3DMATRIX& m) : D3DMATRIX(m) {}
};
typedef D3DXMATRIX* LPD3DXMATRIX;

struct D3DXVECTOR3 : public D3DVECTOR
{
	D3DXVECTOR3() {}
	D3DXVECTOR3(float fx, float fy, float fz) { x = fx; y = fy; z = fz; }
};

D3DXMATRIX* WINAPI D3DXMatrixOrthoLH(D3DXMATRIX* pOut, float w, float h, float zn, float zf);
D3DXMATRIX* WINAPI D3DXMatrixMultiply(D3DXMATRIX* pOut, const D3DXMATRIX* pM1, const D3DXMATRIX* pM2);

class ID3DXBuffer : public Gpu9Object
{
public:
	void* GetBufferPointer();
	DWORD GetBufferSize();
};
typedef ID3DXBuffer* LPD3DXBUFFER;

// Draws 2D quads of a texture over the frame, in screen pixels. The font draws its glyphs with it.
class ID3DXSprite : public Gpu9Object
{
public:
	HRESULT Begin(DWORD Flags);
	HRESULT Draw(IDirect3DTexture9* pTexture, const RECT* pSrcRect, const D3DXVECTOR3* pCenter, const D3DXVECTOR3* pPosition, D3DCOLOR Color);
	HRESULT Flush();
	HRESULT End();
	HRESULT OnLostDevice() { return D3D_OK; }
	HRESULT OnResetDevice() { return D3D_OK; }
	~ID3DXSprite();
	explicit ID3DXSprite(IDirect3DDevice9* device);

	struct Impl;
	Impl* m_impl;
};
typedef ID3DXSprite* LPD3DXSPRITE;

typedef struct _D3DXFONT_DESCA {
	INT Height;
	UINT Width;
	UINT Weight;
	UINT MipLevels;
	BOOL Italic;
	BYTE CharSet;
	BYTE OutputPrecision;
	BYTE Quality;
	BYTE PitchAndFamily;
	CHAR FaceName[LF_FACESIZE];
} D3DXFONT_DESCA, D3DXFONT_DESC;
typedef D3DXFONT_DESC* LPD3DXFONT_DESC;

// A font drawn with FreeType, from the font file the face name stands for (Gpu9Font.cpp).
class ID3DXFont : public Gpu9Object
{
public:
	INT DrawTextA(LPD3DXSPRITE pSprite, LPCSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color);
	INT DrawTextW(LPD3DXSPRITE pSprite, LPCWSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color);
	HRESULT GetDescA(D3DXFONT_DESCA* pDesc);
	HRESULT OnLostDevice() { return D3D_OK; }
	HRESULT OnResetDevice() { return D3D_OK; }
	~ID3DXFont();
	ID3DXFont(IDirect3DDevice9* device, const D3DXFONT_DESC& desc);

	struct Impl;
	Impl* m_impl;
};
typedef ID3DXFont* LPD3DXFONT;

HRESULT WINAPI D3DXCreateSprite(LPDIRECT3DDEVICE9 pDevice, LPD3DXSPRITE* ppSprite);
HRESULT WINAPI D3DXCreateFontIndirect(LPDIRECT3DDEVICE9 pDevice, const D3DXFONT_DESC* pDesc, LPD3DXFONT* ppFont);
HRESULT WINAPI D3DXCreateTexture(LPDIRECT3DDEVICE9 pDevice, UINT Width, UINT Height, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, LPDIRECT3DTEXTURE9* ppTexture);
HRESULT WINAPI D3DXCreateTextureFromFile(LPDIRECT3DDEVICE9 pDevice, LPCSTR pSrcFile, LPDIRECT3DTEXTURE9* ppTexture);
HRESULT WINAPI D3DXLoadSurfaceFromSurface(LPDIRECT3DSURFACE9 pDestSurface, const PALETTEENTRY* pDestPalette, const RECT* pDestRect, LPDIRECT3DSURFACE9 pSrcSurface, const PALETTEENTRY* pSrcPalette, const RECT* pSrcRect, DWORD Filter, D3DCOLOR ColorKey);
HRESULT WINAPI D3DXSaveTextureToFile(LPCSTR pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, LPDIRECT3DBASETEXTURE9 pSrcTexture, const PALETTEENTRY* pSrcPalette);
HRESULT WINAPI D3DXComputeNormalMap(LPDIRECT3DTEXTURE9 pTexture, LPDIRECT3DTEXTURE9 pSrcTexture, const PALETTEENTRY* pSrcPalette, DWORD Flags, DWORD Channel, FLOAT Amplitude);
