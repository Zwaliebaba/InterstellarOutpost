# InterstellarOutpost Graphics Subsystem
## DX9-First Cleanup with DX12-Ready Architecture

**Document Version:** 4.1  
**Date:** Updated with Agent Execution Guide  
**Author:** Principal Graphics Engineer Analysis

---

## Executive Summary

The InterstellarOutpost graphics subsystem has been **rationalized**:
- ✅ Active DX9 rendering code (production-ready) via `Renderer` facade
- DX12 scaffolding/infrastructure (partial implementation, preserved for future)
- Clean abstraction layer via `IRenderBackend`

### Strategic Direction

**Goal:** Clean up and stabilize DX9 rendering while **preserving the DX12 migration path**.

This document provides:
1. Complete technical inventory of all graphics files
2. Target architecture that supports both DX9 (now) and DX12 (future)
3. Phased cleanup plan that maintains the abstraction layer

### Key Principles
- ✅ **KEEP** the `IRenderBackend` abstraction - enables future DX12
- ✅ **KEEP** the `Renderer` facade - API-agnostic game code
- ✅ **KEEP** DX12 infrastructure files - organized in separate folder
- ✅ **DX9Backend** is now the SOLE device owner 
- 🔧 **ORGANIZE** code for clear DX9/DX12 separation

### Completed Work
- ✅ **DX9Backend** enhanced with full device management (lost/reset/observers)
- ✅ **Screen.cpp** updated to use `Renderer::GetDX9Backend()`
- ✅ **Dx6TexMan.cpp** updated to use `Renderer::GetDX9Backend()`
- ✅ **Transform system** migrated to DirectXMath (matrix stack now uses `XMFLOAT4X4`/`XMMATRIX`)
- ✅ **MathCommon.h** created with angle conversion utilities
- ✅ **DeviceManager** consolidated into DX9Backend (files removed)
- ✅ **Phase 1** VS Filters organized (DX9/DX12/Renderer/Transform)
- ✅ **Phase 2** DX9 Backend stabilized (device ownership verified, IRenderBackend complete)

---

## 1. Technical Inventory

### 1.1 File Categorization Overview

| Category | File Count | Action | Status |
|----------|-----------|--------|--------|
| **Core DX9** | 8 | ✅ KEEP & Stabilize | Production rendering |
| **DX12 Infrastructure** | 20 | ✅ KEEP & Maintain | Future migration path |
| **Abstraction Layer** | 8 | ✅ KEEP | Multi-API support |
| **Legacy PIE System** | 14 | ✅ KEEP | Stable primitives |
| **Shared Utilities** | 6 | ✅ KEEP | API-agnostic helpers |
| **Transform System** | 3 | 🔧 CLEANUP | Remove macro compatibility layer |


---

### 1.2 Detailed File Inventory

#### 1.2.1 Core DX9 Files (ACTIVE - Production Code)

| File | Lines | Purpose | Dependencies |
|------|-------|---------|--------------|
| `DX9Backend.h` | ~280 | DX9 IRenderBackend + full device management | d3d9.h, IRenderBackend.h, winrt/base.h |
| `DX9Backend.cpp` | ~900+ | Device creation, resources, rendering, lost/reset | DX9Backend.h |
| `Screen.cpp` | ~600 | Display/present management | Renderer.h, DX9Backend.h |
| `Screen.h` | ~80 | Screen interface | - |
| `D3drender.h` | ~40 | Legacy D3D render functions | d3d9.h, pieState.h |
| `D3drender.cpp` | ~500 | D3D9 render state, drawing | d3d9.h |
| `Texd3d.h` | ~30 | DX9 texture page structure | d3d9.h |
| `Texd3d.cpp` | ~600 | Texture management | Texd3d.h |
| `Dx6TexMan.cpp` | ~420 | Texture manager | Renderer.h, DX9Backend.h |

**Note:** DeviceManager has been consolidated into DX9Backend - it is now the SOLE device owner.

**Total: ~3,450 lines of core DX9 code**

---

#### 1.2.2 DX12 Infrastructure Files (FUTURE - Maintained Alongside DX9)

| File | Lines | Purpose | Migration Status |
|------|-------|---------|-----------------|
| `GraphicsCore.h` | 136 | DX12 device/swapchain management | Scaffolding ready |
| `GraphicsCore.cpp` | ~400 | DX12 initialization, present | Needs completion |
| `GraphicsCommon.h` | 50 | D3D12 state descriptors | Ready |
| `GraphicsCommon.cpp` | ~150 | D3D12 sampler/blend/depth states | Ready |
| `DescriptorHeap.h` | ~100 | D3D12 descriptor management | Ready |
| `DescriptorHeap.cpp` | ~100 | Descriptor allocation | Ready |
| `GpuResource.h` | 60 | D3D12 resource wrapper | Ready |
| `GpuBuffer.h` | 50 | D3D12 buffer abstraction | Ready |
| `GpuBuffer.cpp` | ~100 | Buffer creation | Ready |
| `ResourceStateTracker.h` | 21 | D3D12 barrier management | Ready |
| `ResourceStateTracker.cpp` | ~80 | Barrier batching | Ready |
| `SamplerManager.h` | 48 | D3D12 sampler cache | Ready |
| `SamplerManager.cpp` | 36 | Sampler descriptor creation | Ready |
| `RootSignature.h` | ~150 | D3D12 root signature builder | Ready |
| `RootSignature.cpp` | ~200 | Root signature creation | Ready |
| `PipelineState.h` | ~100 | D3D12 PSO management | Ready |
| `PipelineState.cpp` | ~150 | PSO creation/caching | Ready |
| `FrameResource.h/cpp` | ~150 | Per-frame resources | Ready |
| `d3dx12.h` | ~2000 | D3D12 helper library (Microsoft) | Ready |
| `DX12Backend.h` | 130 | IRenderBackend implementation | Stub - needs work |
| `DX12Backend.cpp` | ~220 | Backend implementation | Stub - needs work |
| `DeviceNotify.h` | ~50 | Device lost callbacks | Ready |

**Total: ~4,300 lines of DX12 infrastructure (PRESERVE for future migration)**

---


#### 1.2.3 Abstraction Layer Files (KEEP - Essential for DX12 Migration)

| File | Lines | Purpose | Recommendation |
|------|-------|---------|----------------|
| `IRenderBackend.h` | 200 | Abstract backend interface | **KEEP** - Core abstraction for multi-API |
| `Renderer.h` | ~250 | Unified facade API | **KEEP** - Game code interface |
| `Renderer.cpp` | ~400 | Facade routing | **KEEP** - Backend switching logic |
| `RenderHandles.h` | ~180 | Opaque resource handles | **KEEP** - API-agnostic handles |
| `RenderTypes.h` | ~120 | API-agnostic types | **KEEP** - Shared enums |
| `RenderStateCache.h` | ~80 | State deduplication | **KEEP** - Performance optimization |
| `RenderCompat.h` | ~50 | Compatibility helpers | **KEEP** - Transition helpers |
| `VertexTypes.h` | ~60 | Vertex structures | **KEEP** - Shared vertex formats |

**Total: ~1,340 lines - PRESERVE for DX12 migration path**

---

#### 1.2.4 Legacy PIE Rendering System (KEEP)

| File | Purpose | Status |
|------|---------|--------|
| `Piedraw.cpp` | 3D shape rendering | Stable, uses DX9 |
| `pieState.h/cpp` | Render state management | Core functionality |
| `pieMatrix.h/cpp` | Transformation matrices | Math utilities |
| `pieBlitFunc.h/cpp` | 2D blitting operations | UI rendering |
| `pieClip.h/cpp` | Clipping operations | Required |
| `pieDef.h` | PIE type definitions | Core types |
| `piefunc.h/cpp` | PIE helper functions | Utilities |
| `pieMode.h/cpp` | Display mode management | Configuration |
| `piePalette.h/cpp` | Color palette management | Legacy support |
| `pieTexture.h/cpp` | Texture management | Required |
| `pieTypes.h` | PIE type definitions | Core types |

**These files are stable and essential - minimal changes needed**

---

#### 1.2.5 Shared/Utility Files (KEEP)

| File | Purpose |
|------|---------|
| `Color.h` | Color type definitions (API-agnostic) |
| `DirectXHelper.h` | DX error checking macros |
| `DDSTextureLoader.h/cpp` | DDS texture loading |
| `d3dmode.h` | Display mode enumeration |
| `Imd.h/cpp` | IMD model format handling |
| `ImdLoad.h/cpp` | IMD loading |

---

### 1.3 Dependency Graph (Target Architecture)

```
                    ???????????????????????????????
                    ?    Game Code (Gameplay)     ?
                    ?    (API-Agnostic)           ?
                    ???????????????????????????????
                                  ?
                    ???????????????????????????????
                    ?     Renderer Facade         ?
                    ?   (Renderer.h/.cpp)         ?
                    ?   Backend-agnostic API      ?
                    ???????????????????????????????
                                  ?
                    ???????????????????????????????
                    ?     IRenderBackend          ?
                    ?   (Abstract Interface)      ?
                    ???????????????????????????????
                                  ?
          ?????????????????????????????????????????????????
          ?                                               ?
?????????????????????                         ?????????????????????
?   DX9Backend      ?  ??? ACTIVE             ?   DX12Backend     ?  ??? FUTURE
?   (Production)    ?                         ?   (Scaffolding)   ?
?????????????????????                         ?????????????????????
? • DX9Context      ?                         ? • GraphicsCore    ?
? • DeviceManager   ?                         ? • DescriptorHeap  ?
? • Screen          ?                         ? • GpuResource     ?
? • D3drender       ?                         ? • PipelineState   ?
? • Texd3d          ?                         ? • RootSignature   ?
?????????????????????                         ?????????????????????
          ?                                             ?
?????????????????????                         ?????????????????????
?   Direct3D 9      ?                         ?   Direct3D 12     ?
?   (d3d9.dll)      ?                         ?   (d3d12.dll)     ?
?????????????????????                         ?????????????????????
```

---

## 2. Target End-State: DX9-First with DX12-Ready Architecture

### 2.1 Architecture Goals

1. **DX9 Active**: DX9 is the production rendering backend
2. **DX12 Reserved**: DX12 infrastructure preserved for future migration
3. **Clean Abstraction**: `IRenderBackend` enables seamless backend switching
4. **Organized Structure**: Clear separation between DX9 and DX12 code
5. **Stable Foundation**: PIE system and game code unchanged

### 2.2 Target File Structure (VS Filters Only)

**Note:** This is a VIRTUAL organization via `.vcxproj.filters` - files remain physically in `Neuron/`.

```
Graphics (VS Filter)/
+-- Backends/
|   +-- DX9/                        # ACTIVE - Production rendering
|   |   +-- DX9Backend.h/cpp        (IRenderBackend + sole device owner)
|   |   +-- Screen.h/cpp            (display management)
|   |   +-- D3drender.h/cpp         (legacy render functions)
|   |   +-- Texd3d.h/cpp            (texture management)
|   |   +-- Dx6TexMan.cpp           (texture manager)
|   |
|   +-- DX12/                       # FUTURE - Maintained alongside DX9
|       +-- DX12Backend.h/cpp       (IRenderBackend stub)
|       +-- GraphicsCore.h/cpp      (device/swapchain)
|       +-- GraphicsCommon.h/cpp    (state descriptors)
|       +-- DescriptorHeap.h/cpp    (descriptor management)
|       +-- GpuResource.h           (resource wrapper)
|       +-- GpuBuffer.h/cpp         (buffer abstraction)
|       +-- ResourceStateTracker.h/cpp (barrier management)
|       +-- SamplerManager.h/cpp    (sampler cache)
|       +-- RootSignature.h/cpp     (root signature builder)
|       +-- PipelineState.h/cpp     (PSO management)
|       +-- d3dx12.h                (Microsoft helper library)
|
+-- Renderer/                       # API-Agnostic Layer
|   +-- IRenderBackend.h            (abstract interface)
|   +-- Renderer.h/cpp              (facade with backend switching)
|   +-- RenderHandles.h             (opaque handles)
|   +-- RenderTypes.h               (enums, constants)
|   +-- RenderStateCache.h          (state optimization)
|   +-- VertexTypes.h               (vertex structures)
|
+-- Transform/                      # Transform System  
|   +-- Transform.h/cpp             (DirectXMath matrix stack)
|   +-- pieMatrix.h                 (compatibility shim - TO REMOVE)
|
+-- ivis02/                         # Legacy PIE System (existing filter)
    +-- Piedraw.cpp
    +-- pieState.h/cpp
    +-- pieBlitFunc.h/cpp
    +-- pieClip.h/cpp
    +-- pieDef.h
    +-- piefunc.h/cpp
    +-- pieMode.h/cpp
    +-- piePalette.h/cpp
    +-- pieTexture.h/cpp
    +-- pieTypes.h
```

### 2.3 Backend Selection Model

```cpp
// Renderer.cpp - Backend selection (preserved for DX12 migration)
BOOL Initialize(HWND hwnd, uint32_t width, uint32_t height, BOOL windowed, BOOL useDX12)
{
    if (useDX12 && IsDX12Available())
    {
        s_pBackend = CreateDX12Backend();  // Future: returns functional backend
    }
    
    if (!s_pBackend)
    {
        s_pBackend = CreateDX9Backend();   // Current: always used
    }
    
    return s_pBackend->Initialize(hwnd, width, height, windowed);
}
```

### 2.4 Renderer Interface (API-Agnostic - Unchanged)

```cpp
// Renderer.h - Keeps full API-agnostic interface
#pragma once
#include "RenderTypes.h"
#include "IRenderBackend.h"

namespace Renderer
{
    // Lifecycle
    BOOL Initialize(HWND hwnd, uint32_t width, uint32_t height, BOOL windowed, BOOL useDX12 = FALSE);
    void Shutdown();
    
    // Frame management
    void BeginFrame();
    void EndFrame();
    void Present(ClearMode clearMode);
    
    // State (works with any backend)
    void SetDepthMode(DepthMode mode);
    void SetBlendMode(BlendMode mode);
    void SetFogEnabled(BOOL enable);
    
    // Backend access (for advanced use)
    IRenderBackend* GetBackend();
    const BackendCaps* GetCaps();
}
```

---

## 3. Phased Cleanup Plan

### Phase 1: Organize VS Filters (Week 1)
**Risk: LOW | No code changes, only project organization**

#### 1.1 Update .vcxproj.filters
Reorganize existing files into logical filter groups:
- Create `Graphics/Backends/DX9` filter
- Create `Graphics/Backends/DX12` filter  
- Create `Graphics/Renderer` filter
- Create `Graphics/Transform` filter (for Transform.h/cpp, pieMatrix.h)

#### 1.2 DX9 Backend Filter
Move to `Graphics/Backends/DX9`:
- [ ] `DX9Backend.h/cpp`
- [ ] `Screen.h/cpp`
- [ ] `D3drender.h/cpp`
- [ ] `Texd3d.h/cpp`
- [ ] `Dx6TexMan.cpp`

#### 1.3 DX12 Backend Filter
Move to `Graphics/Backends/DX12`:
- [ ] `DX12Backend.h/cpp`
- [ ] `GraphicsCore.h/cpp`
- [ ] `GraphicsCommon.h/cpp`
- [ ] `DescriptorHeap.h/cpp`
- [ ] `GpuResource.h`
- [ ] `GpuBuffer.h/cpp`
- [ ] `ResourceStateTracker.h/cpp`
- [ ] `SamplerManager.h/cpp`
- [ ] `RootSignature.h/cpp`
- [ ] `PipelineState.h/cpp`
- [ ] `FrameResource.h/cpp`
- [ ] `d3dx12.h`
- [ ] `DeviceNotify.h`

#### 1.4 Renderer Filter
Move to `Graphics/Renderer`:
- [ ] `IRenderBackend.h`
- [ ] `Renderer.h/cpp`
- [ ] `RenderHandles.h`
- [ ] `RenderTypes.h`
- [ ] `RenderStateCache.h`
- [ ] `VertexTypes.h`

---

### Phase 2: Stabilize DX9 Backend (Week 1-2)
**Risk: MEDIUM | Core rendering changes**

#### 2.1 Verify DX9Backend Device Ownership
- DX9Backend is SOLE device owner (already done)
- Verify all DX9 code queries device from `Renderer::GetDX9Backend()`
- Remove any remaining duplicate device pointers

#### 2.2 Complete DX9Backend Implementation
- Verify all `IRenderBackend` methods are implemented
- Add missing functionality from `D3drender.cpp`
- Ensure device lost/reset handling works through abstraction

#### 2.3 Migrate PIE System to Use Renderer Facade
- Replace direct D3D9 calls with `Renderer::` calls where possible
- Keep legacy paths for complex PIE rendering
- Document which PIE functions still need direct D3D9 access

---

### Phase 3: Remove Legacy Macro Compatibility Layer (Week 2-4)
**Risk: MEDIUM | Many files affected but changes are mechanical**

#### 3.1 Overview

The Transform system has ALREADY been migrated to DirectXMath internally. 
The remaining work is to **eliminate the macro compatibility layer** in `Transform.h` and `pieMatrix.h`.

**Current State:**
- `Transform.h` uses DirectXMath (`XMFLOAT4X4`, `XMMATRIX`, etc.)
- Legacy macros (`pie_MatBegin`, `pie_MatRotY`, etc.) are #defined to call `Transform::` functions
- `pieMatrix.h` is a shim that just includes `Transform.h`

**Goal:** Replace all legacy macro calls with direct `Transform::` namespace calls.

#### 3.2 Macro Compatibility Layer to Remove

From `Transform.h` (lines 183-244):
```cpp
// TO BE REMOVED:
#define pie_MatInit()           Transform::Initialize()
#define pie_MatBegin()          Transform::Push()
#define pie_MatEnd()            Transform::Pop()
#define pie_MatRotX(a)          Transform::RotateX(a)
#define pie_MatRotY(a)          Transform::RotateY(a)
#define pie_MatRotZ(a)          Transform::RotateZ(a)
#define pie_MATTRANS(X, Y, Z)   Transform::SetTranslation(X, Y, Z)
#define pie_TRANSLATE(x, y, z)  { ... }
#define pie_ROTATE_PROJECT(...) { ... }
// etc.
```

Also remove:
- `psMatrix` global pointer alias
- `pieMatrix.h` file entirely

#### 3.3 Migration Pattern

**Before (legacy macro):**
```cpp
pie_MatBegin();
pie_MatRotY(psObj->direction);
pie_MATTRANS(psObj->x, psObj->y, psObj->z);
pie_Draw3DShape(shape, ...);
pie_MatEnd();
```

**After (direct namespace calls):**
```cpp
Transform::Push();
Transform::RotateY(psObj->direction);
Transform::SetTranslation(psObj->x, psObj->y, psObj->z);
pie_Draw3DShape(shape, ...);
Transform::Pop();
```

#### 3.4 Files Requiring Updates

**Neuron Engine (6 files):**
| File | Macro Usage | Complexity |
|------|-------------|------------|
| `Piedraw.cpp` | Core shape rendering | HIGH |
| `Anim.cpp` | Animation transforms | MEDIUM |
| `Bspimd.cpp` | BSP model rendering | MEDIUM |
| `Imdload.cpp` | Model loading | LOW |
| `PieMode.cpp` | Mode setup | LOW |
| `Renderer.cpp` | Facade layer | MEDIUM |

**Game Code (23 files):**
| File | Complexity | Notes |
|------|------------|-------|
| `Display3d.cpp` | HIGH | Main 3D display - largest |
| `Component.cpp` | HIGH | Component rendering |
| `Bucket3d.cpp` | HIGH | Render bucket system |
| `Effects.cpp` | MEDIUM | Visual effects |
| `Projectile.cpp` | MEDIUM | Projectile rendering |
| `Bridge.cpp` | MEDIUM | Bridge rendering |
| `Droid.cpp` | MEDIUM | Droid rendering |
| `Structure.cpp` | MEDIUM | Structure rendering |
| `Atmos.cpp` | LOW | Atmospheric effects |
| `Design.cpp` | LOW | Design screen |
| `Geometry.cpp` | LOW | Geometry helpers |
| `IntDisplay.cpp` | LOW | Interface display |
| `Lighting.cpp` | LOW | Lighting setup |
| `MapDisplay.cpp` | LOW | Map display |
| `Environ.cpp` | LOW | Environment rendering |
| Remaining files... | LOW | Various UI/systems |

#### 3.5 Migration Steps

**Step 1: Update includes**
- Change `#include "pieMatrix.h"` to `#include "Transform.h"`

**Step 2: Replace macros (mechanical find/replace)**
| Old Macro | New Call |
|-----------|----------|
| `pie_MatInit()` | `Transform::Initialize()` |
| `pie_MatBegin()` | `Transform::Push()` |
| `pie_MatEnd()` | `Transform::Pop()` |
| `pie_MatRotX(a)` | `Transform::RotateX(a)` |
| `pie_MatRotY(a)` | `Transform::RotateY(a)` |
| `pie_MatRotZ(a)` | `Transform::RotateZ(a)` |
| `pie_MATTRANS(x,y,z)` | `Transform::SetTranslation(x,y,z)` |
| `pie_TRANSLATE(x,y,z)` | `Transform::Translate(x,y,z)` |
| `pie_SetGeometricOffset(x,y)` | `Transform::SetScreenCenter(x,y)` |
| `pie_RotProj(v3d,v2d)` | `Transform::Project(v3d,v2d)` |
| `psMatrix` | `Transform::GetMatrixPtr()` |

**Step 3: Remove global pointer usage**
- Replace `psMatrix->_41` with `Transform::GetMatrixPtr()->_41` or better abstractions

**Step 4: Delete compatibility files**
- [ ] Remove macro definitions from `Transform.h` (lines 147-244)
- [ ] Delete `pieMatrix.h`
- [ ] Remove `pieMatrix.h` from project files

#### 3.6 Risk Mitigation
- Migrate one file at a time
- Build and test after each file
- Use consistent search/replace patterns
- Preserve the Transform:: API (don't change the underlying implementation)

---

### Phase 4: Strengthen Abstraction Layer (Week 4-5)
**Risk: LOW | Improving existing code**

#### 4.1 Review IRenderBackend Interface
- Ensure interface supports both DX9 and DX12 patterns
- Add any missing methods needed for DX12 (command lists, barriers)
- Document DX12-specific requirements in comments

#### 4.2 Add Backend Capability Flags
```cpp
// IRenderBackend.h
struct BackendCaps
{
    // Existing fields...
    
    // DX12 readiness indicators
    bool supportsCommandLists;
    bool requiresExplicitBarriers;
    bool supportsPSO;
};
```

#### 4.3 Document Migration Points
- Add `// DX12_MIGRATION:` comments where DX12 will differ
- Create migration checklist in code comments

---

### Phase 5: Documentation & Testing (Week 5-6)
**Risk: LOW | No code changes**

#### 5.1 Update Documentation
- [ ] Update `copilot-instructions.md` with new file structure
- [ ] Document backend switching mechanism
- [ ] Document Transform:: API usage patterns

#### 5.2 Verification Testing
- [ ] Full build
- [ ] Runtime testing of all rendering paths
- [ ] Device lost/reset testing
- [ ] Visual regression testing after macro removal

#### 5.3 Create DX12 Migration Roadmap
- Document what's needed to complete DX12Backend
- Prioritize DX12 features (basic rendering → advanced)
- Estimate effort for full DX12 support

---

## 4. File Status Summary

### 4.1 DX9 Files (ACTIVE - Production)
| File | Action | Priority |
|------|--------|----------|
| `DX9Backend.h/cpp` | Organize in VS filter, stabilize | HIGH |
| `Screen.h/cpp` | Organize in VS filter | MEDIUM |
| `D3drender.h/cpp` | Organize in VS filter, consolidate | MEDIUM |
| `Texd3d.h/cpp` | Organize in VS filter | LOW |
| `Dx6TexMan.cpp` | Organize in VS filter | LOW |

### 4.2 DX12 Files (FUTURE - Maintained)
| File | Action | Notes |
|------|--------|-------|
| `DX12Backend.h/cpp` | Organize in VS filter | Stub implementation |
| `GraphicsCore.h/cpp` | Organize in VS filter | Device management |
| `GraphicsCommon.h/cpp` | Organize in VS filter | State descriptors |
| `DescriptorHeap.h/cpp` | Organize in VS filter | Heap management |
| `GpuResource.h` | Organize in VS filter | Resource wrapper |
| `GpuBuffer.h/cpp` | Organize in VS filter | Buffer types |
| `ResourceStateTracker.h/cpp` | Organize in VS filter | Barrier batching |
| `SamplerManager.h/cpp` | Organize in VS filter | Sampler cache |
| `RootSignature.h/cpp` | Organize in VS filter | Signature builder |
| `PipelineState.h/cpp` | Organize in VS filter | PSO management |
| `FrameResource.h/cpp` | Organize in VS filter | Per-frame resources |
| `d3dx12.h` | Organize in VS filter | Microsoft helpers |
| `DeviceNotify.h` | Organize in VS filter | Device callbacks |


### 4.3 Abstraction Layer (KEEP - Essential)
| File | Action | Notes |
|------|--------|-------|
| `IRenderBackend.h` | **KEEP** - Core interface | Multi-API support |
| `Renderer.h/cpp` | **KEEP** - Game-facing API | Backend switching |
| `RenderHandles.h` | **KEEP** - Opaque handles | API agnostic |
| `RenderTypes.h` | **KEEP** - Shared types | Enums, constants |
| `RenderStateCache.h` | **KEEP** - Optimization | State batching |
| `VertexTypes.h` | **KEEP** - Vertex formats | Shared structures |

### 4.4 Transform System (CLEANUP - Phase 3)
| File | Lines | Action | Reason |
|------|-------|--------|--------|
| `Transform.h` | ~244 | **CLEANUP** | Remove macro definitions (lines 147-244) |
| `Transform.cpp` | ~200 | **KEEP** | DirectXMath implementation is good |
| `pieMatrix.h` | ~48 | **DELETE** | Compatibility shim no longer needed |

**Current State:**
- Transform.h/cpp already uses DirectXMath internally ✅
- Legacy macros (`pie_MatBegin`, etc.) are just #defines to `Transform::` functions
- `pieMatrix.h` is just an include wrapper

**Cleanup Required:**
- Remove ~100 lines of macro definitions from Transform.h
- Delete pieMatrix.h
- Update 29 files to use `Transform::` directly instead of macros

### 4.5 Files Requiring Macro-to-Namespace Migration (29 files)

**Neuron Engine (6 files):**
| File | Complexity | Matrix Usage |
|------|------------|--------------|
| `Piedraw.cpp` | HIGH | Core 3D shape rendering |
| `Anim.cpp` | MEDIUM | Animation transforms |
| `Bspimd.cpp` | MEDIUM | BSP model rendering |
| `Imdload.cpp` | LOW | Model loading |
| `PieMode.cpp` | LOW | Mode setup |
| `Renderer.cpp` | MEDIUM | Facade layer |

**Game Code (23 files):**
| File | Complexity | Matrix Usage |
|------|------------|--------------|
| `Display3d.cpp` | HIGH | Main 3D display - largest |
| `Component.cpp` | HIGH | Component rendering |
| `Bucket3d.cpp` | HIGH | Render bucket system |
| `Effects.cpp` | MEDIUM | Visual effects |
| `Projectile.cpp` | MEDIUM | Projectile rendering |
| `Bridge.cpp` | MEDIUM | Bridge rendering |
| `Droid.cpp` | MEDIUM | Droid rendering |
| `Structure.cpp` | MEDIUM | Structure rendering |
| `Atmos.cpp` | LOW | Atmospheric effects |
| `Design.cpp` | LOW | Design screen |
| `Geometry.cpp` | LOW | Geometry helpers |
| `IntDisplay.cpp` | LOW | Interface display |
| `Lighting.cpp` | LOW | Lighting setup |
| `MultiInt.cpp` | LOW | Multiplayer interface |
| `Multilimit.cpp` | LOW | Multiplayer limits |
| `MultiMenu.cpp` | LOW | Multiplayer menu |
| `Radar.cpp` | LOW | Radar display |
| `Target.cpp` | LOW | Targeting system |
| `Transporter.cpp` | LOW | Transporter UI |
| `WarCAM.cpp` | LOW | Camera system |

---

## 5. Risk Assessment

| Risk | Likelihood | Impact | Mitigation |
|------|-----------|--------|------------|
| Breaking DX9 rendering | Low | High | Incremental changes, test each phase |
| VS filter changes break solution | Low | Low | Backup filters before changes |
| PIE system regression | Low | High | PIE implementation unchanged |
| DX12 code bit-rots | Low | Medium | Maintained alongside, periodic builds |
| **Macro removal breaks rendering** | **Low** | **Medium** | **Mechanical replacement, test each file** |
| **Missing macro conversion** | **Medium** | **Low** | **Search for remaining pie_ prefixes** |

---

## 6. Success Criteria

1. **Build succeeds** with organized VS filter structure
2. **DX9 rendering** works identically to current state
3. **DX12 code** compiles and is maintained alongside DX9
4. **Clear separation** between DX9 and DX12 code in VS filters
5. **Abstraction layer** preserved and documented
6. **pieMatrix.h DELETED**
7. **All legacy macros removed** from Transform.h
8. **All code uses `Transform::` namespace** directly (no pie_ macros)

---

## 7. Future DX12 Migration Roadmap

When ready to implement DX12, the following steps are required:

### 7.1 DX12Backend Implementation Checklist
- [ ] Complete `DX12Backend::Initialize()` - device, queue, swap chain
- [ ] Implement descriptor heap management
- [ ] Create root signature for shaders
- [ ] Compile basic shaders (no fixed-function in DX12)
- [ ] Implement PSO creation and caching
- [ ] Implement command list recording
- [ ] Add fence-based synchronization
- [ ] Implement all `IRenderBackend` methods

### 7.2 Estimated Effort
| Component | Estimated Hours | Complexity |
|-----------|----------------|------------|
| Device/SwapChain setup | 16-24 | Medium |
| Descriptor heaps | 8-16 | Medium |
| Shader compilation | 24-40 | High |
| PSO management | 16-24 | High |
| Command lists | 16-24 | Medium |
| Resource management | 24-32 | High |
| Testing/debugging | 40-60 | High |
| **Total** | **144-220 hours** | - |

### 7.3 DX12 Migration Triggers
Consider DX12 migration when:
- Windows 7 support no longer required
- Need advanced features (ray tracing, mesh shaders)
- Performance bottlenecks identified in DX9 path
- Team has DX12 expertise available

---

## 8. Appendix: Macro Migration Examples

### 8.1 Before/After Pattern

**Current (legacy macros):**
```cpp
#include "pieMatrix.h"

pie_MatBegin();
pie_MatRotY(psObj->direction);
pie_MatRotX(psObj->pitch);
pie_MATTRANS(psObj->x, psObj->y, psObj->z);
pie_Draw3DShape(pShape, 0, psDroid->player, WZCOL_WHITE, 0, 0, 0);
pie_MatEnd();
```

**Target (direct namespace calls):**
```cpp
#include "Transform.h"

Transform::Push();
Transform::RotateY(psObj->direction);
Transform::RotateX(psObj->pitch);
Transform::SetTranslation(psObj->x, psObj->y, psObj->z);
pie_Draw3DShape(pShape, 0, psDroid->player, WZCOL_WHITE, 0, 0, 0);
Transform::Pop();
```

### 8.2 Complete Macro Replacement Table

| Legacy Macro | Replacement |
|--------------|-------------|
| `pie_MatInit()` | `Transform::Initialize()` |
| `pie_MatReset()` | `Transform::Reset()` |
| `pie_MatBegin()` | `Transform::Push()` |
| `pie_MatEnd()` | `Transform::Pop()` |
| `pie_MatRotX(a)` | `Transform::RotateX(a)` |
| `pie_MatRotY(a)` | `Transform::RotateY(a)` |
| `pie_MatRotZ(a)` | `Transform::RotateZ(a)` |
| `pie_MatRotXr(r)` | `Transform::RotateXRadians(r)` |
| `pie_MatRotYr(r)` | `Transform::RotateYRadians(r)` |
| `pie_MatRotZr(r)` | `Transform::RotateZRadians(r)` |
| `pie_MATTRANS(x,y,z)` | `Transform::SetTranslation(x,y,z)` |
| `pie_TRANSLATE(x,y,z)` | `Transform::Translate(x,y,z)` |
| `pie_SetGeometricOffset(x,y)` | `Transform::SetScreenCenter(x,y)` |
| `pie_RotProj(v3d,v2d)` | `Transform::Project(v3d,v2d)` |
| `pie_VectorNormalise(v)` | `Transform::NormalizeVector(v)` |
| `pie_SurfaceNormal(...)` | `Transform::SurfaceNormal(...)` |
| `psMatrix` | `Transform::GetMatrixPtr()` |
| `psMatrix->_41` | `Transform::GetMatrixPtr()->_41` |

### 8.3 Angle Conversion (Already in Transform.h)

The angle conversion utilities are already available in `Transform.h`:
```cpp
// Already available - no changes needed
Transform::AngleToRadians(int32_t angle)   // 65536 = 2π
Transform::RadiansToAngle(float radians)
Transform::DegreesToRadians(float degrees)
Transform::RadiansToDegrees(float radians)
```

Trig macros in Transform.h also remain available:
```cpp
SIN(X)   // Uses legacy angle format
COS(X)
SINd(d)  // Uses degrees
COSd(d)
```

---

## 9. Appendix: File Line Counts

| Category | Current Lines | After Cleanup | Change |
|----------|--------------|---------------|--------|
| DX12 Infrastructure | ~4,300 | ~4,300 | Maintained |
| Abstraction Layer | ~1,340 | ~1,340 | Preserved |
| DX9 Core | ~3,450 | ~3,450 | Stabilized |
| PIE System | ~4,000 | ~4,000 | Unchanged |
| Transform System | ~492 | ~400 | ~100 lines of macros removed |
| **pieMatrix.h** | **~48** | **0** | **DELETED** |

### Files Changed
| File | Action | Lines Changed |
|------|--------|---------------|
| `Transform.h` | Remove macro definitions | -~100 lines |
| `pieMatrix.h` | Delete file | -48 lines |
| 29 source files | Replace macros with namespace calls | ~0 net (refactor) |

---

## 10. Appendix: Estimated Effort Summary

| Phase | Weeks | Effort | Risk |
|-------|-------|--------|------|
| Phase 1: Organize VS Filters | 1 | Low | Low |
| Phase 2: Stabilize DX9 | 1-2 | Medium | Medium |
| **Phase 3: Remove Macro Layer** | **2-4** | **Medium** | **Medium** |
| Phase 4: Strengthen Abstraction | 4-5 | Low | Low |
| Phase 5: Documentation | 5-6 | Low | Low |
| **Total** | **5-6 weeks** | - | - |

**Phase 3 Breakdown (Macro Removal):**
| Task | Estimated Hours |
|------|----------------|
| Update 6 Neuron files | 8-12 |
| Update 23 Game files | 16-24 |
| Remove macros from Transform.h | 2 |
| Delete pieMatrix.h | 1 |
| Testing & debugging | 8-12 |
| **Total Phase 3** | **35-51 hours** |

---

## 11. Appendix: Agent Execution Guide

This appendix provides structured task definitions for automated execution by a Copilot Agent.

### 11.1 Execution Principles

1. **Atomic Tasks**: Each task modifies ONE file only
2. **Build Verification**: Every task ends with a build check
3. **Ordered Execution**: Tasks have explicit dependencies
4. **Rollback Ready**: Each task can be reverted independently
5. **No Parallel Execution**: Tasks run sequentially

### 11.2 Global Preconditions

Before starting any phase, verify:
```
PRECONDITION: Build succeeds
COMMAND: msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86 /v:minimal
EXPECTED: Build succeeded. 0 Error(s)
```

### 11.3 Phase 3 Task Queue: Remove Macro Compatibility Layer

#### Execution Order (Dependency-Based)

Files are ordered LOW→HIGH complexity. Early files validate the pattern before tackling complex files.

```
EXECUTION_ORDER:
  BATCH_1_NEURON_LOW:
    - TASK-P3-001: Neuron/Renderer.cpp     (validates Transform:: API)
    - TASK-P3-002: Neuron/PieMode.cpp      (low complexity)
    - TASK-P3-003: Neuron/Imdload.cpp      (low complexity)
  
  BATCH_2_NEURON_MEDIUM:
    - TASK-P3-004: Neuron/Anim.cpp         (medium)
    - TASK-P3-005: Neuron/Bspimd.cpp       (medium)
  
  BATCH_3_NEURON_HIGH:
    - TASK-P3-006: Neuron/Piedraw.cpp      (HIGH - core rendering)
  
  BATCH_4_GAME_LOW:
    - TASK-P3-007: InterstellarOutpost/Atmos.cpp
    - TASK-P3-008: InterstellarOutpost/Design.cpp
    - TASK-P3-009: InterstellarOutpost/Geometry.cpp
    - TASK-P3-010: InterstellarOutpost/IntDisplay.cpp
    - TASK-P3-011: InterstellarOutpost/Lighting.cpp
    - TASK-P3-012: InterstellarOutpost/MapDisplay.cpp
    - TASK-P3-013: InterstellarOutpost/Environ.cpp
    - TASK-P3-014: InterstellarOutpost/MultiInt.cpp
    - TASK-P3-015: InterstellarOutpost/Multilimit.cpp
    - TASK-P3-016: InterstellarOutpost/MultiMenu.cpp
    - TASK-P3-017: InterstellarOutpost/Radar.cpp
    - TASK-P3-018: InterstellarOutpost/Target.cpp
    - TASK-P3-019: InterstellarOutpost/Transporter.cpp
    - TASK-P3-020: InterstellarOutpost/WarCAM.cpp
  
  BATCH_5_GAME_MEDIUM:
    - TASK-P3-021: InterstellarOutpost/Effects.cpp
    - TASK-P3-022: InterstellarOutpost/Projectile.cpp
    - TASK-P3-023: InterstellarOutpost/Bridge.cpp
    - TASK-P3-024: InterstellarOutpost/Droid.cpp
    - TASK-P3-025: InterstellarOutpost/Structure.cpp
  
  BATCH_6_GAME_HIGH:
    - TASK-P3-026: InterstellarOutpost/Component.cpp
    - TASK-P3-027: InterstellarOutpost/Bucket3d.cpp
    - TASK-P3-028: InterstellarOutpost/Display3d.cpp  (LARGEST - do last)
  
  BATCH_7_CLEANUP:
    - TASK-P3-029: Remove macros from Neuron/Transform.h
    - TASK-P3-030: Delete Neuron/pieMatrix.h
    - TASK-P3-031: Final verification
```

---

### 11.4 Task Definitions

#### TASK-P3-001: Migrate Neuron/Renderer.cpp

```yaml
TASK_ID: P3-001
FILE: Neuron/Renderer.cpp
COMPLEXITY: MEDIUM
DESCRIPTION: Migrate Renderer.cpp from legacy macros to Transform:: namespace

PRECONDITIONS:
  - File exists: Neuron/Renderer.cpp
  - Build succeeds before changes

OPERATIONS:
  1. REPLACE_INCLUDE:
     OLD: '#include "pieMatrix.h"'
     NEW: '#include "Transform.h"'
  
  2. REPLACE_ALL (in order):
     - 'pie_MatBegin()'     -> 'Transform::Push()'
     - 'pie_MatEnd()'       -> 'Transform::Pop()'
     - 'pie_MatRotX('       -> 'Transform::RotateX('
     - 'pie_MatRotY('       -> 'Transform::RotateY('
     - 'pie_MatRotZ('       -> 'Transform::RotateZ('
     - 'pie_MATTRANS('      -> 'Transform::SetTranslation('
     - 'pie_TRANSLATE('     -> 'Transform::Translate('
     - 'pie_SetGeometricOffset(' -> 'Transform::SetScreenCenter('
     - 'pie_RotProj('       -> 'Transform::Project('
     - 'psMatrix->'         -> 'Transform::GetMatrixPtr()->'
     - 'psMatrix'           -> 'Transform::GetMatrixPtr()'
  
  3. DO_NOT_CHANGE:
     - 'pie_Draw3DShape' (not a matrix macro)
     - 'pie_SetDepthBufferStatus' (not a matrix macro)
     - Any other 'pie_' functions that are NOT in the macro table

VERIFICATION:
  COMMAND: msbuild Neuron/Neuron.vcxproj /p:Configuration=Debug /p:Platform=x86 /v:minimal
  EXPECTED: Build succeeded. 0 Error(s)

POSTCONDITIONS:
  - No 'pieMatrix.h' include in file
  - No 'pie_MatBegin', 'pie_MatEnd', 'pie_MatRot*', 'pie_MATTRANS' in file
  - Build succeeds

ROLLBACK:
  COMMAND: git checkout -- Neuron/Renderer.cpp

NEXT_TASK: P3-002
```

---

#### TASK-P3-002: Migrate Neuron/PieMode.cpp

```yaml
TASK_ID: P3-002
FILE: Neuron/PieMode.cpp
COMPLEXITY: LOW
DESCRIPTION: Migrate PieMode.cpp from legacy macros to Transform:: namespace

PRECONDITIONS:
  - TASK-P3-001 completed successfully
  - File exists: Neuron/PieMode.cpp

OPERATIONS:
  1. REPLACE_INCLUDE:
     OLD: '#include "pieMatrix.h"'
     NEW: '#include "Transform.h"'
     NOTE: May already include Transform.h - check first
  
  2. REPLACE_ALL (same pattern as P3-001)

VERIFICATION:
  COMMAND: msbuild Neuron/Neuron.vcxproj /p:Configuration=Debug /p:Platform=x86 /v:minimal
  EXPECTED: Build succeeded. 0 Error(s)

ROLLBACK:
  COMMAND: git checkout -- Neuron/PieMode.cpp

NEXT_TASK: P3-003
```

---

#### TASK-P3-006: Migrate Neuron/Piedraw.cpp (HIGH COMPLEXITY)

```yaml
TASK_ID: P3-006
FILE: Neuron/Piedraw.cpp
COMPLEXITY: HIGH
DESCRIPTION: Migrate core rendering file - CRITICAL, test thoroughly

PRECONDITIONS:
  - TASK-P3-001 through P3-005 completed successfully
  - File exists: Neuron/Piedraw.cpp

OPERATIONS:
  1. REPLACE_INCLUDE (if present):
     OLD: '#include "pieMatrix.h"'
     NEW: '#include "Transform.h"'
  
  2. REPLACE_ALL (same pattern)
  
  3. SPECIAL_HANDLING:
     - This file has heavy matrix usage
     - 'psMatrix' may appear in complex expressions
     - Verify each 'psMatrix' replacement contextually

VERIFICATION:
  COMMAND: msbuild Neuron/Neuron.vcxproj /p:Configuration=Debug /p:Platform=x86 /v:minimal
  EXPECTED: Build succeeded. 0 Error(s)

ADDITIONAL_VERIFICATION:
  - Search for remaining 'pie_Mat' patterns: should find 0
  - Search for remaining 'psMatrix': should find 0

ROLLBACK:
  COMMAND: git checkout -- Neuron/Piedraw.cpp

NEXT_TASK: P3-007
```

---

#### TASK-P3-028: Migrate InterstellarOutpost/Display3d.cpp (LARGEST)

```yaml
TASK_ID: P3-028
FILE: InterstellarOutpost/Display3d.cpp
COMPLEXITY: HIGH
DESCRIPTION: Migrate largest rendering file - do LAST in game files

PRECONDITIONS:
  - All prior P3 tasks completed successfully
  - File exists: InterstellarOutpost/Display3d.cpp

OPERATIONS:
  1. REPLACE_INCLUDE:
     OLD: '#include "pieMatrix.h"'
     NEW: '#include "Transform.h"'
  
  2. REPLACE_ALL (same pattern)
  
  3. SPECIAL_HANDLING:
     - File is ~3000+ lines
     - Multiple nested pie_MatBegin/pie_MatEnd blocks
     - Verify Push/Pop balance after migration

VERIFICATION:
  COMMAND: msbuild InterstellarOutpost/InterstellarOutpost.vcxproj /p:Configuration=Debug /p:Platform=x86 /v:minimal
  EXPECTED: Build succeeded. 0 Error(s)

BALANCE_CHECK:
  - Count 'Transform::Push()' occurrences
  - Count 'Transform::Pop()' occurrences  
  - MUST be equal

ROLLBACK:
  COMMAND: git checkout -- InterstellarOutpost/Display3d.cpp

NEXT_TASK: P3-029
```

---

#### TASK-P3-029: Remove Macros from Transform.h

```yaml
TASK_ID: P3-029
FILE: Neuron/Transform.h
COMPLEXITY: LOW
DESCRIPTION: Remove legacy macro definitions (lines 147-244)

PRECONDITIONS:
  - ALL file migration tasks (P3-001 through P3-028) completed
  - Full solution build succeeds
  - No files reference legacy macros

PRE_VERIFICATION:
  COMMAND: findstr /S /I "pie_MatBegin pie_MatEnd pie_MatRotX pie_MatRotY pie_MatRotZ pie_MATTRANS" *.cpp
  EXPECTED: No matches found (or only in Transform.h itself)

OPERATIONS:
  1. REMOVE lines 147-244 from Transform.h containing:
     - All '#define pie_*' macros
     - '#define psMatrix' alias
     - Legacy SIN/COS macros (keep if used elsewhere)
  
  2. KEEP:
     - Transform:: namespace functions (lines 1-145)
     - Transform::AngleToRadians and related utilities
     - SIN(X), COS(X) macros if still referenced

VERIFICATION:
  COMMAND: msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86 /v:minimal
  EXPECTED: Build succeeded. 0 Error(s)

ROLLBACK:
  COMMAND: git checkout -- Neuron/Transform.h

NEXT_TASK: P3-030
```

---

#### TASK-P3-030: Delete pieMatrix.h

```yaml
TASK_ID: P3-030
FILE: Neuron/pieMatrix.h
COMPLEXITY: LOW
DESCRIPTION: Delete the compatibility shim file

PRECONDITIONS:
  - TASK-P3-029 completed
  - No files include pieMatrix.h

PRE_VERIFICATION:
  COMMAND: findstr /S /I "#include.*pieMatrix" *.cpp *.h
  EXPECTED: No matches found

OPERATIONS:
  1. DELETE file: Neuron/pieMatrix.h
  2. REMOVE from Neuron/Neuron.vcxproj (if listed)
  3. REMOVE from Neuron/Neuron.vcxproj.filters (if listed)

VERIFICATION:
  COMMAND: msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86 /v:minimal
  EXPECTED: Build succeeded. 0 Error(s)

ROLLBACK:
  COMMAND: git checkout -- Neuron/pieMatrix.h Neuron/Neuron.vcxproj Neuron/Neuron.vcxproj.filters

NEXT_TASK: P3-031
```

---

#### TASK-P3-031: Final Verification

```yaml
TASK_ID: P3-031
COMPLEXITY: VERIFICATION_ONLY
DESCRIPTION: Verify Phase 3 completion

CHECKS:
  1. BUILD_CHECK:
     COMMAND: msbuild InterstellarOutpost.sln /p:Configuration=Debug /p:Platform=x86 /v:minimal
     EXPECTED: Build succeeded. 0 Error(s)
  
  2. NO_LEGACY_MACROS:
     COMMAND: findstr /S /I "pie_MatBegin pie_MatEnd pie_MATTRANS psMatrix" *.cpp *.h
     EXPECTED: No matches (except possibly comments)
  
  3. NO_PIEMATRIX_INCLUDE:
     COMMAND: findstr /S /I "#include.*pieMatrix" *.cpp *.h
     EXPECTED: No matches
  
  4. FILE_DELETED:
     CHECK: Neuron/pieMatrix.h does not exist
  
  5. TRANSFORM_USAGE:
     COMMAND: findstr /S /I "Transform::Push Transform::Pop" *.cpp
     EXPECTED: Multiple matches in migrated files

SUCCESS_CRITERIA:
  - All 5 checks pass
  - Phase 3 is COMPLETE

NEXT_PHASE: Phase 4 (optional - Strengthen Abstraction)
```

---

### 11.5 Agent Execution Commands

#### Start Phase 3
```
AGENT_INSTRUCTION: Execute Phase 3 macro removal
STARTING_TASK: P3-001
STOPPING_CONDITION: P3-031 completes successfully OR any task fails verification
ON_FAILURE: Report failed task, do not proceed, await human guidance
```

#### Resume After Failure
```
AGENT_INSTRUCTION: Resume Phase 3 from task {TASK_ID}
PRECONDITION: Previous tasks verified manually
```

#### Skip Completed Tasks
```
AGENT_INSTRUCTION: Execute Phase 3, skip tasks P3-001 through P3-005
STARTING_TASK: P3-006
```

---

### 11.6 Error Handling

| Error Type | Detection | Action |
|------------|-----------|--------|
| Build failure | Non-zero exit code | Rollback current file, report error |
| Missing file | File not found | Skip task, report warning |
| Macro still present | Post-replace search finds matches | Re-examine file, may need manual review |
| Push/Pop imbalance | Count mismatch | Report for manual review |

---

### 11.7 Progress Tracking

After each task, update this checklist:

```markdown
## Phase 3 Progress

### Batch 1: Neuron Low Complexity
- [ ] P3-001: Renderer.cpp
- [ ] P3-002: PieMode.cpp  
- [ ] P3-003: Imdload.cpp

### Batch 2: Neuron Medium Complexity
- [ ] P3-004: Anim.cpp
- [ ] P3-005: Bspimd.cpp

### Batch 3: Neuron High Complexity
- [ ] P3-006: Piedraw.cpp

### Batch 4: Game Low Complexity
- [ ] P3-007: Atmos.cpp
- [ ] P3-008: Design.cpp
- [ ] P3-009: Geometry.cpp
- [ ] P3-010: IntDisplay.cpp
- [ ] P3-011: Lighting.cpp
- [ ] P3-012: MapDisplay.cpp
- [ ] P3-013: Environ.cpp
- [ ] P3-014: MultiInt.cpp
- [ ] P3-015: Multilimit.cpp
- [ ] P3-016: MultiMenu.cpp
- [ ] P3-017: Radar.cpp
- [ ] P3-018: Target.cpp
- [ ] P3-019: Transporter.cpp
- [ ] P3-020: WarCAM.cpp

### Batch 5: Game Medium Complexity
- [ ] P3-021: Effects.cpp
- [ ] P3-022: Projectile.cpp
- [ ] P3-023: Bridge.cpp
- [ ] P3-024: Droid.cpp
- [ ] P3-025: Structure.cpp

### Batch 6: Game High Complexity
- [ ] P3-026: Component.cpp
- [ ] P3-027: Bucket3d.cpp
- [ ] P3-028: Display3d.cpp

### Batch 7: Cleanup
- [ ] P3-029: Remove macros from Transform.h
- [ ] P3-030: Delete pieMatrix.h
- [ ] P3-031: Final verification

**Status:** NOT_STARTED | IN_PROGRESS | COMPLETED | BLOCKED
**Current Task:** None
**Last Completed:** None
**Blocker:** None
```

---

*End of Document*
