#include "pch.h"
#include "DeviceManager.h"

//=============================================================================
// Singleton Instance
//=============================================================================

DeviceManager& DeviceManager::Get()
{
    static DeviceManager instance;
    return instance;
}

//=============================================================================
// Constructor / Destructor
//=============================================================================

DeviceManager::DeviceManager()
    : m_state(DeviceState::Shutdown)
    , m_initialized(FALSE)
    , m_hwnd(nullptr)
    , m_screenWidth(640)
    , m_screenHeight(480)
    , m_windowed(TRUE)
{
    memset(&m_presentParams, 0, sizeof(m_presentParams));
    memset(&m_caps, 0, sizeof(m_caps));
}

DeviceManager::~DeviceManager()
{
    Shutdown();
}

//=============================================================================
// Lifecycle
//=============================================================================

BOOL DeviceManager::Initialize(HWND hwnd, UDWORD width, UDWORD height, BOOL windowed)
{
    if (m_initialized)
    {
        DBPRINTF(("DeviceManager: Already initialized\n"));
        return TRUE;
    }

    if (!hwnd)
    {
        DBERROR(("DeviceManager: Invalid window handle"));
        return FALSE;
    }

    m_hwnd = hwnd;
    m_screenWidth = width;
    m_screenHeight = height;
    m_windowed = windowed;

    // Create Direct3D9 object
    IDirect3D9* pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    if (!pD3D)
    {
        DBERROR(("DeviceManager: Failed to create Direct3D9 object"));
        return FALSE;
    }
    m_pD3D.attach(pD3D);  // Takes ownership without AddRef

    // Get adapter info for capabilities
    D3DADAPTER_IDENTIFIER9 adapterInfo;
    if (SUCCEEDED(m_pD3D->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &adapterInfo)))
    {
        strncpy_s(m_caps.adapterName, adapterInfo.Description, sizeof(m_caps.adapterName) - 1);
        DBPRINTF(("DeviceManager: Adapter: %s\n", m_caps.adapterName));
    }

    // Setup present parameters and create device
    SetupPresentParams(!windowed, width, height);

    if (!CreateDeviceInternal())
    {
        m_pD3D = nullptr;
        return FALSE;
    }

    // Query full device capabilities
    QueryCapabilities();

    m_initialized = TRUE;
    m_state = DeviceState::OK;

    DBPRINTF(("DeviceManager: Initialized successfully (%dx%d, %s)\n",
              width, height, windowed ? "windowed" : "fullscreen"));

    return TRUE;
}

void DeviceManager::Shutdown()
{
    if (!m_initialized)
        return;

    DBPRINTF(("DeviceManager: Shutting down\n"));

    m_state = DeviceState::Shutdown;

    // Notify observers before shutdown
    NotifyDeviceLost();

    // Release surfaces first (they depend on the device)
    ReleaseSurfaces();

    // Release device and D3D object (winrt::com_ptr handles Release automatically)
    m_pDevice = nullptr;
    m_pD3D = nullptr;

    m_initialized = FALSE;
    m_hwnd = nullptr;

    DBPRINTF(("DeviceManager: Shutdown complete\n"));
}

//=============================================================================
// Internal Device Creation
//=============================================================================

BOOL DeviceManager::CreateDeviceInternal()
{
    if (!m_pD3D)
        return FALSE;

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
        DBPRINTF(("DeviceManager: Hardware T&L failed (0x%x), trying software\n", hr));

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
        DBERROR(("DeviceManager: Failed to create D3D9 device (0x%x)", hr));
        return FALSE;
    }

    // Set default render states
    m_pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    m_pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    m_pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    m_pDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);

    // IMPORTANT: Explicitly disable fog - D3D9 default may have fog enabled
    m_pDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
    m_pDevice->SetRenderState(D3DRS_FOGCOLOR, 0x00000000);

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

    DBPRINTF(("DeviceManager: Device created successfully\n"));
    return TRUE;
}

void DeviceManager::QueryCapabilities()
{
    if (!m_pDevice)
        return;

    m_pDevice->GetDeviceCaps(&m_caps.d3dCaps);

    m_caps.maxTextureWidth = m_caps.d3dCaps.MaxTextureWidth;
    m_caps.maxTextureHeight = m_caps.d3dCaps.MaxTextureHeight;
    m_caps.maxAnisotropy = m_caps.d3dCaps.MaxAnisotropy;
    m_caps.supportsHardwareTL = (m_caps.d3dCaps.DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) != 0;
    m_caps.supportsFog = (m_caps.d3dCaps.RasterCaps & D3DPRASTERCAPS_FOGVERTEX) != 0;
    m_caps.supportsAlphaBlend = (m_caps.d3dCaps.PrimitiveMiscCaps & D3DPMISCCAPS_BLENDOP) != 0;
    m_caps.supportsNPOT = (m_caps.d3dCaps.TextureCaps & D3DPTEXTURECAPS_POW2) == 0;

    DBPRINTF(("DeviceManager: Max texture: %dx%d, HW T&L: %s, Fog: %s\n",
              m_caps.maxTextureWidth, m_caps.maxTextureHeight,
              m_caps.supportsHardwareTL ? "Yes" : "No",
              m_caps.supportsFog ? "Yes" : "No"));
}

void DeviceManager::SetupPresentParams(BOOL fullScreen, UDWORD width, UDWORD height)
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

D3DFORMAT DeviceManager::FindDepthStencilFormat(D3DFORMAT backBufferFormat)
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

//=============================================================================
// Surface Access
//=============================================================================

IDirect3DSurface9* DeviceManager::GetBackBuffer()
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

IDirect3DSurface9* DeviceManager::GetDepthStencil()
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

void DeviceManager::ReleaseSurfaces()
{
    m_pBackBuffer = nullptr;
    m_pDepthStencil = nullptr;
}

//=============================================================================
// Device State Management
//=============================================================================

BOOL DeviceManager::CheckDeviceState(BOOL hasFocus)
{
    if (!m_pDevice)
        return FALSE;

    HRESULT hr = m_pDevice->TestCooperativeLevel();

    if (hr == D3D_OK)
    {
        if (m_state != DeviceState::OK)
        {
            m_state = DeviceState::OK;
        }
        return TRUE;
    }
    else if (hr == D3DERR_DEVICELOST)
    {
        if (m_state != DeviceState::Lost)
        {
            DBPRINTF(("DeviceManager: Device lost\n"));
            m_state = DeviceState::Lost;
            NotifyDeviceLost();
        }
        return FALSE;
    }
    else if (hr == D3DERR_DEVICENOTRESET)
    {
        if (m_state != DeviceState::NotReset)
        {
            DBPRINTF(("DeviceManager: Device ready for reset\n"));
            m_state = DeviceState::NotReset;
        }
        // Attempt automatic reset
        return ResetDevice();
    }

    return FALSE;
}

BOOL DeviceManager::ResetDevice()
{
    if (!m_pDevice)
        return FALSE;

    DBPRINTF(("DeviceManager: Resetting device\n"));
    m_state = DeviceState::Resetting;

    // Notify observers to release resources
    NotifyDeviceLost();

    // Release surfaces before reset
    ReleaseSurfaces();

    // Perform the reset
    HRESULT hr = m_pDevice->Reset(&m_presentParams);
    if (FAILED(hr))
    {
        DBERROR(("DeviceManager: Device reset failed (0x%x)", hr));
        m_state = DeviceState::Lost;
        return FALSE;
    }

    // Restore default render states
    m_pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
    m_pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
    m_pDevice->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
    m_pDevice->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
    m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
    m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);

    // IMPORTANT: Explicitly disable fog after reset
    m_pDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
    m_pDevice->SetRenderState(D3DRS_FOGCOLOR, 0x00000000);

    m_state = DeviceState::OK;

    // Notify observers to recreate resources
    NotifyDeviceReset();

    DBPRINTF(("DeviceManager: Device reset successful\n"));
    return TRUE;
}

BOOL DeviceManager::Resize(UDWORD width, UDWORD height)
{
    if (!m_pDevice)
        return FALSE;

    m_screenWidth = width;
    m_screenHeight = height;
    m_presentParams.BackBufferWidth = width;
    m_presentParams.BackBufferHeight = height;

    return ResetDevice();
}

//=============================================================================
// Observer Pattern
//=============================================================================

void DeviceManager::AddObserver(IDeviceObserver* observer)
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

void DeviceManager::RemoveObserver(IDeviceObserver* observer)
{
    auto it = std::find(m_observers.begin(), m_observers.end(), observer);
    if (it != m_observers.end())
    {
        m_observers.erase(it);
    }
}

void DeviceManager::NotifyDeviceLost()
{
    for (auto* observer : m_observers)
    {
        if (observer)
        {
            observer->OnDeviceLost();
        }
    }
}

void DeviceManager::NotifyDeviceReset()
{
    for (auto* observer : m_observers)
    {
        if (observer)
        {
            observer->OnDeviceReset();
        }
    }
}
