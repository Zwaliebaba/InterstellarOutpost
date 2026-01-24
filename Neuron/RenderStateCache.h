/*
 * RenderStateCache.h
 *
 * Centralized render state tracking and batching.
 * Caches state changes to minimize redundant GPU state transitions.
 *
 * This is critical for DX12 performance where state changes require
 * Pipeline State Object (PSO) switches.
 *
 * Part of the DX12 migration preparation.
 */
#pragma once

#include "RenderHandles.h"
#include "RenderTypes.h"
#include <cstdint>

/*
 * Cached render state snapshot.
 * Tracks all current state for dirty-checking.
 */
struct RenderState
{
    // Blend state
    BlendMode blendMode;
    bool blendDirty;

    // Depth state
    DepthMode depthMode;
    bool depthDirty;

    // Texture state (up to 8 stages)
    TextureHandle textures[8];
    bool textureDirty[8];

    // Sampler state
    FilterMode filterMode;
    bool filterDirty;

    // Fog state
    bool fogEnabled;
    uint32_t fogColor;
    float fogStart;
    float fogEnd;
    bool fogDirty;

    // Color state
    uint32_t currentColor;

    // Pipeline state handle (cached PSO)
    PipelineStateHandle currentPSO;
    bool psoDirty;

    void Reset()
    {
        blendMode = BlendMode::Opaque;
        blendDirty = true;
        depthMode = DepthMode::TestAndWrite;
        depthDirty = true;
        for (int i = 0; i < 8; ++i)
        {
            textures[i] = TextureHandle::Invalid();
            textureDirty[i] = false;
        }
        filterMode = FilterMode::Bilinear;
        filterDirty = true;
        fogEnabled = false;
        fogColor = 0;
        fogStart = 0.0f;
        fogEnd = 1.0f;
        fogDirty = true;
        currentColor = 0xFFFFFFFF;
        currentPSO = PipelineStateHandle::Invalid();
        psoDirty = true;
    }
};

/*
 * State cache manager.
 * Singleton-style access for global state tracking.
 */
class RenderStateCache
{
public:
    static RenderStateCache& Get();

    // Initialize/reset state cache
    void Initialize();
    void Reset();

    // State setters (dirty-check internally)
    void SetBlendMode(BlendMode mode);
    void SetDepthMode(DepthMode mode);
    void SetTexture(uint32_t slot, TextureHandle handle);
    void SetFilterMode(FilterMode mode);
    void SetFogEnabled(bool enabled);
    void SetFogColor(uint32_t color);
    void SetFogRange(float start, float end);
    void SetColor(uint32_t color);

    // State getters
    BlendMode GetBlendMode() const { return m_state.blendMode; }
    DepthMode GetDepthMode() const { return m_state.depthMode; }
    TextureHandle GetTexture(uint32_t slot) const;
    FilterMode GetFilterMode() const { return m_state.filterMode; }
    bool IsFogEnabled() const { return m_state.fogEnabled; }
    uint32_t GetFogColor() const { return m_state.fogColor; }
    uint32_t GetColor() const { return m_state.currentColor; }

    // Apply all dirty states to the backend
    void ApplyToBackend(class IRenderBackend* backend);

    // Build pipeline state from current settings
    PipelineStateDesc BuildPipelineStateDesc() const;

    // Get raw state for inspection
    const RenderState& GetState() const { return m_state; }

    // Frame statistics
    void BeginFrame();
    uint32_t GetStateChangeCount() const { return m_stateChanges; }

private:
    RenderStateCache();

    RenderState m_state;
    uint32_t m_stateChanges;
};

//=============================================================================
// Inline Implementation
//=============================================================================

inline RenderStateCache& RenderStateCache::Get()
{
    static RenderStateCache instance;
    return instance;
}

inline RenderStateCache::RenderStateCache()
    : m_stateChanges(0)
{
    m_state.Reset();
}

inline void RenderStateCache::Initialize()
{
    Reset();
}

inline void RenderStateCache::Reset()
{
    m_state.Reset();
    m_stateChanges = 0;
}

inline void RenderStateCache::BeginFrame()
{
    m_stateChanges = 0;
}

inline void RenderStateCache::SetBlendMode(BlendMode mode)
{
    if (m_state.blendMode != mode)
    {
        m_state.blendMode = mode;
        m_state.blendDirty = true;
        m_state.psoDirty = true;
        m_stateChanges++;
    }
}

inline void RenderStateCache::SetDepthMode(DepthMode mode)
{
    if (m_state.depthMode != mode)
    {
        m_state.depthMode = mode;
        m_state.depthDirty = true;
        m_state.psoDirty = true;
        m_stateChanges++;
    }
}

inline void RenderStateCache::SetTexture(uint32_t slot, TextureHandle handle)
{
    if (slot < 8 && m_state.textures[slot] != handle)
    {
        m_state.textures[slot] = handle;
        m_state.textureDirty[slot] = true;
        m_stateChanges++;
    }
}

inline TextureHandle RenderStateCache::GetTexture(uint32_t slot) const
{
    return slot < 8 ? m_state.textures[slot] : TextureHandle::Invalid();
}

inline void RenderStateCache::SetFilterMode(FilterMode mode)
{
    if (m_state.filterMode != mode)
    {
        m_state.filterMode = mode;
        m_state.filterDirty = true;
        m_stateChanges++;
    }
}

inline void RenderStateCache::SetFogEnabled(bool enabled)
{
    if (m_state.fogEnabled != enabled)
    {
        m_state.fogEnabled = enabled;
        m_state.fogDirty = true;
        m_stateChanges++;
    }
}

inline void RenderStateCache::SetFogColor(uint32_t color)
{
    if (m_state.fogColor != color)
    {
        m_state.fogColor = color;
        m_state.fogDirty = true;
        m_stateChanges++;
    }
}

inline void RenderStateCache::SetFogRange(float start, float end)
{
    if (m_state.fogStart != start || m_state.fogEnd != end)
    {
        m_state.fogStart = start;
        m_state.fogEnd = end;
        m_state.fogDirty = true;
        m_stateChanges++;
    }
}

inline void RenderStateCache::SetColor(uint32_t color)
{
    m_state.currentColor = color;
}

inline PipelineStateDesc RenderStateCache::BuildPipelineStateDesc() const
{
    PipelineStateDesc desc;

    // Blend state
    switch (m_state.blendMode)
    {
    case BlendMode::Opaque:
        desc.blendEnable = false;
        break;
    case BlendMode::Alpha:
        desc.blendEnable = true;
        desc.srcBlend = BlendFactor::SrcAlpha;
        desc.destBlend = BlendFactor::InvSrcAlpha;
        break;
    case BlendMode::Additive:
        desc.blendEnable = true;
        desc.srcBlend = BlendFactor::SrcAlpha;
        desc.destBlend = BlendFactor::One;
        break;
    case BlendMode::Filter:
        desc.blendEnable = true;
        desc.srcBlend = BlendFactor::DestColor;
        desc.destBlend = BlendFactor::Zero;
        break;
    }

    // Depth state
    switch (m_state.depthMode)
    {
    case DepthMode::TestAndWrite:
        desc.depthEnable = true;
        desc.depthWriteEnable = true;
        desc.depthFunc = CompareFunc::LessEqual;
        break;
    case DepthMode::TestOnly:
        desc.depthEnable = true;
        desc.depthWriteEnable = false;
        desc.depthFunc = CompareFunc::LessEqual;
        break;
    case DepthMode::AlwaysWrite:
        desc.depthEnable = true;
        desc.depthWriteEnable = true;
        desc.depthFunc = CompareFunc::Always;
        break;
    case DepthMode::Disabled:
        desc.depthEnable = false;
        desc.depthWriteEnable = false;
        break;
    }

    return desc;
}

inline void RenderStateCache::ApplyToBackend(IRenderBackend* backend)
{
    if (!backend)
        return;

    // Apply PSO if dirty
    if (m_state.psoDirty)
    {
        PipelineStateDesc desc = BuildPipelineStateDesc();
        m_state.currentPSO = backend->GetOrCreatePipelineState(desc);
        backend->SetPipelineState(m_state.currentPSO);
        m_state.psoDirty = false;
        m_state.blendDirty = false;
        m_state.depthDirty = false;
    }

    // Apply textures
    for (uint32_t i = 0; i < 8; ++i)
    {
        if (m_state.textureDirty[i])
        {
            backend->BindTexture(i, m_state.textures[i]);
            m_state.textureDirty[i] = false;
        }
    }

    // Apply sampler state
    if (m_state.filterDirty)
    {
        SamplerDesc sampler;
        sampler.filter = m_state.filterMode;
        backend->SetSamplerState(0, sampler);
        m_state.filterDirty = false;
    }

    // Apply fog
    if (m_state.fogDirty)
    {
        backend->SetFogEnabled(m_state.fogEnabled);
        backend->SetFogColor(m_state.fogColor);
        backend->SetFogRange(m_state.fogStart, m_state.fogEnd);
        m_state.fogDirty = false;
    }
}
