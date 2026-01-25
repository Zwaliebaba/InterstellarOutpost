/*
 * DX9Backend.h
 *
 * DirectX 9 implementation of IRenderBackend.
 * Wraps all D3D9 functionality behind the abstract interface.
 *
 * This is the ONLY file that should include d3d9.h in the rendering system.
 * All D3D9-specific code is isolated here.
 */
#pragma once

#include "IRenderBackend.h"
#include <d3d9.h>
#include <vector>
#include <unordered_map>

// D3D9-specific FVF for transformed vertices
#define DX9_FVF_TLVERTEX (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_SPECULAR | D3DFVF_TEX1)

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

    // Debug
    const char* GetBackendName() const override;
    void GetFrameStats(uint32_t& outDrawCalls, uint32_t& outTriangles) const override;

    //=========================================================================
    // DX9-Specific Accessors (for legacy code during transition)
    //=========================================================================

    IDirect3D9* GetD3D() const { return m_pD3D; }
    IDirect3DDevice9* GetDevice() const { return m_pDevice; }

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

private:
// Core D3D9 objects
IDirect3D9* m_pD3D;
IDirect3DDevice9* m_pDevice;
D3DPRESENT_PARAMETERS m_presentParams;
HWND m_hwnd;
bool m_initialized;
bool m_inScene;
bool m_useSharedDevice;      // TRUE if using DeviceManager's device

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
    VertexBufferHandle m_currentVertexBuffer;
    IndexBufferHandle m_currentIndexBuffer;

    // Frame statistics
    mutable uint32_t m_frameDrawCalls;
    mutable uint32_t m_frameTriangles;
};

/*
 * Factory function implementation.
 */
inline IRenderBackend* CreateDX9Backend()
{
    return new DX9Backend();
}
