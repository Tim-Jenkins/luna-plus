// The D3DX 9 functions the renderer's code uses, for the SDL GPU device (#88): matrices, the
// sprite the font draws with, texture creation and surface copies, saving a texture as DDS, and
// normal maps.

#include "Gpu9Internal.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <algorithm>

using namespace gpu9;

D3DXMATRIX* WINAPI D3DXMatrixOrthoLH(D3DXMATRIX* pOut, float w, float h, float zn, float zf)
{
	memset(pOut, 0, sizeof(D3DMATRIX));
	pOut->_11 = 2.0f / w;
	pOut->_22 = 2.0f / h;
	pOut->_33 = 1.0f / (zf - zn);
	pOut->_43 = zn / (zn - zf);
	pOut->_44 = 1.0f;
	return pOut;
}

D3DXMATRIX* WINAPI D3DXMatrixMultiply(D3DXMATRIX* pOut, const D3DXMATRIX* pM1, const D3DXMATRIX* pM2)
{
	MatrixMultiply(*pOut, *pM1, *pM2);
	return pOut;
}

void* ID3DXBuffer::GetBufferPointer() { return NULL; }
DWORD ID3DXBuffer::GetBufferSize() { return 0; }

// --- Sprite --------------------------------------------------------------------------------------

struct SpriteVertex
{
	float x, y, z, rhw;
	D3DCOLOR color;
	float u, v;
};

struct ID3DXSprite::Impl
{
	IDirect3DDevice9* device;
	DWORD flags;
	bool begun;
	struct Quad { IDirect3DTexture9* texture; SpriteVertex v[6]; };
	std::vector<Quad> quads;
};

ID3DXSprite::ID3DXSprite(IDirect3DDevice9* device) : m_impl(new Impl())
{
	m_impl->device = device;
	m_impl->flags = 0;
	m_impl->begun = false;
	device->AddRef();
}

ID3DXSprite::~ID3DXSprite()
{
	m_impl->device->Release();
	delete m_impl;
}

HRESULT ID3DXSprite::Begin(DWORD Flags)
{
	if (m_impl->begun)
		return D3DERR_INVALIDCALL;
	m_impl->flags = Flags;
	m_impl->begun = true;
	m_impl->quads.clear();
	return D3D_OK;
}

HRESULT ID3DXSprite::Draw(IDirect3DTexture9* pTexture, const RECT* pSrcRect, const D3DXVECTOR3* pCenter, const D3DXVECTOR3* pPosition, D3DCOLOR Color)
{
	if (!m_impl->begun || !pTexture)
		return D3DERR_INVALIDCALL;
	TextureData* t = pTexture->m_tex;
	RECT r = { 0, 0, (LONG)t->width, (LONG)t->height };
	if (pSrcRect)
		r = *pSrcRect;
	float x = pPosition ? pPosition->x : 0.0f, y = pPosition ? pPosition->y : 0.0f, z = pPosition ? pPosition->z : 0.0f;
	if (pCenter)
	{
		x -= pCenter->x;
		y -= pCenter->y;
	}
	float w = (float)(r.right - r.left), h = (float)(r.bottom - r.top);
	// Direct3D 9 samples texel centres at whole pixel positions minus a half.
	float x0 = x - 0.5f, y0 = y - 0.5f, x1 = x0 + w, y1 = y0 + h;
	float u0 = (float)r.left / t->width, v0 = (float)r.top / t->height;
	float u1 = (float)r.right / t->width, v1 = (float)r.bottom / t->height;
	Impl::Quad q;
	q.texture = pTexture;
	SpriteVertex a = { x0, y0, z, 1.0f, Color, u0, v0 };
	SpriteVertex b = { x1, y0, z, 1.0f, Color, u1, v0 };
	SpriteVertex c = { x0, y1, z, 1.0f, Color, u0, v1 };
	SpriteVertex d = { x1, y1, z, 1.0f, Color, u1, v1 };
	q.v[0] = a; q.v[1] = b; q.v[2] = c;
	q.v[3] = c; q.v[4] = b; q.v[5] = d;
	m_impl->quads.push_back(q);
	return D3D_OK;
}

HRESULT ID3DXSprite::Flush()
{
	if (!m_impl->begun)
		return D3DERR_INVALIDCALL;
	if (m_impl->quads.empty())
		return D3D_OK;
	Device* d = DeviceOf(m_impl->device);
	std::lock_guard<std::recursive_mutex> guard(d->lock);
	if (m_impl->flags & D3DXSPRITE_SORT_TEXTURE)
	{
		std::stable_sort(m_impl->quads.begin(), m_impl->quads.end(),
			[](const Impl::Quad& a, const Impl::Quad& b) { return a.texture < b.texture; });
	}

	// The state ID3DXSprite sets, saved and restored around the draws.
	static DWORD rs[D3DRENDERSTATE_COUNT];
	static DWORD tss[2][D3DTSS_STATE_COUNT];
	static DWORD samp[D3DSAMP_STATE_COUNT];
	memcpy(rs, d->rs, sizeof(rs));
	memcpy(tss, d->tss, sizeof(tss));
	memcpy(samp, d->samp[0], sizeof(samp));
	IDirect3DBaseTexture9* texture0 = d->textures[0];
	DWORD fvf = d->fvf;

	bool blend = (m_impl->flags & D3DXSPRITE_ALPHABLEND) != 0;
	d->rs[D3DRS_ALPHABLENDENABLE] = blend;
	d->rs[D3DRS_SRCBLEND] = D3DBLEND_SRCALPHA;
	d->rs[D3DRS_DESTBLEND] = D3DBLEND_INVSRCALPHA;
	d->rs[D3DRS_BLENDOP] = D3DBLENDOP_ADD;
	d->rs[D3DRS_SEPARATEALPHABLENDENABLE] = FALSE;
	d->rs[D3DRS_ALPHATESTENABLE] = blend;
	d->rs[D3DRS_ALPHAFUNC] = D3DCMP_GREATER;
	d->rs[D3DRS_ALPHAREF] = 0;
	d->rs[D3DRS_COLORWRITEENABLE] = 0xf;
	d->rs[D3DRS_CULLMODE] = D3DCULL_NONE;
	d->rs[D3DRS_FILLMODE] = D3DFILL_SOLID;
	d->rs[D3DRS_FOGENABLE] = FALSE;
	d->rs[D3DRS_LIGHTING] = FALSE;
	d->rs[D3DRS_SPECULARENABLE] = FALSE;
	d->rs[D3DRS_DEPTHBIAS] = 0;
	d->rs[D3DRS_SLOPESCALEDEPTHBIAS] = 0;
	DWORD* t0 = d->tss[0];
	t0[D3DTSS_COLOROP] = D3DTOP_MODULATE;
	t0[D3DTSS_COLORARG1] = D3DTA_TEXTURE;
	t0[D3DTSS_COLORARG2] = D3DTA_DIFFUSE;
	t0[D3DTSS_ALPHAOP] = D3DTOP_MODULATE;
	t0[D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
	t0[D3DTSS_ALPHAARG2] = D3DTA_DIFFUSE;
	t0[D3DTSS_TEXCOORDINDEX] = 0;
	t0[D3DTSS_TEXTURETRANSFORMFLAGS] = D3DTTFF_DISABLE;
	t0[D3DTSS_RESULTARG] = D3DTA_CURRENT;
	d->tss[1][D3DTSS_COLOROP] = D3DTOP_DISABLE;
	d->tss[1][D3DTSS_ALPHAOP] = D3DTOP_DISABLE;
	DWORD* s0 = d->samp[0];
	s0[D3DSAMP_ADDRESSU] = s0[D3DSAMP_ADDRESSV] = D3DTADDRESS_CLAMP;
	s0[D3DSAMP_MAGFILTER] = s0[D3DSAMP_MINFILTER] = D3DTEXF_LINEAR;
	s0[D3DSAMP_MIPFILTER] = D3DTEXF_LINEAR;
	s0[D3DSAMP_MAXMIPLEVEL] = 0;
	s0[D3DSAMP_MIPMAPLODBIAS] = 0;
	DWORD spriteFvf = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;
	d->fvf = spriteFvf;

	std::vector<SpriteVertex> run;
	size_t i = 0;
	while (i < m_impl->quads.size())
	{
		IDirect3DTexture9* tex = m_impl->quads[i].texture;
		run.clear();
		while (i < m_impl->quads.size() && m_impl->quads[i].texture == tex)
		{
			run.insert(run.end(), m_impl->quads[i].v, m_impl->quads[i].v + 6);
			i++;
		}
		d->textures[0] = tex;
		d->Draw(D3DPT_TRIANGLELIST, (UINT)(run.size() / 3), (const uint8_t*)run.data(), sizeof(SpriteVertex), (UINT)run.size(),
			NULL, 0, 0, NULL, false, 0, NULL, 0, spriteFvf, false);
	}
	m_impl->quads.clear();

	memcpy(d->rs, rs, sizeof(rs));
	memcpy(d->tss, tss, sizeof(tss));
	memcpy(d->samp[0], samp, sizeof(samp));
	d->textures[0] = texture0;
	d->fvf = fvf;
	return D3D_OK;
}

HRESULT ID3DXSprite::End()
{
	HRESULT hr = Flush();
	m_impl->begun = false;
	return hr;
}

HRESULT WINAPI D3DXCreateSprite(LPDIRECT3DDEVICE9 pDevice, LPD3DXSPRITE* ppSprite)
{
	*ppSprite = new ID3DXSprite(pDevice);
	return D3D_OK;
}

// --- Textures and surfaces -----------------------------------------------------------------------

HRESULT WINAPI D3DXCreateTexture(LPDIRECT3DDEVICE9 pDevice, UINT Width, UINT Height, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, LPDIRECT3DTEXTURE9* ppTexture)
{
	if (Width == D3DX_DEFAULT || Width == 0) Width = 256;
	if (Height == D3DX_DEFAULT || Height == 0) Height = 256;
	if (MipLevels == D3DX_DEFAULT) MipLevels = 0;
	if (IsBlockCompressed(Format))
	{
		// D3DX rounds compressed textures up to whole blocks.
		Width = (Width + 3) & ~3u;
		Height = (Height + 3) & ~3u;
	}
	return pDevice->CreateTexture(Width, Height, MipLevels, Usage, Format, Pool, ppTexture, NULL);
}

HRESULT WINAPI D3DXCreateTextureFromFile(LPDIRECT3DDEVICE9, LPCSTR, LPDIRECT3DTEXTURE9* ppTexture)
{
	// Not used by the renderer (its DDS loading reads the files itself).
	*ppTexture = NULL;
	return D3DERR_NOTAVAILABLE;
}

// Pixels of a surface as A8R8G8B8, read back from the GPU for a render target.
static bool SurfacePixels(IDirect3DSurface9* s, std::vector<uint32_t>& px, UINT& w, UINT& h)
{
	TextureData* t = s->m_container->m_tex;
	Device* d = s->m_dev;
	w = SDL_max(t->width >> s->m_level, 1u);
	h = SDL_max(t->height >> s->m_level, 1u);
	px.resize((size_t)w * h);
	if (t->kind == TEXTURE_RENDER_TARGET)
	{
		TextureData tmp;
		tmp.kind = TEXTURE_CPU;
		tmp.width = w;
		tmp.height = h;
		tmp.levelCount = 1;
		tmp.format = D3DFMT_A8R8G8B8;
		AllocateLevels(&tmp);
		d->ReadBack(t, &tmp);
		memcpy(px.data(), tmp.levels[0].data.data(), px.size() * 4);
		return true;
	}
	if (t->levels.empty())
		return false;
	ReadPixels(t->format, t->levels[s->m_level], px.data());
	return true;
}

HRESULT WINAPI D3DXLoadSurfaceFromSurface(LPDIRECT3DSURFACE9 pDestSurface, const PALETTEENTRY*, const RECT* pDestRect, LPDIRECT3DSURFACE9 pSrcSurface, const PALETTEENTRY*, const RECT* pSrcRect, DWORD, D3DCOLOR ColorKey)
{
	if (!pDestSurface || !pSrcSurface)
		return D3DERR_INVALIDCALL;
	Device* d = pDestSurface->m_dev;
	std::lock_guard<std::recursive_mutex> guard(d->lock);
	std::vector<uint32_t> src;
	UINT sw, sh;
	if (!SurfacePixels(pSrcSurface, src, sw, sh))
		return D3DERR_INVALIDCALL;
	TextureData* dt = pDestSurface->m_container->m_tex;
	if (dt->levels.empty())
		return D3DERR_INVALIDCALL;	// a render target: not used by the renderer
	Level& dl = dt->levels[pDestSurface->m_level];
	RECT sr = { 0, 0, (LONG)sw, (LONG)sh };
	if (pSrcRect) sr = *pSrcRect;
	RECT dr = { 0, 0, (LONG)dl.width, (LONG)dl.height };
	if (pDestRect) dr = *pDestRect;

	// The whole destination level, as A8R8G8B8, with the rectangle replaced (point sampled if
	// the sizes differ).
	std::vector<uint32_t> dst((size_t)dl.width * dl.height);
	bool whole = dr.left == 0 && dr.top == 0 && (UINT)dr.right == dl.width && (UINT)dr.bottom == dl.height;
	if (!whole)
		ReadPixels(dt->format, dl, dst.data());
	LONG dw = dr.right - dr.left, dh = dr.bottom - dr.top, sW = sr.right - sr.left, sH = sr.bottom - sr.top;
	for (LONG y = 0; y < dh; y++)
	{
		LONG sy = sr.top + (LONG)(((int64_t)y * sH) / dh);
		for (LONG x = 0; x < dw; x++)
		{
			LONG sx = sr.left + (LONG)(((int64_t)x * sW) / dw);
			uint32_t c = src[(size_t)sy * sw + sx];
			if (ColorKey && c == ColorKey)
				c = 0;
			dst[(size_t)(dr.top + y) * dl.width + dr.left + x] = c;
		}
	}
	d->TextureLocking(dt);
	WritePixels(dt->format, dl, dst.data());
	d->TextureWritten(dt, pDestSurface->m_level);
	return D3D_OK;
}

#pragma pack(push, 1)
struct DdsPixelFormat { DWORD size, flags, fourCC, rgbBitCount, rMask, gMask, bMask, aMask; };
struct DdsHeader
{
	DWORD magic, size, flags, height, width, pitchOrLinearSize, depth, mipMapCount, reserved1[11];
	DdsPixelFormat pf;
	DWORD caps, caps2, caps3, caps4, reserved2;
};
#pragma pack(pop)

HRESULT WINAPI D3DXSaveTextureToFile(LPCSTR pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, LPDIRECT3DBASETEXTURE9 pSrcTexture, const PALETTEENTRY*)
{
	TextureData* t = pSrcTexture ? pSrcTexture->m_tex : NULL;
	if (DestFormat != D3DXIFF_DDS || !t || t->levels.empty())
		return D3DERR_INVALIDCALL;
	FILE* f = fopen(pDestFile, "wb");
	if (!f)
		return D3DERR_INVALIDCALL;
	DdsHeader h;
	memset(&h, 0, sizeof(h));
	h.magic = 0x20534444;	// "DDS "
	h.size = 124;
	h.flags = 0x1 | 0x2 | 0x4 | 0x1000 | (t->levelCount > 1 ? 0x20000 : 0);
	h.width = t->width;
	h.height = t->height;
	h.mipMapCount = t->levelCount;
	h.pf.size = 32;
	h.caps = 0x1000 | (t->levelCount > 1 ? 0x400008 : 0);
	if (IsBlockCompressed(t->format))
	{
		h.flags |= 0x80000;
		h.pitchOrLinearSize = t->levels[0].pitch * t->levels[0].rows;
		h.pf.flags = 0x4;
		h.pf.fourCC = (DWORD)t->format;
	}
	else
	{
		h.flags |= 0x8;
		h.pitchOrLinearSize = t->levels[0].pitch;
		h.pf.flags = 0x40;
		h.pf.rgbBitCount = BytesPerPixel(t->format) * 8;
		switch (t->format)
		{
		case D3DFMT_A8R8G8B8: h.pf.flags |= 0x1; h.pf.aMask = 0xff000000; // fall through
		case D3DFMT_X8R8G8B8: h.pf.rMask = 0xff0000; h.pf.gMask = 0xff00; h.pf.bMask = 0xff; break;
		case D3DFMT_R5G6B5: h.pf.rMask = 0xf800; h.pf.gMask = 0x7e0; h.pf.bMask = 0x1f; break;
		case D3DFMT_A1R5G5B5: h.pf.flags |= 0x1; h.pf.aMask = 0x8000; // fall through
		case D3DFMT_X1R5G5B5: h.pf.rMask = 0x7c00; h.pf.gMask = 0x3e0; h.pf.bMask = 0x1f; break;
		case D3DFMT_A4R4G4B4: h.pf.flags |= 0x1; h.pf.aMask = 0xf000; h.pf.rMask = 0xf00; h.pf.gMask = 0xf0; h.pf.bMask = 0xf; break;
		default: break;
		}
	}
	fwrite(&h, sizeof(h), 1, f);
	for (UINT i = 0; i < t->levelCount; i++)
		fwrite(t->levels[i].data.data(), 1, t->levels[i].data.size(), f);
	fclose(f);
	return D3D_OK;
}

HRESULT WINAPI D3DXComputeNormalMap(LPDIRECT3DTEXTURE9 pTexture, LPDIRECT3DTEXTURE9 pSrcTexture, const PALETTEENTRY*, DWORD, DWORD Channel, FLOAT Amplitude)
{
	TextureData* dt = pTexture->m_tex;
	TextureData* st = pSrcTexture->m_tex;
	if (dt->levels.empty() || st->levels.empty())
		return D3DERR_INVALIDCALL;
	Device* d = pTexture->m_dev;
	std::lock_guard<std::recursive_mutex> guard(d->lock);
	d->TextureLocking(dt);
	for (UINT level = 0; level < SDL_min(dt->levelCount, st->levelCount); level++)
	{
		const Level& sl = st->levels[level];
		Level& dl = dt->levels[level];
		if (sl.width != dl.width || sl.height != dl.height)
			continue;
		UINT w = sl.width, h = sl.height;
		std::vector<uint32_t> src((size_t)w * h), dst((size_t)w * h);
		ReadPixels(st->format, sl, src.data());
		std::vector<float> height((size_t)w * h);
		for (size_t i = 0; i < src.size(); i++)
		{
			uint32_t c = src[i];
			float r = ((c >> 16) & 0xff) / 255.0f, g = ((c >> 8) & 0xff) / 255.0f, b = (c & 0xff) / 255.0f, a = (c >> 24) / 255.0f;
			float v = Channel == D3DX_CHANNEL_GREEN ? g : Channel == D3DX_CHANNEL_BLUE ? b : Channel == D3DX_CHANNEL_ALPHA ? a
				: Channel == D3DX_CHANNEL_LUMINANCE ? r * 0.3f + g * 0.59f + b * 0.11f : r;
			height[i] = v;
		}
		for (UINT y = 0; y < h; y++)
			for (UINT x = 0; x < w; x++)
			{
				float dx = (height[(size_t)y * w + (x + 1) % w] - height[(size_t)y * w + (x + w - 1) % w]) * 0.5f * Amplitude;
				float dy = (height[(size_t)((y + 1) % h) * w + x] - height[(size_t)((y + h - 1) % h) * w + x]) * 0.5f * Amplitude;
				float nx = -dx, ny = -dy, nz = 1.0f;
				float len = sqrtf(nx * nx + ny * ny + nz * nz);
				nx /= len; ny /= len; nz /= len;
				uint32_t r = (uint32_t)((nx * 0.5f + 0.5f) * 255.0f + 0.5f);
				uint32_t g = (uint32_t)((ny * 0.5f + 0.5f) * 255.0f + 0.5f);
				uint32_t b = (uint32_t)((nz * 0.5f + 0.5f) * 255.0f + 0.5f);
				dst[(size_t)y * w + x] = 0xff000000u | (r << 16) | (g << 8) | b;
			}
		WritePixels(dt->format, dl, dst.data());
		d->TextureWritten(dt, level);
	}
	return D3D_OK;
}
