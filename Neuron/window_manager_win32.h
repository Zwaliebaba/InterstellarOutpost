#ifndef INCLUDED_WINDOW_MANAGER_WIN32_H
#define INCLUDED_WINDOW_MANAGER_WIN32_H

#include "window_manager.h"

class WindowManagerWin32 : public WindowManager
{
  protected:
    bool m_waitVRT;

    int m_borderWidth;
    int m_titleHeight;

    void UseSecondaryContext();
    void ReleaseSecondaryContext();
    void DestroySecondaryContext();

    HWND m_hWnd;
    HDC m_hDC;
    HGLRC m_hRC;
    HGLRC m_hRC2;

  public:
    WindowManagerWin32();
    ~WindowManagerWin32() override;
    void SaveDesktop();
    void RestoreDesktop();
    bool EnableOpenGL(int _colourDepth, int _zDepth);
    void DisableOpenGL();
    void ListAllDisplayModes() override;
    bool CreateWin(int _width, int _height, bool _windowed, int _colourDepth, int _refreshRate, int _zDepth, bool _waitVRT,
                   bool _antiAlias, const wchar_t* _title) override;
    void DestroyWin() override;
    PlatformWindow* Window() override;
    void Flip() override;
    void NastyPollForMessages() override;
    void NastySetMousePos(int x, int y) override;
    void NastyMoveMouse(int x, int y) override;
    bool Captured();
    void CaptureMouse() override;
    void UncaptureMouse() override;
    void HideMousePointer() override;
    void UnhideMousePointer() override;
    void WindowMoved();
    void OpenWebsite(const char* _url) override;
};

void AppMain();

#endif
