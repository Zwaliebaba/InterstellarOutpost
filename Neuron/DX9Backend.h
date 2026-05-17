/*
 * DX9Backend.h
 *
 * DirectX 9 implementation of IRenderBackend.
 * This is the owner of the active D3D9 device used by the renderer facade.
 * A few legacy helpers (notably D3drender.cpp) still issue D3D9 calls, but
 * they fetch the device from here rather than owning it.
 *
 * Features:
 * - Full device lifecycle management (create, lost, reset, shutdown)
 * - Observer pattern for device state changes
 * - Resource management (textures, buffers, pipeline states)
 * - RAII via winrt::com_ptr for D3D objects
 *
 * d3d9.h is included by several rendering headers (Screen.h, Texd3d.h,
 * dx6TexMan.h, Surface.h, Dderror.h, DirectXHelper.h). Device ownership
 * and lifecycle, however, live only here.
 */
#pragma once

#include "IRenderBackend.h"
#include <d3d9.h>
#include <vector>
#include <unordered_map>
#include <winrt/base.h>  // For winrt::com_ptr

using winrt::com_ptr;

// D3D9-specific FVF for transformed vertices
#define DX9_FVF_TLVERTEX (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1)

/*
 * Device state enumeration
 */
enum class DX9DeviceState
{
    OK,             // Device is ready for rendering
    Lost,           // Device is lost, cannot render
    NotReset,       // Device can be reset
    Resetting,      // Device is being reset
    Shutdown        // Device is shutting down
};

/*
 * Observer interface for device state changes.
 * Implement this to receive notifications about device loss/reset.
 */
class IDX9DeviceObserver
{
public:
    virtual ~IDX9DeviceObserver() = default;

    // Called before device reset - release D3DPOOL_DEFAULT resources
    virtual void OnDeviceLost() = 0;

    // Called after successful device reset - recreate resources
    virtual void OnDeviceReset() = 0;
};

/*
 * Internal texture resource data.
 */
struct DX9TextureData
{
    IDirect3DTexture9* pTexture;
    TextureDesc desc;
    bool isValid;
};

/*
 * Internal vertex buffer data.
 */
struct DX9VertexBufferData
{
    IDirect3DVertexBuffer9* pBuffer;
    BufferDesc desc;
    bool isValid;
};

/*
 * Internal index buffer data.
 */
struct DX9IndexBufferData
{
    IDirect3DIndexBuffer9* pBuffer;
    BufferDesc desc;
    bool use32Bit;
    bool isValid;
};

/*
 * Cached pipeline state for DX9.
 * Since DX9 doesn't have PSOs, we store the state and apply it piece by piece.
 */
struct DX9PipelineStateData
{
    PipelineStateDesc desc;
    bool isValid;
};

/*
 * DirectX 9 backend implementation.
 * This class owns the D3D9 device used by Renderer.
 */
class DX9Backend : public IRenderBackend
{
public:
    DX9Backend();
    virtual ~DX9Backend();

    //=========================================================================
    // IRenderBackend Implementation
    //=========================================================================

    // Lifecycle
    bool Initialize(HWND hwnd, uint32_t width, uint32_t height, bool windowed) override;
    void Shutdown() override;
    const BackendCaps& GetCaps() const override;
    bool Resize(uint32_t width, uint32_t height) override;
    bool CheckDeviceState(bool hasFocus) override;

    // Frame Management
    void BeginFrame() override;
    void EndFrame() override;
    void Present(bool vsync = true) override;
    void Clear(bool clearColor, bool clearDepth, RenderColorValue color, float depth = 1.0f) override;

    // Resource Creation/Destruction
    TextureHandle CreateTexture(const TextureDesc& desc) override;
    void DestroyTexture(TextureHandle handle) override;
    bool UpdateTexture(TextureHandle handle, const void* data, uint32_t pitch, uint32_t mipLevel = 0) override;
    VertexBufferHandle CreateVertexBuffer(const BufferDesc& desc) override;
    void DestroyVertexBuffer(VertexBufferHandle handle) override;
    bool UpdateVertexBuffer(VertexBufferHandle handle, const void* data,
                            uint32_t sizeBytes, uint32_t offsetBytes = 0) override;
    IndexBufferHandle CreateIndexBuffer(const BufferDesc& desc, bool use32Bit) override;
    void DestroyIndexBuffer(IndexBufferHandle handle) override;
    PipelineStateHandle GetOrCreatePipelineState(const PipelineStateDesc& desc) override;

    // State Binding
    void SetPipelineState(PipelineStateHandle handle) override;
    // Forget the cached pipeline-state handle so the next SetPipelineState
    // re-applies blend / alpha-test. Called when the legacy translucency
    // path has written those device states directly.
    void InvalidatePipelineStateCache();
    void BindTexture(uint32_t slot, TextureHandle handle) override;
    void SetSamplerState(uint32_t slot, const SamplerDesc& desc) override;
    void SetViewport(const Viewport& viewport) override;
    void SetScissorRect(const ScissorRect& rect) override;

    // Transforms - Uses XMFLOAT4X4 (aliased as Matrix4x4 in IRenderBackend.h)
    void SetWorldMatrix(const XMFLOAT4X4& matrix) override;
    void SetViewMatrix(const XMFLOAT4X4& matrix) override;
    void SetProjectionMatrix(const XMFLOAT4X4& matrix) override;

    // Drawing - Immediate Mode
    void DrawPrimitivesImmediate(PrimitiveTopology topology,
                                 const TransformedVertex* vertices,
                                 uint32_t vertexCount) override;
    void DrawIndexedPrimitivesImmediate(PrimitiveTopology topology,
                                        const TransformedVertex* vertices,
                                        uint32_t vertexCount,
                                        const uint16_t* indices,
                                        uint32_t indexCount) override;
    void Draw3DPrimitivesImmediate(PrimitiveTopology topology,
                                   const Vertex3D* vertices,
                                   uint32_t vertexCount) override;

    // Drawing - Buffered
    void SetVertexBuffer(VertexBufferHandle handle, uint32_t stride) override;
    void SetIndexBuffer(IndexBufferHandle handle) override;
    void DrawPrimitives(PrimitiveTopology topology,
                        uint32_t startVertex,
                        uint32_t vertexCount) override;
    void DrawIndexedPrimitives(PrimitiveTopology topology,
                               uint32_t startIndex,
                               uint32_t indexCount,
                               int32_t baseVertex = 0) override;

    // Fog
    void SetFogEnabled(bool enable) override;
    void SetFogColor(RenderColorValue color) override;
    void SetFogRange(float start, float end) override;
    bool GetFogEnabled() const override { return m_fogEnabled; }
    RenderColorValue GetFogColor() const override { return m_fogColor; }

    // Debug
    const char* GetBackendName() const override;
    void GetFrameStats(uint32_t& outDrawCalls, uint32_t& outTriangles) const override;

    //=========================================================================
    // DX9-specific accessors for engine interop points.
    //=========================================================================

    IDirect3D9* GetD3D() const { return m_pD3D.get(); }
    IDirect3DDevice9* GetDevice() const { return m_pDevice.get(); }
    IDirect3DSurface9* GetBackBuffer();
    IDirect3DSurface9* GetDepthStencil();
    const D3DPRESENT_PARAMETERS& GetPresentParams() const { return m_presentParams; }
    void SetLegacyDepthState(D3DCMPFUNC depthCompare, bool writeEnable);
    void SetLegacyColorKeying(bool keyingOn, bool alphaKeyEnabled);

    //=========================================================================
    // Device State Management
    //=========================================================================

    DX9DeviceState GetDeviceState() const { return m_deviceState; }
    bool ResetDevice();

    //=========================================================================
    // Observer Pattern
    //=========================================================================

    void AddObserver(IDX9DeviceObserver* observer);
    void RemoveObserver(IDX9DeviceObserver* observer);

    //=========================================================================
    // Screen Info
    //=========================================================================

    uint32_t GetScreenWidth() const { return m_screenWidth; }
    uint32_t GetScreenHeight() const { return m_screenHeight; }
    bool IsWindowed() const { return m_windowed; }
    HWND GetHWND() const { return m_hwnd; }

private:
    // D3D9 format conversion helpers
    D3DFORMAT ToD3DFormat(TextureFormat format);
    D3DPRIMITIVETYPE ToD3DPrimitiveType(PrimitiveTopology topology);
    D3DCMPFUNC ToD3DCmpFunc(CompareFunc func);
    D3DBLEND ToD3DBlend(BlendFactor factor);
    D3DBLENDOP ToD3DBlendOp(BlendOp op);
    D3DCULL ToD3DCull(CullMode mode);
    D3DFILLMODE ToD3DFill(FillMode mode);
    D3DTEXTUREFILTERTYPE ToD3DFilter(FilterMode mode);
    D3DTEXTUREADDRESS ToD3DAddress(AddressMode mode);

    // Apply pipeline state to device
    void ApplyPipelineState(const PipelineStateDesc& desc);

    // Resource handle generation
    uint32_t GenerateHandle();

    // Primitive count calculation
    uint32_t CalculatePrimitiveCount(PrimitiveTopology topology, uint32_t vertexOrIndexCount);

    // Internal device creation helpers
    bool CreateDeviceInternal();
    void SetupPresentParams(bool fullScreen, uint32_t width, uint32_t height);
    D3DFORMAT FindDepthStencilFormat(D3DFORMAT backBufferFormat);
    void SetDefaultRenderStates();
    void QueryCapabilities();
    void ReleaseSurfaces();
    void NotifyDeviceLost();
    void NotifyDeviceReset();

private:
    // Core D3D9 objects - using com_ptr for RAII
    com_ptr<IDirect3D9> m_pD3D;
    com_ptr<IDirect3DDevice9> m_pDevice;
    com_ptr<IDirect3DSurface9> m_pBackBuffer;
    com_ptr<IDirect3DSurface9> m_pDepthStencil;
    D3DPRESENT_PARAMETERS m_presentParams;
    HWND m_hwnd;

    // State
    bool m_initialized;
    DX9DeviceState m_deviceState;
    uint32_t m_screenWidth;
    uint32_t m_screenHeight;
    bool m_windowed;

    // Device capabilities
    BackendCaps m_caps;
    D3DCAPS9 m_d3dCaps;

    // Resource storage
    std::unordered_map<uint32_t, DX9TextureData> m_textures;
    std::unordered_map<uint32_t, DX9VertexBufferData> m_vertexBuffers;
    std::unordered_map<uint32_t, DX9IndexBufferData> m_indexBuffers;
    std::vector<DX9PipelineStateData> m_pipelineStates;

    // Handle counter
    uint32_t m_nextHandle;

    // Current state tracking
    PipelineStateHandle m_currentPipelineState;
    TextureHandle m_currentTextures[8];
    SamplerDesc m_currentSamplerState[8];
    bool m_samplerStateValid[8];
    VertexBufferHandle m_currentVertexBuffer;
    IndexBufferHandle m_currentIndexBuffer;
    DWORD m_currentFVF;

    // Fog state cache
    bool m_fogEnabled;
    RenderColorValue m_fogColor;
    float m_fogStart;
    float m_fogEnd;

    // Frame statistics
    mutable uint32_t m_frameDrawCalls;
    mutable uint32_t m_frameTriangles;

    // Scene state
    bool m_sceneActive;

    // Observers
    std::vector<IDX9DeviceObserver*> m_observers;
};

/*
 * Factory function implementation.
 */
inline IRenderBackend* CreateDX9Backend()
{
    return new DX9Backend();
}
