#pragma once

// #include <pix3.h>

namespace Neuron::Graphics
{
#ifdef PROFILER_ENABLED

  inline void ProfileStart(const std::wstring_view _itemName) { PIXBeginEvent(PIX_COLOR_DEFAULT, _itemName.data()); }

  template <typename CONTEXT>
  void ProfileStart(CONTEXT* _context, const std::wstring_view _itemName)
  {
    static_assert(std::is_base_of_v<ID3D12GraphicsCommandList, CONTEXT>, "CONTEXT is not correct");

    PIXBeginEvent(_context, PIX_COLOR_DEFAULT, _itemName.data());
  }

  template <typename CONTEXT>
  void ProfileEnd(CONTEXT* _context)
  {
    static_assert(std::is_base_of_v<ID3D12GraphicsCommandList, CONTEXT>, "CONTEXT is not correct");

    PIXEndEvent(_context);
  }

  inline void ProfileEnd() { PIXEndEvent(); }

  inline void ProfileSetMarker(const std::wstring_view _itemName) { PIXSetMarker(PIX_COLOR_DEFAULT, _itemName.data()); }

  template <typename CONTEXT>
  void ProfileSetMarker(CONTEXT* _context, const std::wstring_view _itemName)
  {
    PIXSetMarker(_context, PIX_COLOR_DEFAULT, _itemName.data());
  }

#else
  constexpr void ProfileStart([[maybe_unused]] std::wstring_view _itemName) {}
  constexpr void ProfileStart([[maybe_unused]] ID3D12GraphicsCommandList* _context, [[maybe_unused]] const std::wstring_view _itemName) {}

  constexpr void ProfileEnd() {}
  constexpr void ProfileEnd([[maybe_unused]] ID3D12GraphicsCommandList* _context) {}

  constexpr void ProfileSetMarker([[maybe_unused]] const std::wstring_view _itemName) {}
  constexpr void ProfileSetMarker([[maybe_unused]] ID3D12GraphicsCommandList* _context, [[maybe_unused]] const std::wstring_view _itemName) {}
#endif

  class ScopedProfile
  {
    public:
      ScopedProfile(const std::wstring_view _itemName)
        : m_context(nullptr) { ProfileStart(_itemName); }

      template <typename CONTEXT>
      ScopedProfile(CONTEXT* _context, const std::wstring_view _itemName)
        : m_context(_context)
      {
        static_assert(std::is_base_of_v<ID3D12GraphicsCommandList, CONTEXT>, "CONTEXT is not correct");

        ProfileStart(_context, _itemName);
      }

      ~ScopedProfile()
      {
        if (m_context)
          ProfileEnd(m_context);
        else
          ProfileEnd();
      }

    protected:
      ID3D12GraphicsCommandList* m_context;
  };
}
