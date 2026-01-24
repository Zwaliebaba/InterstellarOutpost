/*
 * IRenderBackend.h
 *
 * Abstract interface for graphics API backends.
 * Implementations: DX9Backend (current), DX12Backend (future).
 *
 * This interface is designed to work with both DX9's immediate mode
 * and DX12's command list model. State changes are batched where possible.
 *
 * Usage:
 *   IRenderBackend* backend = CreateDX9Backend(hwnd, width, height);
 *   backend->BeginFrame();
 *   backend->SetPipelineState(pso);
 *   backend->BindTexture(0, texture);
 *   backend->DrawPrimitives(PrimitiveTopology::TriangleList, vertices, 3);
 *   backend->EndFrame();
 *   backend->Present();
 *   // ...
 *   backend->Shutdown();
 *   delete backend;
 */
#pragma once

#include "RenderHandles.h"
#include <DirectXMath.h>
#include <cstdint>

using namespace DirectX;

// Forward declaration for Windows handle
struct HWND__;
typedef HWND__* HWND;

// API-agnostic color type (ARGB format)
using RenderColorValue = uint32_t;

/*
 * Backend capabilities - queried after initialization.
 */
struct BackendCaps
{
    uint32_t maxTextureWidth;
    uint32_t maxTextureHeight;
    uint32_t maxAnisotropy;
    bool supportsNPOT;          // Non-power-of-two textures
    bool supportsDXT;           // DXT/BC compression
    bool supportsHardwareTL;    // Hardware T&L (always true for DX12)
    char adapterName[128];
    char apiName[32];           // "DirectX 9" or "DirectX 12"
};

/*
 * Viewport definition.
 */
struct Viewport
{
    float x, y;
    float width, height;
    float minDepth, maxDepth;

    Viewport() : x(0), y(0), width(0), height(0), minDepth(0), maxDepth(1) {}
    Viewport(float w, float h) : x(0), y(0), width(w), height(h), minDepth(0), maxDepth(1) {}
};

/*
 * Scissor rectangle.
 */
struct ScissorRect
{
    int32_t left, top, right, bottom;
};

/*
 * Transformed vertex for 2D rendering (screen-space).
 * Used for UI, HUD, and post-transform drawing.
 */
struct TransformedVertex
{
    float x, y, z, rhw;         // Screen position (rhw = 1/w for perspective)
    RenderColorValue diffuse;   // ARGB color
    RenderColorValue specular;  // ARGB specular (often unused)
    float u, v;                 // Texture coordinates
};

/*
 * Untransformed vertex for 3D rendering.
 * Backend will apply world/view/projection transforms.
 */
struct Vertex3D
{
    float x, y, z;              // Object-space position
    float nx, ny, nz;           // Normal
    RenderColorValue diffuse;   // Diffuse color
    float u, v;                 // Texture coordinates
};

/*
 * 4x4 matrix for transforms.
 * Uses DirectXMath XMFLOAT4X4 for storage, compatible with XMMATRIX for operations.
 * Row-major layout, compatible with D3D conventions.
 */
using Matrix4x4 = XMFLOAT4X4;

namespace MatrixHelper
{
    inline XMFLOAT4X4 Identity()
    {
        XMFLOAT4X4 mat;
        XMStoreFloat4x4(&mat, XMMatrixIdentity());
        return mat;
    }
}

/*
 * Abstract render backend interface.
 *
 * All graphics API specifics are hidden behind this interface.
 * Game code should use the Renderer facade, not this interface directly.
 */
class IRenderBackend
{
public:
    virtual ~IRenderBackend() = default;

    //=========================================================================
    // Lifecycle
    //=========================================================================

    /*
     * Initialize the backend with the given window and resolution.
     *
     * @param hwnd          Window handle for rendering
     * @param width         Back buffer width
     * @param height        Back buffer height
     * @param windowed      TRUE for windowed mode
     * @return              TRUE on success
     */
    virtual bool Initialize(HWND hwnd, uint32_t width, uint32_t height, bool windowed) = 0;

    /*
     * Shutdown and release all resources.
     */
    virtual void Shutdown() = 0;

    /*
     * Get backend capabilities.
     */
    virtual const BackendCaps& GetCaps() const = 0;

    /*
     * Handle window resize.
     *
     * @param width         New width
     * @param height        New height
     * @return              TRUE on success
     */
    virtual bool Resize(uint32_t width, uint32_t height) = 0;

    /*
     * Check and handle device lost scenarios.
     * DX9: checks cooperative level. DX12: no-op (no lost devices).
     *
     * @param hasFocus      Whether the window has focus
     * @return              TRUE if device is ready for rendering
     */
    virtual bool CheckDeviceState(bool hasFocus) = 0;

    //=========================================================================
    // Frame Management
    //=========================================================================

    /*
     * Begin a new frame. Must be called before any draw calls.
     */
    virtual void BeginFrame() = 0;

    /*
     * End the current frame. Must be called after all draw calls.
     */
    virtual void EndFrame() = 0;

    /*
     * Present the back buffer to the screen.
     *
     * @param vsync         Wait for vertical sync
     */
    virtual void Present(bool vsync = true) = 0;

    /*
     * Clear the render target and/or depth buffer.
     *
     * @param clearColor    TRUE to clear color buffer
     * @param clearDepth    TRUE to clear depth buffer
     * @param color         Clear color (ARGB)
     * @param depth         Depth clear value (0-1)
     */
    virtual void Clear(bool clearColor, bool clearDepth, RenderColorValue color, float depth = 1.0f) = 0;

    //=========================================================================
    // Resource Creation/Destruction
    //=========================================================================

    /*
     * Create a texture resource.
     *
     * @param desc          Texture descriptor
     * @return              Handle to created texture, or Invalid on failure
     */
    virtual TextureHandle CreateTexture(const TextureDesc& desc) = 0;

    /*
     * Destroy a texture resource.
     *
     * @param handle        Texture to destroy
     */
    virtual void DestroyTexture(TextureHandle handle) = 0;

    /*
     * Update texture data (for dynamic textures).
     *
     * @param handle        Texture to update
     * @param data          New pixel data
     * @param pitch         Bytes per row
     * @param mipLevel      Mip level to update (0 = base)
     * @return              TRUE on success
     */
    virtual bool UpdateTexture(TextureHandle handle, const void* data, uint32_t pitch, uint32_t mipLevel = 0) = 0;

    /*
     * Create a vertex buffer.
     *
     * @param desc          Buffer descriptor
     * @return              Handle to created buffer, or Invalid on failure
     */
    virtual VertexBufferHandle CreateVertexBuffer(const BufferDesc& desc) = 0;

    /*
     * Destroy a vertex buffer.
     */
    virtual void DestroyVertexBuffer(VertexBufferHandle handle) = 0;

    /*
     * Update vertex buffer data.
     *
     * @param handle        Buffer to update
     * @param data          New vertex data
     * @param sizeBytes     Size of data to copy
     * @param offsetBytes   Offset within buffer
     * @return              TRUE on success
     */
    virtual bool UpdateVertexBuffer(VertexBufferHandle handle, const void* data,
                                    uint32_t sizeBytes, uint32_t offsetBytes = 0) = 0;

    /*
     * Create an index buffer.
     *
     * @param desc          Buffer descriptor
     * @param use32Bit      TRUE for 32-bit indices, FALSE for 16-bit
     * @return              Handle to created buffer, or Invalid on failure
     */
    virtual IndexBufferHandle CreateIndexBuffer(const BufferDesc& desc, bool use32Bit) = 0;

    /*
     * Destroy an index buffer.
     */
    virtual void DestroyIndexBuffer(IndexBufferHandle handle) = 0;

    /*
     * Create or retrieve a cached pipeline state.
     *
     * @param desc          Pipeline state descriptor
     * @return              Handle to pipeline state
     */
    virtual PipelineStateHandle GetOrCreatePipelineState(const PipelineStateDesc& desc) = 0;

    //=========================================================================
    // State Binding
    //=========================================================================

    /*
     * Set the active pipeline state (blend, depth, raster states).
     *
     * @param handle        Pipeline state to activate
     */
    virtual void SetPipelineState(PipelineStateHandle handle) = 0;

    /*
     * Bind a texture to a texture slot.
     *
     * @param slot          Texture slot (0-7 typically)
     * @param handle        Texture to bind, or Invalid to unbind
     */
    virtual void BindTexture(uint32_t slot, TextureHandle handle) = 0;

    /*
     * Set texture sampler state.
     *
     * @param slot          Sampler slot
     * @param desc          Sampler descriptor
     */
    virtual void SetSamplerState(uint32_t slot, const SamplerDesc& desc) = 0;

    /*
     * Set the viewport.
     *
     * @param viewport      Viewport definition
     */
    virtual void SetViewport(const Viewport& viewport) = 0;

    /*
     * Set the scissor rectangle.
     *
     * @param rect          Scissor rectangle
     */
    virtual void SetScissorRect(const ScissorRect& rect) = 0;

    //=========================================================================
    // Transforms (for backends that support fixed-function or need matrices)
    // Uses DirectXMath XMFLOAT4X4 for storage compatibility.
    //=========================================================================

    /*
     * Set the world transform matrix.
     */
    virtual void SetWorldMatrix(const XMFLOAT4X4& matrix) = 0;

    /*
     * Set the view transform matrix.
     */
    virtual void SetViewMatrix(const XMFLOAT4X4& matrix) = 0;

    /*
     * Set the projection transform matrix.
     */
    virtual void SetProjectionMatrix(const XMFLOAT4X4& matrix) = 0;

    //=========================================================================
    // Drawing - Immediate Mode (for compatibility with existing code)
    //=========================================================================

    /*
     * Draw primitives from user memory (immediate mode).
     * For maximum compatibility with existing pie_ code.
     *
     * @param topology      Primitive type
     * @param vertices      Pointer to vertex data (TransformedVertex)
     * @param vertexCount   Number of vertices
     */
    virtual void DrawPrimitivesImmediate(PrimitiveTopology topology,
                                         const TransformedVertex* vertices,
                                         uint32_t vertexCount) = 0;

    /*
     * Draw indexed primitives from user memory.
     *
     * @param topology      Primitive type
     * @param vertices      Pointer to vertex data
     * @param vertexCount   Number of vertices
     * @param indices       Pointer to index data (16-bit)
     * @param indexCount    Number of indices
     */
    virtual void DrawIndexedPrimitivesImmediate(PrimitiveTopology topology,
                                                const TransformedVertex* vertices,
                                                uint32_t vertexCount,
                                                const uint16_t* indices,
                                                uint32_t indexCount) = 0;

    /*
     * Draw 3D primitives (untransformed, backend applies matrices).
     *
     * @param topology      Primitive type
     * @param vertices      Pointer to Vertex3D data
     * @param vertexCount   Number of vertices
     */
    virtual void Draw3DPrimitivesImmediate(PrimitiveTopology topology,
                                           const Vertex3D* vertices,
                                           uint32_t vertexCount) = 0;

    //=========================================================================
    // Drawing - Buffered (preferred for DX12 efficiency)
    //=========================================================================

    /*
     * Set the active vertex buffer.
     *
     * @param handle        Vertex buffer to use
     * @param stride        Vertex stride in bytes
     */
    virtual void SetVertexBuffer(VertexBufferHandle handle, uint32_t stride) = 0;

    /*
     * Set the active index buffer.
     *
     * @param handle        Index buffer to use
     */
    virtual void SetIndexBuffer(IndexBufferHandle handle) = 0;

    /*
     * Draw primitives from the bound vertex buffer.
     *
     * @param topology      Primitive type
     * @param startVertex   First vertex index
     * @param vertexCount   Number of vertices
     */
    virtual void DrawPrimitives(PrimitiveTopology topology,
                                uint32_t startVertex,
                                uint32_t vertexCount) = 0;

    /*
     * Draw indexed primitives from bound buffers.
     *
     * @param topology      Primitive type
     * @param startIndex    First index
     * @param indexCount    Number of indices
     * @param baseVertex    Value added to each index
     */
    virtual void DrawIndexedPrimitives(PrimitiveTopology topology,
                                       uint32_t startIndex,
                                       uint32_t indexCount,
                                       int32_t baseVertex = 0) = 0;

    //=========================================================================
    // Fog (legacy support - can be no-op in DX12 with shaders)
    //=========================================================================

    /*
     * Enable or disable fog.
     */
    virtual void SetFogEnabled(bool enable) = 0;

    /*
     * Set fog color.
     */
    virtual void SetFogColor(RenderColorValue color) = 0;

    /*
     * Set fog parameters.
     *
     * @param start         Fog start distance
     * @param end           Fog end distance
     */
    virtual void SetFogRange(float start, float end) = 0;

    //=========================================================================
    // Debug / Statistics
    //=========================================================================

    /*
     * Get the name of this backend for debugging.
     */
    virtual const char* GetBackendName() const = 0;

    /*
     * Get draw call statistics for the current frame.
     *
     * @param outDrawCalls  Number of draw calls
     * @param outTriangles  Number of triangles rendered
     */
    virtual void GetFrameStats(uint32_t& outDrawCalls, uint32_t& outTriangles) const = 0;
};

//=============================================================================
// Backend Factory Functions
//=============================================================================

/*
 * Create the DirectX 9 backend.
 * Returns nullptr if DX9 is not available.
 */
IRenderBackend* CreateDX9Backend();

/*
 * Create the DirectX 12 backend.
 * Returns nullptr if DX12 is not available (future implementation).
 */
IRenderBackend* CreateDX12Backend();

/*
 * Create the best available backend for the system.
 * Prefers DX12, falls back to DX9.
 */
IRenderBackend* CreateBestBackend();
