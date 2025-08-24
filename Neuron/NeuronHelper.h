#pragma once

#include <type_traits>

#define SAFE_FREE(x) {free(x);x=NULL;}
#define SAFE_DELETE(x) {delete x;x=NULL;}
#define SAFE_DELETE_ARRAY(x) {delete[] x;x=NULL;}
#define SAFE_RELEASE(x) {if(x){(x)->Release();x=NULL;}}

namespace Neuron
{
#define ENUM_HELPER(T, S, E)                                                                                                                    \
T inline operator ++(T& _value) { return _value = static_cast<T>(static_cast<_ENUM_FLAG_SIZED_INTEGER<T>::type>(_value) + 1); }                 \
T inline operator --(T& _value) { return _value = static_cast<T>(static_cast<_ENUM_FLAG_SIZED_INTEGER<T>::type>(_value) - 1); }                 \
inline T operator*(T _type) { return _type; }                                                                                                   \
constexpr size_t SizeOf##T() { return static_cast<size_t>(T::E) + 1; }                                                                          \
constexpr T begin([[maybe_unused]] T _type) { return T::S; }                                                                                    \
constexpr T end([[maybe_unused]] T _type) { return static_cast<T>(SizeOf##T()); }                                                               \
constexpr T operator | (T a, T b) throw() { return T(((_ENUM_FLAG_SIZED_INTEGER<T>::type)a) | ((_ENUM_FLAG_SIZED_INTEGER<T>::type)b)); }        \
inline T &operator |= (T &a, T b) throw() { return (T &)(((_ENUM_FLAG_SIZED_INTEGER<T>::type &)a) |= ((_ENUM_FLAG_SIZED_INTEGER<T>::type)b)); } \
constexpr T operator & (T a, T b) throw() { return T(((_ENUM_FLAG_SIZED_INTEGER<T>::type)a) & ((_ENUM_FLAG_SIZED_INTEGER<T>::type)b)); }        \
inline T &operator &= (T &a, T b) throw() { return (T &)(((_ENUM_FLAG_SIZED_INTEGER<T>::type &)a) &= ((_ENUM_FLAG_SIZED_INTEGER<T>::type)b)); } \
constexpr T operator ~ (T a) throw() { return T(~((_ENUM_FLAG_SIZED_INTEGER<T>::type)a)); }                                                     \
constexpr T operator ^ (T a, T b) throw() { return T(((_ENUM_FLAG_SIZED_INTEGER<T>::type)a) ^ ((_ENUM_FLAG_SIZED_INTEGER<T>::type)b)); }        \
inline T &operator ^= (T &a, T b) throw() { return (T &)(((_ENUM_FLAG_SIZED_INTEGER<T>::type &)a) ^= ((_ENUM_FLAG_SIZED_INTEGER<T>::type)b)); }

  template <typename T> constexpr bool IsValidEnum(T _value) { return (_value >= begin(_value) && _value < end(_value)); }

  template <typename T> constexpr size_t Index(T _value) { return static_cast<size_t>(_value); }

  struct NonCopyable
  {
    NonCopyable() = default;
    NonCopyable(const NonCopyable&) = delete;
    NonCopyable& operator=(const NonCopyable&) = delete;
  };

  // Helper smart-pointers
  struct virtual_deleter
  {
    void operator()(void* p) noexcept
    {
      if (p)
        VirtualFree(p, 0, MEM_RELEASE);
    }
  };

  struct aligned_deleter
  {
    void operator()(void* p) noexcept { _aligned_free(p); }
  };

  struct handle_closer
  {
    void operator()(HANDLE h) noexcept
    {
      if (h)
        CloseHandle(h);
    }
  };

  using ScopedHandle = std::unique_ptr<void, handle_closer>;

  inline HANDLE safe_handle(HANDLE h) noexcept { return (h == INVALID_HANDLE_VALUE) ? nullptr : h; }
}