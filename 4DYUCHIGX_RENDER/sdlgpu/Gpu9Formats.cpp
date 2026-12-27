// Pixel formats for the SDL GPU device (#88): sizes, the GPU format for each Direct3D 9 one, and
// conversion to and from A8R8G8B8, including DXT decoding and a DXT1 encoder for
// D3DXLoadSurfaceFromSurface.

#include "Gpu9Internal.h"
#include <string.h>

namespace gpu9
{

bool IsBlockCompressed(D3DFORMAT f)
{
	return f == D3DFMT_DXT1 || f == D3DFMT_DXT2 || f == D3DFMT_DXT3 || f == D3DFMT_DXT4 || f == D3DFMT_DXT5;
}

UINT BytesPerPixel(D3DFORMAT f)
{
	switch (f)
	{
	case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_D24X8: case D3DFMT_D24S8: case D3DFMT_D32:
		return 4;
	case D3DFMT_R8G8B8:
		return 3;
	case D3DFMT_R5G6B5: case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4:
	case D3DFMT_X4R4G4B4: case D3DFMT_A8L8: case D3DFMT_D16: case D3DFMT_INDEX16:
		return 2;
	case D3DFMT_L8: case D3DFMT_A8: case D3DFMT_P8:
		return 1;
	case D3DFMT_DXT1:
		return 8;
	case D3DFMT_DXT2: case D3DFMT_DXT3: case D3DFMT_DXT4: case D3DFMT_DXT5:
		return 16;
	default:
		return 4;
	}
}

void LevelLayout(D3DFORMAT f, UINT width, UINT height, UINT& pitch, UINT& rows)
{
	if (IsBlockCompressed(f))
	{
		pitch = SDL_max((width + 3) / 4, 1u) * BytesPerPixel(f);
		rows = SDL_max((height + 3) / 4, 1u);
	}
	else
	{
		pitch = width * BytesPerPixel(f);
		rows = height;
	}
}

void AllocateLevels(TextureData* t)
{
	t->levels.resize(t->levelCount);
	size_t total = 0;
	for (UINT i = 0; i < t->levelCount; i++)
	{
		Level& l = t->levels[i];
		l.width = SDL_max(t->width >> i, 1u);
		l.height = SDL_max(t->height >> i, 1u);
		LevelLayout(t->format, l.width, l.height, l.pitch, l.rows);
		l.data.n = (size_t)l.pitch * l.rows;
		total += l.data.n;
	}
	const size_t padding = 64;
	t->storage.assign(total + padding, 0);
	size_t offset = 0;
	for (UINT i = 0; i < t->levelCount; i++)
	{
		t->levels[i].data.p = t->storage.data() + offset;
		offset += t->levels[i].data.n;
	}
}

SDL_GPUTextureFormat GpuFormatFor(D3DFORMAT f)
{
	switch (f)
	{
	case D3DFMT_DXT1: return SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM;
	case D3DFMT_DXT2: case D3DFMT_DXT3: return SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM;
	case D3DFMT_DXT4: case D3DFMT_DXT5: return SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM;
	default: return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
	}
}

bool UploadsAsIs(D3DFORMAT f, SDL_GPUTextureFormat gpuFormat)
{
	if (gpuFormat != SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM)
		return true;	// block compressed on the GPU too
	return f == D3DFMT_A8R8G8B8 || f == D3DFMT_X8R8G8B8;
}

static inline uint32_t Expand5(uint32_t v) { return (v << 3) | (v >> 2); }
static inline uint32_t Expand6(uint32_t v) { return (v << 2) | (v >> 4); }
static inline uint32_t Expand4(uint32_t v) { return (v << 4) | v; }

static inline uint32_t From565(uint16_t c)
{
	return 0xff000000u | (Expand5(c >> 11) << 16) | (Expand6((c >> 5) & 0x3f) << 8) | Expand5(c & 0x1f);
}

static void DecodeColorBlock(const uint8_t* b, uint32_t out[16], bool dxt1)
{
	uint16_t c0 = (uint16_t)(b[0] | (b[1] << 8)), c1 = (uint16_t)(b[2] | (b[3] << 8));
	uint32_t p[4];
	p[0] = From565(c0);
	p[1] = From565(c1);
	int r0 = (p[0] >> 16) & 0xff, g0 = (p[0] >> 8) & 0xff, b0 = p[0] & 0xff;
	int r1 = (p[1] >> 16) & 0xff, g1 = (p[1] >> 8) & 0xff, b1 = p[1] & 0xff;
	if (!dxt1 || c0 > c1)
	{
		p[2] = 0xff000000u | (((2 * r0 + r1) / 3) << 16) | (((2 * g0 + g1) / 3) << 8) | ((2 * b0 + b1) / 3);
		p[3] = 0xff000000u | (((r0 + 2 * r1) / 3) << 16) | (((g0 + 2 * g1) / 3) << 8) | ((b0 + 2 * b1) / 3);
	}
	else
	{
		p[2] = 0xff000000u | (((r0 + r1) / 2) << 16) | (((g0 + g1) / 2) << 8) | ((b0 + b1) / 2);
		p[3] = 0;
	}
	uint32_t bits = b[4] | (b[5] << 8) | (b[6] << 16) | ((uint32_t)b[7] << 24);
	for (int i = 0; i < 16; i++)
		out[i] = p[(bits >> (2 * i)) & 3];
}

static void DecodeBlock(D3DFORMAT f, const uint8_t* b, uint32_t out[16])
{
	if (f == D3DFMT_DXT1)
	{
		DecodeColorBlock(b, out, true);
		return;
	}
	DecodeColorBlock(b + 8, out, false);
	uint8_t alpha[16];
	if (f == D3DFMT_DXT2 || f == D3DFMT_DXT3)
	{
		for (int i = 0; i < 16; i++)
			alpha[i] = (uint8_t)Expand4((b[i / 2] >> ((i & 1) * 4)) & 0xf);
	}
	else
	{
		int a0 = b[0], a1 = b[1];
		int a[8];
		a[0] = a0;
		a[1] = a1;
		if (a0 > a1)
			for (int i = 1; i < 7; i++)
				a[i + 1] = ((7 - i) * a0 + i * a1) / 7;
		else
		{
			for (int i = 1; i < 5; i++)
				a[i + 1] = ((5 - i) * a0 + i * a1) / 5;
			a[6] = 0;
			a[7] = 255;
		}
		uint64_t bits = 0;
		for (int i = 0; i < 6; i++)
			bits |= (uint64_t)b[2 + i] << (8 * i);
		for (int i = 0; i < 16; i++)
			alpha[i] = (uint8_t)a[(bits >> (3 * i)) & 7];
	}
	for (int i = 0; i < 16; i++)
		out[i] = (out[i] & 0x00ffffffu) | ((uint32_t)alpha[i] << 24);
}

void ReadPixels(D3DFORMAT f, const Level& l, uint32_t* out)
{
	const uint8_t* data = l.data.data();
	if (IsBlockCompressed(f))
	{
		UINT bytes = BytesPerPixel(f);
		for (UINT by = 0; by < l.rows; by++)
			for (UINT bx = 0; bx < l.pitch / bytes; bx++)
			{
				uint32_t block[16];
				DecodeBlock(f, data + by * l.pitch + bx * bytes, block);
				for (UINT y = 0; y < 4; y++)
					for (UINT x = 0; x < 4; x++)
					{
						UINT px = bx * 4 + x, py = by * 4 + y;
						if (px < l.width && py < l.height)
							out[py * l.width + px] = block[y * 4 + x];
					}
			}
		return;
	}
	for (UINT y = 0; y < l.height; y++)
	{
		const uint8_t* row = data + (size_t)y * l.pitch;
		uint32_t* o = out + (size_t)y * l.width;
		for (UINT x = 0; x < l.width; x++)
		{
			uint32_t c;
			switch (f)
			{
			case D3DFMT_A8R8G8B8: memcpy(&c, row + x * 4, 4); break;
			case D3DFMT_X8R8G8B8: memcpy(&c, row + x * 4, 4); c |= 0xff000000u; break;
			case D3DFMT_R8G8B8: c = 0xff000000u | (row[x * 3 + 2] << 16) | (row[x * 3 + 1] << 8) | row[x * 3]; break;
			case D3DFMT_R5G6B5: c = From565((uint16_t)(row[x * 2] | (row[x * 2 + 1] << 8))); break;
			case D3DFMT_X1R5G5B5:
			case D3DFMT_A1R5G5B5:
			{
				uint32_t v = row[x * 2] | (row[x * 2 + 1] << 8);
				uint32_t a = f == D3DFMT_X1R5G5B5 || (v & 0x8000) ? 0xff : 0;
				c = (a << 24) | (Expand5((v >> 10) & 0x1f) << 16) | (Expand5((v >> 5) & 0x1f) << 8) | Expand5(v & 0x1f);
				break;
			}
			case D3DFMT_A4R4G4B4:
			case D3DFMT_X4R4G4B4:
			{
				uint32_t v = row[x * 2] | (row[x * 2 + 1] << 8);
				uint32_t a = f == D3DFMT_X4R4G4B4 ? 0xff : Expand4(v >> 12);
				c = (a << 24) | (Expand4((v >> 8) & 0xf) << 16) | (Expand4((v >> 4) & 0xf) << 8) | Expand4(v & 0xf);
				break;
			}
			case D3DFMT_L8: c = 0xff000000u | (row[x] * 0x010101u); break;
			case D3DFMT_A8: c = (uint32_t)row[x] << 24; break;
			case D3DFMT_A8L8: c = ((uint32_t)row[x * 2 + 1] << 24) | (row[x * 2] * 0x010101u); break;
			default: c = 0xffff00ffu; break;
			}
			o[x] = c;
		}
	}
}

// --- DXT1 encoding -------------------------------------------------------------------------------

static inline uint16_t To565(int r, int g, int b)
{
	return (uint16_t)((((r * 31 + 127) / 255) << 11) | (((g * 63 + 127) / 255) << 5) | ((b * 31 + 127) / 255));
}

// A range fit along the block's widest axis; transparent pixels (alpha < 128) use DXT1's
// three-color mode.
static void EncodeDxt1Block(const uint32_t px[16], uint8_t* out)
{
	bool transparent = false;
	int minC[3] = { 255, 255, 255 }, maxC[3] = { 0, 0, 0 };
	int opaque = 0;
	for (int i = 0; i < 16; i++)
	{
		if ((px[i] >> 24) < 128)
		{
			transparent = true;
			continue;
		}
		opaque++;
		int c[3] = { (int)((px[i] >> 16) & 0xff), (int)((px[i] >> 8) & 0xff), (int)(px[i] & 0xff) };
		for (int k = 0; k < 3; k++)
		{
			minC[k] = SDL_min(minC[k], c[k]);
			maxC[k] = SDL_max(maxC[k], c[k]);
		}
	}
	if (opaque == 0)
	{
		// All transparent: c0 <= c1 and every index 3.
		memset(out, 0, 4);
		memset(out + 4, 0xff, 4);
		return;
	}
	// Endpoints: the bounding box's corners, along the diagonal that fits the pixels best.
	int axis[3] = { maxC[0] - minC[0], maxC[1] - minC[1], maxC[2] - minC[2] };
	double cov[3] = { 0, 0, 0 };
	double mean[3] = { (minC[0] + maxC[0]) * 0.5, (minC[1] + maxC[1]) * 0.5, (minC[2] + maxC[2]) * 0.5 };
	for (int i = 0; i < 16; i++)
	{
		if ((px[i] >> 24) < 128)
			continue;
		double c[3] = { (double)((px[i] >> 16) & 0xff) - mean[0], (double)((px[i] >> 8) & 0xff) - mean[1], (double)(px[i] & 0xff) - mean[2] };
		cov[0] += c[0] * c[1];	// r g
		cov[1] += c[0] * c[2];	// r b
		cov[2] += c[1] * c[2];	// g b
	}
	int lo[3] = { minC[0], minC[1], minC[2] }, hi[3] = { maxC[0], maxC[1], maxC[2] };
	// Flip green or blue against red where they run the other way.
	int major = axis[0] >= axis[1] && axis[0] >= axis[2] ? 0 : axis[1] >= axis[2] ? 1 : 2;
	for (int k = 0; k < 3; k++)
	{
		if (k == major)
			continue;
		double c = major == 0 ? (k == 1 ? cov[0] : cov[1]) : major == 1 ? (k == 0 ? cov[0] : cov[2]) : (k == 0 ? cov[1] : cov[2]);
		if (c < 0)
		{
			int t = lo[k];
			lo[k] = hi[k];
			hi[k] = t;
		}
	}
	uint16_t c0 = To565(hi[0], hi[1], hi[2]), c1 = To565(lo[0], lo[1], lo[2]);
	if (transparent)
	{
		if (c0 > c1) { uint16_t t = c0; c0 = c1; c1 = t; }
	}
	else
	{
		if (c0 < c1) { uint16_t t = c0; c0 = c1; c1 = t; }
		if (c0 == c1)
		{
			// One color: index 0 everywhere.
			out[0] = (uint8_t)c0; out[1] = (uint8_t)(c0 >> 8); out[2] = (uint8_t)c1; out[3] = (uint8_t)(c1 >> 8);
			memset(out + 4, 0, 4);
			return;
		}
	}
	uint8_t block[8] = { (uint8_t)c0, (uint8_t)(c0 >> 8), (uint8_t)c1, (uint8_t)(c1 >> 8), 0, 0, 0, 0 };
	uint32_t palette[16];
	DecodeColorBlock(block, palette, true);
	// palette[i] = color of index (bits) 0: decode with zero bits gives index 0 only, so build it.
	uint32_t p[4];
	{
		uint8_t tmp[8];
		memcpy(tmp, block, 4);
		for (int idx = 0; idx < 4; idx++)
		{
			uint8_t v = (uint8_t)(idx | (idx << 2) | (idx << 4) | (idx << 6));
			memset(tmp + 4, v, 4);
			DecodeColorBlock(tmp, palette, true);
			p[idx] = palette[0];
		}
	}
	uint32_t bits = 0;
	for (int i = 0; i < 16; i++)
	{
		int best = 0;
		if ((px[i] >> 24) < 128)
			best = 3;
		else
		{
			int bestErr = 0x7fffffff;
			int n = transparent ? 3 : 4;
			for (int k = 0; k < n; k++)
			{
				int dr = (int)((px[i] >> 16) & 0xff) - (int)((p[k] >> 16) & 0xff);
				int dg = (int)((px[i] >> 8) & 0xff) - (int)((p[k] >> 8) & 0xff);
				int db = (int)(px[i] & 0xff) - (int)(p[k] & 0xff);
				int err = dr * dr + dg * dg + db * db;
				if (err < bestErr)
				{
					bestErr = err;
					best = k;
				}
			}
		}
		bits |= (uint32_t)best << (2 * i);
	}
	memcpy(out, block, 4);
	out[4] = (uint8_t)bits;
	out[5] = (uint8_t)(bits >> 8);
	out[6] = (uint8_t)(bits >> 16);
	out[7] = (uint8_t)(bits >> 24);
}

void WritePixels(D3DFORMAT f, Level& l, const uint32_t* in)
{
	uint8_t* data = l.data.data();
	if (IsBlockCompressed(f))
	{
		if (f != D3DFMT_DXT1)
			return;	// the renderer only compresses to DXT1
		for (UINT by = 0; by < l.rows; by++)
			for (UINT bx = 0; bx < l.pitch / 8; bx++)
			{
				uint32_t block[16];
				for (UINT y = 0; y < 4; y++)
					for (UINT x = 0; x < 4; x++)
					{
						UINT px = SDL_min(bx * 4 + x, l.width - 1), py = SDL_min(by * 4 + y, l.height - 1);
						block[y * 4 + x] = in[py * l.width + px];
					}
				EncodeDxt1Block(block, data + by * l.pitch + bx * 8);
			}
		return;
	}
	for (UINT y = 0; y < l.height; y++)
	{
		uint8_t* row = data + (size_t)y * l.pitch;
		const uint32_t* s = in + (size_t)y * l.width;
		for (UINT x = 0; x < l.width; x++)
		{
			uint32_t c = s[x];
			uint32_t a = c >> 24, r = (c >> 16) & 0xff, g = (c >> 8) & 0xff, b = c & 0xff;
			switch (f)
			{
			case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: memcpy(row + x * 4, &c, 4); break;
			case D3DFMT_R8G8B8: row[x * 3] = (uint8_t)b; row[x * 3 + 1] = (uint8_t)g; row[x * 3 + 2] = (uint8_t)r; break;
			case D3DFMT_R5G6B5:
			{
				uint16_t v = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
				row[x * 2] = (uint8_t)v; row[x * 2 + 1] = (uint8_t)(v >> 8);
				break;
			}
			case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5:
			{
				uint16_t v = (uint16_t)(((a >= 128 ? 1 : 0) << 15) | ((r >> 3) << 10) | ((g >> 3) << 5) | (b >> 3));
				row[x * 2] = (uint8_t)v; row[x * 2 + 1] = (uint8_t)(v >> 8);
				break;
			}
			case D3DFMT_A4R4G4B4: case D3DFMT_X4R4G4B4:
			{
				uint16_t v = (uint16_t)(((a >> 4) << 12) | ((r >> 4) << 8) | ((g >> 4) << 4) | (b >> 4));
				row[x * 2] = (uint8_t)v; row[x * 2 + 1] = (uint8_t)(v >> 8);
				break;
			}
			case D3DFMT_L8: row[x] = (uint8_t)((r * 77 + g * 151 + b * 28) >> 8); break;
			case D3DFMT_A8: row[x] = (uint8_t)a; break;
			case D3DFMT_A8L8: row[x * 2] = (uint8_t)((r * 77 + g * 151 + b * 28) >> 8); row[x * 2 + 1] = (uint8_t)a; break;
			default: break;
			}
		}
	}
}

}	// namespace gpu9
