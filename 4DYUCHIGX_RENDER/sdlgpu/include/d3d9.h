#pragma once

// Direct3D 9's interfaces, as far as the renderer's code uses them, implemented on SDL3's GPU API
// (#88, docs/adr/0004-sdl-gpu-renderer-reuses-the-d3d9-code.md). The renderer's sources compile
// against this header instead of the DirectX SDK's, so the same code draws through SDL GPU. The
// classes are plain C++ (no COM registration), with the methods and signatures of Direct3D 9; the
// implementation is in sdlgpu/*.cpp.

#include <windows.h>
#include <unknwn.h>
#include "d3d9types.h"

#define D3D_SDK_VERSION 32

#ifndef _WIN32
// The window call the renderer's code makes, elsewhere than Windows (#89). A window handle (HWND)
// is the client's SDL_Window there (ClientWindow::GetNativeHandle); GetClientRect gives its size
// in pixels (sdlgpu/Gpu9Device.cpp).
BOOL GetClientRect(HWND hWnd, LPRECT lpRect);
#endif

#define D3DADAPTER_DEFAULT 0

#define D3DCREATE_FPU_PRESERVE              0x00000002L
#define D3DCREATE_MULTITHREADED             0x00000004L
#define D3DCREATE_PUREDEVICE                0x00000010L
#define D3DCREATE_SOFTWARE_VERTEXPROCESSING 0x00000020L
#define D3DCREATE_HARDWARE_VERTEXPROCESSING 0x00000040L
#define D3DCREATE_MIXED_VERTEXPROCESSING    0x00000080L

#define _FACD3D 0x876
#define MAKE_D3DHRESULT(code) MAKE_HRESULT(1, _FACD3D, code)
#define MAKE_D3DSTATUS(code)  MAKE_HRESULT(0, _FACD3D, code)
#define D3D_OK                      S_OK
#define D3DERR_WRONGTEXTUREFORMAT   MAKE_D3DHRESULT(2072)
#define D3DERR_NOTFOUND             MAKE_D3DHRESULT(2150)
#define D3DERR_MOREDATA             MAKE_D3DHRESULT(2151)
#define D3DERR_DEVICELOST           MAKE_D3DHRESULT(2152)
#define D3DERR_DEVICENOTRESET       MAKE_D3DHRESULT(2153)
#define D3DERR_NOTAVAILABLE         MAKE_D3DHRESULT(2154)
#define D3DERR_OUTOFVIDEOMEMORY     MAKE_D3DHRESULT(380)
#define D3DERR_INVALIDCALL          MAKE_D3DHRESULT(2156)
#define D3DERR_DRIVERINTERNALERROR  MAKE_D3DHRESULT(2087)

extern "C" const GUID IID_IDirect3DDevice9;

typedef enum _D3DBACKBUFFER_TYPE { D3DBACKBUFFER_TYPE_MONO = 0, D3DBACKBUFFER_TYPE_FORCE_DWORD = 0x7fffffff } D3DBACKBUFFER_TYPE;

namespace gpu9 { struct Device; struct TextureData; struct BufferData; }
struct SDL_GPUTexture;
class IDirect3DDevice9;
class IDirect3DTexture9;

// The reference count every object has. Objects are deleted when it reaches zero.
class Gpu9Object : public IUnknown
{
public:
	STDMETHOD(QueryInterface)(REFIID riid, void** ppvObj);
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();
	virtual ~Gpu9Object() {}
protected:
	Gpu9Object() : m_refs(1) {}
	LONG m_refs;
};

class IDirect3DResource9 : public Gpu9Object
{
public:
	HRESULT GetDevice(IDirect3DDevice9** ppDevice);
	D3DRESOURCETYPE GetType() const { return m_type; }
	void PreLoad() {}
	DWORD SetPriority(DWORD) { return 0; }
	DWORD GetPriority() { return 0; }
	gpu9::Device* m_dev;
	D3DRESOURCETYPE m_type;
protected:
	IDirect3DResource9(gpu9::Device* dev, D3DRESOURCETYPE type) : m_dev(dev), m_type(type) {}
};

// A surface: a level of a texture, a depth buffer, the back buffer, or an offscreen plain surface.
class IDirect3DSurface9 : public IDirect3DResource9
{
public:
	STDMETHOD_(ULONG, AddRef)();
	STDMETHOD_(ULONG, Release)();
	HRESULT GetDesc(D3DSURFACE_DESC* pDesc);
	HRESULT LockRect(D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags);
	HRESULT UnlockRect();
	HRESULT GetContainer(REFIID riid, void** ppContainer);
	~IDirect3DSurface9();

	IDirect3DSurface9(gpu9::Device* dev, IDirect3DTexture9* container, UINT level);
	IDirect3DTexture9* m_container;	// the texture whose level this is; it owns the surface
	UINT m_level;
};

class IDirect3DBaseTexture9 : public IDirect3DResource9
{
public:
	DWORD GetLevelCount();
	DWORD SetLOD(DWORD) { return 0; }
	DWORD GetLOD() { return 0; }
	void GenerateMipSubLevels() {}
	gpu9::TextureData* m_tex;
protected:
	IDirect3DBaseTexture9(gpu9::Device* dev) : IDirect3DResource9(dev, D3DRTYPE_TEXTURE), m_tex(0) {}
};

class IDirect3DTexture9 : public IDirect3DBaseTexture9
{
public:
	HRESULT GetLevelDesc(UINT Level, D3DSURFACE_DESC* pDesc);
	HRESULT GetSurfaceLevel(UINT Level, IDirect3DSurface9** ppSurfaceLevel);
	HRESULT LockRect(UINT Level, D3DLOCKED_RECT* pLockedRect, const RECT* pRect, DWORD Flags);
	HRESULT UnlockRect(UINT Level);
	HRESULT AddDirtyRect(const RECT*) { return D3D_OK; }
	~IDirect3DTexture9();

	explicit IDirect3DTexture9(gpu9::Device* dev);
	IDirect3DSurface9** m_surfaces;	// one per level, made when first asked for
};

class IDirect3DVertexBuffer9 : public IDirect3DResource9
{
public:
	HRESULT Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags);
	HRESULT Unlock();
	HRESULT GetDesc(D3DVERTEXBUFFER_DESC* pDesc);
	~IDirect3DVertexBuffer9();

	explicit IDirect3DVertexBuffer9(gpu9::Device* dev);
	gpu9::BufferData* m_buf;
};

class IDirect3DIndexBuffer9 : public IDirect3DResource9
{
public:
	HRESULT Lock(UINT OffsetToLock, UINT SizeToLock, void** ppbData, DWORD Flags);
	HRESULT Unlock();
	HRESULT GetDesc(D3DINDEXBUFFER_DESC* pDesc);
	~IDirect3DIndexBuffer9();

	explicit IDirect3DIndexBuffer9(gpu9::Device* dev);
	gpu9::BufferData* m_buf;
};

// Programmable shaders aren't supported: the renderer draws with the fixed-function state, which
// the device turns into its own shaders. CreateVertexShader and CreatePixelShader fail.
class IDirect3DVertexShader9 : public Gpu9Object {};
class IDirect3DPixelShader9 : public Gpu9Object {};

class IDirect3D9;

class IDirect3DDevice9 : public Gpu9Object
{
public:
	HRESULT TestCooperativeLevel();
	UINT GetAvailableTextureMem();
	HRESULT GetDirect3D(IDirect3D9** ppD3D9);
	HRESULT GetDisplayMode(UINT iSwapChain, D3DDISPLAYMODE* pMode);
	HRESULT Reset(D3DPRESENT_PARAMETERS* pPresentationParameters);
	HRESULT Present(const RECT* pSourceRect, const RECT* pDestRect, HWND hDestWindowOverride, const void* pDirtyRegion);
	HRESULT GetBackBuffer(UINT iSwapChain, UINT iBackBuffer, D3DBACKBUFFER_TYPE Type, IDirect3DSurface9** ppBackBuffer);

	HRESULT CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DTexture9** ppTexture, HANDLE* pSharedHandle);
	HRESULT CreateVertexBuffer(UINT Length, DWORD Usage, DWORD FVF, D3DPOOL Pool, IDirect3DVertexBuffer9** ppVertexBuffer, HANDLE* pSharedHandle);
	HRESULT CreateIndexBuffer(UINT Length, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, IDirect3DIndexBuffer9** ppIndexBuffer, HANDLE* pSharedHandle);
	HRESULT CreateRenderTarget(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Lockable, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle);
	HRESULT CreateDepthStencilSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DMULTISAMPLE_TYPE MultiSample, DWORD MultisampleQuality, BOOL Discard, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle);
	HRESULT CreateOffscreenPlainSurface(UINT Width, UINT Height, D3DFORMAT Format, D3DPOOL Pool, IDirect3DSurface9** ppSurface, HANDLE* pSharedHandle);
	HRESULT UpdateSurface(IDirect3DSurface9* pSourceSurface, const RECT* pSourceRect, IDirect3DSurface9* pDestinationSurface, const POINT* pDestPoint);
	HRESULT UpdateTexture(IDirect3DBaseTexture9* pSourceTexture, IDirect3DBaseTexture9* pDestinationTexture);
	HRESULT GetRenderTargetData(IDirect3DSurface9* pRenderTarget, IDirect3DSurface9* pDestSurface);

	HRESULT SetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9* pRenderTarget);
	HRESULT GetRenderTarget(DWORD RenderTargetIndex, IDirect3DSurface9** ppRenderTarget);
	HRESULT SetDepthStencilSurface(IDirect3DSurface9* pNewZStencil);
	HRESULT GetDepthStencilSurface(IDirect3DSurface9** ppZStencilSurface);

	HRESULT BeginScene();
	HRESULT EndScene();
	HRESULT Clear(DWORD Count, const D3DRECT* pRects, DWORD Flags, D3DCOLOR Color, float Z, DWORD Stencil);

	HRESULT SetTransform(D3DTRANSFORMSTATETYPE State, const D3DMATRIX* pMatrix);
	HRESULT GetTransform(D3DTRANSFORMSTATETYPE State, D3DMATRIX* pMatrix);
	HRESULT SetViewport(const D3DVIEWPORT9* pViewport);
	HRESULT GetViewport(D3DVIEWPORT9* pViewport);
	HRESULT SetMaterial(const D3DMATERIAL9* pMaterial);
	HRESULT GetMaterial(D3DMATERIAL9* pMaterial);
	HRESULT SetLight(DWORD Index, const D3DLIGHT9* pLight);
	HRESULT GetLight(DWORD Index, D3DLIGHT9* pLight);
	HRESULT LightEnable(DWORD Index, BOOL Enable);
	HRESULT SetRenderState(D3DRENDERSTATETYPE State, DWORD Value);
	HRESULT GetRenderState(D3DRENDERSTATETYPE State, DWORD* pValue);
	HRESULT SetTexture(DWORD Stage, IDirect3DBaseTexture9* pTexture);
	HRESULT GetTexture(DWORD Stage, IDirect3DBaseTexture9** ppTexture);
	HRESULT SetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD Value);
	HRESULT GetTextureStageState(DWORD Stage, D3DTEXTURESTAGESTATETYPE Type, DWORD* pValue);
	HRESULT SetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD Value);
	HRESULT GetSamplerState(DWORD Sampler, D3DSAMPLERSTATETYPE Type, DWORD* pValue);

	HRESULT DrawPrimitive(D3DPRIMITIVETYPE PrimitiveType, UINT StartVertex, UINT PrimitiveCount);
	HRESULT DrawIndexedPrimitive(D3DPRIMITIVETYPE PrimitiveType, INT BaseVertexIndex, UINT MinVertexIndex, UINT NumVertices, UINT startIndex, UINT primCount);
	HRESULT DrawPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT PrimitiveCount, const void* pVertexStreamZeroData, UINT VertexStreamZeroStride);
	HRESULT DrawIndexedPrimitiveUP(D3DPRIMITIVETYPE PrimitiveType, UINT MinVertexIndex, UINT NumVertices, UINT PrimitiveCount, const void* pIndexData, D3DFORMAT IndexDataFormat, const void* pVertexStreamZeroData, UINT VertexStreamZeroStride);

	HRESULT SetFVF(DWORD FVF);
	HRESULT GetFVF(DWORD* pFVF);
	HRESULT CreateVertexShader(const DWORD* pFunction, IDirect3DVertexShader9** ppShader);
	HRESULT SetVertexShader(IDirect3DVertexShader9* pShader);
	HRESULT GetVertexShader(IDirect3DVertexShader9** ppShader);
	HRESULT SetVertexShaderConstantF(UINT StartRegister, const float* pConstantData, UINT Vector4fCount);
	HRESULT CreatePixelShader(const DWORD* pFunction, IDirect3DPixelShader9** ppShader);
	HRESULT SetPixelShader(IDirect3DPixelShader9* pShader);
	HRESULT GetPixelShader(IDirect3DPixelShader9** ppShader);
	HRESULT SetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9* pStreamData, UINT OffsetInBytes, UINT Stride);
	HRESULT GetStreamSource(UINT StreamNumber, IDirect3DVertexBuffer9** ppStreamData, UINT* pOffsetInBytes, UINT* pStride);
	HRESULT SetIndices(IDirect3DIndexBuffer9* pIndexData);
	HRESULT GetIndices(IDirect3DIndexBuffer9** ppIndexData);

	~IDirect3DDevice9();
	IDirect3DDevice9();
	gpu9::Device* m_dev;
	IDirect3D9* m_d3d;
};

class IDirect3D9 : public Gpu9Object
{
public:
	UINT GetAdapterCount() { return 1; }
	HRESULT GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE* pMode);
	HRESULT CheckDeviceFormat(UINT Adapter, D3DDEVTYPE DeviceType, D3DFORMAT AdapterFormat, DWORD Usage, D3DRESOURCETYPE RType, D3DFORMAT CheckFormat);
	HRESULT CreateDevice(UINT Adapter, D3DDEVTYPE DeviceType, HWND hFocusWindow, DWORD BehaviorFlags, D3DPRESENT_PARAMETERS* pPresentationParameters, IDirect3DDevice9** ppReturnedDeviceInterface);
};

typedef IDirect3D9*             LPDIRECT3D9;
typedef IDirect3DDevice9*       LPDIRECT3DDEVICE9;
typedef IDirect3DResource9*     LPDIRECT3DRESOURCE9;
typedef IDirect3DBaseTexture9*  LPDIRECT3DBASETEXTURE9;
typedef IDirect3DTexture9*      LPDIRECT3DTEXTURE9;
typedef IDirect3DSurface9*      LPDIRECT3DSURFACE9;
typedef IDirect3DVertexBuffer9* LPDIRECT3DVERTEXBUFFER9;
typedef IDirect3DIndexBuffer9*  LPDIRECT3DINDEXBUFFER9;
typedef IDirect3DVertexShader9* LPDIRECT3DVERTEXSHADER9;
typedef IDirect3DPixelShader9*  LPDIRECT3DPIXELSHADER9;
typedef IDirect3D9*             PDIRECT3D9;
typedef IDirect3DDevice9*       PDIRECT3DDEVICE9;

IDirect3D9* WINAPI Direct3DCreate9(UINT SDKVersion);
