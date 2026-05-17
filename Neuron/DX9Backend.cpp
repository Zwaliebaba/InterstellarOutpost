/*
 * DX9Backend.cpp
 *
 * DirectX 9 implementation of IRenderBackend.
 * Owns the D3D9 device used by Renderer.
 */
#include "pch.h"
#include "DX9Backend.h"
#include "pieState.h"
#include <bit>
#include <cstring>
#include <algorithm>

// Link D3D9 library
#pragma comment(lib, "d3d9.lib")

//=============================================================================
// Constructor / Destructor
//=============================================================================

DX9Backend::DX9Backend()
    : m_hwnd(nullptr)
    , m_initialized(false)
    , m_deviceState(DX9DeviceState::Shutdown)
    , m_screenWidth(640)
    , m_screenHeight(480)
    , m_windowed(true)
    , m_nextHandle(1)
    , m_currentPipelineState(PipelineStateHandle::Invalid())
    , m_currentVertexBuffer(VertexBufferHandle::Invalid())
    , m_currentIndexBuffer(IndexBufferHandle::Invalid())
    , m_currentFVF(DX9_FVF_TLVERTEX)
    , m_fogEnabled(false)
    , m_fogColor(0x00000000)
    , m_fogStart(14000.0f)
    , m_fogEnd(56000.0f)
    , m_frameDrawCalls(0)
    , m_frameTriangles(0)
    , m_sceneActive(false)
{
    memset(&m_presentParams, 0, sizeof(m_presentParams));
    memset(&m_caps, 0, sizeof(m_caps));
    memset(&m_d3dCaps, 0, sizeof(m_d3dCaps));
    memset(m_currentTextures, 0, sizeof(m_currentTextures));
    memset(m_samplerStateValid, 0, sizeof(m_samplerStateValid));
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
    {
        DebugTrace("DX9Backend: Already initialized\n");
        return true;
    }

    if (!hwnd)
    {
        Fatal("DX9Backend: Invalid window handle");
        return false;
    }

    m_hwnd = hwnd;
    m_screenWidth = width;
    m_screenHeight = height;
    m_windowed = windowed;

    // Create Direct3D9 object
    IDirect3D9* pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (!pD3D)
    {
        Fatal("DX9Backend: Failed to create Direct3D9 object");
        return false;
    }
    m_pD3D.attach(pD3D);  // Takes ownership without AddRef

    // Get adapter info for capabilities
    D3DADAPTER_IDENTIFIER9 adapterInfo;
    if (SUCCEEDED(m_pD3D->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &adapterInfo)))
    {
        strncpy_s(m_caps.adapterName, adapterInfo.Description, sizeof(m_caps.adapterName) - 1);
        DebugTrace("DX9Backend: Adapter: {}\n", m_caps.adapterName);
    }

    // Setup present parameters and create device
    SetupPresentParams(!windowed, width, height);

    if (!CreateDeviceInternal())
    {
        m_pD3D = nullptr;
        return false;
    }

    // Query full device capabilities
    QueryCapabilities();

    m_initialized = true;
    m_deviceState = DX9DeviceState::OK;

    DebugTrace("DX9Backend: Initialized successfully ({}x{}, {})\n", width, height, windowed ? "windowed" : "fullscreen");

    return true;
}

void DX9Backend::Shutdown()
{
    if (!m_initialized)
        return;

    DebugTrace("DX9Backend: Shutting down\n");

    m_deviceState = DX9DeviceState::Shutdown;
    m_sceneActive = false;

    // Notify observers before shutdown
    NotifyDeviceLost();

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

    // Release surfaces first (they depend on the device)
    ReleaseSurfaces();

    // Release device and D3D object (com_ptr handles Release automatically)
    m_pDevice = nullptr;
    m_pD3D = nullptr;

    m_initialized = false;
    m_hwnd = nullptr;

    DebugTrace("DX9Backend: Shutdown complete\n");
}

const BackendCaps& DX9Backend::GetCaps() const
{
    return m_caps;
}

bool DX9Backend::Resize(uint32_t width, uint32_t height)
{
    if (!m_initialized || !m_pDevice)
        return false;

    m_screenWidth = width;
    m_screenHeight = height;
    m_presentParams.BackBufferWidth = width;
    m_presentParams.BackBufferHeight = height;

    return ResetDevice();
}

bool DX9Backend::CheckDeviceState(bool hasFocus)
{
    if (!m_initialized || !m_pDevice)
        return false;

    HRESULT hr = m_pDevice->TestCooperativeLevel();

    if (hr == D3D_OK)
    {
        if (m_deviceState != DX9DeviceState::OK)
        {
            m_deviceState = DX9DeviceState::OK;
        }
        return true;
    }
    else if (hr == D3DERR_DEVICELOST)
    {
        if (m_deviceState != DX9DeviceState::Lost)
        {
            DebugTrace("DX9Backend: Device lost\n");
            m_deviceState = DX9DeviceState::Lost;
            NotifyDeviceLost();
        }
        return false;
    }
    else if (hr == D3DERR_DEVICENOTRESET)
    {
        if (m_deviceState != DX9DeviceState::NotReset)
        {
            DebugTrace("DX9Backend: Device ready for reset\n");
            m_deviceState = DX9DeviceState::NotReset;
        }
        // Attempt automatic reset
        return ResetDevice();
    }

    return false;
}

//=============================================================================
// Device Management (Internal)
//=============================================================================

bool DX9Backend::CreateDeviceInternal()
{
    if (!m_pD3D)
        return false;

    // Try hardware vertex processing first
    HRESULT hr = m_pD3D->CreateDevice(
        D3DADAPTER_DEFAULT,
        D3DDEVTYPE_HAL,
        m_hwnd,
        D3DCREATE_HARDWARE_VERTEXPROCESSING,
        &m_presentParams,
        m_pDevice.put()
    );

    if (FAILED(hr))
    {
        DebugTrace("DX9Backend: Hardware T&L failed (0x{:x}, trying software\n", hr);

        // Fall back to software vertex processing
        hr = m_pD3D->CreateDevice(
            D3DADAPTER_DEFAULT,
            D3DDEVTYPE_HAL,
            m_hwnd,
            D3DCREATE_SOFTWARE_VERTEXPROCESSING,
            &m_presentParams,
            m_pDevice.put()
        );
    }

    if (FAILED(hr))
    {
        Fatal("DX9Backend: Failed to create D3D9 device (0x{:x})", hr);
        return false;
    }

    SetDefaultRenderStates();

    DebugTrace("DX9Backend: Device created successfully\n");
    return true;
}

void DX9Backend::SetupPresentParams(bool fullScreen, uint32_t width, uint32_t height)
{
    memset(&m_presentParams, 0, sizeof(m_presentParams));

    m_presentParams.Windowed = !fullScreen;
    m_presentParams.SwapEffect = D3DSWAPEFFECT_DISCARD;
    m_presentParams.BackBufferCount = 1;
    m_presentParams.hDeviceWindow = m_hwnd;
    m_presentParams.PresentationInterval = D3DPRESENT_INTERVAL_ONE;  // VSync

    if (fullScreen)
    {
        m_presentParams.BackBufferWidth = width;
        m_presentParams.BackBufferHeight = height;
        m_presentParams.BackBufferFormat = D3DFMT_X8R8G8B8;
        m_presentParams.FullScreen_RefreshRateInHz = D3DPRESENT_RATE_DEFAULT;
    }
    else
    {
        // Windowed mode - use desktop format
        D3DDISPLAYMODE desktopMode;
        if (SUCCEEDED(m_pD3D->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &desktopMode)))
        {
            m_presentParams.BackBufferFormat = desktopMode.Format;
        }
        else
        {
            m_presentParams.BackBufferFormat = D3DFMT_UNKNOWN;
        }
        m_presentParams.BackBufferWidth = width;
        m_presentParams.BackBufferHeight = height;
    }

    // Enable depth buffer
    m_presentParams.EnableAutoDepthStencil = TRUE;
    m_presentParams.AutoDepthStencilFormat = FindDepthStencilFormat(m_presentParams.BackBufferFormat);

    // No multisampling
    m_presentParams.MultiSampleType = D3DMULTISAMPLE_NONE;
    m_presentParams.MultiSampleQuality = 0;
}

D3DFORMAT DX9Backend::FindDepthStencilFormat(D3DFORMAT backBufferFormat)
{
    D3DFORMAT depthFormats[] = {
        D3DFMT_D24S8,    // 24-bit depth, 8-bit stencil
        D3DFMT_D24X8,    // 24-bit depth, no stencil
        D3DFMT_D16,      // 16-bit depth
        D3DFMT_D32,      // 32-bit depth
    };

    for (int i = 0; i < ARRAYSIZE(depthFormats); i++)
    {
        HRESULT hr = m_pD3D->CheckDeviceFormat(
            D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, backBufferFormat,
            D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, depthFormats[i]);

        if (SUCCEEDED(hr))
        {
            hr = m_pD3D->CheckDepthStencilMatch(
                D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, backBufferFormat,
                backBufferFormat, depthFormats[i]);

            if (SUCCEEDED(hr))
            {
                return depthFormats[i];
            }
        }
    }

    return D3DFMT_D16;  // Fallback
}

void DX9Backend::SetDefaultRenderStates()
{
    if (!m_pDevice)
        return;

    // Set default render states
    m_pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    m_pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    m_pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    m_pDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
    // Cutout threshold for opaque draws of textures that carry a real alpha
    // channel (DDS billboards). PCX colour-keyed pages have alpha 0 or 255
    // only, so any threshold below 255 is equivalent for them.
    m_pDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
    m_pDevice->SetRenderState(D3DRS_ALPHAREF, 0x00000080);

    // Keep fog configuration in one place for the fixed-function TL path.
    m_pDevice->SetRenderState(D3DRS_FOGENABLE, m_fogEnabled ? TRUE : FALSE);
    m_pDevice->SetRenderState(D3DRS_FOGCOLOR, m_fogColor);
    m_pDevice->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
    m_pDevice->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
    m_pDevice->SetRenderState(D3DRS_FOGSTART, std::bit_cast<DWORD>(m_fogStart));
    m_pDevice->SetRenderState(D3DRS_FOGEND, std::bit_cast<DWORD>(m_fogEnd));
    m_pDevice->SetRenderState(D3DRS_RANGEFOGENABLE, FALSE);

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
    m_currentFVF = DX9_FVF_TLVERTEX;
}

void DX9Backend::QueryCapabilities()
{
    if (!m_pDevice)
        return;

    m_pDevice->GetDeviceCaps(&m_d3dCaps);

    m_caps.maxTextureWidth = m_d3dCaps.MaxTextureWidth;
    m_caps.maxTextureHeight = m_d3dCaps.MaxTextureHeight;
    m_caps.maxAnisotropy = m_d3dCaps.MaxAnisotropy;
    m_caps.supportsHardwareTL = (m_d3dCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) != 0;
    m_caps.supportsNPOT = (m_d3dCaps.TextureCaps & D3DPTEXTURECAPS_POW2) == 0;
    m_caps.supportsDXT = true;

    DebugTrace("DX9Backend: Max texture: {}x{} HW T&L: %s\n", m_caps.maxTextureWidth, m_caps.maxTextureHeight, m_caps.supportsHardwareTL ? "Yes" : "No");
}

//=============================================================================
// Surface Access
//=============================================================================

IDirect3DSurface9* DX9Backend::GetBackBuffer()
{
    if (!m_pDevice)
        return nullptr;

    // Refresh back buffer reference if needed
    if (!m_pBackBuffer)
    {
        IDirect3DSurface9* pSurface = nullptr;
        if (SUCCEEDED(m_pDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &pSurface)))
        {
            m_pBackBuffer.attach(pSurface);  // Takes ownership
        }
    }

    return m_pBackBuffer.get();
}

IDirect3DSurface9* DX9Backend::GetDepthStencil()
{
    if (!m_pDevice)
        return nullptr;

    // Refresh depth stencil reference if needed
    if (!m_pDepthStencil)
    {
        IDirect3DSurface9* pSurface = nullptr;
        if (SUCCEEDED(m_pDevice->GetDepthStencilSurface(&pSurface)))
        {
            m_pDepthStencil.attach(pSurface);  // Takes ownership
        }
    }

    return m_pDepthStencil.get();
}

void DX9Backend::ReleaseSurfaces()
{
    m_pBackBuffer = nullptr;
    m_pDepthStencil = nullptr;
}

//=============================================================================
// Device Reset
//=============================================================================

bool DX9Backend::ResetDevice()
{
    if (!m_pDevice)
        return false;

    DebugTrace("DX9Backend: Resetting device\n");
    m_deviceState = DX9DeviceState::Resetting;
    m_sceneActive = false;

    // Notify observers to release resources
    NotifyDeviceLost();

    // Release surfaces before reset
    ReleaseSurfaces();

    // Perform the reset
    HRESULT hr = m_pDevice->Reset(&m_presentParams);
    if (FAILED(hr))
    {
        Fatal("DX9Backend: Device reset failed (0x{:x})", hr);
        m_deviceState = DX9DeviceState::Lost;
        return false;
    }

    // Restore default render states
    SetDefaultRenderStates();
    m_currentPipelineState = PipelineStateHandle::Invalid();
    memset(m_currentTextures, 0, sizeof(m_currentTextures));
    memset(m_samplerStateValid, 0, sizeof(m_samplerStateValid));
    m_currentFVF = DX9_FVF_TLVERTEX;

    m_deviceState = DX9DeviceState::OK;

    // Notify observers to recreate resources
    NotifyDeviceReset();

    DebugTrace("DX9Backend: Device reset successful\n");
    return true;
}

//=============================================================================
// Observer Pattern
//=============================================================================

void DX9Backend::AddObserver(IDX9DeviceObserver* observer)
{
    if (observer)
    {
        auto it = std::find(m_observers.begin(), m_observers.end(), observer);
        if (it == m_observers.end())
        {
            m_observers.push_back(observer);
        }
    }
}

void DX9Backend::RemoveObserver(IDX9DeviceObserver* observer)
{
    auto it = std::find(m_observers.begin(), m_observers.end(), observer);
    if (it != m_observers.end())
    {
        m_observers.erase(it);
    }
}

void DX9Backend::NotifyDeviceLost()
{
    for (auto* observer : m_observers)
    {
        if (observer)
            observer->OnDeviceLost();
    }
}

void DX9Backend::NotifyDeviceReset()
{
    for (auto* observer : m_observers)
    {
        if (observer)
            observer->OnDeviceReset();
    }
}

//=============================================================================
// Frame Management
//=============================================================================

void DX9Backend::BeginFrame()
{
    if (!m_initialized || !m_pDevice)
        return;

    // Prevent nested BeginScene calls in the same frame path.
    if (m_sceneActive)
        return;

    // If previously marked lost/not-reset, skip rendering this frame.
    if (m_deviceState != DX9DeviceState::OK)
        return;

    m_frameDrawCalls = 0;
    m_frameTriangles = 0;

    HRESULT hr = m_pDevice->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
    if (FAILED(hr))
    {
        if (hr == D3DERR_DEVICELOST)
        {
            if (m_deviceState != DX9DeviceState::Lost)
            {
                DebugTrace("DX9Backend: Device lost during Clear\n");
                m_deviceState = DX9DeviceState::Lost;
                NotifyDeviceLost();
            }
            return;
        }

        Fatal("DX9Backend::BeginFrame: Z buffer clear failed (0x{:x})", hr);
        return;
    }

    hr = m_pDevice->BeginScene();
    if (FAILED(hr))
    {
        if (hr == D3DERR_DEVICELOST)
        {
            if (m_deviceState != DX9DeviceState::Lost)
            {
                DebugTrace("DX9Backend: Device lost during BeginScene\n");
                m_deviceState = DX9DeviceState::Lost;
                NotifyDeviceLost();
            }
            return;
        }

        Fatal("DX9Backend::BeginFrame: BeginScene failed (0x{:x})", hr);
        return;
    }

    m_sceneActive = true;
}

void DX9Backend::EndFrame()
{
    if (!m_initialized || !m_pDevice)
        return;

    // End only if BeginScene succeeded.
    if (!m_sceneActive)
        return;

    HRESULT hr = m_pDevice->EndScene();
    if (FAILED(hr))
    {
        if (hr == D3DERR_DEVICELOST)
        {
            if (m_deviceState != DX9DeviceState::Lost)
            {
                DebugTrace("DX9Backend: Device lost during EndScene\n");
                m_deviceState = DX9DeviceState::Lost;
                NotifyDeviceLost();
            }
            m_sceneActive = false;
            return;
        }

        Fatal("DX9Backend::EndFrame: EndScene failed (0x{:x})", hr);
    }

    m_sceneActive = false;
}

void DX9Backend::Present(bool vsync)
{
    if (!m_initialized || !m_pDevice)
        return;

    const UINT desiredInterval = vsync ? D3DPRESENT_INTERVAL_ONE : D3DPRESENT_INTERVAL_IMMEDIATE;
    if (m_presentParams.PresentationInterval != desiredInterval)
    {
        m_presentParams.PresentationInterval = desiredInterval;
        if (!ResetDevice())
        {
            return;
        }
    }

    const HRESULT hr = m_pDevice->Present(nullptr, nullptr, nullptr, nullptr);
    if (hr == D3DERR_DEVICELOST)
    {
        if (m_deviceState != DX9DeviceState::Lost)
        {
            DebugTrace("DX9Backend: Device lost during Present\n");
            m_deviceState = DX9DeviceState::Lost;
            NotifyDeviceLost();
        }
        m_sceneActive = false;
    }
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
    auto equalsDesc = [](const PipelineStateDesc& a, const PipelineStateDesc& b) -> bool
    {
        return a.blendEnable == b.blendEnable &&
               a.srcBlend == b.srcBlend &&
               a.destBlend == b.destBlend &&
               a.blendOp == b.blendOp &&
               a.srcBlendAlpha == b.srcBlendAlpha &&
               a.destBlendAlpha == b.destBlendAlpha &&
               a.blendOpAlpha == b.blendOpAlpha &&
               a.depthEnable == b.depthEnable &&
               a.depthWriteEnable == b.depthWriteEnable &&
               a.depthFunc == b.depthFunc &&
               a.cullMode == b.cullMode &&
               a.fillMode == b.fillMode &&
               a.scissorEnable == b.scissorEnable &&
               a.alphaTestEnable == b.alphaTestEnable &&
               a.alphaFunc == b.alphaFunc &&
               a.alphaRef == b.alphaRef;
    };

    // Search for existing matching state
    for (size_t i = 0; i < m_pipelineStates.size(); ++i)
    {
        if (equalsDesc(m_pipelineStates[i].desc, desc))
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

void DX9Backend::InvalidatePipelineStateCache()
{
    m_currentPipelineState = PipelineStateHandle::Invalid();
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

    // The legacy translucency path (D3DSetTranslucencyMode) caches blend and
    // alpha-test state behind a separate variable. Invalidate it so the next
    // legacy draw re-applies instead of inheriting the state this PSO set.
    pie_DirtyTranslucencyCache();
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

    if (m_samplerStateValid[slot] &&
        m_currentSamplerState[slot].filter == desc.filter &&
        m_currentSamplerState[slot].addressU == desc.addressU &&
        m_currentSamplerState[slot].addressV == desc.addressV &&
        m_currentSamplerState[slot].maxAnisotropy == desc.maxAnisotropy)
    {
        return;
    }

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

    m_currentSamplerState[slot] = desc;
    m_samplerStateValid[slot] = true;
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
    if (!m_initialized || !m_pDevice || !vertices || vertexCount == 0)
        return;

    D3DPRIMITIVETYPE primType = ToD3DPrimitiveType(topology);
    uint32_t primCount = CalculatePrimitiveCount(topology, vertexCount);

    // TransformedVertex matches DX9_FVF_TLVERTEX layout
    if (m_currentFVF != DX9_FVF_TLVERTEX)
    {
        m_pDevice->SetFVF(DX9_FVF_TLVERTEX);
        m_currentFVF = DX9_FVF_TLVERTEX;
    }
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
    if (!m_initialized || !m_pDevice || !vertices || !indices)
        return;

    D3DPRIMITIVETYPE primType = ToD3DPrimitiveType(topology);
    uint32_t primCount = CalculatePrimitiveCount(topology, indexCount);

    if (m_currentFVF != DX9_FVF_TLVERTEX)
    {
        m_pDevice->SetFVF(DX9_FVF_TLVERTEX);
        m_currentFVF = DX9_FVF_TLVERTEX;
    }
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
    if (!m_initialized || !m_pDevice || !vertices || vertexCount == 0)
        return;

    // Define FVF for Vertex3D
    const DWORD fvf3D = D3DFVF_XYZ | D3DFVF_NORMAL | D3DFVF_DIFFUSE | D3DFVF_TEX1;

    D3DPRIMITIVETYPE primType = ToD3DPrimitiveType(topology);
    uint32_t primCount = CalculatePrimitiveCount(topology, vertexCount);

    if (m_currentFVF != fvf3D)
    {
        m_pDevice->SetFVF(fvf3D);
        m_currentFVF = fvf3D;
    }
    HRESULT hr = m_pDevice->DrawPrimitiveUP(primType, primCount, vertices, sizeof(Vertex3D));

    if (m_currentFVF != DX9_FVF_TLVERTEX)
    {
        m_pDevice->SetFVF(DX9_FVF_TLVERTEX);
        m_currentFVF = DX9_FVF_TLVERTEX;
    }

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
    if (!m_initialized || !m_pDevice)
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
    if (!m_initialized || !m_pDevice)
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

void DX9Backend::SetLegacyDepthState(D3DCMPFUNC depthCompare, bool writeEnable)
{
    if (!m_initialized || !m_pDevice)
        return;

    m_pDevice->SetRenderState(D3DRS_ZFUNC, depthCompare);
    m_pDevice->SetRenderState(D3DRS_ZWRITEENABLE,
        (writeEnable && m_presentParams.EnableAutoDepthStencil) ? TRUE : FALSE);
}

void DX9Backend::SetLegacyColorKeying(bool keyingOn, bool alphaKeyEnabled)
{
    if (!m_initialized || !m_pDevice)
        return;

    if (alphaKeyEnabled)
    {
        m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, keyingOn ? TRUE : FALSE);
    }
    else
    {
        m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, keyingOn ? TRUE : FALSE);
    }
}

void DX9Backend::SetFogEnabled(bool enable)
{
    if (m_fogEnabled == enable)
        return;

    // Cache unconditionally so the backend stays the source of truth even
    // before the device exists; SetDefaultRenderStates() re-applies it on
    // device create/reset.
    m_fogEnabled = enable;
    if (m_initialized && m_pDevice)
        m_pDevice->SetRenderState(D3DRS_FOGENABLE, enable ? TRUE : FALSE);
}

void DX9Backend::SetFogColor(RenderColorValue color)
{
    if (m_fogColor == color)
        return;

    m_fogColor = color;
    if (m_initialized && m_pDevice)
        m_pDevice->SetRenderState(D3DRS_FOGCOLOR, color);
}

void DX9Backend::SetFogRange(float start, float end)
{
    if (!m_initialized || !m_pDevice)
        return;

    if (m_fogStart == start && m_fogEnd == end)
        return;

    m_fogStart = start;
    m_fogEnd = end;
    m_pDevice->SetRenderState(D3DRS_FOGSTART, std::bit_cast<DWORD>(start));
    m_pDevice->SetRenderState(D3DRS_FOGEND, std::bit_cast<DWORD>(end));
    m_pDevice->SetRenderState(D3DRS_FOGVERTEXMODE, D3DFOG_LINEAR);
    m_pDevice->SetRenderState(D3DRS_FOGTABLEMODE, D3DFOG_NONE);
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
