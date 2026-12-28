// The SDL GPU device behind sdlgpu/include/d3d9.h (#88). See Gpu9Internal.h for how it works.

#include "Gpu9Internal.h"
#include "Gpu9Shaders.h"
#include "Gpu9Cascades.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include <algorithm>
#include <map>
#include <string>

extern "C" const GUID IID_IDirect3DDevice9 = { 0xd0223b96, 0xbf7a, 0x43fd, { 0x92, 0xbd, 0xa4, 0x3b, 0xd, 0x82, 0xb9, 0xeb } };

namespace gpu9
{

// LUNA_GPU_LOG=<file>: the renderer's log, and SDL's, go to that file too.
// LUNA_GPU_TRACE=1: also every draw, and each segment executed and waited for, to find a draw
// the GPU fails on.
static FILE* g_logFile = NULL;
static bool g_trace = false;
static SDL_LogOutputFunction g_sdlLog = NULL;
static void* g_sdlLogData = NULL;

static void Log(const char* format, ...)
{
	char text[1024];
	va_list args;
	va_start(args, format);
	vsnprintf(text, sizeof(text), format, args);
	va_end(args);
	if (g_logFile)
	{
		fprintf(g_logFile, "%s\n", text);
		fflush(g_logFile);
	}
#ifdef _WIN32
	OutputDebugStringA("Renderer: ");
	OutputDebugStringA(text);
	OutputDebugStringA("\n");
#endif
}

static void SDLCALL LogSdl(void* userdata, int category, SDL_LogPriority priority, const char* message)
{
	if (g_logFile)
	{
		fprintf(g_logFile, "SDL: %s\n", message);
		fflush(g_logFile);
	}
	if (g_sdlLog)
		g_sdlLog(g_sdlLogData, category, priority, message);
}

static void OpenLog()
{
	static bool opened = false;
	if (opened)
		return;
	opened = true;
	const char* path = SDL_getenv("LUNA_GPU_LOG");
	if (path && *path)
	{
		g_logFile = fopen(path, "w");
		SDL_GetLogOutputFunction(&g_sdlLog, &g_sdlLogData);
		SDL_SetLogOutputFunction(LogSdl, NULL);
	}
	g_trace = SDL_getenv("LUNA_GPU_TRACE") != NULL;
	if (g_logFile)
		SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_DEBUG);
}

static float4 ColorOf(D3DCOLOR c)
{
	float4 r = { ((c >> 16) & 0xff) / 255.0f, ((c >> 8) & 0xff) / 255.0f, (c & 0xff) / 255.0f, ((c >> 24) & 0xff) / 255.0f };
	return r;
}

static float4 ColorOf(const D3DCOLORVALUE& c)
{
	float4 r = { c.r, c.g, c.b, c.a };
	return r;
}

static float FloatOf(DWORD d)
{
	float f;
	memcpy(&f, &d, sizeof(f));
	return f;
}

static void Identity(D3DMATRIX& m)
{
	memset(&m, 0, sizeof(m));
	m._11 = m._22 = m._33 = m._44 = 1.0f;
}

void MatrixMultiply(D3DMATRIX& out, const D3DMATRIX& a, const D3DMATRIX& b)
{
	D3DMATRIX r;
	for (int i = 0; i < 4; i++)
		for (int j = 0; j < 4; j++)
			r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j] + a.m[i][3] * b.m[3][j];
	out = r;
}

static uint32_t Align(uint32_t v, uint32_t a) { return (v + a - 1) & ~(a - 1); }

// The vertex size and attribute offsets of a flexible vertex format.
struct FvfLayout
{
	UINT size;
	int normal, diffuse, specular;	// offsets, -1 if absent
	int tex[8];
	int texComponents[8];
	int texCount;
	bool rhw;
};

static FvfLayout LayoutOf(DWORD fvf)
{
	FvfLayout l;
	memset(&l, 0xff, sizeof(l));
	UINT o = 0;
	DWORD pos = fvf & D3DFVF_POSITION_MASK;
	l.rhw = pos == D3DFVF_XYZRHW;
	if (pos == D3DFVF_XYZ) o = 12;
	else if (pos == D3DFVF_XYZRHW || pos == D3DFVF_XYZW) o = 16;
	else if (pos >= D3DFVF_XYZB1 && pos <= D3DFVF_XYZB5) o = 12 + 4 * ((pos - D3DFVF_XYZ) / 2);
	if (fvf & D3DFVF_NORMAL) { l.normal = o; o += 12; }
	if (fvf & D3DFVF_PSIZE) o += 4;
	if (fvf & D3DFVF_DIFFUSE) { l.diffuse = o; o += 4; }
	if (fvf & D3DFVF_SPECULAR) { l.specular = o; o += 4; }
	l.texCount = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
	for (int i = 0; i < 8; i++)
	{
		l.tex[i] = -1;
		l.texComponents[i] = 0;
		if (i >= l.texCount)
			continue;
		int code = (fvf >> (16 + i * 2)) & 3;
		int n = code == D3DFVF_TEXTUREFORMAT1 ? 1 : code == D3DFVF_TEXTUREFORMAT3 ? 3 : code == D3DFVF_TEXTUREFORMAT4 ? 4 : 2;
		l.tex[i] = o;
		l.texComponents[i] = n;
		o += 4 * n;
	}
	l.size = o;
	return l;
}

// --- Device ----------------------------------------------------------------------------------

Device::Device()
{
	api = NULL;
	gpu = NULL;
	window = NULL;
	ownWindow = false;
	hwnd = NULL;
	memset(&pp, 0, sizeof(pp));
	backBuffer = NULL;
	autoDepth = NULL;
	memset(rs, 0, sizeof(rs));
	memset(tss, 0, sizeof(tss));
	memset(samp, 0, sizeof(samp));
	memset(textures, 0, sizeof(textures));
	streamSource = NULL;
	streamOffset = streamStride = 0;
	indices = NULL;
	fvf = 0;
	memset(&viewport, 0, sizeof(viewport));
	renderTarget = NULL;
	depthStencil = NULL;
	segment.serial = 1;
	segment.color = segment.depth = NULL;
	segment.clearColor = segment.clearDepth = false;
	segment.lastVS = segment.lastPS = 0xffffffff;
	nextSegment = 2;
	frame = 1;
	commands = NULL;
	transfer = NULL;
	transferSize = 0;
	streamBuffer = NULL;
	streamBufferSize = 0;
	defaults = NULL;
	white = NULL;
	vertexShader = fragmentShader = NULL;
	cascadeShaders.assign(SDL_arraysize(gpu9_cascades), (SDL_GPUShader*)NULL);
	nullTextureWhite = true;
	presentMode = SDL_GPU_PRESENTMODE_VSYNC;
}

Device::~Device()
{
	if (gpu)
	{
		if (commands)
			SDL_SubmitGPUCommandBuffer(commands);
		SDL_WaitForGPUIdle(gpu);
		ReleaseDeleted();
		for (auto& p : pipelines)
			SDL_ReleaseGPUGraphicsPipeline(gpu, p.second);
		for (auto& s : samplers)
			SDL_ReleaseGPUSampler(gpu, s.second);
		if (transfer) SDL_ReleaseGPUTransferBuffer(gpu, transfer);
		if (streamBuffer) SDL_ReleaseGPUBuffer(gpu, streamBuffer);
		if (defaults) SDL_ReleaseGPUBuffer(gpu, defaults);
		if (white) SDL_ReleaseGPUTexture(gpu, white);
		if (vertexShader) SDL_ReleaseGPUShader(gpu, vertexShader);
		if (fragmentShader) SDL_ReleaseGPUShader(gpu, fragmentShader);
		for (SDL_GPUShader* shader : cascadeShaders)
			if (shader) SDL_ReleaseGPUShader(gpu, shader);
		if (window)
			SDL_ReleaseWindowFromGPUDevice(gpu, window);
		SDL_DestroyGPUDevice(gpu);
	}
	if (window && ownWindow)
		SDL_DestroyWindow(window);
}

static SDL_Window* FindSdlWindow(HWND hwnd)
{
	int count = 0;
	SDL_Window** windows = SDL_GetWindows(&count);
	SDL_Window* found = NULL;
	for (int i = 0; windows && i < count; i++)
	{
#ifdef _WIN32
		HWND h = (HWND)SDL_GetPointerProperty(SDL_GetWindowProperties(windows[i]), SDL_PROP_WINDOW_WIN32_HWND_POINTER, NULL);
		if (h == hwnd)
		{
			found = windows[i];
			break;
		}
#else
		// Elsewhere the handle is the SDL window itself (ClientWindow::GetNativeHandle).
		if ((HWND)windows[i] == hwnd)
		{
			found = windows[i];
			break;
		}
#endif
	}
	SDL_free(windows);
	return found;
}

// cascade: -1 for the general fragment shader, else an entry of gpu9_cascades (Cascades.txt).
static SDL_GPUShader* CreateShader(SDL_GPUDevice* gpu, SDL_GPUShaderStage stage, int cascade = -1)
{
	SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(gpu);
	SDL_GPUShaderCreateInfo info;
	SDL_zero(info);
	info.stage = stage;
	info.entrypoint = "main";
	if (stage == SDL_GPU_SHADERSTAGE_VERTEX)
		info.num_uniform_buffers = 1;
	else
	{
		info.num_samplers = kMaxStages;
		info.num_uniform_buffers = 1;
	}
	bool vertex = stage == SDL_GPU_SHADERSTAGE_VERTEX;
#ifdef GPU9_SHADERS_DXBC
	// LUNA_GPU_SHADER=dxbc: Direct3D 12 gets the shaders as DXBC (Shader Model 5.1) instead of DXIL.
	const char* choice = SDL_getenv("LUNA_GPU_SHADER");
	if ((formats & SDL_GPU_SHADERFORMAT_DXBC) && choice && !SDL_strcasecmp(choice, "dxbc"))
	{
		info.format = SDL_GPU_SHADERFORMAT_DXBC;
		info.code = vertex ? gpu9_vs_dxbc : cascade < 0 ? gpu9_fs_dxbc : gpu9_cascade_dxbc[cascade];
		info.code_size = vertex ? sizeof(gpu9_vs_dxbc) : cascade < 0 ? sizeof(gpu9_fs_dxbc) : gpu9_cascade_dxbc_size[cascade];
		return SDL_CreateGPUShader(gpu, &info);
	}
#endif
#ifdef GPU9_SHADERS_DXIL
	if (formats & SDL_GPU_SHADERFORMAT_DXIL)
	{
		info.format = SDL_GPU_SHADERFORMAT_DXIL;
		info.code = vertex ? gpu9_vs_dxil : cascade < 0 ? gpu9_fs_dxil : gpu9_cascade_dxil[cascade];
		info.code_size = vertex ? sizeof(gpu9_vs_dxil) : cascade < 0 ? sizeof(gpu9_fs_dxil) : gpu9_cascade_dxil_size[cascade];
		return SDL_CreateGPUShader(gpu, &info);
	}
#endif
#ifdef GPU9_SHADERS_SPIRV
	if (formats & SDL_GPU_SHADERFORMAT_SPIRV)
	{
		info.format = SDL_GPU_SHADERFORMAT_SPIRV;
		info.code = vertex ? gpu9_vs_spirv : cascade < 0 ? gpu9_fs_spirv : gpu9_cascade_spirv[cascade];
		info.code_size = vertex ? sizeof(gpu9_vs_spirv) : cascade < 0 ? sizeof(gpu9_fs_spirv) : gpu9_cascade_spirv_size[cascade];
		return SDL_CreateGPUShader(gpu, &info);
	}
#endif
#ifdef GPU9_SHADERS_MSL
	if (formats & SDL_GPU_SHADERFORMAT_MSL)
	{
		info.format = SDL_GPU_SHADERFORMAT_MSL;
		info.entrypoint = "main0";
		info.code = vertex ? gpu9_vs_msl : cascade < 0 ? gpu9_fs_msl : gpu9_cascade_msl[cascade];
		info.code_size = vertex ? sizeof(gpu9_vs_msl) : cascade < 0 ? sizeof(gpu9_fs_msl) : gpu9_cascade_msl_size[cascade];
		return SDL_CreateGPUShader(gpu, &info);
	}
#endif
	(void)vertex;
	(void)formats;
	(void)cascade;
	SDL_SetError("no shader format the device takes");
	return NULL;
}

bool Device::Create(HWND hWnd, D3DPRESENT_PARAMETERS* params)
{
	OpenLog();
	hwnd = hWnd;
	pp = *params;
	if (!SDL_WasInit(SDL_INIT_VIDEO) && !SDL_InitSubSystem(SDL_INIT_VIDEO))
	{
		Log("SDL video: %s", SDL_GetError());
		return false;
	}
	window = FindSdlWindow(hwnd);
	if (!window)
	{
		// Not the client's SDL window (a tool's Win32 window): wrap it.
		SDL_PropertiesID props = SDL_CreateProperties();
#ifdef _WIN32
		SDL_SetPointerProperty(props, SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER, hwnd);
#endif
		window = SDL_CreateWindowWithProperties(props);
		SDL_DestroyProperties(props);
		ownWindow = window != NULL;
	}
	if (!window)
	{
		Log("no SDL window for the renderer: %s", SDL_GetError());
		return false;
	}

	SDL_GPUShaderFormat formats = 0;
#ifdef GPU9_SHADERS_DXIL
	formats |= SDL_GPU_SHADERFORMAT_DXIL;
#endif
#ifdef GPU9_SHADERS_DXBC
	formats |= SDL_GPU_SHADERFORMAT_DXBC;
#endif
#ifdef GPU9_SHADERS_SPIRV
	formats |= SDL_GPU_SHADERFORMAT_SPIRV;
#endif
#ifdef GPU9_SHADERS_MSL
	formats |= SDL_GPU_SHADERFORMAT_MSL;
#endif
	const char* driver = SDL_getenv("LUNA_GPU_DRIVER");
	bool debug = SDL_getenv("LUNA_GPU_DEBUG") != NULL;
	gpu = SDL_CreateGPUDevice(formats, debug, driver && *driver ? driver : NULL);
	if (!gpu)
	{
		Log("SDL_CreateGPUDevice: %s", SDL_GetError());
		return false;
	}
	SDL_PropertiesID props = SDL_GetGPUDeviceProperties(gpu);
	Log("%s on %s", SDL_GetGPUDeviceDriver(gpu), SDL_GetStringProperty(props, SDL_PROP_GPU_DEVICE_NAME_STRING, "?"));
	if (!SDL_ClaimWindowForGPUDevice(gpu, window))
	{
		Log("SDL_ClaimWindowForGPUDevice: %s", SDL_GetError());
		return false;
	}
	// Vertical sync off, as the client has it with DirectX 9.
	if (SDL_WindowSupportsGPUPresentMode(gpu, window, SDL_GPU_PRESENTMODE_IMMEDIATE))
		presentMode = SDL_GPU_PRESENTMODE_IMMEDIATE;
	else if (SDL_WindowSupportsGPUPresentMode(gpu, window, SDL_GPU_PRESENTMODE_MAILBOX))
		presentMode = SDL_GPU_PRESENTMODE_MAILBOX;
	SDL_SetGPUSwapchainParameters(gpu, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, presentMode);

	vertexShader = CreateShader(gpu, SDL_GPU_SHADERSTAGE_VERTEX);
	fragmentShader = CreateShader(gpu, SDL_GPU_SHADERSTAGE_FRAGMENT);
	if (!vertexShader || !fragmentShader)
	{
		Log("shaders: %s", SDL_GetError());
		return false;
	}

	const char* nullTexture = SDL_getenv("LUNA_GPU_NULL_TEXTURE");
	if (nullTexture && !SDL_strcasecmp(nullTexture, "black"))
		nullTextureWhite = false;

	// The attributes a vertex format lacks come from here: a normal of 0, white diffuse, black
	// specular, texture coordinates of 0.
	{
		SDL_GPUBufferCreateInfo bi;
		SDL_zero(bi);
		bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
		bi.size = 64;
		defaults = SDL_CreateGPUBuffer(gpu, &bi);
		SDL_GPUTextureCreateInfo ti;
		SDL_zero(ti);
		ti.type = SDL_GPU_TEXTURETYPE_2D;
		ti.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
		ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
		ti.width = ti.height = 1;
		ti.layer_count_or_depth = 1;
		ti.num_levels = 1;
		white = SDL_CreateGPUTexture(gpu, &ti);

		SDL_GPUTransferBufferCreateInfo tbi;
		SDL_zero(tbi);
		tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
		tbi.size = 128;
		SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(gpu, &tbi);
		uint8_t* p = (uint8_t*)SDL_MapGPUTransferBuffer(gpu, tb, false);
		memset(p, 0, 128);
		// normal (0,0,0) at 0; diffuse at 12; specular at 16; texture coordinates at 20.
		memset(p + 12, 0xff, 4);
		p[19] = 0xff;
		memset(p + 64, 0xff, 4);	// the white pixel
		SDL_UnmapGPUTransferBuffer(gpu, tb);
		SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(gpu);
		SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
		SDL_GPUTransferBufferLocation src = { tb, 0 };
		SDL_GPUBufferRegion dst = { defaults, 0, 64 };
		SDL_UploadToGPUBuffer(cp, &src, &dst, false);
		SDL_GPUTextureTransferInfo tsrc;
		SDL_zero(tsrc);
		tsrc.transfer_buffer = tb;
		tsrc.offset = 64;
		SDL_GPUTextureRegion tdst;
		SDL_zero(tdst);
		tdst.texture = white;
		tdst.w = tdst.h = tdst.d = 1;
		SDL_UploadToGPUTexture(cp, &tsrc, &tdst, false);
		SDL_EndGPUCopyPass(cp);
		SDL_SubmitGPUCommandBuffer(cb);
		SDL_ReleaseGPUTransferBuffer(gpu, tb);
	}

	CreateBackBuffer();
	SetDefaultState();
	BeginSegment();
	return true;
}

static IDirect3DTexture9* NewTexture(Device* dev, TextureKind kind, UINT width, UINT height, UINT levels, D3DFORMAT format, DWORD usage, D3DPOOL pool)
{
	IDirect3DTexture9* tex = new IDirect3DTexture9(dev);
	TextureData* t = new TextureData();
	t->kind = kind;
	t->width = width;
	t->height = height;
	if (levels == 0)
	{
		levels = 1;
		for (UINT w = width, h = height; w > 1 || h > 1; w = SDL_max(w / 2, 1u), h = SDL_max(h / 2, 1u))
			levels++;
	}
	t->levelCount = levels;
	t->format = format;
	t->usage = usage;
	t->pool = pool;
	t->gpu = NULL;
	t->gpuFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
	t->dirtyLevels = 0;
	t->queuedForUpload = false;
	t->usedInSegment = 0;
	t->lockedLevel = -1;
	if (kind == TEXTURE_SAMPLED || kind == TEXTURE_CPU)
		AllocateLevels(t);
	tex->m_tex = t;
	tex->m_surfaces = new IDirect3DSurface9*[levels];
	memset(tex->m_surfaces, 0, sizeof(IDirect3DSurface9*) * levels);
	if (kind == TEXTURE_RENDER_TARGET || kind == TEXTURE_DEPTH)
		dev->CreateGpuTexture(t);
	return tex;
}

void Device::CreateGpuTexture(TextureData* t)
{
	SDL_GPUTextureCreateInfo ti;
	SDL_zero(ti);
	ti.type = SDL_GPU_TEXTURETYPE_2D;
	ti.width = t->width;
	ti.height = t->height;
	ti.layer_count_or_depth = 1;
	if (t->kind == TEXTURE_RENDER_TARGET)
	{
		ti.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
		ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
		ti.num_levels = 1;
	}
	else if (t->kind == TEXTURE_DEPTH)
	{
		ti.format = SDL_GPU_TEXTUREFORMAT_D16_UNORM;
		ti.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
		ti.num_levels = 1;
	}
	else
	{
		ti.format = GpuFormatFor(t->format);
		static const bool noBc = SDL_getenv("LUNA_GPU_NO_BC") != NULL;
		if (IsBlockCompressed(t->format) && (noBc || (t->width & 3) || (t->height & 3)))
			ti.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;	// decoded on upload
		if (!SDL_GPUTextureSupportsFormat(gpu, ti.format, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER))
			ti.format = SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
		ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
		ti.num_levels = t->levelCount;
	}
	t->gpuFormat = ti.format;
	t->gpu = SDL_CreateGPUTexture(gpu, &ti);
	if (!t->gpu)
		Log("SDL_CreateGPUTexture %ux%u format %d: %s", t->width, t->height, (int)t->format, SDL_GetError());
}

void Device::DestroyTexture(TextureData* t)
{
	if (t->queuedForUpload)
		uploadTextures.erase(std::remove(uploadTextures.begin(), uploadTextures.end(), t), uploadTextures.end());
	if (t->gpu && gpu)
		releaseTextures.push_back(t->gpu);
	delete t;
}

void Device::DestroyBuffer(BufferData* b)
{
	if (b->queuedForUpload)
		uploadBuffers.erase(std::remove(uploadBuffers.begin(), uploadBuffers.end(), b), uploadBuffers.end());
	if (b->gpu && gpu)
		releaseBuffers.push_back(b->gpu);
	delete b;
}

// After the segment's draws are recorded: SDL keeps what they use until the GPU is done.
void Device::ReleaseDeleted()
{
	for (SDL_GPUTexture* t : releaseTextures)
		SDL_ReleaseGPUTexture(gpu, t);
	for (SDL_GPUBuffer* b : releaseBuffers)
		SDL_ReleaseGPUBuffer(gpu, b);
	releaseTextures.clear();
	releaseBuffers.clear();
}

void Device::CreateBackBuffer()
{
	int w = 0, h = 0;
	SDL_GetWindowSizeInPixels(window, &w, &h);
	if (!pp.BackBufferWidth) pp.BackBufferWidth = w > 0 ? w : 1;
	if (!pp.BackBufferHeight) pp.BackBufferHeight = h > 0 ? h : 1;
	if (pp.BackBufferFormat == D3DFMT_UNKNOWN) pp.BackBufferFormat = D3DFMT_X8R8G8B8;
	backBuffer = NewTexture(this, TEXTURE_RENDER_TARGET, pp.BackBufferWidth, pp.BackBufferHeight, 1, pp.BackBufferFormat, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT);
	if (pp.EnableAutoDepthStencil)
		autoDepth = NewTexture(this, TEXTURE_DEPTH, pp.BackBufferWidth, pp.BackBufferHeight, 1, pp.AutoDepthStencilFormat, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT);
	if (renderTarget) renderTarget->Release();
	if (depthStencil) depthStencil->Release();
	renderTarget = NULL;
	depthStencil = NULL;
	backBuffer->GetSurfaceLevel(0, &renderTarget);
	if (autoDepth)
		autoDepth->GetSurfaceLevel(0, &depthStencil);
	viewport.X = viewport.Y = 0;
	viewport.Width = pp.BackBufferWidth;
	viewport.Height = pp.BackBufferHeight;
	viewport.MinZ = 0.0f;
	viewport.MaxZ = 1.0f;
}

void Device::SetDefaultState()
{
	// Direct3D 9's defaults.
	memset(rs, 0, sizeof(rs));
	rs[D3DRS_ZENABLE] = pp.EnableAutoDepthStencil ? D3DZB_TRUE : D3DZB_FALSE;
	rs[D3DRS_FILLMODE] = D3DFILL_SOLID;
	rs[D3DRS_SHADEMODE] = D3DSHADE_GOURAUD;
	rs[D3DRS_ZWRITEENABLE] = TRUE;
	rs[D3DRS_LASTPIXEL] = TRUE;
	rs[D3DRS_SRCBLEND] = D3DBLEND_ONE;
	rs[D3DRS_DESTBLEND] = D3DBLEND_ZERO;
	rs[D3DRS_CULLMODE] = D3DCULL_CCW;
	rs[D3DRS_ZFUNC] = D3DCMP_LESSEQUAL;
	rs[D3DRS_ALPHAFUNC] = D3DCMP_ALWAYS;
	float one = 1.0f;
	memcpy(&rs[D3DRS_FOGEND], &one, 4);
	memcpy(&rs[D3DRS_FOGDENSITY], &one, 4);
	rs[D3DRS_STENCILFUNC] = D3DCMP_ALWAYS;
	rs[D3DRS_STENCILMASK] = 0xffffffff;
	rs[D3DRS_STENCILWRITEMASK] = 0xffffffff;
	rs[D3DRS_TEXTUREFACTOR] = 0xffffffff;
	rs[D3DRS_CLIPPING] = TRUE;
	rs[D3DRS_LIGHTING] = TRUE;
	rs[D3DRS_COLORVERTEX] = TRUE;
	rs[D3DRS_LOCALVIEWER] = TRUE;
	rs[D3DRS_DIFFUSEMATERIALSOURCE] = D3DMCS_COLOR1;
	rs[D3DRS_SPECULARMATERIALSOURCE] = D3DMCS_COLOR2;
	rs[D3DRS_AMBIENTMATERIALSOURCE] = D3DMCS_MATERIAL;
	rs[D3DRS_EMISSIVEMATERIALSOURCE] = D3DMCS_MATERIAL;
	memcpy(&rs[D3DRS_POINTSIZE], &one, 4);
	rs[D3DRS_MULTISAMPLEANTIALIAS] = TRUE;
	rs[D3DRS_MULTISAMPLEMASK] = 0xffffffff;
	rs[D3DRS_COLORWRITEENABLE] = 0xf;
	rs[D3DRS_BLENDOP] = D3DBLENDOP_ADD;
	rs[D3DRS_SRCBLENDALPHA] = D3DBLEND_ONE;
	rs[D3DRS_DESTBLENDALPHA] = D3DBLEND_ZERO;
	rs[D3DRS_BLENDOPALPHA] = D3DBLENDOP_ADD;
	for (int s = 0; s < 8; s++)
	{
		DWORD* t = tss[s];
		memset(t, 0, sizeof(tss[s]));
		t[D3DTSS_COLOROP] = s == 0 ? D3DTOP_MODULATE : D3DTOP_DISABLE;
		t[D3DTSS_COLORARG1] = D3DTA_TEXTURE;
		t[D3DTSS_COLORARG2] = D3DTA_CURRENT;
		t[D3DTSS_ALPHAOP] = s == 0 ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE;
		t[D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
		t[D3DTSS_ALPHAARG2] = D3DTA_CURRENT;
		t[D3DTSS_TEXCOORDINDEX] = s;
		t[D3DTSS_COLORARG0] = D3DTA_CURRENT;
		t[D3DTSS_ALPHAARG0] = D3DTA_CURRENT;
		t[D3DTSS_RESULTARG] = D3DTA_CURRENT;
		DWORD* p = samp[s];
		memset(p, 0, sizeof(samp[s]));
		p[D3DSAMP_ADDRESSU] = p[D3DSAMP_ADDRESSV] = p[D3DSAMP_ADDRESSW] = D3DTADDRESS_WRAP;
		p[D3DSAMP_MAGFILTER] = p[D3DSAMP_MINFILTER] = D3DTEXF_POINT;
		p[D3DSAMP_MIPFILTER] = D3DTEXF_NONE;
		p[D3DSAMP_MAXANISOTROPY] = 1;
		Identity(texMatrix[s]);
	}
	Identity(world);
	Identity(view);
	Identity(proj);
	memset(lights, 0, sizeof(lights));
	memset(lightEnabled, 0, sizeof(lightEnabled));
	memset(&material, 0, sizeof(material));
}

void Device::BeginSegment()
{
	if (segment.color) segment.color->Release();
	if (segment.depth) segment.depth->Release();
	segment.serial = nextSegment++;
	segment.color = renderTarget;
	segment.depth = depthStencil;
	if (segment.color) segment.color->AddRef();
	if (segment.depth) segment.depth->AddRef();
	segment.clearColor = segment.clearDepth = false;
	segment.draws.clear();
	segment.stream.clear();
	segment.uniforms.clear();
	segment.lastVS = segment.lastPS = 0xffffffff;
}

void Device::EnsureCommands()
{
	if (!commands)
		commands = SDL_AcquireGPUCommandBuffer(gpu);
}

static TextureData* TextureOf(IDirect3DSurface9* s)
{
	return s ? s->m_container->m_tex : NULL;
}

void Device::UploadTexture(SDL_GPUCopyPass* pass, TextureData* t, uint8_t*& mapped, uint32_t& offset)
{
	if (!t->gpu)
		CreateGpuTexture(t);
	if (!t->gpu)
		return;
	for (UINT i = 0; i < t->levelCount; i++)
	{
		if (!(t->dirtyLevels & (1u << i)))
			continue;
		const Level& l = t->levels[i];
		bool native = UploadsAsIs(t->format, t->gpuFormat);
		UINT pitch = native ? l.pitch : l.width * 4;
		UINT rows = native ? l.rows : l.height;
		offset = Align(offset, 16);
		if (native)
			memcpy(mapped + offset, l.data.data(), (size_t)pitch * rows);
		else
			ReadPixels(t->format, l, (uint32_t*)(mapped + offset));	// to BGRA8
		SDL_GPUTextureTransferInfo src;
		SDL_zero(src);
		src.transfer_buffer = transfer;
		src.offset = offset;
		if (IsBlockCompressed(t->format) && native)
		{
			src.pixels_per_row = pitch / BytesPerPixel(t->format) * 4;
			src.rows_per_layer = rows * 4;
		}
		else
		{
			src.pixels_per_row = pitch / (native ? BytesPerPixel(t->format) : 4);
			src.rows_per_layer = rows;
		}
		SDL_GPUTextureRegion dst;
		SDL_zero(dst);
		dst.texture = t->gpu;
		dst.mip_level = i;
		dst.w = l.width;
		dst.h = l.height;
		dst.d = 1;
		SDL_UploadToGPUTexture(pass, &src, &dst, false);
		offset += pitch * rows;
	}
	t->dirtyLevels = 0;
	t->queuedForUpload = false;
}

static uint32_t TextureUploadSize(TextureData* t, SDL_GPUTextureFormat gpuFormat)
{
	uint32_t size = 0;
	for (UINT i = 0; i < t->levelCount; i++)
	{
		if (!(t->dirtyLevels & (1u << i)))
			continue;
		const Level& l = t->levels[i];
		size = Align(size, 16);
		if (UploadsAsIs(t->format, gpuFormat))
			size += l.pitch * l.rows;
		else
			size += l.width * l.height * 4;
	}
	return size;
}

// Counts for LUNA_GPU_LOG: per 120 frames, what Flush sent.
// Draws per texture stage set-up, for LUNA_GPU_LOG.
static std::map<std::string, unsigned> g_cascades;

static struct FlushStats
{
	unsigned segments, draws, pipelines, vsPushes, psPushes, textures, buffers;
	unsigned long long streamBytes, uploadBytes;
} g_stats;

void Device::Flush()
{
	std::lock_guard<std::recursive_mutex> guard(lock);
	bool work = !segment.draws.empty() || segment.clearColor || segment.clearDepth;
	if (!work && uploadTextures.empty() && uploadBuffers.empty())
		return;
	EnsureCommands();
	if (g_trace)
		Log("segment %llu: %u draws, %u textures and %u buffers to upload, %u stream bytes", (unsigned long long)segment.serial,
			(unsigned)segment.draws.size(), (unsigned)uploadTextures.size(), (unsigned)uploadBuffers.size(), (unsigned)segment.stream.size());

	// Everything that goes to the GPU this time, in one transfer buffer.
	for (TextureData* t : uploadTextures)
		if (!t->gpu)
			CreateGpuTexture(t);
	uint32_t total = Align((uint32_t)segment.stream.size(), 16);
	for (TextureData* t : uploadTextures)
		total = Align(total, 16) + TextureUploadSize(t, t->gpuFormat);
	for (BufferData* b : uploadBuffers)
		if (!b->streaming)
			total = Align(total, 16) + (b->gpu ? b->dirtyHi - b->dirtyLo : b->size);
	g_stats.segments++;
	g_stats.draws += (unsigned)segment.draws.size();
	g_stats.textures += (unsigned)uploadTextures.size();
	g_stats.buffers += (unsigned)uploadBuffers.size();
	g_stats.streamBytes += segment.stream.size();
	g_stats.uploadBytes += total;
	if (total == 0)
		total = 16;
	if (total > transferSize)
	{
		if (transfer)
			SDL_ReleaseGPUTransferBuffer(gpu, transfer);
		transferSize = SDL_max(total, transferSize * 2);
		transferSize = SDL_max(transferSize, 4u << 20);
		SDL_GPUTransferBufferCreateInfo tbi;
		SDL_zero(tbi);
		tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
		tbi.size = transferSize;
		transfer = SDL_CreateGPUTransferBuffer(gpu, &tbi);
	}
	uint8_t* mapped = (uint8_t*)SDL_MapGPUTransferBuffer(gpu, transfer, true);
	uint32_t offset = 0;
	if (!segment.stream.empty())
		memcpy(mapped, segment.stream.data(), segment.stream.size());
	offset = Align((uint32_t)segment.stream.size(), 16);

	SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
	if (!segment.stream.empty())
	{
		uint32_t size = (uint32_t)segment.stream.size();
		if (size > streamBufferSize)
		{
			if (streamBuffer)
				SDL_ReleaseGPUBuffer(gpu, streamBuffer);
			streamBufferSize = SDL_max(Align(size, 1u << 20), streamBufferSize * 2);
			SDL_GPUBufferCreateInfo bi;
			SDL_zero(bi);
			bi.usage = SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_INDEX;
			bi.size = streamBufferSize;
			streamBuffer = SDL_CreateGPUBuffer(gpu, &bi);
		}
		SDL_GPUTransferBufferLocation src = { transfer, 0 };
		SDL_GPUBufferRegion dst = { streamBuffer, 0, size };
		SDL_UploadToGPUBuffer(copy, &src, &dst, true);
	}
	for (TextureData* t : uploadTextures)
	{
		if (g_trace)
			Log("  upload %ux%u format %d -> %d, levels %u, dirty %x", t->width, t->height, (int)t->format, (int)t->gpuFormat, t->levelCount, t->dirtyLevels);
		UploadTexture(copy, t, mapped, offset);
	}
	uploadTextures.clear();

	// The buffers' new contents are copied now, but uploaded after the draws, which still read
	// the old contents on the GPU.
	struct BufferUpload { BufferData* b; uint32_t offset, lo, size; };
	std::vector<BufferUpload> bufferUploads;
	for (BufferData* b : uploadBuffers)
	{
		b->queuedForUpload = false;
		if (b->streaming)
			continue;
		uint32_t lo = b->gpu ? b->dirtyLo : 0;
		uint32_t size = b->gpu ? b->dirtyHi - b->dirtyLo : b->size;
		offset = Align(offset, 16);
		memcpy(mapped + offset, b->cpu.data() + lo, size);
		BufferUpload u = { b, offset, lo, size };
		bufferUploads.push_back(u);
		offset += size;
	}
	uploadBuffers.clear();
	SDL_UnmapGPUTransferBuffer(gpu, transfer);
	SDL_EndGPUCopyPass(copy);

	TextureData* color = TextureOf(segment.color);
	TextureData* depth = TextureOf(segment.depth);
	if (work && color && color->gpu)
	{
		SDL_GPUColorTargetInfo ct;
		SDL_zero(ct);
		ct.texture = color->gpu;
		ct.load_op = segment.clearColor ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
		ct.store_op = SDL_GPU_STOREOP_STORE;
		ct.clear_color = segment.clearColorValue;
		SDL_GPUDepthStencilTargetInfo dt;
		SDL_zero(dt);
		if (depth && depth->gpu)
		{
			dt.texture = depth->gpu;
			dt.load_op = segment.clearDepth ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
			dt.store_op = SDL_GPU_STOREOP_STORE;
			dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
			dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
			dt.clear_depth = segment.clearDepthValue;
		}
		SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(commands, &ct, 1, depth && depth->gpu ? &dt : NULL);
		SDL_GPUGraphicsPipeline* boundPipeline = NULL;
		SDL_GPUViewport boundViewport = { -1, -1, -1, -1, -1, -1 };
		uint32_t boundVS = 0xffffffff, boundPS = 0xffffffff;
		for (const DrawCommand& d : segment.draws)
		{
			if (!d.pipeline)
				continue;
			if (d.pipeline != boundPipeline)
			{
				SDL_BindGPUGraphicsPipeline(pass, d.pipeline);
				boundPipeline = d.pipeline;
				g_stats.pipelines++;
			}
			if (memcmp(&d.viewport, &boundViewport, sizeof(boundViewport)) != 0)
			{
				SDL_SetGPUViewport(pass, &d.viewport);
				SDL_Rect scissor = { (int)d.viewport.x, (int)d.viewport.y, (int)d.viewport.w, (int)d.viewport.h };
				SDL_SetGPUScissor(pass, &scissor);
				boundViewport = d.viewport;
			}
			SDL_GPUBufferBinding vb[2];
			vb[0].buffer = d.vertexBuffer ? d.vertexBuffer : streamBuffer;
			vb[0].offset = d.vertexOffset;
			vb[1].buffer = defaults;
			vb[1].offset = 0;
			SDL_BindGPUVertexBuffers(pass, 0, vb, 2);
			SDL_GPUTextureSamplerBinding ts[kMaxStages];
			for (int s = 0; s < kMaxStages; s++)
			{
				ts[s].texture = d.textures[s];
				ts[s].sampler = d.samplers[s];
			}
			SDL_BindGPUFragmentSamplers(pass, 0, ts, kMaxStages);
			if (d.vsUniforms != boundVS)
			{
				SDL_PushGPUVertexUniformData(commands, 0, segment.uniforms.data() + d.vsUniforms, sizeof(VSUniforms));
				boundVS = d.vsUniforms;
				g_stats.vsPushes++;
			}
			if (d.psUniforms != boundPS)
			{
				SDL_PushGPUFragmentUniformData(commands, 0, segment.uniforms.data() + d.psUniforms, sizeof(PSUniforms));
				boundPS = d.psUniforms;
				g_stats.psPushes++;
			}
			if (d.indexed)
			{
				SDL_GPUBufferBinding ib = { d.indexBuffer ? d.indexBuffer : streamBuffer, d.indexOffset };
				SDL_BindGPUIndexBuffer(pass, &ib, d.index32 ? SDL_GPU_INDEXELEMENTSIZE_32BIT : SDL_GPU_INDEXELEMENTSIZE_16BIT);
				SDL_DrawGPUIndexedPrimitives(pass, d.count, 1, 0, d.baseVertex, 0);
			}
			else
				SDL_DrawGPUPrimitives(pass, d.count, 1, 0, 0);
		}
		SDL_EndGPURenderPass(pass);
	}

	if (!bufferUploads.empty())
	{
		SDL_GPUCopyPass* after = SDL_BeginGPUCopyPass(commands);
		for (const BufferUpload& u : bufferUploads)
		{
			BufferData* b = u.b;
			if (!b->gpu)
			{
				SDL_GPUBufferCreateInfo bi;
				SDL_zero(bi);
				bi.usage = b->index ? SDL_GPU_BUFFERUSAGE_INDEX : SDL_GPU_BUFFERUSAGE_VERTEX;
				bi.size = Align(b->size, 4);
				b->gpu = SDL_CreateGPUBuffer(gpu, &bi);
			}
			SDL_GPUTransferBufferLocation src = { transfer, u.offset };
			SDL_GPUBufferRegion dst = { b->gpu, u.lo, u.size };
			SDL_UploadToGPUBuffer(after, &src, &dst, false);
			b->gpuValid = true;
			b->dirtyLo = b->size;
			b->dirtyHi = 0;
		}
		SDL_EndGPUCopyPass(after);
	}

	ReleaseDeleted();
	if (g_trace)
	{
		Submit(true);
		Log("segment %llu done", (unsigned long long)segment.serial);
	}
	BeginSegment();
}

void Device::Submit(bool wait)
{
	if (!commands)
		return;
	if (wait)
	{
		SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
		if (fence)
		{
			SDL_WaitForGPUFences(gpu, true, &fence, 1);
			SDL_ReleaseGPUFence(gpu, fence);
		}
	}
	else
		SDL_SubmitGPUCommandBuffer(commands);
	commands = NULL;
}

void Device::Present()
{
	Flush();
	EnsureCommands();
	SDL_GPUTexture* swapchain = NULL;
	Uint32 w = 0, h = 0;
	if (SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &swapchain, &w, &h) && swapchain)
	{
		TextureData* bb = backBuffer->m_tex;
		SDL_GPUBlitInfo blit;
		SDL_zero(blit);
		blit.source.texture = bb->gpu;
		blit.source.w = bb->width;
		blit.source.h = bb->height;
		blit.destination.texture = swapchain;
		blit.destination.w = w;
		blit.destination.h = h;
		blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
		blit.filter = (w == bb->width && h == bb->height) ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
		SDL_BlitGPUTexture(commands, &blit);
	}
	Submit(false);
	frame++;
	if (frame % 120 == 0)
	{
		const FlushStats& st = g_stats;
		Log("frames %llu: per frame %.1f segments, %.1f draws, %.1f pipeline binds, %.1f/%.1f uniform pushes, %.1f textures and %.1f buffers uploaded, %.0f KB stream, %.0f KB transfer",
			(unsigned long long)frame, st.segments / 120.0, st.draws / 120.0, st.pipelines / 120.0, st.vsPushes / 120.0, st.psPushes / 120.0,
			st.textures / 120.0, st.buffers / 120.0, st.streamBytes / 120.0 / 1024, st.uploadBytes / 120.0 / 1024);
		SDL_zero(g_stats);
		if (frame % 1200 == 0)
			for (auto& c : g_cascades)
				Log("  cascade %8u draws: %s", c.second, c.first.c_str());
	}
}

void Device::ReadBack(TextureData* t, TextureData* dest)
{
	Flush();
	EnsureCommands();
	uint32_t size = t->width * t->height * 4;
	SDL_GPUTransferBufferCreateInfo tbi;
	SDL_zero(tbi);
	tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
	tbi.size = size;
	SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(gpu, &tbi);
	SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(commands);
	SDL_GPUTextureRegion src;
	SDL_zero(src);
	src.texture = t->gpu;
	src.w = t->width;
	src.h = t->height;
	src.d = 1;
	SDL_GPUTextureTransferInfo dst;
	SDL_zero(dst);
	dst.transfer_buffer = tb;
	dst.pixels_per_row = t->width;
	dst.rows_per_layer = t->height;
	SDL_DownloadFromGPUTexture(copy, &src, &dst);
	SDL_EndGPUCopyPass(copy);
	Submit(true);
	const uint8_t* p = (const uint8_t*)SDL_MapGPUTransferBuffer(gpu, tb, false);
	if (p && !dest->levels.empty())
	{
		Level& l = dest->levels[0];
		std::vector<uint32_t> px(p ? (size_t)t->width * t->height : 0);
		memcpy(px.data(), p, size);
		// The render target's format is BGRA8, which is A8R8G8B8's layout.
		if (dest->format == D3DFMT_A8R8G8B8 || dest->format == D3DFMT_X8R8G8B8)
		{
			for (UINT y = 0; y < SDL_min(l.height, t->height); y++)
				memcpy(l.data.data() + (size_t)y * l.pitch, px.data() + (size_t)y * t->width, SDL_min(l.width, t->width) * 4);
		}
		else if (l.width == t->width && l.height == t->height)
			WritePixels(dest->format, l, px.data());
	}
	SDL_UnmapGPUTransferBuffer(gpu, tb);
	SDL_ReleaseGPUTransferBuffer(gpu, tb);
}

void Device::Resize(UINT width, UINT height)
{
	Flush();
	Submit(true);
	if (backBuffer) backBuffer->Release();
	if (autoDepth) autoDepth->Release();
	backBuffer = autoDepth = NULL;
	pp.BackBufferWidth = width;
	pp.BackBufferHeight = height;
	CreateBackBuffer();
	BeginSegment();
}

// --- Resources ---------------------------------------------------------------------------------

void Device::TextureLocking(TextureData* t)
{
	// A draw in this segment reads the texture: draw first, then let it be written.
	if (t->usedInSegment == segment.serial)
		Flush();
}

void Device::TextureWritten(TextureData* t, UINT level)
{
	if (t->kind != TEXTURE_SAMPLED)
		return;
	t->dirtyLevels |= 1u << level;
	if (!t->queuedForUpload)
	{
		t->queuedForUpload = true;
		uploadTextures.push_back(t);
	}
}

void Device::BufferWritten(BufferData* b, UINT offset, UINT size)
{
	if (size == 0)
		return;
	b->gpuValid = false;
	b->dirtyLo = SDL_min(b->dirtyLo, offset);
	b->dirtyHi = SDL_max(b->dirtyHi, offset + size);
	if (b->lastDirtyFrame != frame)
	{
		b->dirtyFrames = b->lastDirtyFrame + 1 == frame ? b->dirtyFrames + 1 : 1;
		b->lastDirtyFrame = frame;
		// Written in frame after frame: stop keeping the GPU copy up to date, the draws copy what
		// they use instead. Big buffers (the vertex heaps) keep their GPU copy: they are written
		// a little at a time.
		if (b->dirtyFrames >= 3 && b->size <= (256u << 10) && !b->streaming)
			b->streaming = true;
	}
	if (!b->queuedForUpload)
	{
		b->queuedForUpload = true;
		uploadBuffers.push_back(b);
	}
}

// --- Drawing -----------------------------------------------------------------------------------

static SDL_GPUBlendFactor BlendFactor(DWORD b, bool noDestAlpha)
{
	switch (b)
	{
	case D3DBLEND_ZERO: return SDL_GPU_BLENDFACTOR_ZERO;
	case D3DBLEND_ONE: return SDL_GPU_BLENDFACTOR_ONE;
	case D3DBLEND_SRCCOLOR: return SDL_GPU_BLENDFACTOR_SRC_COLOR;
	case D3DBLEND_INVSRCCOLOR: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
	case D3DBLEND_SRCALPHA: return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
	case D3DBLEND_INVSRCALPHA: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
	case D3DBLEND_DESTALPHA: return noDestAlpha ? SDL_GPU_BLENDFACTOR_ONE : SDL_GPU_BLENDFACTOR_DST_ALPHA;
	case D3DBLEND_INVDESTALPHA: return noDestAlpha ? SDL_GPU_BLENDFACTOR_ZERO : SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
	case D3DBLEND_DESTCOLOR: return SDL_GPU_BLENDFACTOR_DST_COLOR;
	case D3DBLEND_INVDESTCOLOR: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
	case D3DBLEND_SRCALPHASAT: return SDL_GPU_BLENDFACTOR_SRC_ALPHA_SATURATE;
	case D3DBLEND_BLENDFACTOR: return SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
	case D3DBLEND_INVBLENDFACTOR: return SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR;
	default: return SDL_GPU_BLENDFACTOR_ONE;
	}
}

static SDL_GPUBlendOp BlendOp(DWORD op)
{
	switch (op)
	{
	case D3DBLENDOP_SUBTRACT: return SDL_GPU_BLENDOP_SUBTRACT;
	case D3DBLENDOP_REVSUBTRACT: return SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
	case D3DBLENDOP_MIN: return SDL_GPU_BLENDOP_MIN;
	case D3DBLENDOP_MAX: return SDL_GPU_BLENDOP_MAX;
	default: return SDL_GPU_BLENDOP_ADD;
	}
}

static SDL_GPUCompareOp CompareOp(DWORD f)
{
	switch (f)
	{
	case D3DCMP_NEVER: return SDL_GPU_COMPAREOP_NEVER;
	case D3DCMP_LESS: return SDL_GPU_COMPAREOP_LESS;
	case D3DCMP_EQUAL: return SDL_GPU_COMPAREOP_EQUAL;
	case D3DCMP_LESSEQUAL: return SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
	case D3DCMP_GREATER: return SDL_GPU_COMPAREOP_GREATER;
	case D3DCMP_NOTEQUAL: return SDL_GPU_COMPAREOP_NOT_EQUAL;
	case D3DCMP_GREATEREQUAL: return SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
	default: return SDL_GPU_COMPAREOP_ALWAYS;
	}
}

SDL_GPUGraphicsPipeline* Device::GetPipeline(const PipelineKey& key)
{
	auto it = pipelines.find(key);
	if (it != pipelines.end())
		return it->second;

	FvfLayout l = LayoutOf(key.fvf);
	SDL_GPUVertexBufferDescription buffers[2];
	SDL_zero(buffers);
	buffers[0].slot = 0;
	buffers[0].pitch = key.stride;
	buffers[0].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
	buffers[1].slot = 1;
	buffers[1].pitch = 64;
	buffers[1].input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
	SDL_GPUVertexAttribute attrs[8];
	SDL_zero(attrs);
	attrs[0].location = 0;
	attrs[0].buffer_slot = 0;
	attrs[0].format = l.rhw ? SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4 : SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
	attrs[0].offset = 0;
	attrs[1].location = 1;
	attrs[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3;
	attrs[1].buffer_slot = l.normal >= 0 ? 0 : 1;
	attrs[1].offset = l.normal >= 0 ? l.normal : 0;
	attrs[2].location = 2;
	attrs[2].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
	attrs[2].buffer_slot = l.diffuse >= 0 ? 0 : 1;
	attrs[2].offset = l.diffuse >= 0 ? l.diffuse : 12;
	attrs[3].location = 3;
	attrs[3].format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
	attrs[3].buffer_slot = l.specular >= 0 ? 0 : 1;
	attrs[3].offset = l.specular >= 0 ? l.specular : 16;
	for (int i = 0; i < 4; i++)
	{
		SDL_GPUVertexAttribute& a = attrs[4 + i];
		a.location = 4 + i;
		if (l.tex[i] >= 0)
		{
			static const SDL_GPUVertexElementFormat f[] = { SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4 };
			a.format = f[l.texComponents[i] - 1];
			a.buffer_slot = 0;
			a.offset = l.tex[i];
		}
		else
		{
			a.format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2;
			a.buffer_slot = 1;
			a.offset = 20;
		}
	}

	SDL_GPUColorTargetDescription ct;
	SDL_zero(ct);
	ct.format = (SDL_GPUTextureFormat)key.colorFormat;
	ct.blend_state.enable_blend = key.blend != 0;
	ct.blend_state.src_color_blendfactor = (SDL_GPUBlendFactor)key.srcColor;
	ct.blend_state.dst_color_blendfactor = (SDL_GPUBlendFactor)key.dstColor;
	ct.blend_state.color_blend_op = (SDL_GPUBlendOp)key.colorOp;
	ct.blend_state.src_alpha_blendfactor = (SDL_GPUBlendFactor)key.srcAlpha;
	ct.blend_state.dst_alpha_blendfactor = (SDL_GPUBlendFactor)key.dstAlpha;
	ct.blend_state.alpha_blend_op = (SDL_GPUBlendOp)key.alphaOp;
	ct.blend_state.color_write_mask = key.writeMask;
	ct.blend_state.enable_color_write_mask = true;

	SDL_GPUGraphicsPipelineCreateInfo pi;
	SDL_zero(pi);
	pi.vertex_shader = vertexShader;
	pi.fragment_shader = fragmentShader;
	if (key.cascade)
	{
		SDL_GPUShader*& shader = cascadeShaders[key.cascade - 1];
		if (!shader)
			shader = CreateShader(gpu, SDL_GPU_SHADERSTAGE_FRAGMENT, key.cascade - 1);
		if (shader)
			pi.fragment_shader = shader;
	}
	pi.vertex_input_state.vertex_buffer_descriptions = buffers;
	pi.vertex_input_state.num_vertex_buffers = 2;
	pi.vertex_input_state.vertex_attributes = attrs;
	pi.vertex_input_state.num_vertex_attributes = 8;
	pi.primitive_type = (SDL_GPUPrimitiveType)key.primitive;
	pi.rasterizer_state.fill_mode = (SDL_GPUFillMode)key.fill;
	pi.rasterizer_state.cull_mode = (SDL_GPUCullMode)key.cull;
	pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE;
	pi.rasterizer_state.enable_depth_bias = key.depthBias != 0.0f || key.slopeBias != 0.0f;
	pi.rasterizer_state.depth_bias_constant_factor = key.depthBias;
	pi.rasterizer_state.depth_bias_slope_factor = key.slopeBias;
	pi.rasterizer_state.enable_depth_clip = true;
	pi.depth_stencil_state.enable_depth_test = key.depthTest != 0;
	pi.depth_stencil_state.enable_depth_write = key.depthWrite != 0;
	pi.depth_stencil_state.compare_op = (SDL_GPUCompareOp)key.depthFunc;
	pi.target_info.color_target_descriptions = &ct;
	pi.target_info.num_color_targets = 1;
	pi.target_info.has_depth_stencil_target = key.depthFormat != 0;
	pi.target_info.depth_stencil_format = (SDL_GPUTextureFormat)key.depthFormat;
	SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(gpu, &pi);
	if (!p)
		Log("SDL_CreateGPUGraphicsPipeline (fvf %x): %s", key.fvf, SDL_GetError());
	pipelines[key] = p;
	return p;
}

SDL_GPUSampler* Device::GetSampler(int stage)
{
	const DWORD* s = samp[stage];
	DWORD mag = s[D3DSAMP_MAGFILTER], min = s[D3DSAMP_MINFILTER], mip = s[D3DSAMP_MIPFILTER];
	DWORD aniso = SDL_min(SDL_max(s[D3DSAMP_MAXANISOTROPY], 1u), 16u);
	uint64_t key = (uint64_t)(s[D3DSAMP_ADDRESSU] & 7) | ((uint64_t)(s[D3DSAMP_ADDRESSV] & 7) << 3)
		| ((uint64_t)(mag & 7) << 6) | ((uint64_t)(min & 7) << 9) | ((uint64_t)(mip & 7) << 12)
		| ((uint64_t)aniso << 15) | ((uint64_t)(s[D3DSAMP_MAXMIPLEVEL] & 0xff) << 20)
		| ((uint64_t)s[D3DSAMP_MIPMAPLODBIAS] << 32);
	auto it = samplers.find(key);
	if (it != samplers.end())
		return it->second;
	SDL_GPUSamplerCreateInfo si;
	SDL_zero(si);
	si.mag_filter = mag == D3DTEXF_POINT || mag == D3DTEXF_NONE ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
	si.min_filter = min == D3DTEXF_POINT || min == D3DTEXF_NONE ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
	si.mipmap_mode = mip == D3DTEXF_LINEAR ? SDL_GPU_SAMPLERMIPMAPMODE_LINEAR : SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
	SDL_GPUSamplerAddressMode modes[2];
	for (int i = 0; i < 2; i++)
	{
		DWORD a = s[D3DSAMP_ADDRESSU + i];
		modes[i] = a == D3DTADDRESS_MIRROR || a == D3DTADDRESS_MIRRORONCE ? SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT
			: a == D3DTADDRESS_CLAMP || a == D3DTADDRESS_BORDER ? SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE
			: SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
	}
	si.address_mode_u = modes[0];
	si.address_mode_v = modes[1];
	si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
	si.mip_lod_bias = FloatOf(s[D3DSAMP_MIPMAPLODBIAS]);
	si.enable_anisotropy = (min == D3DTEXF_ANISOTROPIC || mag == D3DTEXF_ANISOTROPIC) && aniso > 1;
	si.max_anisotropy = (float)aniso;
	si.min_lod = (float)s[D3DSAMP_MAXMIPLEVEL];
	si.max_lod = mip == D3DTEXF_NONE ? (float)s[D3DSAMP_MAXMIPLEVEL] : 1000.0f;
	SDL_GPUSampler* sampler = SDL_CreateGPUSampler(gpu, &si);
	samplers[key] = sampler;
	return sampler;
}

static uint32_t StageArgs(DWORD op, DWORD a1, DWORD a2, DWORD a0)
{
	return (op & 0xff) | ((a1 & 0xff) << 8) | ((a2 & 0xff) << 16) | ((a0 & 0xff) << 24);
}

// The entry of gpu9_cascades (Cascades.txt) for ps's texture stages, plus one; 0: none, use the
// general fragment shader. LUNA_GPU_NO_CASCADES=1 uses the general one always.
static uint8_t CascadeOf(const PSUniforms& ps)
{
	static const bool off = SDL_getenv("LUNA_GPU_NO_CASCADES") != NULL;
	if (off)
		return 0;
	unsigned stages = 0;
	while (stages < kMaxStages && (ps.stage[stages].x & 0xff) != D3DTOP_DISABLE)
		stages++;
	for (size_t i = 0; i < SDL_arraysize(gpu9_cascades) && i < 255; i++)
	{
		const Gpu9Cascade& c = gpu9_cascades[i];
		if (c.stages != stages)
			continue;
		bool match = true;
		for (unsigned s = 0; s < stages && match; s++)
			match = c.state[s][0] == ps.stage[s].x && c.state[s][1] == ps.stage[s].y && c.state[s][2] == ps.stage[s].w;
		if (match)
			return (uint8_t)(i + 1);
	}
	return 0;
}

void Device::FillUniforms(VSUniforms& vs, PSUniforms& ps, DWORD vertexFvf, bool raw)
{
	memset(&vs, 0, sizeof(vs));
	memset(&ps, 0, sizeof(ps));
	FvfLayout l = LayoutOf(vertexFvf);
	D3DMATRIX wv;
	MatrixMultiply(wv, world, view);
	memcpy(vs.worldView.m, &wv, 64);
	memcpy(vs.proj.m, &proj, 64);
	for (int s = 0; s < kMaxStages; s++)
		memcpy(vs.texMatrix[s].m, &texMatrix[s], 64);
	float vw = (float)SDL_max(viewport.Width, 1u), vh = (float)SDL_max(viewport.Height, 1u);
	// Direct3D 9 puts pixel centres on whole coordinates, later APIs half a pixel further.
	vs.rhwScaleOffset.x = 2.0f / vw;
	vs.rhwScaleOffset.y = -2.0f / vh;
	vs.rhwScaleOffset.z = 2.0f * (0.5f - (float)viewport.X) / vw - 1.0f;
	vs.rhwScaleOffset.w = 1.0f - 2.0f * (0.5f - (float)viewport.Y) / vh;
	vs.pixelOffset.x = 1.0f / vw;
	vs.pixelOffset.y = -1.0f / vh;
	vs.matDiffuse = ColorOf(material.Diffuse);
	vs.matAmbient = ColorOf(material.Ambient);
	vs.matSpecular = ColorOf(material.Specular);
	vs.matEmissive = ColorOf(material.Emissive);
	vs.matEmissive.w = material.Power;
	vs.globalAmbient = ColorOf((D3DCOLOR)rs[D3DRS_AMBIENT]);

	uint32_t flags = 0;
	if (l.rhw) flags |= VSF_RHW;
	if (rs[D3DRS_LIGHTING] && !l.rhw) flags |= VSF_LIGHTING;
	if (rs[D3DRS_NORMALIZENORMALS]) flags |= VSF_NORMALIZE;
	if (rs[D3DRS_SPECULARENABLE]) flags |= VSF_SPECULAR;
	if (rs[D3DRS_LOCALVIEWER]) flags |= VSF_LOCALVIEWER;
	if (l.diffuse >= 0) flags |= VSF_HAS_DIFFUSE;
	if (l.specular >= 0) flags |= VSF_HAS_SPECULAR;
	if (rs[D3DRS_COLORVERTEX]) flags |= VSF_COLORVERTEX;
	vs.flags.x = flags;
	vs.flags.z = (rs[D3DRS_DIFFUSEMATERIALSOURCE] & 3) | ((rs[D3DRS_AMBIENTMATERIALSOURCE] & 3) << 2)
		| ((rs[D3DRS_SPECULARMATERIALSOURCE] & 3) << 4) | ((rs[D3DRS_EMISSIVEMATERIALSOURCE] & 3) << 6);

	if (flags & VSF_LIGHTING)
	{
		uint32_t n = 0;
		for (int i = 0; i < kMaxLights; i++)
		{
			if (!lightEnabled[i])
				continue;
			const D3DLIGHT9& L = lights[i];
			vs.lightDiffuse[n] = ColorOf(L.Diffuse);
			vs.lightSpecular[n] = ColorOf(L.Specular);
			vs.lightAmbient[n] = ColorOf(L.Ambient);
			const D3DMATRIX& v = view;
			float px = L.Position.x, py = L.Position.y, pz = L.Position.z;
			vs.lightPosition[n].x = px * v._11 + py * v._21 + pz * v._31 + v._41;
			vs.lightPosition[n].y = px * v._12 + py * v._22 + pz * v._32 + v._42;
			vs.lightPosition[n].z = px * v._13 + py * v._23 + pz * v._33 + v._43;
			vs.lightPosition[n].w = L.Range > 0.0f ? L.Range : 3.4e38f;
			float dx = L.Direction.x, dy = L.Direction.y, dz = L.Direction.z;
			float cx = dx * v._11 + dy * v._21 + dz * v._31;
			float cy = dx * v._12 + dy * v._22 + dz * v._32;
			float cz = dx * v._13 + dy * v._23 + dz * v._33;
			float len = sqrtf(cx * cx + cy * cy + cz * cz);
			if (len > 0.0f) { cx /= len; cy /= len; cz /= len; }
			vs.lightDirection[n].x = -cx;
			vs.lightDirection[n].y = -cy;
			vs.lightDirection[n].z = -cz;
			vs.lightDirection[n].w = (float)L.Type;
			vs.lightAttenuation[n].x = L.Attenuation0;
			vs.lightAttenuation[n].y = L.Attenuation1;
			vs.lightAttenuation[n].z = L.Attenuation2;
			vs.lightAttenuation[n].w = L.Falloff;
			vs.lightSpot[n].x = cosf(L.Theta * 0.5f);
			vs.lightSpot[n].y = cosf(L.Phi * 0.5f);
			n++;
		}
		vs.flags.y = n;
	}

	for (int s = 0; s < kMaxStages; s++)
	{
		DWORD index = tss[s][D3DTSS_TEXCOORDINDEX];
		vs.texGen[s].x = index;
		vs.texGen[s].y = tss[s][D3DTSS_TEXTURETRANSFORMFLAGS];
		DWORD set = index & 0xffff;
		vs.texGen[s].z = set < 8 && l.tex[set] >= 0 ? l.texComponents[set] : 2;
		if (set >= 4)
			vs.texGen[s].x = (index & 0xffff0000) | 3;
	}

	bool fog = rs[D3DRS_FOGENABLE] != 0;
	DWORD tableMode = rs[D3DRS_FOGTABLEMODE], vertexMode = rs[D3DRS_FOGVERTEXMODE];
	if (fog && tableMode == D3DFOG_NONE && vertexMode != D3DFOG_NONE && !l.rhw)
	{
		vs.fog.x = FloatOf(rs[D3DRS_FOGSTART]);
		vs.fog.y = FloatOf(rs[D3DRS_FOGEND]);
		vs.fog.z = FloatOf(rs[D3DRS_FOGDENSITY]);
		vs.fog.w = (float)vertexMode;
	}

	// The texture stages.
	for (int s = 0; s < kMaxStages; s++)
	{
		const DWORD* t = tss[s];
		ps.stage[s].x = StageArgs(t[D3DTSS_COLOROP], t[D3DTSS_COLORARG1], t[D3DTSS_COLORARG2], t[D3DTSS_COLORARG0]);
		ps.stage[s].y = StageArgs(t[D3DTSS_ALPHAOP], t[D3DTSS_ALPHAARG1], t[D3DTSS_ALPHAARG2], t[D3DTSS_ALPHAARG0]);
		uint32_t tf = nullTextureWhite ? TEXF_NULL_WHITE : 0;
		IDirect3DBaseTexture9* tex = textures[s];
		if (tex && tex->m_tex && tex->m_tex->kind != TEXTURE_CPU && tex->m_tex->kind != TEXTURE_DEPTH)
		{
			tf |= TEXF_SAMPLE;
			if (tex->m_tex->format == D3DFMT_X8R8G8B8 || tex->m_tex->format == D3DFMT_R5G6B5 || tex->m_tex->format == D3DFMT_X1R5G5B5)
				tf |= TEXF_ALPHA_ONE;
		}
		DWORD ttff = t[D3DTSS_TEXTURETRANSFORMFLAGS];
		if ((ttff & D3DTTFF_PROJECTED) && !l.rhw)
			tf |= (ttff & 0xff) << TEXF_PROJECTED_SHIFT;
		ps.stage[s].z = tf;
		ps.stage[s].w = t[D3DTSS_RESULTARG];
	}
	ps.textureFactor = ColorOf((D3DCOLOR)rs[D3DRS_TEXTUREFACTOR]);
	ps.fogColor = ColorOf((D3DCOLOR)rs[D3DRS_FOGCOLOR]);
	uint32_t pf = 0;
	if (rs[D3DRS_SPECULARENABLE]) pf |= PSF_SPECULAR;
	if (fog)
	{
		pf |= PSF_FOG;
		if (tableMode != D3DFOG_NONE)
		{
			ps.fog.x = FloatOf(rs[D3DRS_FOGSTART]);
			ps.fog.y = FloatOf(rs[D3DRS_FOGEND]);
			ps.fog.z = FloatOf(rs[D3DRS_FOGDENSITY]);
			ps.fog.w = (float)tableMode;
		}
		else if (vertexMode == D3DFOG_NONE || l.rhw)
			pf |= PSF_FOG_SPECULAR;
	}
	if (raw)
		pf = PSF_RAW;
	ps.flags.x = pf;
	if (rs[D3DRS_ALPHATESTENABLE] && !raw)
	{
		ps.flags.y = rs[D3DRS_ALPHAFUNC];
		ps.flags.z = rs[D3DRS_ALPHAREF] & 0xff;
	}
}

uint32_t Device::PushUniforms(const void* data, uint32_t size, uint32_t& last)
{
	if (last != 0xffffffff && memcmp(segment.uniforms.data() + last, data, size) == 0)
		return last;
	uint32_t offset = (uint32_t)segment.uniforms.size();
	segment.uniforms.resize(offset + size);
	memcpy(segment.uniforms.data() + offset, data, size);
	last = offset;
	return offset;
}

void Device::BindTextures(DrawCommand& cmd)
{
	TextureData* target = TextureOf(segment.color);
	for (int s = 0; s < kMaxStages; s++)
	{
		IDirect3DBaseTexture9* tex = textures[s];
		TextureData* t = tex ? tex->m_tex : NULL;
		cmd.samplers[s] = GetSampler(s);
		cmd.textures[s] = white;
		if (!t || t->kind == TEXTURE_CPU || t->kind == TEXTURE_DEPTH || t == target)
			continue;
		if (s > 0 && tss[s][D3DTSS_COLOROP] == D3DTOP_DISABLE)
			continue;
		if (!t->gpu)
			CreateGpuTexture(t);
		if (!t->gpu)
			continue;
		t->usedInSegment = segment.serial;
		cmd.textures[s] = t->gpu;
	}
}

static SDL_GPUPrimitiveType PrimitiveOf(D3DPRIMITIVETYPE type)
{
	switch (type)
	{
	case D3DPT_POINTLIST: return SDL_GPU_PRIMITIVETYPE_POINTLIST;
	case D3DPT_LINELIST: return SDL_GPU_PRIMITIVETYPE_LINELIST;
	case D3DPT_LINESTRIP: return SDL_GPU_PRIMITIVETYPE_LINESTRIP;
	case D3DPT_TRIANGLESTRIP: return SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
	default: return SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;	// fans become lists
	}
}

UINT VertexCountOf(D3DPRIMITIVETYPE type, UINT primitives)
{
	switch (type)
	{
	case D3DPT_POINTLIST: return primitives;
	case D3DPT_LINELIST: return primitives * 2;
	case D3DPT_LINESTRIP: return primitives + 1;
	case D3DPT_TRIANGLELIST: return primitives * 3;
	case D3DPT_TRIANGLESTRIP:
	case D3DPT_TRIANGLEFAN: return primitives + 2;
	default: return 0;
	}
}

HRESULT Device::Draw(D3DPRIMITIVETYPE type, UINT primitives, const uint8_t* vertices, UINT vertexStride, UINT vertexCount,
	SDL_GPUBuffer* vertexBuffer, uint32_t vertexOffset, int32_t baseVertex,
	const void* indexData, bool index32, UINT indexCount, SDL_GPUBuffer* indexBuffer, uint32_t indexOffset,
	DWORD vertexFvf, bool raw)
{
	if (primitives == 0 || vertexStride == 0)
		return D3D_OK;
	TextureData* color = TextureOf(segment.color);
	if (!color || !color->gpu)
		return D3D_OK;
	TextureData* depth = TextureOf(segment.depth);

	DrawCommand cmd;
	SDL_zero(cmd);
	// Fans: SDL GPU has none, so they become indexed lists.
	std::vector<uint32_t> fan;
	if (type == D3DPT_TRIANGLEFAN)
	{
		std::vector<uint32_t> source(indexCount ? indexCount : primitives + 2);
		for (size_t i = 0; i < source.size(); i++)
		{
			if (!indexCount)
				source[i] = (uint32_t)i;
			else if (index32)
				source[i] = ((const uint32_t*)indexData)[i];
			else
				source[i] = ((const uint16_t*)indexData)[i];
		}
		if (indexCount && !indexData)
			return D3D_OK;	// a fan from an index buffer on the GPU only: not used by the renderer
		for (UINT p = 0; p < primitives && p + 2 < source.size(); p++)
		{
			fan.push_back(source[0]);
			fan.push_back(source[p + 1]);
			fan.push_back(source[p + 2]);
		}
		indexData = fan.data();
		index32 = true;
		indexCount = (UINT)fan.size();
		indexBuffer = NULL;
	}

	if (vertexBuffer)
	{
		cmd.vertexBuffer = vertexBuffer;
		cmd.vertexOffset = vertexOffset;
		cmd.baseVertex = baseVertex;
	}
	else
	{
		uint32_t at = Align((uint32_t)segment.stream.size(), 16);
		size_t bytes = (size_t)vertexCount * vertexStride;
		segment.stream.resize(at + bytes);
		memcpy(segment.stream.data() + at, vertices, bytes);
		cmd.vertexBuffer = NULL;
		cmd.vertexOffset = at;
		cmd.baseVertex = baseVertex;
	}
	if (indexCount)
	{
		cmd.indexed = true;
		cmd.index32 = index32;
		cmd.count = indexCount;
		if (indexBuffer)
		{
			cmd.indexBuffer = indexBuffer;
			cmd.indexOffset = indexOffset;
		}
		else
		{
			uint32_t at = Align((uint32_t)segment.stream.size(), 4);
			size_t bytes = (size_t)indexCount * (index32 ? 4 : 2);
			segment.stream.resize(at + bytes);
			memcpy(segment.stream.data() + at, indexData, bytes);
			cmd.indexBuffer = NULL;
			cmd.indexOffset = at;
		}
	}
	else
		cmd.count = VertexCountOf(type, primitives);

	PipelineKey key;
	memset(&key, 0, sizeof(key));
	key.fvf = vertexFvf;
	key.stride = (uint16_t)vertexStride;
	key.primitive = (uint8_t)PrimitiveOf(type);
	key.fill = rs[D3DRS_FILLMODE] == D3DFILL_SOLID ? SDL_GPU_FILLMODE_FILL : SDL_GPU_FILLMODE_LINE;
	key.cull = rs[D3DRS_CULLMODE] == D3DCULL_CCW ? SDL_GPU_CULLMODE_BACK : rs[D3DRS_CULLMODE] == D3DCULL_CW ? SDL_GPU_CULLMODE_FRONT : SDL_GPU_CULLMODE_NONE;
	bool hasDepth = depth && depth->gpu;
	key.depthTest = hasDepth && rs[D3DRS_ZENABLE] != D3DZB_FALSE;
	key.depthWrite = key.depthTest && rs[D3DRS_ZWRITEENABLE];
	key.depthFunc = (uint8_t)CompareOp(rs[D3DRS_ZFUNC]);
	bool noDestAlpha = color->format == D3DFMT_X8R8G8B8 || color->format == D3DFMT_R5G6B5;
	key.blend = rs[D3DRS_ALPHABLENDENABLE] ? 1 : 0;
	DWORD src = rs[D3DRS_SRCBLEND], dst = rs[D3DRS_DESTBLEND];
	if (src == D3DBLEND_BOTHSRCALPHA) { src = D3DBLEND_SRCALPHA; dst = D3DBLEND_INVSRCALPHA; }
	if (src == D3DBLEND_BOTHINVSRCALPHA) { src = D3DBLEND_INVSRCALPHA; dst = D3DBLEND_SRCALPHA; }
	key.srcColor = (uint8_t)BlendFactor(src, noDestAlpha);
	key.dstColor = (uint8_t)BlendFactor(dst, noDestAlpha);
	key.colorOp = (uint8_t)BlendOp(rs[D3DRS_BLENDOP]);
	if (rs[D3DRS_SEPARATEALPHABLENDENABLE])
	{
		key.srcAlpha = (uint8_t)BlendFactor(rs[D3DRS_SRCBLENDALPHA], noDestAlpha);
		key.dstAlpha = (uint8_t)BlendFactor(rs[D3DRS_DESTBLENDALPHA], noDestAlpha);
		key.alphaOp = (uint8_t)BlendOp(rs[D3DRS_BLENDOPALPHA]);
	}
	else
	{
		key.srcAlpha = key.srcColor;
		key.dstAlpha = key.dstColor;
		key.alphaOp = key.colorOp;
	}
	if (!key.blend)
		key.srcColor = key.dstColor = key.colorOp = key.srcAlpha = key.dstAlpha = key.alphaOp = 0;
	key.writeMask = (uint8_t)(rs[D3DRS_COLORWRITEENABLE] & 0xf);
	key.colorFormat = (uint8_t)color->gpuFormat;
	key.depthFormat = hasDepth ? (uint8_t)depth->gpuFormat : 0;
	if (key.depthTest)
	{
		// Direct3D 9's bias is in depth units; SDL GPU's in the depth buffer's smallest step.
		key.depthBias = FloatOf(rs[D3DRS_DEPTHBIAS]) * 65535.0f;
		key.slopeBias = FloatOf(rs[D3DRS_SLOPESCALEDEPTHBIAS]);
	}
	VSUniforms vs;
	PSUniforms ps;
	FillUniforms(vs, ps, vertexFvf, raw);
	key.cascade = raw ? 0 : CascadeOf(ps);
	cmd.pipeline = GetPipeline(key);

	cmd.vsUniforms = PushUniforms(&vs, sizeof(vs), segment.lastVS);
	cmd.psUniforms = PushUniforms(&ps, sizeof(ps), segment.lastPS);
	if (g_logFile)
	{
		char k[160];
		int n = 0;
		for (int s = 0; s < kMaxStages && n < 150; s++)
		{
			n += snprintf(k + n, sizeof(k) - n, "%08x/%08x/%x/%x ", ps.stage[s].x, ps.stage[s].y, ps.stage[s].z & TEXF_SAMPLE, ps.stage[s].w);
			if ((ps.stage[s].x & 0xff) == D3DTOP_DISABLE)
				break;
		}
		snprintf(k + n, sizeof(k) - n, "f%x a%u", ps.flags.x, ps.flags.y);
		g_cascades[k]++;
	}
	BindTextures(cmd);

	cmd.viewport.x = (float)viewport.X;
	cmd.viewport.y = (float)viewport.Y;
	cmd.viewport.w = (float)viewport.Width;
	cmd.viewport.h = (float)viewport.Height;
	cmd.viewport.min_depth = viewport.MinZ;
	cmd.viewport.max_depth = viewport.MaxZ;
	if (g_trace)
	{
		char tex[256] = "";
		for (int s = 0; s < kMaxStages; s++)
		{
			IDirect3DBaseTexture9* t = textures[s];
			char one[64];
			snprintf(one, sizeof(one), " t%d=%s%ux%u/%d/%u", s, cmd.textures[s] == white ? "(white)" : "",
				t && t->m_tex ? t->m_tex->width : 0, t && t->m_tex ? t->m_tex->height : 0, t && t->m_tex ? (int)t->m_tex->format : 0,
				t && t->m_tex ? t->m_tex->levelCount : 0);
			strncat(tex, one, sizeof(tex) - strlen(tex) - 1);
		}
		Log("  draw %u: fvf %x stride %u prim %u count %u %s%s vb %s+%u base %d ib %s+%u vs %x/%u ps %x %x/%x/%x/%x %x/%x/%x/%x blend %u depth %u/%u%s",
			(unsigned)segment.draws.size(), vertexFvf, vertexStride, (unsigned)type, cmd.count, cmd.indexed ? "indexed" : "", cmd.index32 ? "32" : "",
			cmd.vertexBuffer ? "gpu" : "stream", cmd.vertexOffset, cmd.baseVertex, cmd.indexBuffer ? "gpu" : "stream", cmd.indexOffset,
			vs.flags.x, vs.flags.y, ps.flags.x, ps.stage[0].x, ps.stage[0].y, ps.stage[0].z, ps.stage[0].w,
			ps.stage[1].x, ps.stage[1].y, ps.stage[1].z, ps.stage[1].w, key.blend, key.depthTest, key.depthWrite, tex);
	}
	segment.draws.push_back(cmd);
	return D3D_OK;
}

void Device::ClearQuad(DWORD flags, D3DCOLOR color, float z)
{
	struct V { float x, y, z, rhw; DWORD c; } v[4];
	float x0 = (float)viewport.X - 0.5f, y0 = (float)viewport.Y - 0.5f;
	float x1 = x0 + viewport.Width, y1 = y0 + viewport.Height;
	V q[4] = { { x0, y0, z, 1, color }, { x1, y0, z, 1, color }, { x0, y1, z, 1, color }, { x1, y1, z, 1, color } };
	memcpy(v, q, sizeof(v));
	static const D3DRENDERSTATETYPE saved[] = { D3DRS_ZENABLE, D3DRS_ZWRITEENABLE, D3DRS_ZFUNC, D3DRS_ALPHABLENDENABLE,
		D3DRS_COLORWRITEENABLE, D3DRS_CULLMODE, D3DRS_FILLMODE, D3DRS_DEPTHBIAS, D3DRS_SLOPESCALEDEPTHBIAS };
	DWORD old[sizeof(saved) / sizeof(saved[0])];
	for (size_t i = 0; i < sizeof(saved) / sizeof(saved[0]); i++)
		old[i] = rs[saved[i]];
	bool depth = (flags & D3DCLEAR_ZBUFFER) != 0;
	rs[D3DRS_ZENABLE] = depth;
	rs[D3DRS_ZWRITEENABLE] = depth;
	rs[D3DRS_ZFUNC] = D3DCMP_ALWAYS;
	rs[D3DRS_ALPHABLENDENABLE] = FALSE;
	rs[D3DRS_COLORWRITEENABLE] = (flags & D3DCLEAR_TARGET) ? 0xf : 0;
	rs[D3DRS_CULLMODE] = D3DCULL_NONE;
	rs[D3DRS_FILLMODE] = D3DFILL_SOLID;
	rs[D3DRS_DEPTHBIAS] = 0;
	rs[D3DRS_SLOPESCALEDEPTHBIAS] = 0;
	Draw(D3DPT_TRIANGLESTRIP, 2, (const uint8_t*)v, sizeof(V), 4, NULL, 0, 0, NULL, false, 0, NULL, 0, D3DFVF_XYZRHW | D3DFVF_DIFFUSE, true);
	for (size_t i = 0; i < sizeof(saved) / sizeof(saved[0]); i++)
		rs[saved[i]] = old[i];
}

Device* DeviceOf(IDirect3DDevice9* api)
{
	return api ? api->m_dev : NULL;
}

}	// namespace gpu9

using namespace gpu9;

#ifndef _WIN32
BOOL GetClientRect(HWND hWnd, LPRECT lpRect)
{
	SDL_Window* window = gpu9::FindSdlWindow(hWnd);
	int w = 0, h = 0;
	if (!window || !lpRect || !SDL_GetWindowSizeInPixels(window, &w, &h))
		return FALSE;
	lpRect->left = 0;
	lpRect->top = 0;
	lpRect->right = w;
	lpRect->bottom = h;
	return TRUE;
}
#endif

// --- Objects -----------------------------------------------------------------------------------

HRESULT Gpu9Object::QueryInterface(REFIID, void** ppvObj)
{
	if (ppvObj)
		*ppvObj = NULL;
	return E_NOINTERFACE;
}

ULONG Gpu9Object::AddRef()
{
	return (ULONG)InterlockedIncrement(&m_refs);
}

ULONG Gpu9Object::Release()
{
	LONG r = InterlockedDecrement(&m_refs);
	if (r == 0)
		delete this;
	return (ULONG)r;
}

HRESULT IDirect3DResource9::GetDevice(IDirect3DDevice9** ppDevice)
{
	*ppDevice = m_dev->api;
	m_dev->api->AddRef();
	return D3D_OK;
}

// Surfaces belong to their texture: their references are the texture's.
IDirect3DSurface9::IDirect3DSurface9(Device* dev, IDirect3DTexture9* container, UINT level)
	: IDirect3DResource9(dev, D3DRTYPE_SURFACE), m_container(container), m_level(level)
{
}

IDirect3DSurface9::~IDirect3DSurface9()
{
}

ULONG IDirect3DSurface9::AddRef()
{
	return m_container->AddRef();
}

ULONG IDirect3DSurface9::Release()
{
	return m_container->Release();
}

HRESULT IDirect3DSurface9::GetDesc(D3DSURFACE_DESC* pDesc)
{
	return m_container->GetLevelDesc(m_level, pDesc);
}

HRESULT IDirect3DSurface9::LockRect(D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags)
{
	return m_container->LockRect(m_level, pLockedRect, pRect, Flags);
}

HRESULT IDirect3DSurface9::UnlockRect()
{
	return m_container->UnlockRect(m_level);
}

HRESULT IDirect3DSurface9::GetContainer(REFIID, void** ppContainer)
{
	*ppContainer = m_container;
	m_container->AddRef();
	return D3D_OK;
}

DWORD IDirect3DBaseTexture9::GetLevelCount()
{
	return m_tex ? m_tex->levelCount : 0;
}

IDirect3DTexture9::IDirect3DTexture9(Device* dev) : IDirect3DBaseTexture9(dev), m_surfaces(NULL)
{
}

IDirect3DTexture9::~IDirect3DTexture9()
{
	std::lock_guard<std::recursive_mutex> guard(m_dev->lock);
	if (m_surfaces)
	{
		for (UINT i = 0; i < m_tex->levelCount; i++)
			delete m_surfaces[i];
		delete[] m_surfaces;
	}
	if (m_tex)
		m_dev->DestroyTexture(m_tex);
}

HRESULT IDirect3DTexture9::GetLevelDesc(UINT Level, D3DSURFACE_DESC* pDesc)
{
	if (Level >= m_tex->levelCount || !pDesc)
		return D3DERR_INVALIDCALL;
	memset(pDesc, 0, sizeof(*pDesc));
	pDesc->Format = m_tex->format;
	pDesc->Type = D3DRTYPE_SURFACE;
	pDesc->Usage = m_tex->usage;
	pDesc->Pool = m_tex->pool;
	pDesc->Width = SDL_max(m_tex->width >> Level, 1u);
	pDesc->Height = SDL_max(m_tex->height >> Level, 1u);
	return D3D_OK;
}

HRESULT IDirect3DTexture9::GetSurfaceLevel(UINT Level, IDirect3DSurface9** ppSurfaceLevel)
{
	if (Level >= m_tex->levelCount || !ppSurfaceLevel)
		return D3DERR_INVALIDCALL;
	if (!m_surfaces[Level])
		m_surfaces[Level] = new IDirect3DSurface9(m_dev, this, Level);
	*ppSurfaceLevel = m_surfaces[Level];
	AddRef();
	return D3D_OK;
}

HRESULT IDirect3DTexture9::LockRect(UINT Level, D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags)
{
	std::lock_guard<std::recursive_mutex> guard(m_dev->lock);
	if (Level >= m_tex->levelCount || m_tex->levels.empty())
		return D3DERR_INVALIDCALL;
	if (!(Flags & D3DLOCK_READONLY))
		m_dev->TextureLocking(m_tex);
	gpu9::Level& l = m_tex->levels[Level];
	UINT x = 0, y = 0;
	if (pRect)
	{
		x = pRect->left;
		y = pRect->top;
		if (IsBlockCompressed(m_tex->format))
		{
			x /= 4;
			y /= 4;
		}
	}
	UINT bpp = BytesPerPixel(m_tex->format);
	pLockedRect->Pitch = (INT)l.pitch;
	pLockedRect->pBits = l.data.data() + (size_t)y * l.pitch + (size_t)x * bpp;
	m_tex->lockedLevel = (Flags & D3DLOCK_READONLY) ? -1 : (int)Level;
	return D3D_OK;
}

HRESULT IDirect3DTexture9::UnlockRect(UINT Level)
{
	std::lock_guard<std::recursive_mutex> guard(m_dev->lock);
	if (m_tex->lockedLevel == (int)Level)
		m_dev->TextureWritten(m_tex, Level);
	m_tex->lockedLevel = -1;
	return D3D_OK;
}

static BufferData* NewBuffer(bool index, UINT size, DWORD usage, DWORD fvf, D3DFORMAT format, D3DPOOL pool)
{
	BufferData* b = new BufferData();
	b->index = index;
	b->size = size;
	b->usage = usage;
	b->fvf = fvf;
	b->format = format;
	b->pool = pool;
	b->cpu.assign(size, 0);
	b->gpu = NULL;
	b->gpuValid = false;
	b->dirtyLo = 0;
	b->dirtyHi = size;
	b->queuedForUpload = false;
	b->streaming = (usage & D3DUSAGE_DYNAMIC) != 0;
	b->lastDirtyFrame = 0;
	b->dirtyFrames = 0;
	b->lockOffset = b->lockSize = 0;
	b->lockFlags = 0;
	return b;
}

static HRESULT LockBuffer(Device* dev, BufferData* b, UINT offset, UINT size, void** pp, DWORD flags)
{
	if (offset > b->size)
		return D3DERR_INVALIDCALL;
	if (size == 0 || offset + size > b->size)
		size = b->size - offset;
	b->lockOffset = offset;
	b->lockSize = size;
	b->lockFlags = flags;
	*pp = b->cpu.data() + offset;
	(void)dev;
	return D3D_OK;
}

static HRESULT UnlockBuffer(Device* dev, BufferData* b)
{
	std::lock_guard<std::recursive_mutex> guard(dev->lock);
	if (!(b->lockFlags & D3DLOCK_READONLY))
		dev->BufferWritten(b, b->lockOffset, b->lockSize);
	b->lockFlags = D3DLOCK_READONLY;
	return D3D_OK;
}

IDirect3DVertexBuffer9::IDirect3DVertexBuffer9(Device* dev) : IDirect3DResource9(dev, D3DRTYPE_VERTEXBUFFER), m_buf(NULL) {}
IDirect3DVertexBuffer9::~IDirect3DVertexBuffer9()
{
	std::lock_guard<std::recursive_mutex> guard(m_dev->lock);
	m_dev->DestroyBuffer(m_buf);
}
HRESULT IDirect3DVertexBuffer9::Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags) { return LockBuffer(m_dev, m_buf, OffsetToLock, SizeToLock, ppbData, Flags); }
HRESULT IDirect3DVertexBuffer9::Unlock() { return UnlockBuffer(m_dev, m_buf); }
HRESULT IDirect3DVertexBuffer9::GetDesc(D3DVERTEXBUFFER_DESC* pDesc)
{
	memset(pDesc, 0, sizeof(*pDesc));
	pDesc->Format = D3DFMT_UNKNOWN;
	pDesc->Type = D3DRTYPE_VERTEXBUFFER;
	pDesc->Usage = m_buf->usage;
	pDesc->Pool = m_buf->pool;
	pDesc->Size = m_buf->size;
	pDesc->FVF = m_buf->fvf;
	return D3D_OK;
}

IDirect3DIndexBuffer9::IDirect3DIndexBuffer9(Device* dev) : IDirect3DResource9(dev, D3DRTYPE_INDEXBUFFER), m_buf(NULL) {}
IDirect3DIndexBuffer9::~IDirect3DIndexBuffer9()
{
	std::lock_guard<std::recursive_mutex> guard(m_dev->lock);
	m_dev->DestroyBuffer(m_buf);
}
HRESULT IDirect3DIndexBuffer9::Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags) { return LockBuffer(m_dev, m_buf, OffsetToLock, SizeToLock, ppbData, Flags); }
HRESULT IDirect3DIndexBuffer9::Unlock() { return UnlockBuffer(m_dev, m_buf); }
HRESULT IDirect3DIndexBuffer9::GetDesc(D3DINDEXBUFFER_DESC* pDesc)
{
	memset(pDesc, 0, sizeof(*pDesc));
	pDesc->Format = m_buf->format;
	pDesc->Type = D3DRTYPE_INDEXBUFFER;
	pDesc->Usage = m_buf->usage;
	pDesc->Pool = m_buf->pool;
	pDesc->Size = m_buf->size;
	return D3D_OK;
}

// --- IDirect3D9 ----------------------------------------------------------------------------------

IDirect3D9* WINAPI Direct3DCreate9(UINT)
{
	return new IDirect3D9();
}

HRESULT IDirect3D9::GetAdapterDisplayMode(UINT, D3DDISPLAYMODE* pMode)
{
	memset(pMode, 0, sizeof(*pMode));
	pMode->Format = D3DFMT_X8R8G8B8;
	if (SDL_WasInit(SDL_INIT_VIDEO))
	{
		const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
		if (mode)
		{
			pMode->Width = mode->w;
			pMode->Height = mode->h;
			pMode->RefreshRate = (UINT)mode->refresh_rate;
		}
	}
	return D3D_OK;
}

HRESULT IDirect3D9::CheckDeviceFormat(UINT, D3DDEVTYPE, D3DFORMAT, DWORD Usage, D3DRESOURCETYPE, D3DFORMAT CheckFormat)
{
	switch (CheckFormat)
	{
	case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_R5G6B5: case D3DFMT_A1R5G5B5:
	case D3DFMT_X1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_L8: case D3DFMT_A8: case D3DFMT_A8L8:
		return D3D_OK;
	case D3DFMT_DXT1: case D3DFMT_DXT2: case D3DFMT_DXT3: case D3DFMT_DXT4: case D3DFMT_DXT5:
		return (Usage & D3DUSAGE_RENDERTARGET) ? D3DERR_NOTAVAILABLE : D3D_OK;
	case D3DFMT_D16: case D3DFMT_D24X8:
		return D3D_OK;
	default:
		return D3DERR_NOTAVAILABLE;
	}
}

HRESULT IDirect3D9::CreateDevice(UINT, D3DDEVTYPE, HWND hFocusWindow, DWORD, D3DPRESENT_PARAMETERS* pp, IDirect3DDevice9** ppReturnedDeviceInterface)
{
	*ppReturnedDeviceInterface = NULL;
	IDirect3DDevice9* api = new IDirect3DDevice9();
	api->m_d3d = this;
	AddRef();
	Device* dev = api->m_dev;
	HWND hwnd = pp->hDeviceWindow ? pp->hDeviceWindow : hFocusWindow;
	if (!dev->Create(hwnd, pp))
	{
		api->Release();
		return D3DERR_NOTAVAILABLE;
	}
	*pp = dev->pp;
	*ppReturnedDeviceInterface = api;
	return D3D_OK;
}

// --- IDirect3DDevice9 --------------------------------------------------------------------------

#define LOCK std::lock_guard<std::recursive_mutex> guard(m_dev->lock)

IDirect3DDevice9::IDirect3DDevice9() : m_dev(new Device()), m_d3d(NULL)
{
	m_dev->api = this;
}

IDirect3DDevice9::~IDirect3DDevice9()
{
	Device* d = m_dev;
	{
		std::lock_guard<std::recursive_mutex> guard(d->lock);
		for (int i = 0; i < 8; i++)
			if (d->textures[i]) d->textures[i]->Release();
		if (d->streamSource) d->streamSource->Release();
		if (d->indices) d->indices->Release();
		if (d->segment.color) d->segment.color->Release();
		if (d->segment.depth) d->segment.depth->Release();
		d->segment.color = d->segment.depth = NULL;
		if (d->renderTarget) d->renderTarget->Release();
		if (d->depthStencil) d->depthStencil->Release();
		if (d->backBuffer) d->backBuffer->Release();
		if (d->autoDepth) d->autoDepth->Release();
	}
	delete d;
	if (m_d3d)
		m_d3d->Release();
}

HRESULT IDirect3DDevice9::TestCooperativeLevel() { return D3D_OK; }
UINT IDirect3DDevice9::GetAvailableTextureMem() { return 512u << 20; }

HRESULT IDirect3DDevice9::GetDirect3D(IDirect3D9** ppD3D9)
{
	*ppD3D9 = m_d3d;
	m_d3d->AddRef();
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetDisplayMode(UINT, D3DDISPLAYMODE* pMode)
{
	return m_d3d->GetAdapterDisplayMode(0, pMode);
}

HRESULT IDirect3DDevice9::Reset(D3DPRESENT_PARAMETERS* pp)
{
	LOCK;
	m_dev->pp.SwapEffect = pp->SwapEffect;
	UINT w = pp->BackBufferWidth, h = pp->BackBufferHeight;
	if (!w || !h)
	{
		int ww = 0, wh = 0;
		SDL_GetWindowSizeInPixels(m_dev->window, &ww, &wh);
		w = ww;
		h = wh;
	}
	if (w != m_dev->pp.BackBufferWidth || h != m_dev->pp.BackBufferHeight)
		m_dev->Resize(w, h);
	m_dev->SetDefaultState();
	return D3D_OK;
}

HRESULT IDirect3DDevice9::Present(const RECT*, const RECT*, HWND, const void*)
{
	LOCK;
	m_dev->Present();
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetBackBuffer(UINT, UINT, D3DBACKBUFFER_TYPE, IDirect3DSurface9** ppBackBuffer)
{
	return m_dev->backBuffer->GetSurfaceLevel(0, ppBackBuffer);
}

HRESULT IDirect3DDevice9::CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE*)
{
	LOCK;
	if (!Width || !Height)
		return D3DERR_INVALIDCALL;
	TextureKind kind = TEXTURE_SAMPLED;
	if (Usage & D3DUSAGE_RENDERTARGET)
	{
		kind = TEXTURE_RENDER_TARGET;
		Levels = 1;
	}
	else if (Usage & D3DUSAGE_DEPTHSTENCIL)
	{
		kind = TEXTURE_DEPTH;
		Levels = 1;
	}
	else if (Pool == D3DPOOL_SYSTEMMEM || Pool == D3DPOOL_SCRATCH)
		kind = TEXTURE_CPU;
	*ppTexture = NewTexture(m_dev, kind, Width, Height, Levels, Format, Usage, Pool);
	return D3D_OK;
}

HRESULT IDirect3DDevice9::CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE*)
{
	LOCK;
	IDirect3DVertexBuffer9* vb = new IDirect3DVertexBuffer9(m_dev);
	vb->m_buf = NewBuffer(false, Length, Usage, FVF, D3DFMT_UNKNOWN, Pool);
	*ppVertexBuffer = vb;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE*)
{
	LOCK;
	IDirect3DIndexBuffer9* ib = new IDirect3DIndexBuffer9(m_dev);
	ib->m_buf = NewBuffer(true, Length, Usage, 0, Format, Pool);
	*ppIndexBuffer = ib;
	return D3D_OK;
}

static HRESULT StandaloneSurface(Device* dev, TextureKind kind, UINT w, UINT h, D3DFORMAT f, DWORD usage, D3DPOOL pool, IDirect3DSurface9** pp)
{
	IDirect3DTexture9* tex = NewTexture(dev, kind, w, h, 1, f, usage, pool);
	tex->GetSurfaceLevel(0, pp);
	tex->Release();	// the surface holds the texture now
	return D3D_OK;
}

HRESULT IDirect3DDevice9::CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE, DWORD, BOOL, IDirect3DSurface9** ppSurface, HANDLE*)
{
	LOCK;
	return StandaloneSurface(m_dev, TEXTURE_RENDER_TARGET, Width, Height, Format, D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, ppSurface);
}

HRESULT IDirect3DDevice9::CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE, DWORD, BOOL, IDirect3DSurface9** ppSurface, HANDLE*)
{
	LOCK;
	return StandaloneSurface(m_dev, TEXTURE_DEPTH, Width, Height, Format, D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, ppSurface);
}

HRESULT IDirect3DDevice9::CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9** ppSurface, HANDLE*)
{
	LOCK;
	return StandaloneSurface(m_dev, TEXTURE_CPU, Width, Height, Format, 0, Pool, ppSurface);
}

HRESULT IDirect3DDevice9::UpdateSurface(IDirect3DSurface9* pSourceSurface, const RECT*, IDirect3DSurface9* pDestinationSurface, const POINT*)
{
	return D3DXLoadSurfaceFromSurface(pDestinationSurface, NULL, NULL, pSourceSurface, NULL, NULL, D3DX_FILTER_NONE, 0);
}

HRESULT IDirect3DDevice9::UpdateTexture(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture)
{
	LOCK;
	TextureData* s = pSourceTexture->m_tex;
	TextureData* d = pDestinationTexture->m_tex;
	if (s->levels.empty() || d->levels.empty() || s->format != d->format)
		return D3DERR_INVALIDCALL;
	m_dev->TextureLocking(d);
	for (UINT i = 0; i < SDL_min(s->levelCount, d->levelCount); i++)
	{
		if (s->levels[i].data.size() == d->levels[i].data.size())
		{
			memcpy(d->levels[i].data.data(), s->levels[i].data.data(), s->levels[i].data.size());
			m_dev->TextureWritten(d, i);
		}
	}
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetRenderTargetData(IDirect3DSurface9* pRenderTarget, IDirect3DSurface9* pDestSurface)
{
	LOCK;
	TextureData* s = pRenderTarget->m_container->m_tex;
	TextureData* d = pDestSurface->m_container->m_tex;
	if (s->kind != TEXTURE_RENDER_TARGET || !s->gpu || d->levels.empty())
		return D3DERR_INVALIDCALL;
	m_dev->ReadBack(s, d);
	return D3D_OK;
}

HRESULT IDirect3DDevice9::SetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9* pRenderTarget)
{
	LOCK;
	if (RenderTargetIndex != 0 || !pRenderTarget)
		return D3DERR_INVALIDCALL;
	Device* d = m_dev;
	if (pRenderTarget != d->renderTarget)
	{
		d->Flush();
		pRenderTarget->AddRef();
		if (d->renderTarget)
			d->renderTarget->Release();
		d->renderTarget = pRenderTarget;
		d->BeginSegment();
	}
	// As Direct3D 9 does, the viewport becomes the whole target.
	TextureData* t = pRenderTarget->m_container->m_tex;
	d->viewport.X = d->viewport.Y = 0;
	d->viewport.Width = t->width;
	d->viewport.Height = t->height;
	d->viewport.MinZ = 0.0f;
	d->viewport.MaxZ = 1.0f;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9** ppRenderTarget)
{
	LOCK;
	if (RenderTargetIndex != 0 || !m_dev->renderTarget)
		return D3DERR_NOTFOUND;
	*ppRenderTarget = m_dev->renderTarget;
	m_dev->renderTarget->AddRef();
	return D3D_OK;
}

HRESULT IDirect3DDevice9::SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil)
{
	LOCK;
	Device* d = m_dev;
	if (pNewZStencil != d->depthStencil)
	{
		d->Flush();
		if (pNewZStencil)
			pNewZStencil->AddRef();
		if (d->depthStencil)
			d->depthStencil->Release();
		d->depthStencil = pNewZStencil;
		d->BeginSegment();
	}
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface)
{
	LOCK;
	if (!m_dev->depthStencil)
	{
		*ppZStencilSurface = NULL;
		return D3DERR_NOTFOUND;
	}
	*ppZStencilSurface = m_dev->depthStencil;
	m_dev->depthStencil->AddRef();
	return D3D_OK;
}

HRESULT IDirect3DDevice9::BeginScene() { return D3D_OK; }
HRESULT IDirect3DDevice9::EndScene() { return D3D_OK; }

HRESULT IDirect3DDevice9::Clear(DWORD Count, const D3DRECT* pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD)
{
	LOCK;
	Device* d = m_dev;
	TextureData* color = TextureOf(d->segment.color);
	TextureData* depth = TextureOf(d->segment.depth);
	if (!color)
		return D3D_OK;
	if (!depth)
		Flags &= ~(DWORD)D3DCLEAR_ZBUFFER;
	Flags &= D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER;
	if (!Flags)
		return D3D_OK;
	const D3DVIEWPORT9& vp = d->viewport;
	bool whole = vp.X == 0 && vp.Y == 0 && vp.Width >= color->width && vp.Height >= color->height;
	if (Count == 0 && whole && d->segment.draws.empty())
	{
		// At the start of the pass: the pass clears.
		if (Flags & D3DCLEAR_TARGET)
		{
			d->segment.clearColor = true;
			float4 c = ColorOf(Color);
			d->segment.clearColorValue.r = c.x;
			d->segment.clearColorValue.g = c.y;
			d->segment.clearColorValue.b = c.z;
			d->segment.clearColorValue.a = c.w;
		}
		if (Flags & D3DCLEAR_ZBUFFER)
		{
			d->segment.clearDepth = true;
			d->segment.clearDepthValue = Z;
		}
		return D3D_OK;
	}
	if (Count == 0 || !pRects)
	{
		d->ClearQuad(Flags, Color, Z);
		return D3D_OK;
	}
	D3DVIEWPORT9 saved = d->viewport;
	for (DWORD i = 0; i < Count; i++)
	{
		LONG x1 = SDL_max(pRects[i].x1, (LONG)saved.X), y1 = SDL_max(pRects[i].y1, (LONG)saved.Y);
		LONG x2 = SDL_min(pRects[i].x2, (LONG)(saved.X + saved.Width)), y2 = SDL_min(pRects[i].y2, (LONG)(saved.Y + saved.Height));
		if (x2 <= x1 || y2 <= y1)
			continue;
		d->viewport.X = x1;
		d->viewport.Y = y1;
		d->viewport.Width = x2 - x1;
		d->viewport.Height = y2 - y1;
		d->ClearQuad(Flags, Color, Z);
	}
	d->viewport = saved;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix)
{
	LOCK;
	Device* d = m_dev;
	if (State == D3DTS_WORLD) d->world = *pMatrix;
	else if (State == D3DTS_VIEW) d->view = *pMatrix;
	else if (State == D3DTS_PROJECTION) d->proj = *pMatrix;
	else if (State >= D3DTS_TEXTURE0 && State <= D3DTS_TEXTURE7) d->texMatrix[State - D3DTS_TEXTURE0] = *pMatrix;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix)
{
	LOCK;
	Device* d = m_dev;
	if (State == D3DTS_WORLD) *pMatrix = d->world;
	else if (State == D3DTS_VIEW) *pMatrix = d->view;
	else if (State == D3DTS_PROJECTION) *pMatrix = d->proj;
	else if (State >= D3DTS_TEXTURE0 && State <= D3DTS_TEXTURE7) *pMatrix = d->texMatrix[State - D3DTS_TEXTURE0];
	else Identity(*pMatrix);
	return D3D_OK;
}

HRESULT IDirect3DDevice9::SetViewport(const D3DVIEWPORT9* pViewport) { LOCK; m_dev->viewport = *pViewport; return D3D_OK; }
HRESULT IDirect3DDevice9::GetViewport(D3DVIEWPORT9* pViewport) { LOCK; *pViewport = m_dev->viewport; return D3D_OK; }
HRESULT IDirect3DDevice9::SetMaterial(const D3DMATERIAL9* pMaterial) { LOCK; m_dev->material = *pMaterial; return D3D_OK; }
HRESULT IDirect3DDevice9::GetMaterial(D3DMATERIAL9* pMaterial) { LOCK; *pMaterial = m_dev->material; return D3D_OK; }

HRESULT IDirect3DDevice9::SetLight(DWORD Index, const D3DLIGHT9* pLight)
{
	LOCK;
	if (Index >= (DWORD)kMaxLights)
		return D3DERR_INVALIDCALL;
	m_dev->lights[Index] = *pLight;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetLight(DWORD Index, D3DLIGHT9* pLight)
{
	LOCK;
	if (Index >= (DWORD)kMaxLights)
		return D3DERR_INVALIDCALL;
	*pLight = m_dev->lights[Index];
	return D3D_OK;
}

HRESULT IDirect3DDevice9::LightEnable(DWORD Index, BOOL Enable)
{
	LOCK;
	if (Index >= (DWORD)kMaxLights)
		return D3DERR_INVALIDCALL;
	m_dev->lightEnabled[Index] = Enable;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::SetRenderState(D3DRENDERSTATETYPE State, DWORD Value)
{
	if ((DWORD)State >= D3DRENDERSTATE_COUNT)
		return D3DERR_INVALIDCALL;
	m_dev->rs[State] = Value;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue)
{
	if ((DWORD)State >= D3DRENDERSTATE_COUNT)
		return D3DERR_INVALIDCALL;
	*pValue = m_dev->rs[State];
	return D3D_OK;
}

HRESULT IDirect3DDevice9::SetTexture(DWORD Stage, IDirect3DBaseTexture9* pTexture)
{
	LOCK;
	if (Stage >= 8)
		return D3DERR_INVALIDCALL;
	if (pTexture)
		pTexture->AddRef();
	if (m_dev->textures[Stage])
		m_dev->textures[Stage]->Release();
	m_dev->textures[Stage] = pTexture;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetTexture(DWORD Stage, IDirect3DBaseTexture9** ppTexture)
{
	LOCK;
	if (Stage >= 8)
		return D3DERR_INVALIDCALL;
	*ppTexture = m_dev->textures[Stage];
	if (*ppTexture)
		(*ppTexture)->AddRef();
	return D3D_OK;
}

HRESULT IDirect3DDevice9::SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value)
{
	if (Stage >= 8 || (DWORD)Type >= D3DTSS_STATE_COUNT)
		return D3DERR_INVALIDCALL;
	m_dev->tss[Stage][Type] = Value;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue)
{
	if (Stage >= 8 || (DWORD)Type >= D3DTSS_STATE_COUNT)
		return D3DERR_INVALIDCALL;
	*pValue = m_dev->tss[Stage][Type];
	return D3D_OK;
}

HRESULT IDirect3DDevice9::SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value)
{
	if (Sampler >= 8 || (DWORD)Type >= D3DSAMP_STATE_COUNT)
		return D3DERR_INVALIDCALL;
	m_dev->samp[Sampler][Type] = Value;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue)
{
	if (Sampler >= 8 || (DWORD)Type >= D3DSAMP_STATE_COUNT)
		return D3DERR_INVALIDCALL;
	*pValue = m_dev->samp[Sampler][Type];
	return D3D_OK;
}

static UINT IndexCountOf(D3DPRIMITIVETYPE type, UINT primitives)
{
	return VertexCountOf(type, primitives);
}

HRESULT IDirect3DDevice9::DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount)
{
	LOCK;
	Device* d = m_dev;
	if (!d->streamSource || !PrimitiveCount)
		return D3D_OK;
	BufferData* b = d->streamSource->m_buf;
	UINT stride = d->streamStride;
	UINT count = VertexCountOf(PrimitiveType, PrimitiveCount);
	size_t start = d->streamOffset + (size_t)StartVertex * stride;
	if (start + (size_t)count * stride > b->size)
		return D3DERR_INVALIDCALL;
	if (b->gpuValid && b->gpu && !b->streaming)
		return d->Draw(PrimitiveType, PrimitiveCount, NULL, stride, count, b->gpu, (uint32_t)start, 0, NULL, false, 0, NULL, 0, d->fvf, false);
	return d->Draw(PrimitiveType, PrimitiveCount, b->cpu.data() + start, stride, count, NULL, 0, 0, NULL, false, 0, NULL, 0, d->fvf, false);
}

HRESULT IDirect3DDevice9::DrawIndexedPrimitive(D3DPRIMITIVETYPE PrimitiveType, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount)
{
	LOCK;
	Device* d = m_dev;
	if (!d->streamSource || !d->indices || !primCount)
		return D3D_OK;
	BufferData* vb = d->streamSource->m_buf;
	BufferData* ib = d->indices->m_buf;
	UINT stride = d->streamStride;
	bool index32 = ib->format == D3DFMT_INDEX32;
	UINT indexSize = index32 ? 4 : 2;
	UINT indexCount = IndexCountOf(PrimitiveType, primCount);
	if ((size_t)(startIndex + indexCount) * indexSize > ib->size)
		return D3DERR_INVALIDCALL;
	const uint8_t* indexData = ib->cpu.data() + (size_t)startIndex * indexSize;
	SDL_GPUBuffer* indexBuffer = ib->gpuValid && ib->gpu && !ib->streaming ? ib->gpu : NULL;
	if (PrimitiveType == D3DPT_TRIANGLEFAN)
		indexBuffer = NULL;

	if (vb->gpuValid && vb->gpu && !vb->streaming)
		return d->Draw(PrimitiveType, primCount, NULL, stride, 0, vb->gpu, d->streamOffset, BaseVertexIndex,
			indexData, index32, indexCount, indexBuffer, startIndex * indexSize, d->fvf, false);
	// The vertices the draw uses, copied: index i reads vertex BaseVertexIndex + i, which is
	// copied to (i - MinVertexIndex).
	size_t first = d->streamOffset + ((size_t)BaseVertexIndex + MinVertexIndex) * stride;
	if (first + (size_t)NumVertices * stride > vb->size)
	{
		if (first >= vb->size)
			return D3DERR_INVALIDCALL;
		NumVertices = (UINT)((vb->size - first) / stride);
	}
	return d->Draw(PrimitiveType, primCount, vb->cpu.data() + first, stride, NumVertices, NULL, 0, -(int32_t)MinVertexIndex,
		indexData, index32, indexCount, indexBuffer, startIndex * indexSize, d->fvf, false);
}

HRESULT IDirect3DDevice9::DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, const void* pVertexStreamZeroData, UINT VertexStreamZeroStride)
{
	LOCK;
	Device* d = m_dev;
	UINT count = VertexCountOf(PrimitiveType, PrimitiveCount);
	HRESULT hr = d->Draw(PrimitiveType, PrimitiveCount, (const uint8_t*)pVertexStreamZeroData, VertexStreamZeroStride, count, NULL, 0, 0, NULL, false, 0, NULL, 0, d->fvf, false);
	// As Direct3D 9 does, the stream source is unset.
	if (d->streamSource)
		d->streamSource->Release();
	d->streamSource = NULL;
	d->streamOffset = d->streamStride = 0;
	return hr;
}

HRESULT IDirect3DDevice9::DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertices, UINT PrimitiveCount, const void* pIndexData, D3DFORMAT IndexDataFormat, const void* pVertexStreamZeroData, UINT VertexStreamZeroStride)
{
	LOCK;
	Device* d = m_dev;
	bool index32 = IndexDataFormat == D3DFMT_INDEX32;
	UINT indexCount = IndexCountOf(PrimitiveType, PrimitiveCount);
	const uint8_t* v = (const uint8_t*)pVertexStreamZeroData + (size_t)MinVertexIndex * VertexStreamZeroStride;
	HRESULT hr = d->Draw(PrimitiveType, PrimitiveCount, v, VertexStreamZeroStride, NumVertices, NULL, 0, -(int32_t)MinVertexIndex,
		pIndexData, index32, indexCount, NULL, 0, d->fvf, false);
	if (d->streamSource)
		d->streamSource->Release();
	d->streamSource = NULL;
	if (d->indices)
		d->indices->Release();
	d->indices = NULL;
	return hr;
}

HRESULT IDirect3DDevice9::SetFVF(DWORD FVF) { m_dev->fvf = FVF; return D3D_OK; }
HRESULT IDirect3DDevice9::GetFVF(DWORD* pFVF) { *pFVF = m_dev->fvf; return D3D_OK; }
HRESULT IDirect3DDevice9::CreateVertexShader(const DWORD*, IDirect3DVertexShader9** ppShader) { *ppShader = NULL; return D3DERR_NOTAVAILABLE; }
HRESULT IDirect3DDevice9::SetVertexShader(IDirect3DVertexShader9*) { return D3D_OK; }
HRESULT IDirect3DDevice9::GetVertexShader(IDirect3DVertexShader9** ppShader) { *ppShader = NULL; return D3D_OK; }
HRESULT IDirect3DDevice9::SetVertexShaderConstantF(UINT, const float*, UINT) { return D3D_OK; }
HRESULT IDirect3DDevice9::CreatePixelShader(const DWORD*, IDirect3DPixelShader9** ppShader) { *ppShader = NULL; return D3DERR_NOTAVAILABLE; }
HRESULT IDirect3DDevice9::SetPixelShader(IDirect3DPixelShader9*) { return D3D_OK; }
HRESULT IDirect3DDevice9::GetPixelShader(IDirect3DPixelShader9** ppShader) { *ppShader = NULL; return D3D_OK; }

HRESULT IDirect3DDevice9::SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride)
{
	LOCK;
	if (StreamNumber != 0)
		return D3D_OK;	// the renderer uses one stream
	if (pStreamData)
		pStreamData->AddRef();
	if (m_dev->streamSource)
		m_dev->streamSource->Release();
	m_dev->streamSource = pStreamData;
	m_dev->streamOffset = OffsetInBytes;
	m_dev->streamStride = Stride;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9** ppStreamData, UINT* pOffsetInBytes, UINT* pStride)
{
	LOCK;
	*ppStreamData = StreamNumber == 0 ? m_dev->streamSource : NULL;
	if (*ppStreamData)
		(*ppStreamData)->AddRef();
	*pOffsetInBytes = m_dev->streamOffset;
	*pStride = m_dev->streamStride;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::SetIndices(IDirect3DIndexBuffer9* pIndexData)
{
	LOCK;
	if (pIndexData)
		pIndexData->AddRef();
	if (m_dev->indices)
		m_dev->indices->Release();
	m_dev->indices = pIndexData;
	return D3D_OK;
}

HRESULT IDirect3DDevice9::GetIndices(IDirect3DIndexBuffer9** ppIndexData)
{
	LOCK;
	*ppIndexData = m_dev->indices;
	if (*ppIndexData)
		(*ppIndexData)->AddRef();
	return D3D_OK;
}
