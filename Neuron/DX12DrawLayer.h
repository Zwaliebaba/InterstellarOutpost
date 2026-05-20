#pragma once

/*
 * DX12DrawLayer.h
 *
 * Phase 1 of the DirectX 9 -> DirectX 12 renderer migration.
 * See dx12-migration.md at the repository root.
 *
 * A minimal immediate-mode 2D draw layer on Neuron::Graphics::Core: it owns the
 * UI root signature, one pipeline state per blend mode, a per-frame dynamic
 * vertex buffer and a small texture registry (a procedural default plus any
 * loaded DDS files). Submit quads in screen-pixel space between BeginFrame()
 * and Core::Present().
 */

#include <d3d12.h>

#include <cstdint>
#include <string>

namespace DX12DrawLayer
{
  enum class BlendMode
  {
    Opaque,   // src 1,    dst 0
    Alpha,    // src srcA, dst 1-srcA
    Additive, // src 1,    dst 1
  };

  // Texture index 0 is always a built-in solid-white texture, used to draw
  // untextured primitives (lines, filled boxes) with their vertex colour.
  constexpr int kDefaultTexture = 0;

  /*
   * Create the root signature, per-blend-mode pipeline states, per-frame
   * buffers and the default texture. Call once, after Neuron::Graphics::Core
   * is started. Returns false only if the device is unavailable;
   * resource-creation failures throw (winrt::hresult_error).
   */
  bool Initialize();

  /*
   * Release all draw-layer resources. Call before Core::Shutdown() so the
   * D3D objects are gone before Core reports live objects.
   */
  void Shutdown();

  /*
   * Load a DDS file (legacy header; BC-compressed or uncompressed, with mips)
   * into a texture and return its registry index for DrawQuad. Returns -1 on
   * failure. Repeated loads of the same path return the cached index. Call
   * outside a BeginFrame()/Present() pair (e.g. at load time) -- it uses
   * Core's command list to upload.
   */
  int LoadTexture(const std::wstring& path);

  /*
   * Begin a frame's 2D submission: selects this frame's dynamic buffers and
   * refreshes the pixel-to-clip transform. Call after Core::Prepare().
   */
  void BeginFrame();

  /*
   * Append a textured quad (screen-pixel coordinates, ARGB colour) to the
   * current frame. textureIndex selects a registry entry (kDefaultTexture or
   * a LoadTexture() result); an out-of-range index falls back to the default.
   * Call between BeginFrame() and Core::Present().
   */
  void DrawQuad(float left, float top, float right, float bottom, uint32_t color, BlendMode blend,
                int textureIndex = kDefaultTexture);

  /*
   * Append a textured quad sampling the sub-rectangle (u0,v0)-(u1,v1) of the
   * texture -- the basis for drawing images and text glyphs. DrawQuad is the
   * (0,0)-(1,1) special case. Call between BeginFrame() and Core::Present().
   */
  void DrawTexturedQuad(float left, float top, float right, float bottom, float u0, float v0, float u1, float v1,
                        uint32_t color, BlendMode blend, int textureIndex = kDefaultTexture);

  /*
   * Append a line of the given thickness between two screen-pixel endpoints,
   * drawn with the default (white) texture. Call between BeginFrame() and
   * Core::Present().
   */
  void DrawLine(float x0, float y0, float x1, float y1, float thickness, uint32_t color, BlendMode blend);

  /*
   * Append a rectangle outline (screen-pixel coordinates, given edge
   * thickness). Call between BeginFrame() and Core::Present().
   */
  void DrawRectOutline(float left, float top, float right, float bottom, float thickness, uint32_t color,
                       BlendMode blend);

  /*
   * Append a single triangle in screen-pixel space with a per-vertex ARGB
   * colour, drawn with the default (white) texture. Call between BeginFrame()
   * and Core::Present().
   */
  void DrawTriangle(float x0, float y0, uint32_t color0, float x1, float y1, uint32_t color1, float x2, float y2,
                    uint32_t color2, BlendMode blend);

  /*
   * Load a legacy-header DDS image from a memory buffer (the game's asset
   * loader supplies texture pages this way). Returns the texture registry
   * index, or -1 on failure.
   */
  int LoadTextureFromMemory(const uint8_t* ddsData, size_t size);

  /*
   * Map a game texture-page slot to a texture registry index (typically a
   * LoadTextureFromMemory result). DrawImageRegion resolves pages through
   * this table.
   */
  void SetTexturePage(int pageId, int textureIndex);

  /*
   * Upload a CPU pixel buffer (BGRA, up to 128x128) into the radar minimap
   * texture and map it to texture page `pageId`. The texture is created on
   * the first call. The alpha channel is forced opaque. Records the copy on
   * the current frame's command list, so call between BeginFrame() and
   * Core::Present(), before the radar is drawn.
   */
  void UpdateRadarTexture(int pageId, const uint8_t* bgra, uint32_t width, uint32_t height);

  /*
   * Report a registry texture's pixel dimensions; returns false for an
   * out-of-range index.
   */
  bool GetTextureSize(int textureIndex, uint32_t& width, uint32_t& height);

  /*
   * The shader-visible SRV for a texture in the shared registry, suitable for
   * binding via SetGraphicsRootDescriptorTable. Returns the default-texture
   * SRV for an out-of-range index, so callers can fall through safely.
   */
  D3D12_GPU_DESCRIPTOR_HANDLE GetTextureSRV(int textureIndex);

  /*
   * Draw a sub-image: the texel rectangle (srcX,srcY,srcWidth,srcHeight) of
   * texture page `pageId` into the screen rectangle
   * (dstLeft,dstTop)-(dstRight,dstBottom). Texel coordinates are normalised
   * against the page's pixel size. A page that is not loaded draws nothing.
   * Call between BeginFrame() and Core::Present().
   */
  void DrawImageRegion(int pageId, int srcX, int srcY, int srcWidth, int srcHeight, float dstLeft, float dstTop,
                       float dstRight, float dstBottom, uint32_t color, BlendMode blend);

  /*
   * Set the rectangular clip (scissor) for subsequent 2D and world draws, in
   * screen pixels -- the GPU rasterizer discards fragments outside it. The
   * legacy pie_Set2DClip clip region feeds this.
   */
  void SetScissor(int left, int top, int right, int bottom);

  //---------------------------------------------------------------------------
  // 3D world geometry (DX12 migration, Phase 3).
  //
  // The world path transforms and projects model-space vertices on the GPU
  // (Terrain_VS.hlsl) with depth testing enabled, so it can coexist with the
  // depth-disabled 2D UI in the same frame.
  //---------------------------------------------------------------------------

  // A model-space 3D vertex. Transformed, projected and textured on the GPU.
  // u,v are texel coordinates in the page texture; DrawWorldGeometry
  // normalises them against the resolved texture's size.
  struct World3DVertex
  {
    float    x, y, z;  // model-space position
    uint32_t diffuse;  // ARGB8888 vertex colour
    float    u, v;     // texture coordinates in texels
  };

  /*
   * Build the perspective projection the world vertex shader applies after
   * the modelview transform: focal lengths perspX/perspY (1<<xpshift), the
   * projection centre centreX/centreY (rendSurface) and the far plane farZ.
   * The result is a standard off-centre perspective matrix -- the projection
   * centre need not coincide with the viewport centre (button renders move
   * it) -- with standard hyperbolic depth. The viewport size is taken from
   * GraphicsCore. Call before submitting world geometry.
   */
  void SetWorldProjection(float perspX, float perspY, float centreX, float centreY, float farZ);

  /*
   * The row-major world projection matrix most recently built by
   * SetWorldProjection (16 floats). Lets the world camera mirror the
   * projection submitted to the GPU.
   */
  const float* GetWorldProjectionMatrix();

  /*
   * Submit world geometry as a triangle list (vertexCount a multiple of 3).
   * `modelView` is a row-major 4x4 (the Transform stack matrix at draw time);
   * `pageId` selects a texture page (SetTexturePage). A page that is not
   * loaded draws with the default white texture. Opaque geometry is recorded
   * immediately; translucent / additive geometry is deferred until
   * FlushWorldTransparent. Call between BeginFrame() and Core::Present().
   */
  void DrawWorldGeometry(const World3DVertex* verts, int vertexCount, const float* modelView, int pageId,
                         BlendMode blend);

  /*
   * Replay the translucent / additive world draws deferred since the last
   * flush, in submission order. Call once the opaque world geometry of the
   * frame is complete (end of the 3D scene), before the 2D HUD.
   */
  void FlushWorldTransparent();

  /*
   * Clear the depth buffer over a screen rectangle to far (1.0). Used before
   * rendering 3D models into HUD buttons so they depth-test among themselves
   * rather than against the leftover world depth.
   */
  void ClearWorldDepthRegion(int x, int y, int width, int height);
}
