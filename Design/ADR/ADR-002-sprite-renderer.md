# ADR-002 — The renderer: sprites into a 640 × 360 image, shown at a whole-number scale

**Status:** accepted, 2026-12-12. The fixed 640 × 360 image and the black bars round it are **amended by ADR-008**: the image is now the size of the view, which grows to fill the window at the same whole-number scale. The upscale pass is **amended by ADR-009**: it resamples the view to the window at the player's zoom, sharp bilinear when enlarging and box-filtered when shrinking, with one sampler for that pass alone. Zoom 1.0 is still exactly the whole-number image described here.

## Context

R12 asks for the renderer's shape to be decided once and written down. The settled facts it answers to are in `Design/Design.md`: pixel art in the Apollo palette with every pixel fully opaque or fully transparent, an isometric view on 32 × 16 tiles, and a 640 × 360 internal image scaled by whole numbers. A pixel-art game whose filtering or scaling differs between draws looks broken in a way no test catches, so the decision has to make that impossible rather than merely unlikely. R14 limits Direct3D to what the Windows SDK installs: no `d3dx12.h`, no Agility SDK, no DirectXTK.

`Design/MVP-Flight.md` §7 proposed this design; this ADR records it as built, in `Engine/GraphicsDevice`, `Engine/SwapChain`, `Engine/SpriteRenderer` and `Engine/Shader/`.

## Decision

- **Device.** The high-performance hardware adapter from `IDXGIFactory6::EnumAdapterByGpuPreference`, falling back to `EnumAdapters1`; software adapters are skipped. **Minimum feature level 11_0 and Shader Model 6.0**, checked with `CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL)`; if either is missing the game says so in a message box. The debug layer is enabled in Debug when it is installed. One direct queue and one fence.
- **Frames in flight: two.** Each has its own command allocator and its own persistently mapped upload buffer of sprite instances, and waits on its own fence value before reuse.
- **Two passes, one draw call each.**
  1. **Sprites** into a 640 × 360 `B8G8R8A8_UNORM` render target, cleared to `#090a14`. The clear colour is fixed when the renderer is created and given to the image as its optimized clear value, so every clear takes the fast path. Every sprite is one instance of a 4-vertex strip; the vertex shader reads its instance from a `StructuredBuffer` (a root SRV) by `SV_InstanceID`. An instance is 32 bytes: integer screen position and size, texel origin, texture slot and a solid colour. Stars use the solid colour (slot `0xFFFFFFFF`) and no texture.
  2. **Upscale** into the back buffer: one full-screen triangle at the largest whole scale *k* with 640*k* ≤ width and 360*k* ≤ height, centred, black outside.
- **No sampler exists anywhere.** Both pixel shaders read with `Texture2D.Load` on integer texel coordinates. The sprite quads are pixel-aligned, so each pixel centre interpolates to a texel centre and `floor` gives that texel exactly; the upscale pass divides the window pixel by *k*. Filtering cannot vary between draws because there is nothing to configure.
- **No blending and no depth buffer.** Texels with alpha 0 are `discard`ed and everything else is opaque (ADR-001). The order is the CPU's (`Engine/DrawOrder`, MVP-Flight.md §5): instances are drawn in the order they were queued.
- **Textures: one descriptor table of 128 SRVs** in a shader-visible heap, `t0`–`t127` in `space1`, indexed with `NonUniformResourceIndex`. Slot 0 is the internal image, read by the upscale pass; sprite sheets take slots from 1 in load order, one per sprite file (ADR-001). Every slot holds a valid view from the start (a null `Texture2D` SRV until filled), as resource binding tier 1 requires of a bound table. 128 is tier 1's per-stage SRV limit, and the MVP uses 13. Uploads go through `GetCopyableFootprints`, row by row into the aligned layout, and block until done: textures load once, at start.
- **Root signature, version 1.0, written by hand:** four 32-bit root constants at `b0` (each pass reads its own layout), the instance buffer as a root SRV at `t0`, and the texture table.
- **Swap chain:** flip-discard, two `B8G8R8A8_UNORM` buffers, `DXGI_SCALING_NONE`, Alt+Enter disabled (F11 is the game's), presented with vsync. A resize waits for the GPU to go idle and resizes the buffers.
- **Window:** per-monitor DPI aware (v2), so a window pixel is a display pixel and Windows never stretches the image. It opens at the largest whole multiple of 640 × 360 that fits the work area, and its client area cannot be made smaller than 640 × 360. The game starts in borderless fullscreen on the window's monitor (settled 2026-12-12), and F11 toggles between that and the window; Esc closes.
- **Shaders:** Shader Model 6.0 HLSL in `Engine/Shader/`, compiled by `FXCompile` items (which run `dxc` from the Windows SDK for SM 6) into `Engine/CompiledShader/<Name>.h` as `g_<Name>` byte arrays (AGENTS.md §2). Shader optimisation is on and debug information off **in both configurations**, so Debug and Release run the same bytecode.

## What this forecloses

- **Sub-pixel anything.** No rotation, no non-integer scaling and no smooth camera at the sprite level: every sprite lands on whole internal pixels, and the only rounding is the one in `IsoProjection` (`RoundToPixel`). Effects that need it, such as a smooth zoom, need a new pass and a new ADR.
- **Translucency.** With no blending, a semi-transparent pixel cannot be drawn. That matches ADR-001's art rule; shields or glows that want alpha would reopen both.
- **More than 127 sprite sheets at once** without moving to a larger table, which needs resource binding tier 2.
- **Shader Model 5.1 hardware.** Feature level 11_0 GPUs whose drivers lack SM 6.0 are refused at start-up rather than served by a second shader path.
- **Hot-loading shaders.** A shader change is a rebuild (AGENTS.md §2).

*Amended 2026-12-13 by [ADR-025](ADR-025-full-color-and-alpha.md): sprites now blend by straight alpha, back to front in the same CPU order, and the target's alpha blends so the frame stays opaque. Texels at alpha 0 are still discarded.*

## Left open

- **Text and UI.** There is none in the MVP; when there is, it goes into the same 640 × 360 image. *Settled otherwise by [ADR-021](ADR-021-hud-and-directwrite-text.md), 2026-12-13: since ADR-009 that image is scaled with the zoom, so the HUD is a third pass drawn into the window after it.*
- **The cost.** Nothing here has been profiled. At MVP counts — 13 objects and 200 stars a frame — it is two draw calls either way.
