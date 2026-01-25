/*
 * DX9Backend.cpp
 *
 * DirectX 9 implementation of IRenderBackend.
 *
 * NOTE: This backend can operate in two modes:
 * 1. Shared mode: Uses DeviceManager's device (preferred)
 * 2. Standalone mode: Creates its own device (legacy fallback)
 */
#include "pch.h"
#include "DX9Backend.h"
#include "DeviceManager.h"
#include <cstring>

// Link D3D9 library
#pragma comment(lib, "d3d9.lib")

//=============================================================================
// Constructor / Destructor
//=============================================================================

DX9Backend::DX9Backend()
    : m_pD3D(nullptr)
    , m_pDevice(nullptr)
    , m_hwnd(nullptr)
    , m_initialized(false)
    , m_inScene(false)
    , m_useSharedDevice(false)
    , m_nextHandle(1)
    , m_currentPipelineState(PipelineStateHandle::Invalid())
    , m_currentVertexBuffer(VertexBufferHandle::Invalid())
    , m_currentIndexBuffer(IndexBufferHandle::Invalid())
    , m_frameDrawCalls(0)
    , m_frameTriangles(0)
{
    memset(&m_presentParams, 0, sizeof(m_presentParams));
    memset(&m_caps, 0, sizeof(m_caps));
    memset(&m_d3dCaps, 0, sizeof(m_d3dCaps));
    memset(m_currentTextures, 0, sizeof(m_currentTextures));
    strcpy_s(m_caps.apiName, "DirectX 9");
}

DX9Backend::~DX9Backend()
{
    Shutdown();
}

//=============================================================================
// Lifecycle
//=============================================================================

bool DX9Backend::Initialize(HWND hwnd, uint32_t width, uint32_t height, bool windowed)
{
    if (m_initialized)
        return true;

    m_hwnd = hwnd;

    /*
     * Check if DeviceManager is already initialized.
     * If so, use its device instead of creating our own.
     * This prevents duplicate device ownership.
     */
    if (DeviceManager::Get().IsInitialized())
    {
        m_pD3D = DeviceManager::Get().GetD3D();
        m_pDevice = DeviceManager::Get().GetDevice();
        m_useSharedDevice = true;

        if (m_pD3D && m_pDevice)
        {
            // Copy present params from DeviceManager
            memcpy(&m_presentParams, &DeviceManager::Get().GetPresentParams(), sizeof(m_presentParams));
            
            // Get adapter info
            const DeviceCaps& devCaps = DeviceManager::Get().GetCaps();
            strncpy_s(m_caps.adapterName, devCaps.adapterName, sizeof(m_caps.adapterName) - 1);
            
            // Get device capabilities
            m_pDevice->GetDeviceCaps(&m_d3dCaps);
            
            // Fill capabilities structure
            m_caps.maxTextureWidth = m_d3dCaps.MaxTextureWidth;
            m_caps.maxTextureHeight = m_d3dCaps.MaxTextureHeight;
            m_caps.maxAnisotropy = m_d3dCaps.MaxAnisotropy;
            m_caps.supportsNPOT = (m_d3dCaps.TextureCaps & D3DPTEXTURECAPS_POW2) == 0;
            m_caps.supportsDXT = true;
            m_caps.supportsHardwareTL = (m_d3dCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) != 0;

            m_initialized = true;
            return true;
        }
    }

    /*
     * Fallback: Create our own device (standalone mode)
     * This path is used when Renderer::Initialize() is called
     * before DeviceManager is initialized.
     */
    m_useSharedDevice = false;

    m_hwnd = hwnd;

    // Create Direct3D9 object
    m_pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (!m_pD3D)
        return false;

    // Get adapter info
    D3DADAPTER_IDENTIFIER9 adapterInfo;
    if (SUCCEEDED(m_pD3D->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &adapterInfo)))
    {
        strncpy_s(m_caps.adapterName, adapterInfo.Description, sizeof(m_caps.adapterName) - 1);
    }

    // Setup present parameters
    m_presentParams.Windowed = windowed ? TRUE : FALSE;
    m_presentParams.SwapEffect = D3DSWAPEFFECT_DISCARD;
    m_presentParams.BackBufferFormat = windowed ? D3DFMT_UNKNOWN : D3DFMT_X8R8G8B8;
    m_presentParams.BackBufferWidth = width;
    m_presentParams.BackBufferHeight = height;
    m_presentParams.BackBufferCount = 1;
    m_presentParams.EnableAutoDepthStencil = TRUE;
    m_presentParams.AutoDepthStencilFormat = D3DFMT_D24S8;
    m_presentParams.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    m_presentParams.hDeviceWindow = hwnd;

    // Try hardware vertex processing first
    HRESULT hr = m_pD3D->CreateDevice(
        D3DADAPTER_DEFAULT,
        D3DDEVTYPE_HAL,
        hwnd,
        D3DCREATE_HARDWARE_VERTEXPROCESSING,
        &m_presentParams,
        &m_pDevice
    );

    if (FAILED(hr))
    {
        // Fall back to software vertex processing
        hr = m_pD3D->CreateDevice(
            D3DADAPTER_DEFAULT,
            D3DDEVTYPE_HAL,
            hwnd,
            D3DCREATE_SOFTWARE_VERTEXPROCESSING,
            &m_presentParams,
            &m_pDevice
        );
    }

    if (FAILED(hr))
    {
        m_pD3D->Release();
        m_pD3D = nullptr;
        return false;
    }

    // Get device capabilities
    m_pDevice->GetDeviceCaps(&m_d3dCaps);

    // Fill capabilities structure
    m_caps.maxTextureWidth = m_d3dCaps.MaxTextureWidth;
    m_caps.maxTextureHeight = m_d3dCaps.MaxTextureHeight;
    m_caps.maxAnisotropy = m_d3dCaps.MaxAnisotropy;
    m_caps.supportsNPOT = (m_d3dCaps.TextureCaps & D3DPTEXTURECAPS_POW2) == 0;
    m_caps.supportsDXT = true; // Assume DXT support
    m_caps.supportsHardwareTL = (m_d3dCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) != 0;

    // Set default render states
    m_pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    m_pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    m_pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    m_pDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);

    // Set default texture states
    m_pDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    m_pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
    m_pDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
    m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
    m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);

    // Set default sampler states
    m_pDevice->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
    m_pDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
    m_pDevice->SetSamplerState(0, D3DSAMP_MIPFILTER, D3DTEXF_LINEAR);
    m_pDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
    m_pDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);

    // Set FVF for transformed vertices
    m_pDevice->SetFVF(DX9_FVF_TLVERTEX);

    m_initialized = true;
    return true;
}

void DX9Backend::Shutdown()
{
    if (!m_initialized)
        return;

    // Release all textures
    for (auto& pair : m_textures)
    {
        if (pair.second.pTexture)
            pair.second.pTexture->Release();
    }
    m_textures.clear();

    // Release all vertex buffers
    for (auto& pair : m_vertexBuffers)
    {
        if (pair.second.pBuffer)
            pair.second.pBuffer->Release();
    }
    m_vertexBuffers.clear();

    // Release all index buffers
    for (auto& pair : m_indexBuffers)
    {
        if (pair.second.pBuffer)
            pair.second.pBuffer->Release();
    }
    m_indexBuffers.clear();

    m_pipelineStates.clear();

    /*
     * Only release device/D3D if we created them ourselves.
     * If using shared device from DeviceManager, just clear pointers.
     */
    if (!m_useSharedDevice)
    {
        if (m_pDevice)
        {
            m_pDevice->Release();
            m_pDevice = nullptr;
        }

        if (m_pD3D)
        {
            m_pD3D->Release();
            m_pD3D = nullptr;
        }
    }
    else
    {
        // Just clear pointers - DeviceManager owns these
        m_pDevice = nullptr;
        m_pD3D = nullptr;
    }

    m_initialized = false;
}

const BackendCaps& DX9Backend::GetCaps() const
{
    return m_caps;
}

bool DX9Backend::Resize(uint32_t width, uint32_t height)
{
    if (!m_initialized || !m_pDevice)
        return false;

    m_presentParams.BackBufferWidth = width;
    m_presentParams.BackBufferHeight = height;

    HRESULT hr = m_pDevice->Reset(&m_presentParams);
    return SUCCEEDED(hr);
}

bool DX9Backend::CheckDeviceState(bool hasFocus)
{
    if (!m_initialized || !m_pDevice)
        return false;

    HRESULT hr = m_pDevice->TestCooperativeLevel();

    if (hr == D3DERR_DEVICELOST)
    {
        // Device is lost, can't do anything yet
        return false;
    }
    else if (hr == D3DERR_DEVICENOTRESET)
    {
        // Device is ready to be reset
        hr = m_pDevice->Reset(&m_presentParams);
        return SUCCEEDED(hr);
    }

    return true;
}

//=============================================================================
// Frame Management
//=============================================================================

void DX9Backend::BeginFrame()
{
    if (!m_initialized || !m_pDevice || m_inScene)
        return;

    m_frameDrawCalls = 0;
    m_frameTriangles = 0;

    m_pDevice->BeginScene();
    m_inScene = true;
}

void DX9Backend::EndFrame()
{
    if (!m_initialized || !m_pDevice || !m_inScene)
        return;

    m_pDevice->EndScene();
    m_inScene = false;
}

void DX9Backend::Present(bool vsync)
{
    if (!m_initialized || !m_pDevice)
        return;

    m_pDevice->Present(nullptr, nullptr, nullptr, nullptr);
}

void DX9Backend::Clear(bool clearColor, bool clearDepth, RenderColorValue color, float depth)
{
    if (!m_initialized || !m_pDevice)
        return;

    DWORD flags = 0;
    if (clearColor) flags |= D3DCLEAR_TARGET;
    if (clearDepth) flags |= D3DCLEAR_ZBUFFER;

    m_pDevice->Clear(0, nullptr, flags, color, depth, 0);
}

//=============================================================================
// Resource Creation / Destruction
//=============================================================================

TextureHandle DX9Backend::CreateTexture(const TextureDesc& desc)
{
    if (!m_initialized || !m_pDevice)
        return TextureHandle::Invalid();

    IDirect3DTexture9* pTexture = nullptr;
    D3DFORMAT format = ToD3DFormat(desc.format);
    DWORD usage = 0;
    D3DPOOL pool = D3DPOOL_MANAGED;

    if (HasFlag(desc.usage, TextureUsage::Dynamic))
    {
        usage |= D3DUSAGE_DYNAMIC;
        pool = D3DPOOL_DEFAULT;
    }
    if (HasFlag(desc.usage, TextureUsage::RenderTarget))
    {
        usage |= D3DUSAGE_RENDERTARGET;
        pool = D3DPOOL_DEFAULT;
    }

    HRESULT hr = m_pDevice->CreateTexture(
        desc.width, desc.height,
        desc.mipLevels,
        usage,
        format,
        pool,
        &pTexture,
        nullptr
    );

    if (FAILED(hr))
        return TextureHandle::Invalid();

    // Upload initial data if provided
    if (desc.initialData && pTexture)
    {
        D3DLOCKED_RECT lockedRect;
        hr = pTexture->LockRect(0, &lockedRect, nullptr, 0);
        if (SUCCEEDED(hr))
        {
            const uint8_t* srcData = static_cast<const uint8_t*>(desc.initialData);
            uint8_t* destData = static_cast<uint8_t*>(lockedRect.pBits);
            uint32_t srcPitch = desc.initialDataPitch ? desc.initialDataPitch : desc.width * 4;

            for (uint32_t y = 0; y < desc.height; ++y)
            {
                memcpy(destData, srcData, srcPitch);
                srcData += srcPitch;
                destData += lockedRect.Pitch;
            }
            pTexture->UnlockRect(0);
        }
    }

    uint32_t handle = GenerateHandle();
    DX9TextureData data;
    data.pTexture = pTexture;
    data.desc = desc;
    data.isValid = true;
    m_textures[handle] = data;

    return { handle };
}

void DX9Backend::DestroyTexture(TextureHandle handle)
{
    auto it = m_textures.find(handle.id);
    if (it != m_textures.end())
    {
        if (it->second.pTexture)
            it->second.pTexture->Release();
        m_textures.erase(it);
    }
}

bool DX9Backend::UpdateTexture(TextureHandle handle, const void* data, uint32_t pitch, uint32_t mipLevel)
{
    auto it = m_textures.find(handle.id);
    if (it == m_textures.end() || !it->second.pTexture)
        return false;

    D3DLOCKED_RECT lockedRect;
    HRESULT hr = it->second.pTexture->LockRect(mipLevel, &lockedRect, nullptr, D3DLOCK_DISCARD);
    if (FAILED(hr))
        return false;

    const uint8_t* srcData = static_cast<const uint8_t*>(data);
    uint8_t* destData = static_cast<uint8_t*>(lockedRect.pBits);
    uint32_t height = it->second.desc.height >> mipLevel;
    if (height == 0) height = 1;

    for (uint32_t y = 0; y < height; ++y)
    {
        memcpy(destData, srcData, pitch);
        srcData += pitch;
        destData += lockedRect.Pitch;
    }

    it->second.pTexture->UnlockRect(mipLevel);
    return true;
}

VertexBufferHandle DX9Backend::CreateVertexBuffer(const BufferDesc& desc)
{
    if (!m_initialized || !m_pDevice)
        return VertexBufferHandle::Invalid();

    IDirect3DVertexBuffer9* pBuffer = nullptr;
    DWORD usage = desc.dynamic ? D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY : D3DUSAGE_WRITEONLY;
    D3DPOOL pool = desc.dynamic ? D3DPOOL_DEFAULT : D3DPOOL_MANAGED;

    HRESULT hr = m_pDevice->CreateVertexBuffer(
        desc.sizeBytes,
        usage,
        DX9_FVF_TLVERTEX,
        pool,
        &pBuffer,
        nullptr
    );

    if (FAILED(hr))
        return VertexBufferHandle::Invalid();

    // Upload initial data if provided
    if (desc.initialData && pBuffer)
    {
        void* pData = nullptr;
        hr = pBuffer->Lock(0, desc.sizeBytes, &pData, desc.dynamic ? D3DLOCK_DISCARD : 0);
        if (SUCCEEDED(hr))
        {
            memcpy(pData, desc.initialData, desc.sizeBytes);
            pBuffer->Unlock();
        }
    }

    uint32_t handle = GenerateHandle();
    DX9VertexBufferData data;
    data.pBuffer = pBuffer;
    data.desc = desc;
    data.isValid = true;
    m_vertexBuffers[handle] = data;

    return { handle };
}

void DX9Backend::DestroyVertexBuffer(VertexBufferHandle handle)
{
    auto it = m_vertexBuffers.find(handle.id);
    if (it != m_vertexBuffers.end())
    {
        if (it->second.pBuffer)
            it->second.pBuffer->Release();
        m_vertexBuffers.erase(it);
    }
}

bool DX9Backend::UpdateVertexBuffer(VertexBufferHandle handle, const void* data,
                                    uint32_t sizeBytes, uint32_t offsetBytes)
{
    auto it = m_vertexBuffers.find(handle.id);
    if (it == m_vertexBuffers.end() || !it->second.pBuffer)
        return false;

    void* pData = nullptr;
    DWORD flags = it->second.desc.dynamic ? D3DLOCK_DISCARD : 0;
    HRESULT hr = it->second.pBuffer->Lock(offsetBytes, sizeBytes, &pData, flags);
    if (FAILED(hr))
        return false;

    memcpy(pData, data, sizeBytes);
    it->second.pBuffer->Unlock();
    return true;
}

IndexBufferHandle DX9Backend::CreateIndexBuffer(const BufferDesc& desc, bool use32Bit)
{
    if (!m_initialized || !m_pDevice)
        return IndexBufferHandle::Invalid();

    IDirect3DIndexBuffer9* pBuffer = nullptr;
    DWORD usage = desc.dynamic ? D3DUSAGE_DYNAMIC | D3DUSAGE_WRITEONLY : D3DUSAGE_WRITEONLY;
    D3DPOOL pool = desc.dynamic ? D3DPOOL_DEFAULT : D3DPOOL_MANAGED;
    D3DFORMAT format = use32Bit ? D3DFMT_INDEX32 : D3DFMT_INDEX16;

    HRESULT hr = m_pDevice->CreateIndexBuffer(
        desc.sizeBytes,
        usage,
        format,
        pool,
        &pBuffer,
        nullptr
    );

    if (FAILED(hr))
        return IndexBufferHandle::Invalid();

    // Upload initial data if provided
    if (desc.initialData && pBuffer)
    {
        void* pData = nullptr;
        hr = pBuffer->Lock(0, desc.sizeBytes, &pData, desc.dynamic ? D3DLOCK_DISCARD : 0);
        if (SUCCEEDED(hr))
        {
            memcpy(pData, desc.initialData, desc.sizeBytes);
            pBuffer->Unlock();
        }
    }

    uint32_t handle = GenerateHandle();
    DX9IndexBufferData data;
    data.pBuffer = pBuffer;
    data.desc = desc;
    data.use32Bit = use32Bit;
    data.isValid = true;
    m_indexBuffers[handle] = data;

    return { handle };
}

void DX9Backend::DestroyIndexBuffer(IndexBufferHandle handle)
{
    auto it = m_indexBuffers.find(handle.id);
    if (it != m_indexBuffers.end())
    {
        if (it->second.pBuffer)
            it->second.pBuffer->Release();
        m_indexBuffers.erase(it);
    }
}

PipelineStateHandle DX9Backend::GetOrCreatePipelineState(const PipelineStateDesc& desc)
{
    // Search for existing matching state
    for (size_t i = 0; i < m_pipelineStates.size(); ++i)
    {
        if (memcmp(&m_pipelineStates[i].desc, &desc, sizeof(PipelineStateDesc)) == 0)
        {
            return { static_cast<uint32_t>(i + 1) };
        }
    }

    // Create new state
    DX9PipelineStateData data;
    data.desc = desc;
    data.isValid = true;
    m_pipelineStates.push_back(data);

    return { static_cast<uint32_t>(m_pipelineStates.size()) };
}

//=============================================================================
// State Binding
//=============================================================================

void DX9Backend::SetPipelineState(PipelineStateHandle handle)
{
    if (!m_initialized || !m_pDevice)
        return;

    if (handle.id == 0 || handle.id > m_pipelineStates.size())
        return;

    if (m_currentPipelineState == handle)
        return;

    ApplyPipelineState(m_pipelineStates[handle.id - 1].desc);
    m_currentPipelineState = handle;
}

void DX9Backend::ApplyPipelineState(const PipelineStateDesc& desc)
{
    // Blend state
    m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, desc.blendEnable ? TRUE : FALSE);
    if (desc.blendEnable)
    {
        m_pDevice->SetRenderState(D3DRS_SRCBLEND, ToD3DBlend(desc.srcBlend));
        m_pDevice->SetRenderState(D3DRS_DESTBLEND, ToD3DBlend(desc.destBlend));
        m_pDevice->SetRenderState(D3DRS_BLENDOP, ToD3DBlendOp(desc.blendOp));
        m_pDevice->SetRenderState(D3DRS_SRCBLENDALPHA, ToD3DBlend(desc.srcBlendAlpha));
        m_pDevice->SetRenderState(D3DRS_DESTBLENDALPHA, ToD3DBlend(desc.destBlendAlpha));
        m_pDevice->SetRenderState(D3DRS_BLENDOPALPHA, ToD3DBlendOp(desc.blendOpAlpha));
    }

    // Depth state
    m_pDevice->SetRenderState(D3DRS_ZENABLE, desc.depthEnable ? D3DZB_TRUE : D3DZB_FALSE);
    m_pDevice->SetRenderState(D3DRS_ZWRITEENABLE, desc.depthWriteEnable ? TRUE : FALSE);
    m_pDevice->SetRenderState(D3DRS_ZFUNC, ToD3DCmpFunc(desc.depthFunc));

    // Rasterizer state
    m_pDevice->SetRenderState(D3DRS_CULLMODE, ToD3DCull(desc.cullMode));
    m_pDevice->SetRenderState(D3DRS_FILLMODE, ToD3DFill(desc.fillMode));
    m_pDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, desc.scissorEnable ? TRUE : FALSE);

    // Alpha test
    m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, desc.alphaTestEnable ? TRUE : FALSE);
    if (desc.alphaTestEnable)
    {
        m_pDevice->SetRenderState(D3DRS_ALPHAFUNC, ToD3DCmpFunc(desc.alphaFunc));
        m_pDevice->SetRenderState(D3DRS_ALPHAREF, desc.alphaRef);
    }
}

void DX9Backend::BindTexture(uint32_t slot, TextureHandle handle)
{
    if (!m_initialized || !m_pDevice || slot >= 8)
        return;

    if (m_currentTextures[slot] == handle)
        return;

    IDirect3DTexture9* pTexture = nullptr;
    if (handle.IsValid())
    {
        auto it = m_textures.find(handle.id);
        if (it != m_textures.end())
            pTexture = it->second.pTexture;
    }

    m_pDevice->SetTexture(slot, pTexture);
    m_currentTextures[slot] = handle;
}

void DX9Backend::SetSamplerState(uint32_t slot, const SamplerDesc& desc)
{
    if (!m_initialized || !m_pDevice || slot >= 8)
        return;

    D3DTEXTUREFILTERTYPE filter = ToD3DFilter(desc.filter);
    m_pDevice->SetSamplerState(slot, D3DSAMP_MINFILTER, filter);
    m_pDevice->SetSamplerState(slot, D3DSAMP_MAGFILTER, filter);
    m_pDevice->SetSamplerState(slot, D3DSAMP_MIPFILTER,
        desc.filter == FilterMode::Trilinear ? D3DTEXF_LINEAR : D3DTEXF_POINT);
    m_pDevice->SetSamplerState(slot, D3DSAMP_ADDRESSU, ToD3DAddress(desc.addressU));
    m_pDevice->SetSamplerState(slot, D3DSAMP_ADDRESSV, ToD3DAddress(desc.addressV));

    if (desc.filter == FilterMode::Anisotropic && desc.maxAnisotropy > 1)
    {
        m_pDevice->SetSamplerState(slot, D3DSAMP_MAXANISOTROPY, desc.maxAnisotropy);
    }
}

void DX9Backend::SetViewport(const Viewport& viewport)
{
    if (!m_initialized || !m_pDevice)
        return;

    D3DVIEWPORT9 vp;
    vp.X = static_cast<DWORD>(viewport.x);
    vp.Y = static_cast<DWORD>(viewport.y);
    vp.Width = static_cast<DWORD>(viewport.width);
    vp.Height = static_cast<DWORD>(viewport.height);
    vp.MinZ = viewport.minDepth;
    vp.MaxZ = viewport.maxDepth;

    m_pDevice->SetViewport(&vp);
}

void DX9Backend::SetScissorRect(const ScissorRect& rect)
{
    if (!m_initialized || !m_pDevice)
        return;

    RECT r;
    r.left = rect.left;
    r.top = rect.top;
    r.right = rect.right;
    r.bottom = rect.bottom;

    m_pDevice->SetScissorRect(&r);
}

//=============================================================================
// Transforms - DirectXMath XMFLOAT4X4 is compatible with D3DMATRIX layout
//=============================================================================

void DX9Backend::SetWorldMatrix(const XMFLOAT4X4& matrix)
{
    if (!m_initialized || !m_pDevice)
        return;

    // XMFLOAT4X4 and D3DMATRIX have identical memory layout (16 floats, row-major)
    m_pDevice->SetTransform(D3DTS_WORLD, reinterpret_cast<const D3DMATRIX*>(&matrix));
}

void DX9Backend::SetViewMatrix(const XMFLOAT4X4& matrix)
{
    if (!m_initialized || !m_pDevice)
        return;

    m_pDevice->SetTransform(D3DTS_VIEW, reinterpret_cast<const D3DMATRIX*>(&matrix));
}

void DX9Backend::SetProjectionMatrix(const XMFLOAT4X4& matrix)
{
    if (!m_initialized || !m_pDevice)
        return;

    m_pDevice->SetTransform(D3DTS_PROJECTION, reinterpret_cast<const D3DMATRIX*>(&matrix));
}

//=============================================================================
// Drawing - Immediate Mode
//=============================================================================

void DX9Backend::DrawPrimitivesImmediate(PrimitiveTopology topology,
                                         const TransformedVertex* vertices,
                                         uint32_t vertexCount)
{
    if (!m_initialized || !m_pDevice || !m_inScene || !vertices || vertexCount == 0)
        return;

    D3DPRIMITIVETYPE primType = ToD3DPrimitiveType(topology);
    uint32_t primCount = CalculatePrimitiveCount(topology, vertexCount);

    // TransformedVertex matches DX9_FVF_TLVERTEX layout
    m_pDevice->SetFVF(DX9_FVF_TLVERTEX);
    HRESULT hr = m_pDevice->DrawPrimitiveUP(primType, primCount, vertices, sizeof(TransformedVertex));

    if (SUCCEEDED(hr))
    {
        m_frameDrawCalls++;
        m_frameTriangles += primCount;
    }
}

void DX9Backend::DrawIndexedPrimitivesImmediate(PrimitiveTopology topology,
                                                const TransformedVertex* vertices,
                                                uint32_t vertexCount,
                                                const uint16_t* indices,
                                                uint32_t indexCount)
{
    if (!m_initialized || !m_pDevice || !m_inScene || !vertices || !indices)
        return;

    D3DPRIMITIVETYPE primType = ToD3DPrimitiveType(topology);
    uint32_t primCount = CalculatePrimitiveCount(topology, indexCount);

    m_pDevice->SetFVF(DX9_FVF_TLVERTEX);
    HRESULT hr = m_pDevice->DrawIndexedPrimitiveUP(
        primType, 0, vertexCount, primCount,
        indices, D3DFMT_INDEX16,
        vertices, sizeof(TransformedVertex)
    );

    if (SUCCEEDED(hr))
    {
        m_frameDrawCalls++;
        m_frameTriangles += primCount;
    }
}

void DX9Backend::Draw3DPrimitivesImmediate(PrimitiveTopology topology,
                                           const Vertex3D* vertices,
                                           uint32_t vertexCount)
{
    if (!m_initialized || !m_pDevice || !m_inScene || !vertices || vertexCount == 0)
        return;

    // Define FVF for Vertex3D
    const DWORD fvf3D = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX1;

    D3DPRIMITIVETYPE primType = ToD3DPrimitiveType(topology);
    uint32_t primCount = CalculatePrimitiveCount(topology, vertexCount);

    m_pDevice->SetFVF(fvf3D);
    HRESULT hr = m_pDevice->DrawPrimitiveUP(primType, primCount, vertices, sizeof(Vertex3D));

    if (SUCCEEDED(hr))
    {
        m_frameDrawCalls++;
        m_frameTriangles += primCount;
    }
}

//=============================================================================
// Drawing - Buffered
//=============================================================================

void DX9Backend::SetVertexBuffer(VertexBufferHandle handle, uint32_t stride)
{
    if (!m_initialized || !m_pDevice)
        return;

    IDirect3DVertexBuffer9* pBuffer = nullptr;
    if (handle.IsValid())
    {
        auto it = m_vertexBuffers.find(handle.id);
        if (it != m_vertexBuffers.end())
            pBuffer = it->second.pBuffer;
    }

    m_pDevice->SetStreamSource(0, pBuffer, 0, stride);
    m_currentVertexBuffer = handle;
}

void DX9Backend::SetIndexBuffer(IndexBufferHandle handle)
{
    if (!m_initialized || !m_pDevice)
        return;

    IDirect3DIndexBuffer9* pBuffer = nullptr;
    if (handle.IsValid())
    {
        auto it = m_indexBuffers.find(handle.id);
        if (it != m_indexBuffers.end())
            pBuffer = it->second.pBuffer;
    }

    m_pDevice->SetIndices(pBuffer);
    m_currentIndexBuffer = handle;
}

void DX9Backend::DrawPrimitives(PrimitiveTopology topology,
                                uint32_t startVertex,
                                uint32_t vertexCount)
{
    if (!m_initialized || !m_pDevice || !m_inScene)
        return;

    D3DPRIMITIVETYPE primType = ToD3DPrimitiveType(topology);
    uint32_t primCount = CalculatePrimitiveCount(topology, vertexCount);

    HRESULT hr = m_pDevice->DrawPrimitive(primType, startVertex, primCount);

    if (SUCCEEDED(hr))
    {
        m_frameDrawCalls++;
        m_frameTriangles += primCount;
    }
}

void DX9Backend::DrawIndexedPrimitives(PrimitiveTopology topology,
                                       uint32_t startIndex,
                                       uint32_t indexCount,
                                       int32_t baseVertex)
{
    if (!m_initialized || !m_pDevice || !m_inScene)
        return;

    D3DPRIMITIVETYPE primType = ToD3DPrimitiveType(topology);
    uint32_t primCount = CalculatePrimitiveCount(topology, indexCount);

    // DX9 DrawIndexedPrimitive has different signature
    // Assume we know the vertex count from the bound buffer
    HRESULT hr = m_pDevice->DrawIndexedPrimitive(
        primType,
        baseVertex,
        0,
        0xFFFFFFFF, // MinIndex (use large number, let driver figure it out)
        startIndex,
        primCount
    );

    if (SUCCEEDED(hr))
    {
        m_frameDrawCalls++;
        m_frameTriangles += primCount;
    }
}

//=============================================================================
// Fog
//=============================================================================

void DX9Backend::SetFogEnabled(bool enable)
{
    if (!m_initialized || !m_pDevice)
        return;

    m_pDevice->SetRenderState(D3DRS_FOGENABLE, enable ? TRUE : FALSE);
}

void DX9Backend::SetFogColor(RenderColorValue color)
{
    if (!m_initialized || !m_pDevice)
        return;

    m_pDevice->SetRenderState(D3DRS_FOGCOLOR, color);
}

void DX9Backend::SetFogRange(float start, float end)
{
    if (!m_initialized || !m_pDevice)
        return;

    m_pDevice->SetRenderState(D3DRS_FOGSTART, *reinterpret_cast<DWORD*>(&start));
    m_pDevice->SetRenderState(D3DRS_FOGEND, *reinterpret_cast<DWORD*>(&end));
    m_pDevice->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_LINEAR);
}

//=============================================================================
// Debug / Statistics
//=============================================================================

const char* DX9Backend::GetBackendName() const
{
    return "DirectX 9";
}

void DX9Backend::GetFrameStats(uint32_t& outDrawCalls, uint32_t& outTriangles) const
{
    outDrawCalls = m_frameDrawCalls;
    outTriangles = m_frameTriangles;
}

//=============================================================================
// Format Conversion Helpers
//=============================================================================

D3DFORMAT DX9Backend::ToD3DFormat(TextureFormat format)
{
    switch (format)
    {
    case TextureFormat::R8G8B8A8_UNORM:  return D3DFMT_A8R8G8B8;
    case TextureFormat::B8G8R8A8_UNORM:  return D3DFMT_A8R8G8B8;
    case TextureFormat::R8G8B8X8_UNORM:  return D3DFMT_X8R8G8B8;
    case TextureFormat::B5G6R5_UNORM:    return D3DFMT_R5G6B5;
    case TextureFormat::B5G5R5A1_UNORM:  return D3DFMT_A1R5G5B5;
    case TextureFormat::B4G4R4A4_UNORM:  return D3DFMT_A4R4G4B4;
    case TextureFormat::A8_UNORM:        return D3DFMT_A8;
    case TextureFormat::R8_UNORM:        return D3DFMT_L8;
    case TextureFormat::DXT1:            return D3DFMT_DXT1;
    case TextureFormat::DXT3:            return D3DFMT_DXT3;
    case TextureFormat::DXT5:            return D3DFMT_DXT5;
    case TextureFormat::D24S8:           return D3DFMT_D24S8;
    default:                             return D3DFMT_A8R8G8B8;
    }
}

D3DPRIMITIVETYPE DX9Backend::ToD3DPrimitiveType(PrimitiveTopology topology)
{
    switch (topology)
    {
    case PrimitiveTopology::PointList:      return D3DPT_POINTLIST;
    case PrimitiveTopology::LineList:       return D3DPT_LINELIST;
    case PrimitiveTopology::LineStrip:      return D3DPT_LINESTRIP;
    case PrimitiveTopology::TriangleList:   return D3DPT_TRIANGLELIST;
    case PrimitiveTopology::TriangleStrip:  return D3DPT_TRIANGLESTRIP;
    case PrimitiveTopology::TriangleFan:    return D3DPT_TRIANGLEFAN;
    default:                                return D3DPT_TRIANGLELIST;
    }
}

D3DCMPFUNC DX9Backend::ToD3DCmpFunc(CompareFunc func)
{
    switch (func)
    {
    case CompareFunc::Never:        return D3DCMP_NEVER;
    case CompareFunc::Less:         return D3DCMP_LESS;
    case CompareFunc::Equal:        return D3DCMP_EQUAL;
    case CompareFunc::LessEqual:    return D3DCMP_LESSEQUAL;
    case CompareFunc::Greater:      return D3DCMP_GREATER;
    case CompareFunc::NotEqual:     return D3DCMP_NOTEQUAL;
    case CompareFunc::GreaterEqual: return D3DCMP_GREATEREQUAL;
    case CompareFunc::Always:       return D3DCMP_ALWAYS;
    default:                        return D3DCMP_LESSEQUAL;
    }
}

D3DBLEND DX9Backend::ToD3DBlend(BlendFactor factor)
{
    switch (factor)
    {
    case BlendFactor::Zero:         return D3DBLEND_ZERO;
    case BlendFactor::One:          return D3DBLEND_ONE;
    case BlendFactor::SrcColor:     return D3DBLEND_SRCCOLOR;
    case BlendFactor::InvSrcColor:  return D3DBLEND_INVSRCCOLOR;
    case BlendFactor::SrcAlpha:     return D3DBLEND_SRCALPHA;
    case BlendFactor::InvSrcAlpha:  return D3DBLEND_INVSRCALPHA;
    case BlendFactor::DestColor:    return D3DBLEND_DESTCOLOR;
    case BlendFactor::InvDestColor: return D3DBLEND_INVDESTCOLOR;
    case BlendFactor::DestAlpha:    return D3DBLEND_DESTALPHA;
    case BlendFactor::InvDestAlpha: return D3DBLEND_INVDESTALPHA;
    default:                        return D3DBLEND_ONE;
    }
}

D3DBLENDOP DX9Backend::ToD3DBlendOp(BlendOp op)
{
    switch (op)
    {
    case BlendOp::Add:         return D3DBLENDOP_ADD;
    case BlendOp::Subtract:    return D3DBLENDOP_SUBTRACT;
    case BlendOp::RevSubtract: return D3DBLENDOP_REVSUBTRACT;
    case BlendOp::Min:         return D3DBLENDOP_MIN;
    case BlendOp::Max:         return D3DBLENDOP_MAX;
    default:                   return D3DBLENDOP_ADD;
    }
}

D3DCULL DX9Backend::ToD3DCull(CullMode mode)
{
    switch (mode)
    {
    case CullMode::None:  return D3DCULL_NONE;
    case CullMode::Front: return D3DCULL_CW;
    case CullMode::Back:  return D3DCULL_CCW;
    default:              return D3DCULL_NONE;
    }
}

D3DFILLMODE DX9Backend::ToD3DFill(FillMode mode)
{
    switch (mode)
    {
    case FillMode::Solid:     return D3DFILL_SOLID;
    case FillMode::Wireframe: return D3DFILL_WIREFRAME;
    default:                  return D3DFILL_SOLID;
    }
}

D3DTEXTUREFILTERTYPE DX9Backend::ToD3DFilter(FilterMode mode)
{
    switch (mode)
    {
    case FilterMode::Point:       return D3DTEXF_POINT;
    case FilterMode::Bilinear:    return D3DTEXF_LINEAR;
    case FilterMode::Trilinear:   return D3DTEXF_LINEAR;
    case FilterMode::Anisotropic: return D3DTEXF_ANISOTROPIC;
    default:                      return D3DTEXF_LINEAR;
    }
}

D3DTEXTUREADDRESS DX9Backend::ToD3DAddress(AddressMode mode)
{
    switch (mode)
    {
    case AddressMode::Wrap:   return D3DTADDRESS_WRAP;
    case AddressMode::Clamp:  return D3DTADDRESS_CLAMP;
    case AddressMode::Mirror: return D3DTADDRESS_MIRROR;
    case AddressMode::Border: return D3DTADDRESS_BORDER;
    default:                  return D3DTADDRESS_WRAP;
    }
}

uint32_t DX9Backend::GenerateHandle()
{
    return m_nextHandle++;
}

uint32_t DX9Backend::CalculatePrimitiveCount(PrimitiveTopology topology, uint32_t vertexOrIndexCount)
{
    switch (topology)
    {
    case PrimitiveTopology::PointList:      return vertexOrIndexCount;
    case PrimitiveTopology::LineList:       return vertexOrIndexCount / 2;
    case PrimitiveTopology::LineStrip:      return vertexOrIndexCount > 1 ? vertexOrIndexCount - 1 : 0;
    case PrimitiveTopology::TriangleList:   return vertexOrIndexCount / 3;
    case PrimitiveTopology::TriangleStrip:  return vertexOrIndexCount > 2 ? vertexOrIndexCount - 2 : 0;
    case PrimitiveTopology::TriangleFan:    return vertexOrIndexCount > 2 ? vertexOrIndexCount - 2 : 0;
    default:                                return 0;
    }
}

//=============================================================================
// Factory Functions
//=============================================================================

// DX12 backend stub (not implemented yet)
IRenderBackend* CreateDX12Backend()
{
    // TODO: Implement DX12 backend
    return nullptr;
}

IRenderBackend* CreateBestBackend()
{
    // Try DX12 first (when implemented)
    IRenderBackend* backend = CreateDX12Backend();
    if (backend)
        return backend;

    // Fall back to DX9
    return CreateDX9Backend();
}
