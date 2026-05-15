/*
 * DX12Backend.h
 *
 * DirectX 12 implementation of IRenderBackend.
 * STUB - Not yet implemented.
 *
 * DX12 requires significant architectural differences:
 *   - Command lists instead of immediate mode
 *   - Descriptor heaps for resource binding
 *   - Explicit resource state management
 *   - Pipeline State Objects (PSOs) instead of individual state calls
 *   - Fence-based synchronization
 *
 * Implementation TODO:
 *   1. Create ID3D12Device and command queue
 *   2. Implement swap chain with DXGI
 *   3. Create root signature for shader resources
 *   4. Compile shaders (no fixed-function pipeline in DX12)
 *   5. Build PSO cache
 *   6. Implement descriptor heap management
 *   7. Implement command list recording and submission
 */
#pragma once

#include "IRenderBackend.h"

// DX12 headers (uncomment when implementing)
// #include <d3d12.h>
// #include <dxgi1_6.h>
// #include <wrl/client.h>  // ComPtr

/*
 * DirectX 12 backend implementation (STUB).
 */
class DX12Backend : public IRenderBackend
{
public:
    DX12Backend();
    virtual ~DX12Backend();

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

    // Transforms
    void SetWorldMatrix(const Matrix4x4& matrix) override;
    void SetViewMatrix(const Matrix4x4& matrix) override;
    void SetProjectionMatrix(const Matrix4x4& matrix) override;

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

private:
    BackendCaps m_caps;
    bool m_initialized;
    bool m_fogEnabled = false;
    RenderColorValue m_fogColor = 0;

    // TODO: Add DX12 objects when implementing:
    // Microsoft::WRL::ComPtr<ID3D12Device> m_device;
    // Microsoft::WRL::ComPtr<ID3D12CommandQueue> m_commandQueue;
    // Microsoft::WRL::ComPtr<IDXGISwapChain4> m_swapChain;
    // Microsoft::WRL::ComPtr<ID3D12GraphicsCommandList> m_commandList;
    // etc.
};

/*
 * Check if DX12 is available on this system.
 */
bool IsDX12Available();
