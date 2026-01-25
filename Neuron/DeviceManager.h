/*
 * DeviceManager.h
 *
 * Unified singleton for D3D9 device ownership and lifecycle management.
 * This is the SINGLE SOURCE OF TRUTH for the D3D9 device.
 * 
 * All other modules (Screen.cpp, D3drender.cpp, DX9Backend.cpp) should
 * query the device from here rather than maintaining their own pointers.
 *
 * Features:
 * - RAII via winrt::com_ptr for automatic cleanup
 * - Device lost/reset handling with observer notifications
 * - Thread-safe device access
 * - Centralized capability queries
 */
#pragma once

#include <d3d9.h>
#include <vector>
#include <functional>
#include <winrt/base.h>  // For winrt::com_ptr

// D3DPRESENT_PARAMETERS is already defined in d3d9.h - no forward declaration needed

/*
 * Device state enumeration for observers
 */
enum class DeviceState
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
class IDeviceObserver
{
public:
    virtual ~IDeviceObserver() = default;

    // Called before device reset - release D3DPOOL_DEFAULT resources
    virtual void OnDeviceLost() = 0;

    // Called after successful device reset - recreate resources
    virtual void OnDeviceReset() = 0;
};

/*
 * Device capabilities structure - queried once at initialization
 */
struct DeviceCaps
{
    UINT maxTextureWidth;
    UINT maxTextureHeight;
    UINT maxAnisotropy;
    BOOL supportsHardwareTL;
    BOOL supportsFog;
    BOOL supportsAlphaBlend;
    BOOL supportsNPOT;
    char adapterName[256];
    D3DCAPS9 d3dCaps;           // Full D3D9 caps for advanced queries
};

/*
 * Singleton device manager class.
 * Access via DeviceManager::Get().
 */
class DeviceManager
{
public:
    //=========================================================================
    // Singleton Access
    //=========================================================================

    static DeviceManager& Get();

    // Prevent copying
    DeviceManager(const DeviceManager&) = delete;
    DeviceManager& operator=(const DeviceManager&) = delete;

    //=========================================================================
    // Lifecycle
    //=========================================================================

    /*
     * Initialize the D3D9 device.
     *
     * @param hwnd          Window handle for rendering
     * @param width         Back buffer width
     * @param height        Back buffer height
     * @param windowed      TRUE for windowed mode
     * @return              TRUE on success
     */
    BOOL Initialize(HWND hwnd, UDWORD width, UDWORD height, BOOL windowed);

    /*
     * Shutdown and release all D3D9 resources.
     */
    void Shutdown();

    /*
     * Check if the device manager is initialized.
     */
    BOOL IsInitialized() const { return m_initialized; }

    //=========================================================================
    // Device Access
    //=========================================================================

    /*
     * Get the Direct3D9 object.
     * Returns nullptr if not initialized.
     */
    IDirect3D9* GetD3D() const { return m_pD3D.get(); }

    /*
     * Get the Direct3D9 device.
     * Returns nullptr if not initialized or device is lost.
     */
    IDirect3DDevice9* GetDevice() const { return m_pDevice.get(); }

    /*
     * Get the back buffer surface.
     * Returns nullptr if not available.
     */
    IDirect3DSurface9* GetBackBuffer();

    /*
     * Get the depth stencil surface.
     * Returns nullptr if not available.
     */
    IDirect3DSurface9* GetDepthStencil();

    /*
     * Get the current present parameters.
     */
    const D3DPRESENT_PARAMETERS& GetPresentParams() const { return m_presentParams; }

    /*
     * Get device capabilities.
     */
    const DeviceCaps& GetCaps() const { return m_caps; }

    //=========================================================================
    // Device State
    //=========================================================================

    /*
     * Get current device state.
     */
    DeviceState GetState() const { return m_state; }

    /*
     * Check cooperative level and handle device lost/reset.
     * Should be called every frame in the main loop.
     *
     * @param hasFocus      TRUE if window has focus
     * @return              TRUE if device is ready for rendering
     */
    BOOL CheckDeviceState(BOOL hasFocus);

    /*
     * Attempt to reset the device after it was lost.
     * Notifies all observers before and after reset.
     *
     * @return              TRUE on successful reset
     */
    BOOL ResetDevice();

    /*
     * Resize the back buffer.
     *
     * @param width         New back buffer width
     * @param height        New back buffer height
     * @return              TRUE on success
     */
    BOOL Resize(UDWORD width, UDWORD height);

    //=========================================================================
    // Observer Pattern
    //=========================================================================

    /*
     * Register an observer for device state changes.
     */
    void AddObserver(IDeviceObserver* observer);

    /*
     * Unregister an observer.
     */
    void RemoveObserver(IDeviceObserver* observer);

    //=========================================================================
    // Screen Info
    //=========================================================================

    UDWORD GetScreenWidth() const { return m_screenWidth; }
    UDWORD GetScreenHeight() const { return m_screenHeight; }
    BOOL IsWindowed() const { return m_windowed; }
    HWND GetHWND() const { return m_hwnd; }

private:
    DeviceManager();
    ~DeviceManager();

    // Internal helpers
    BOOL CreateDeviceInternal();
    void QueryCapabilities();
    D3DFORMAT FindDepthStencilFormat(D3DFORMAT backBufferFormat);
    void SetupPresentParams(BOOL fullScreen, UDWORD width, UDWORD height);
    void NotifyDeviceLost();
    void NotifyDeviceReset();
    void ReleaseSurfaces();

    // COM smart pointers for automatic cleanup (using winrt::com_ptr)
    winrt::com_ptr<IDirect3D9> m_pD3D;
    winrt::com_ptr<IDirect3DDevice9> m_pDevice;
    winrt::com_ptr<IDirect3DSurface9> m_pBackBuffer;
    winrt::com_ptr<IDirect3DSurface9> m_pDepthStencil;

    // Present parameters
    D3DPRESENT_PARAMETERS m_presentParams;

    // Capabilities
    DeviceCaps m_caps;

    // State
    DeviceState m_state;
    BOOL m_initialized;
    HWND m_hwnd;
    UDWORD m_screenWidth;
    UDWORD m_screenHeight;
    BOOL m_windowed;

    // Observers
    std::vector<IDeviceObserver*> m_observers;
};

/*
 * NOTE: Legacy compatibility functions (screenGetD3D, screenGetDevice, etc.)
 * are implemented in Screen.cpp and D3drender.cpp respectively.
 * They now forward to DeviceManager internally.
 */
