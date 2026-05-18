/*
 * Renderer.h
 *
 * Unified rendering API for InterstellarOutpost.
 * API-agnostic facade - routes to IRenderBackend (DX9 now, DX12 future).
 *
 * Part of the DX12 migration preparation - Phase 4: Facade Consolidation
 *
 * Usage:
 *   Renderer::Initialize(hWnd, 640, 480, false);
 *   // In game loop:
 *   Renderer::BeginFrame();
 *   Renderer::DrawLine(0, 0, 100, 100, 0xFFFFFFFF);
 *   Renderer::EndFrame();
 *   Renderer::Present(ClearMode::Black);
 *   // On shutdown:
 *   Renderer::Shutdown();
 */
#pragma once

#include "RenderTypes.h"
#include "IRenderBackend.h"

// Forward declarations for legacy types (during transition)
struct iIMDShape;
struct IMAGEFILE;
struct IMAGEDEF;

// Forward declare SCREENTYPE for backdrop functions (temporary, will be removed)
enum _screenType;
using SCREENTYPE = enum _screenType;

// Forward declaration for DX9Backend
class DX9Backend;

namespace Renderer
{
    //-------------------------------------------------------------------------
    // Renderer mode (DX12 migration)
    //-------------------------------------------------------------------------

    /*
     * Selects which renderer the facade routes to. DX9 (the default) keeps the
     * legacy IRenderBackend / PIE path unchanged. DX12 routes 2D drawing to the
     * GraphicsCore-based draw layer (DX12DrawLayer). See dx12-migration.md.
     */
    enum class RenderMode { DX9, DX12 };

    void SetRenderMode(RenderMode mode);
    RenderMode GetRenderMode();

    //-------------------------------------------------------------------------
    // Lifecycle
    //-------------------------------------------------------------------------

    /*
     * Initialize the rendering system with the specified backend.
     * Must be called before any other Renderer functions.
     *
     * @param hwnd      Window handle for rendering
     * @param width     Back buffer width
     * @param height    Back buffer height
     * @param windowed  TRUE for windowed mode
     * @return          TRUE on success, FALSE on failure
     */
    bool Initialize(HWND hwnd, uint32_t width, uint32_t height, bool windowed);

    /*
     * Legacy initialization (for compatibility during transition).
     * @deprecated Use the new Initialize(hwnd, width, height, windowed) instead.
     */
    bool InitializeLegacy(int32_t mode);

    /*
     * Shutdown the rendering system and release all resources.
     */
    void Shutdown();

    /*
     * Get the active render backend.
     * Use sparingly - prefer Renderer API when possible.
     *
     * @return  Pointer to active backend, or nullptr if not initialized
     */
    IRenderBackend* GetBackend();

    /*
     * Get the DX9 backend (for legacy code that needs direct D3D9 access).
     * Returns nullptr if backend is not DX9 or not initialized.
     */
    DX9Backend* GetDX9Backend();

    /*
     * Get backend capabilities.
     */
    const BackendCaps* GetCaps();

    //-------------------------------------------------------------------------
    // Frame Management
    //-------------------------------------------------------------------------

    /*
     * Begin a new rendering frame.
     * Must be called before any drawing operations.
     */
    void BeginFrame();

    /*
     * End the current rendering frame.
     * Must be called after all drawing operations.
     */
    void EndFrame();

    /*
     * Present the back buffer to the screen and optionally clear.
     *
     * @param clearMode     How to clear the back buffer for next frame
     */
    void Present(ClearMode clearMode);

    //-------------------------------------------------------------------------
    // State Management
    //-------------------------------------------------------------------------

    /*
     * Set the depth buffer mode.
     *
     * @param mode      Depth testing/writing mode
     */
    void SetDepthMode(DepthMode mode);

    /*
     * Set the blend mode for subsequent draw calls.
     *
     * @param mode      Blending mode (Opaque, Alpha, Additive, Filter)
     */
    void SetBlendMode(BlendMode mode);

    /*
     * Enable or disable fog rendering.
     *
     * @param enable    TRUE to enable fog
     */
    void SetFogEnabled(bool enable);

    /*
     * Set the fog color.
     *
     * @param color     Fog color in ARGB format
     */
    void SetFogColor(uint32_t color);

    /*
     * Get the current fog color.
     *
     * @return          Fog color in ARGB format
     */
    uint32_t GetFogColor();

    /*
     * Check if fog is currently enabled.
     *
     * @return          TRUE if fog is enabled
     */
    bool IsFogEnabled();

    /*
     * Set the fog capability level.
     * Legacy equivalent: pie_SetFogCap()
     *
     * Renderer forwards this to PIE so PIE remains the logical source of truth
     * for fog capability, while DX9Backend remains the hardware fog writer.
     *
     * @param hasFog    TRUE if fog is supported/desired
     */
    void SetFogCapability(bool hasFog);

    /*
     * Enable fog (shortcut for SetFogEnabled with fog availability check).
     * Legacy equivalent: pie_EnableFog()
     *
     * The capability gate is derived from PIE fog capability state rather than
     * a separate Renderer-owned shadow flag.
     *
     * @param enable    TRUE to enable fog
     */
    void EnableFog(bool enable);

    //-------------------------------------------------------------------------
    // Mouse Cursor
    //-------------------------------------------------------------------------

    /*
     * Set the mouse cursor image.
     * Legacy equivalent: pie_SetMouse()
     *
     * @param imageFile     Image file containing cursor
     * @param imageID       Image index for cursor
     */
    void SetMouseCursor(IMAGEFILE* imageFile, uint16_t imageID);

    /*
     * Draw the mouse cursor at position.
     * Legacy equivalent: pie_DrawMouse()
     *
     * @param x, y      Screen position
     */
    void DrawMouseCursor(int32_t x, int32_t y);

    /*
     * Set the current texture page for rendering.
     *
     * @param pageIndex     Texture page index, or -1 for no texture
     */
    void SetTexturePage(int32_t pageIndex);

    /*
     * Enable or disable bilinear texture filtering.
     *
     * @param enable    TRUE for bilinear, FALSE for nearest-neighbor
     */
    void SetBilinearFilter(bool enable);

    /*
     * Get bilinear filter state.
     *
     * @return          TRUE if bilinear filtering is enabled
     */
    bool GetBilinearFilter();

    /*
     * Set the current drawing color (for untextured primitives).
     *
     * @param color     Color value (ARGB)
     */
    void SetColor(uint32_t color);

    /*
     * Get the current drawing color.
     *
     * @return          Current color value
     */
    uint32_t GetColor();

    //-------------------------------------------------------------------------
    // 2D Drawing
    //-------------------------------------------------------------------------

    /*
     * Draw a line between two points.
     *
     * @param x0, y0    Start point
     * @param x1, y1    End point
     * @param color     Line color (ARGB)
     */
    void DrawLine(int x0, int y0, int x1, int y1, uint32_t color);

    /*
     * Draw a rectangle outline.
     *
     * @param x0, y0    Top-left corner
     * @param x1, y1    Bottom-right corner
     * @param color     Border color
     */
    void DrawBox(int x0, int y0, int x1, int y1, uint32_t color);

    /*
     * Draw a filled rectangle.
     *
     * @param x0, y0    Top-left corner
     * @param x1, y1    Bottom-right corner
     * @param color     Fill color (ARGB)
     */
    void DrawFilledBox(int x0, int y0, int x1, int y1, uint32_t color);

    /*
     * Draw a filled rectangle. Retained alias of DrawFilledBox.
     *
     * @param x0, y0    Top-left corner
     * @param x1, y1    Bottom-right corner
     * @param color     Fill color (ARGB)
     */
    void DrawFilledBoxIndex(int x0, int y0, int x1, int y1, uint32_t color);

    /*
     * Draw a semi-transparent box.
     *
     * @param x0, y0    Top-left corner
     * @param x1, y1    Bottom-right corner
     */
    void DrawTransBox(int x0, int y0, int x1, int y1);

    /*
     * Draw a semi-transparent box with custom color and alpha.
     *
     * @param x0, y0        Top-left corner
     * @param x1, y1        Bottom-right corner
     * @param rgb           Color (RGB, alpha ignored)
     * @param transparency  Alpha value (0-255)
     */
    void DrawTransBoxColored(int x0, int y0, int x1, int y1, uint32_t rgb, uint32_t transparency);

    /*
     * Draw an image from an image file at the specified position.
     *
     * @param imageFile     Pointer to loaded IMAGEFILE
     * @param imageID       Image index within the file
     * @param x, y          Screen position
     * @param color         ARGB modulation colour (default opaque white)
     */
    void DrawImage(IMAGEFILE* imageFile, uint16_t imageID, int x, int y, uint32_t color = 0xFFFFFFFFu);

    /*
     * Draw a portion of an image (tiled/clipped).
     *
     * @param imageFile     Pointer to loaded IMAGEFILE
     * @param imageID       Image index within the file
     * @param x, y          Screen position
     * @param srcX, srcY    Source rectangle top-left
     * @param width, height Source rectangle size
     */
    void DrawImageTile(IMAGEFILE* imageFile, uint16_t imageID, int x, int y,
                       int srcX, int srcY, int width, int height);

    //-------------------------------------------------------------------------
    // 3D Drawing
    //-------------------------------------------------------------------------

    /*
     * Draw a 3D shape (IMD model).
     *
     * @param shape         Pointer to the IMD shape
     * @param frame         Animation frame
     * @param team          Team/player for coloring
     * @param color         Diffuse color
     * @param specular      Specular color
     * @param pieFlag       PIE rendering flags (pie_TRANSLUCENT, etc.)
     * @param pieFlagData   Additional flag data (e.g., alpha value)
     */
    void Draw3DShape(iIMDShape* shape, int frame, int team,
                     uint32_t color, uint32_t specular,
                     int pieFlag, int pieFlagData);

    //-------------------------------------------------------------------------
    // Screen Queries
    //-------------------------------------------------------------------------

    /*
     * Get the current video buffer width.
     *
     * @return          Width in pixels
     */
    uint32_t GetScreenWidth();

    /*
     * Get the current video buffer height.
     *
     * @return          Height in pixels
     */
    uint32_t GetScreenHeight();

    /*
     * Set the video buffer dimensions.
     * Used during initialization and resolution changes.
     *
     * @param width     Width in pixels
     * @param height    Height in pixels
     */
    void SetScreenSize(uint32_t width, uint32_t height);

    /*
     * Get the resolution scaling factor (100 = 640x480 base).
     *
     * @return          Scaling factor percentage
     */
    uint32_t GetScalingFactor();

    /*
     * Set the geometric offset (screen center for projection).
     *
     * @param x         X offset (typically width/2)
     * @param y         Y offset (typically height/2)
     */
    void SetGeometricOffset(int32_t x, int32_t y);

    //-------------------------------------------------------------------------
    // Transform Stack
    //-------------------------------------------------------------------------

    /*
     * Push a copy of current transform matrix onto stack.
     * Legacy equivalent: Transform::Push()
     */
    void PushMatrix();

    /*
     * Pop transform matrix from stack.
     * Legacy equivalent: Transform::Pop()
     */
    void PopMatrix();

    /*
     * Translate (move) the current transform.
     * Legacy equivalent: Transform::Translate(x, y, z)
     */
    void Translate(int32_t x, int32_t y, int32_t z);

    /*
     * Rotate around X axis.
     * Legacy equivalent: Transform::RotateX(angle)
     *
     * @param angle     Angle in legacy units (65536 = 360 degrees)
     */
    void RotateX(int32_t angle);

    /*
     * Rotate around Y axis.
     * Legacy equivalent: Transform::RotateY(angle)
     */
    void RotateY(int32_t angle);

    /*
     * Rotate around Z axis.
     * Legacy equivalent: Transform::RotateZ(angle)
     */
    void RotateZ(int32_t angle);

    /*
     * Project a 3D point to 2D screen coordinates.
     * Legacy equivalent: pie_RotProj()
     *
     * @param x, y, z   3D world position
     * @param outX, outY Output screen position
     * @return          Z depth for sorting
     */
    int32_t RotateProject(int32_t x, int32_t y, int32_t z, int32_t* outX, int32_t* outY);

    //-------------------------------------------------------------------------
    // Backdrop/Background (legacy - will be removed)
    //-------------------------------------------------------------------------

    /*
     * Load a backdrop image for the specified screen type.
     * @deprecated Use texture-based backgrounds instead.
     *
     * @param screenType    Type of screen (menu, credits, etc.)
     */
    void LoadBackdrop(SCREENTYPE screenType);

    /*
     * Reset/clear the current backdrop.
     * @deprecated Use texture-based backgrounds instead.
     */
    void ResetBackdrop();

    //-------------------------------------------------------------------------
    // Resource Management (new API)
    //-------------------------------------------------------------------------

    /*
     * Create a texture from descriptor.
     *
     * @param desc      Texture descriptor
     * @return          Handle to texture, or Invalid if failed
     */
    TextureHandle CreateTexture(const TextureDesc& desc);

    /*
     * Destroy a texture.
     *
     * @param handle    Texture to destroy
     */
    void DestroyTexture(TextureHandle handle);

    /*
     * Bind a texture to a slot for rendering.
     *
     * @param slot      Texture slot (0-7)
     * @param handle    Texture to bind, or Invalid to unbind
     */
    void BindTexture(uint32_t slot, TextureHandle handle);

    //-------------------------------------------------------------------------
    // Pipeline State (new API for DX12 compatibility)
    //-------------------------------------------------------------------------

    /*
     * Get or create a cached pipeline state.
     *
     * @param desc      Pipeline state descriptor
     * @return          Handle to pipeline state
     */
    PipelineStateHandle GetPipelineState(const PipelineStateDesc& desc);

    /*
     * Set the active pipeline state.
     *
     * @param handle    Pipeline state to activate
     */
    void SetPipelineState(PipelineStateHandle handle);

    //-------------------------------------------------------------------------
    // Immediate Drawing (new backend-routed API)
    //-------------------------------------------------------------------------

    /*
     * Draw transformed vertices directly.
     *
     * @param topology      Primitive type
     * @param vertices      Vertex data
     * @param vertexCount   Number of vertices
     */
    void DrawVertices(PrimitiveTopology topology,
                      const TransformedVertex* vertices,
                      uint32_t vertexCount);

} // namespace Renderer

//-----------------------------------------------------------------------------
// Legacy Macro Compatibility
// These map the old iV_* macros to the new Renderer:: functions.
// TODO: Remove after migrating all game code to use Renderer:: directly.
//-----------------------------------------------------------------------------

// Uncomment to enable legacy macro compatibility during transition:
// #define RENDERER_LEGACY_COMPAT
#ifdef RENDERER_LEGACY_COMPAT
    #define iV_Line(x0, y0, x1, y1, c)      Renderer::DrawLine(x0, y0, x1, y1, c)
    #define iV_Box(x0, y0, x1, y1, c)       Renderer::DrawBox(x0, y0, x1, y1, c)
    #define iV_BoxFill(x0, y0, x1, y1, c)   Renderer::DrawFilledBoxIndex(x0, y0, x1, y1, c)
    #define iV_TransBoxFill(x0, y0, x1, y1) Renderer::DrawTransBox(x0, y0, x1, y1)
#endif
