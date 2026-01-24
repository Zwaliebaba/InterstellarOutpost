/*
 * RenderHandles.h
 *
 * Opaque handle types for renderer resources.
 * These handles are API-agnostic and hide the underlying graphics API details.
 *
 * Part of the DX12 migration preparation - no D3D types exposed.
 *
 * Usage:
 *   TextureHandle tex = backend->CreateTexture(desc);
 *   backend->BindTexture(0, tex);
 *   // ... render ...
 *   backend->DestroyTexture(tex);
 */
#pragma once

#include <cstdint>

//=============================================================================
// Opaque Resource Handles
//=============================================================================

/*
 * Handle type for textures.
 * Internally maps to IDirect3DTexture9 (DX9) or ID3D12Resource (DX12).
 */
struct TextureHandle
{
    uint32_t id;

    bool IsValid() const { return id != 0; }
    static TextureHandle Invalid() { return { 0 }; }

    bool operator==(const TextureHandle& other) const { return id == other.id; }
    bool operator!=(const TextureHandle& other) const { return id != other.id; }
};

/*
 * Handle type for vertex buffers.
 * Internally maps to IDirect3DVertexBuffer9 (DX9) or ID3D12Resource (DX12).
 */
struct VertexBufferHandle
{
    uint32_t id;

    bool IsValid() const { return id != 0; }
    static VertexBufferHandle Invalid() { return { 0 }; }

    bool operator==(const VertexBufferHandle& other) const { return id == other.id; }
    bool operator!=(const VertexBufferHandle& other) const { return id != other.id; }
};

/*
 * Handle type for index buffers.
 * Internally maps to IDirect3DIndexBuffer9 (DX9) or ID3D12Resource (DX12).
 */
struct IndexBufferHandle
{
    uint32_t id;

    bool IsValid() const { return id != 0; }
    static IndexBufferHandle Invalid() { return { 0 }; }

    bool operator==(const IndexBufferHandle& other) const { return id == other.id; }
    bool operator!=(const IndexBufferHandle& other) const { return id != other.id; }
};

/*
 * Handle type for pipeline states (combined render state).
 * Maps to D3D9 render state group or D3D12 PSO.
 */
struct PipelineStateHandle
{
    uint32_t id;

    bool IsValid() const { return id != 0; }
    static PipelineStateHandle Invalid() { return { 0 }; }

    bool operator==(const PipelineStateHandle& other) const { return id == other.id; }
    bool operator!=(const PipelineStateHandle& other) const { return id != other.id; }
};

//=============================================================================
// Resource Descriptors (API-agnostic creation parameters)
//=============================================================================

/*
 * Texture format enumeration.
 * Maps to DXGI_FORMAT for DX12 or D3DFORMAT for DX9.
 */
enum class TextureFormat
{
    Unknown,
    R8G8B8A8_UNORM,     // 32-bit RGBA
    B8G8R8A8_UNORM,     // 32-bit BGRA (common for DX9)
    R8G8B8X8_UNORM,     // 32-bit RGB, alpha ignored
    B5G6R5_UNORM,       // 16-bit RGB
    B5G5R5A1_UNORM,     // 16-bit RGBA
    B4G4R4A4_UNORM,     // 16-bit RGBA
    A8_UNORM,           // 8-bit alpha only
    R8_UNORM,           // 8-bit grayscale
    DXT1,               // BC1 compressed
    DXT3,               // BC2 compressed
    DXT5,               // BC3 compressed
    D24S8               // Depth-stencil
};

/*
 * Texture usage flags.
 */
enum class TextureUsage : uint32_t
{
    Default     = 0,
    RenderTarget = 1 << 0,
    DepthStencil = 1 << 1,
    Dynamic     = 1 << 2,   // CPU write access
    Staging     = 1 << 3    // CPU read/write
};

inline TextureUsage operator|(TextureUsage a, TextureUsage b)
{
    return static_cast<TextureUsage>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
}

inline bool HasFlag(TextureUsage flags, TextureUsage flag)
{
    return (static_cast<uint32_t>(flags) & static_cast<uint32_t>(flag)) != 0;
}

/*
 * Texture creation descriptor.
 */
struct TextureDesc
{
    uint32_t width;
    uint32_t height;
    uint32_t mipLevels;     // 0 = full mip chain, 1 = no mipmaps
    TextureFormat format;
    TextureUsage usage;
    const void* initialData;
    uint32_t initialDataPitch;  // Bytes per row for initialData

    TextureDesc()
        : width(0), height(0), mipLevels(1)
        , format(TextureFormat::R8G8B8A8_UNORM)
        , usage(TextureUsage::Default)
        , initialData(nullptr), initialDataPitch(0)
    {}
};

/*
 * Vertex element semantic.
 */
enum class VertexSemantic
{
    Position,
    Normal,
    Color,
    TexCoord0,
    TexCoord1
};

/*
 * Vertex element format.
 */
enum class VertexElementFormat
{
    Float1,
    Float2,
    Float3,
    Float4,
    Color32,    // 32-bit ARGB color
    UByte4,
    Short2,
    Short4
};

/*
 * Single vertex element descriptor.
 */
struct VertexElement
{
    VertexSemantic semantic;
    VertexElementFormat format;
    uint32_t offset;        // Byte offset within vertex
};

/*
 * Vertex layout descriptor (up to 8 elements).
 */
struct VertexLayoutDesc
{
    VertexElement elements[8];
    uint32_t elementCount;
    uint32_t stride;        // Total vertex size in bytes
};

/*
 * Buffer creation descriptor.
 */
struct BufferDesc
{
    uint32_t sizeBytes;
    bool dynamic;           // Allow CPU updates
    const void* initialData;

    BufferDesc()
        : sizeBytes(0), dynamic(false), initialData(nullptr)
    {}
};

/*
 * Primitive topology for draw calls.
 */
enum class PrimitiveTopology
{
    PointList,
    LineList,
    LineStrip,
    TriangleList,
    TriangleStrip,
    TriangleFan
};

/*
 * Filter mode for texture sampling.
 */
enum class FilterMode
{
    Point,          // Nearest neighbor
    Bilinear,       // Linear filtering
    Trilinear,      // Linear with mip interpolation
    Anisotropic     // Anisotropic filtering
};

/*
 * Address mode for texture coordinates.
 */
enum class AddressMode
{
    Wrap,
    Clamp,
    Mirror,
    Border
};

/*
 * Sampler state descriptor.
 */
struct SamplerDesc
{
    FilterMode filter;
    AddressMode addressU;
    AddressMode addressV;
    uint32_t maxAnisotropy;

    SamplerDesc()
        : filter(FilterMode::Bilinear)
        , addressU(AddressMode::Wrap)
        , addressV(AddressMode::Wrap)
        , maxAnisotropy(1)
    {}
};

//=============================================================================
// Pipeline State Descriptor
//=============================================================================

/*
 * Comparison function for depth/stencil.
 */
enum class CompareFunc
{
    Never,
    Less,
    Equal,
    LessEqual,
    Greater,
    NotEqual,
    GreaterEqual,
    Always
};

/*
 * Blend factor.
 */
enum class BlendFactor
{
    Zero,
    One,
    SrcColor,
    InvSrcColor,
    SrcAlpha,
    InvSrcAlpha,
    DestColor,
    InvDestColor,
    DestAlpha,
    InvDestAlpha
};

/*
 * Blend operation.
 */
enum class BlendOp
{
    Add,
    Subtract,
    RevSubtract,
    Min,
    Max
};

/*
 * Cull mode.
 */
enum class CullMode
{
    None,
    Front,
    Back
};

/*
 * Fill mode.
 */
enum class FillMode
{
    Solid,
    Wireframe
};

/*
 * Complete pipeline state descriptor.
 * In DX12, this becomes a PSO. In DX9, individual states are set.
 */
struct PipelineStateDesc
{
    // Blend state
    bool blendEnable;
    BlendFactor srcBlend;
    BlendFactor destBlend;
    BlendOp blendOp;
    BlendFactor srcBlendAlpha;
    BlendFactor destBlendAlpha;
    BlendOp blendOpAlpha;

    // Depth state
    bool depthEnable;
    bool depthWriteEnable;
    CompareFunc depthFunc;

    // Rasterizer state
    CullMode cullMode;
    FillMode fillMode;
    bool scissorEnable;

    // Alpha test (DX9 only, emulated in DX12 shader)
    bool alphaTestEnable;
    CompareFunc alphaFunc;
    uint8_t alphaRef;

    PipelineStateDesc()
        : blendEnable(false)
        , srcBlend(BlendFactor::One), destBlend(BlendFactor::Zero)
        , blendOp(BlendOp::Add)
        , srcBlendAlpha(BlendFactor::One), destBlendAlpha(BlendFactor::Zero)
        , blendOpAlpha(BlendOp::Add)
        , depthEnable(true), depthWriteEnable(true)
        , depthFunc(CompareFunc::LessEqual)
        , cullMode(CullMode::Back), fillMode(FillMode::Solid)
        , scissorEnable(false)
        , alphaTestEnable(false), alphaFunc(CompareFunc::Always), alphaRef(0)
    {}
};
