#pragma once

// The SDL GPU device behind sdlgpu/include/d3d9.h (#88).
//
// How it works: the renderer's code sets Direct3D 9 state and draws. Each draw is recorded with
// a pipeline for its state, its textures and samplers, and two uniform blocks that hold the rest
// of the state for the fixed-function shaders (shaders/FixedFunction.hlsl). The draws are
// recorded into a "segment": the draws into one render target, between changes of render
// target, a texture being written while a draw still has to read it, a read-back and Present.
// A segment is executed as one copy pass (texture uploads, and the vertices and indices that
// have to be copied), one render pass with the draws, and a copy pass that brings the buffers
// written during the segment up to date on the GPU for the next one.
//
// Vertex and index buffers live in memory, as D3DPOOL_MANAGED ones do, with a copy on the GPU.
// A draw reads the GPU copy if it is up to date; if the buffer was written since, the draw
// copies the vertices and indices it uses into the segment's stream buffer. Buffers written
// every frame are drawn from the stream buffer only.

#include "include/d3d9.h"
#include "include/d3dx9.h"
#include <SDL3/SDL.h>
#include <vector>
#include <unordered_map>
#include <mutex>
#include <string>
#include <stdint.h>

namespace gpu9
{
	static const int kMaxLights = 8;
	static const int kMaxStages = 4;	// texture stages the shaders do; the game uses up to 3

	struct float4 { float x, y, z, w; };
	struct uint4 { uint32_t x, y, z, w; };
	struct float4x4 { float m[16]; };

	// Keep these two in step with shaders/FixedFunction.hlsl.
	struct VSUniforms
	{
		float4x4 worldView;
		float4x4 proj;
		float4x4 texMatrix[kMaxStages];
		float4 rhwScaleOffset;
		float4 pixelOffset;
		float4 matDiffuse;
		float4 matAmbient;
		float4 matSpecular;
		float4 matEmissive;
		float4 globalAmbient;
		float4 lightDiffuse[kMaxLights];
		float4 lightSpecular[kMaxLights];
		float4 lightAmbient[kMaxLights];
		float4 lightPosition[kMaxLights];
		float4 lightDirection[kMaxLights];
		float4 lightAttenuation[kMaxLights];
		float4 lightSpot[kMaxLights];
		uint4 flags;
		uint4 texGen[kMaxStages];
		float4 fog;
	};

	struct PSUniforms
	{
		uint4 stage[kMaxStages];
		float4 textureFactor;
		float4 fogColor;
		float4 fog;
		uint4 flags;
	};

	enum
	{
		VSF_RHW = 0x001, VSF_LIGHTING = 0x002, VSF_NORMALIZE = 0x004, VSF_SPECULAR = 0x008,
		VSF_LOCALVIEWER = 0x010, VSF_HAS_DIFFUSE = 0x020, VSF_HAS_SPECULAR = 0x040, VSF_COLORVERTEX = 0x080,
		PSF_SPECULAR = 0x001, PSF_FOG = 0x002, PSF_RAW = 0x004, PSF_FOG_SPECULAR = 0x008,
		TEXF_ALPHA_ONE = 0x01, TEXF_SAMPLE = 0x02, TEXF_NULL_WHITE = 0x04, TEXF_PROJECTED_SHIFT = 4,
	};

	// A level's bytes, in its texture's storage.
	struct LevelBytes
	{
		uint8_t* p;
		size_t n;
		uint8_t* data() { return p; }
		const uint8_t* data() const { return p; }
		size_t size() const { return n; }
	};

	struct Level
	{
		UINT width, height;
		UINT pitch;		// bytes per row of pixels, or of 4x4 blocks for DXT
		UINT rows;		// rows of pixels, or of blocks
		LevelBytes data;
	};

	enum TextureKind
	{
		TEXTURE_SAMPLED,		// a texture the renderer fills from the CPU and draws with
		TEXTURE_RENDER_TARGET,	// D3DUSAGE_RENDERTARGET, and the back buffer
		TEXTURE_DEPTH,			// a depth buffer
		TEXTURE_CPU,			// D3DPOOL_SYSTEMMEM or D3DPOOL_SCRATCH: memory only
	};

	struct TextureData
	{
		TextureKind kind;
		UINT width, height, levelCount;
		D3DFORMAT format;
		DWORD usage;
		D3DPOOL pool;
		std::vector<Level> levels;	// empty for render targets and depth buffers: they're on the GPU only
		// The levels' bytes, one after the other, as Direct3D 9 keeps them: the renderer's DDS
		// loading writes a small level's rows past its end (a 2x2 DXT1 level as two 4-byte rows
		// 8 bytes apart), which lands in the next level, or in the padding after the last.
		std::vector<uint8_t> storage;
		SDL_GPUTexture* gpu;
		SDL_GPUTextureFormat gpuFormat;
		uint32_t dirtyLevels;		// levels written since the last upload
		bool queuedForUpload;
		uint64_t usedInSegment;		// the last segment a draw read it in
		int lockedLevel;
	};

	struct BufferData
	{
		bool index;
		UINT size;
		DWORD usage, fvf;
		D3DFORMAT format;
		D3DPOOL pool;
		std::vector<uint8_t> cpu;
		SDL_GPUBuffer* gpu;
		bool gpuValid;			// the GPU copy holds what cpu does
		UINT dirtyLo, dirtyHi;	// the bytes written since the last upload
		bool queuedForUpload;
		bool streaming;			// written every frame: always drawn from the stream buffer
		uint64_t lastDirtyFrame;
		uint32_t dirtyFrames;	// frames in a row it was written in
		UINT lockOffset, lockSize;
		DWORD lockFlags;
	};

	// What makes a graphics pipeline: everything SDL GPU bakes in.
	struct PipelineKey
	{
		uint32_t fvf;
		uint16_t stride;
		uint8_t primitive;		// SDL_GPUPrimitiveType
		uint8_t fill;			// SDL_GPUFillMode
		uint8_t cull;			// SDL_GPUCullMode
		uint8_t depthTest, depthWrite, depthFunc;	// depthFunc: SDL_GPUCompareOp
		uint8_t blend, srcColor, dstColor, colorOp;
		uint8_t srcAlpha, dstAlpha, alphaOp, writeMask;
		uint8_t colorFormat, depthFormat;	// SDL_GPUTextureFormat, 0 = none
		uint8_t cascade;		// the fragment shader: 0 the general one, else gpu9_cascades[cascade - 1]
		uint8_t pad;
		float depthBias, slopeBias;
		bool operator==(const PipelineKey& o) const { return memcmp(this, &o, sizeof(*this)) == 0; }
	};
	struct PipelineKeyHash
	{
		size_t operator()(const PipelineKey& k) const
		{
			const uint8_t* p = (const uint8_t*)&k;
			size_t h = 1469598103934665603ull;
			for (size_t i = 0; i < sizeof(k); i++) { h ^= p[i]; h *= 1099511628211ull; }
			return h;
		}
	};

	struct DrawCommand
	{
		SDL_GPUGraphicsPipeline* pipeline;
		SDL_GPUBuffer* vertexBuffer;	// NULL: the stream buffer
		uint32_t vertexOffset;
		SDL_GPUBuffer* indexBuffer;		// NULL: the stream buffer, if indexed
		uint32_t indexOffset;
		bool indexed, index32;
		uint32_t count;			// vertices or indices
		int32_t baseVertex;
		SDL_GPUTexture* textures[kMaxStages];
		SDL_GPUSampler* samplers[kMaxStages];
		uint32_t vsUniforms, psUniforms;	// offsets into Segment::uniforms
		SDL_GPUViewport viewport;
	};

	struct Segment
	{
		uint64_t serial;
		IDirect3DSurface9* color;		// the render target, referenced
		IDirect3DSurface9* depth;		// the depth buffer, referenced, or NULL
		bool clearColor, clearDepth;	// clear when the pass begins
		SDL_FColor clearColorValue;
		float clearDepthValue;
		std::vector<DrawCommand> draws;
		std::vector<uint8_t> stream;	// vertices and indices copied for draws
		std::vector<uint8_t> uniforms;
		uint32_t lastVS, lastPS;		// the last uniform blocks, to share identical ones
	};

	struct Device
	{
		std::recursive_mutex lock;
		IDirect3DDevice9* api;
		SDL_GPUDevice* gpu;
		SDL_Window* window;
		bool ownWindow;
		HWND hwnd;
		D3DPRESENT_PARAMETERS pp;
		IDirect3DTexture9* backBuffer;
		IDirect3DTexture9* autoDepth;

		// Direct3D 9 state.
		DWORD rs[D3DRENDERSTATE_COUNT];
		DWORD tss[8][D3DTSS_STATE_COUNT];
		DWORD samp[8][D3DSAMP_STATE_COUNT];
		D3DMATRIX world, view, proj, texMatrix[8];
		D3DLIGHT9 lights[kMaxLights];
		BOOL lightEnabled[kMaxLights];
		D3DMATERIAL9 material;
		IDirect3DBaseTexture9* textures[8];
		IDirect3DVertexBuffer9* streamSource;
		UINT streamOffset, streamStride;
		IDirect3DIndexBuffer9* indices;
		DWORD fvf;
		D3DVIEWPORT9 viewport;
		IDirect3DSurface9* renderTarget;
		IDirect3DSurface9* depthStencil;

		// Recording and executing.
		Segment segment;
		uint64_t nextSegment;
		uint64_t frame;
		SDL_GPUCommandBuffer* commands;
		std::vector<TextureData*> uploadTextures;
		std::vector<BufferData*> uploadBuffers;
		// GPU objects of textures and buffers deleted while recorded draws may still use them,
		// released once those draws are executed.
		std::vector<SDL_GPUTexture*> releaseTextures;
		std::vector<SDL_GPUBuffer*> releaseBuffers;
		void ReleaseDeleted();
		SDL_GPUTransferBuffer* transfer;
		uint32_t transferSize;
		SDL_GPUBuffer* streamBuffer;
		uint32_t streamBufferSize;
		SDL_GPUBuffer* defaults;	// the attributes a vertex format lacks
		SDL_GPUTexture* white;
		SDL_GPUShader* vertexShader;
		SDL_GPUShader* fragmentShader;
		std::vector<SDL_GPUShader*> cascadeShaders;	// made when a pipeline first needs one
		std::unordered_map<PipelineKey, SDL_GPUGraphicsPipeline*, PipelineKeyHash> pipelines;
		std::unordered_map<uint64_t, SDL_GPUSampler*> samplers;
		bool nullTextureWhite;
		SDL_GPUPresentMode presentMode;

		Device();
		~Device();
		bool Create(HWND hwnd, D3DPRESENT_PARAMETERS* pp);
		void CreateBackBuffer();
		void SetDefaultState();

		// Recording.
		void BeginSegment();
		void Flush();				// executes the segment so far
		void EnsureCommands();
		void Submit(bool wait);
		HRESULT Draw(D3DPRIMITIVETYPE type, UINT primitives, const uint8_t* vertices, UINT vertexStride, UINT vertexCount,
			SDL_GPUBuffer* vertexBuffer, uint32_t vertexOffset, int32_t baseVertex,
			const void* indices, bool index32, UINT indexCount, SDL_GPUBuffer* indexBuffer, uint32_t indexOffset,
			DWORD fvf, bool raw);
		void ClearQuad(DWORD flags, D3DCOLOR color, float z);
		SDL_GPUGraphicsPipeline* GetPipeline(const PipelineKey& key);
		SDL_GPUSampler* GetSampler(int stage);
		void FillUniforms(VSUniforms& vs, PSUniforms& ps, DWORD fvf, bool raw);
		void BindTextures(DrawCommand& cmd);
		uint32_t PushUniforms(const void* data, uint32_t size, uint32_t& last);

		// Resources.
		void TextureWritten(TextureData* t, UINT level);
		void TextureLocking(TextureData* t);
		void BufferWritten(BufferData* b, UINT offset, UINT size);
		void UploadTexture(SDL_GPUCopyPass* pass, TextureData* t, uint8_t*& mapped, uint32_t& offset);
		void CreateGpuTexture(TextureData* t);
		void DestroyTexture(TextureData* t);
		void DestroyBuffer(BufferData* b);
		void ReadBack(TextureData* t, TextureData* dest);
		void Present();
		void Resize(UINT width, UINT height);
	};

	// Pixel formats.
	bool IsBlockCompressed(D3DFORMAT format);
	UINT BytesPerPixel(D3DFORMAT format);	// bytes per 4x4 block for DXT
	void LevelLayout(D3DFORMAT format, UINT width, UINT height, UINT& pitch, UINT& rows);
	// Lays out and allocates t's levels (t->width, height, levelCount and format set), zeroed.
	void AllocateLevels(TextureData* t);
	SDL_GPUTextureFormat GpuFormatFor(D3DFORMAT format);
	// Whether a level's bytes go to its GPU texture as they are; if not, they're converted to BGRA8.
	bool UploadsAsIs(D3DFORMAT format, SDL_GPUTextureFormat gpuFormat);
	// Reads and writes pixels as A8R8G8B8, for D3DXLoadSurfaceFromSurface.
	void ReadPixels(D3DFORMAT format, const Level& level, uint32_t* out);
	void WritePixels(D3DFORMAT format, Level& level, const uint32_t* in);

	Device* DeviceOf(IDirect3DDevice9* api);
	void MatrixMultiply(D3DMATRIX& out, const D3DMATRIX& a, const D3DMATRIX& b);
}
