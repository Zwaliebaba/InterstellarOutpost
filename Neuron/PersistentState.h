#pragma once

#include <DirectXMath.h>

#undef LoadString

enum class EngineVarType : uint8_t
{
  Bool,
  Int32,
  Float,
  Vector3,
  String,
  Enum
};

class EngineVar
{
public:
  EngineVar(const hstring& name, EngineVarType _type)
    : m_name(name),
    m_type(_type) {
  }

  hstring Name() const { return m_name; }
  EngineVarType Type() const { return m_type; }

protected:
  hstring m_name;
  EngineVarType m_type;
};

class PersistentState
{
public:
  static void Startup(_In_ const Windows::Foundation::Collections::IPropertySet& _settingsValues,
    _In_ const hstring& _key);
  static void Shutdown()
  {
    // do not delete the items, they are all pointers to static variables
    if (m_varList != nullptr)
    {
      delete m_varList;
      m_varList = nullptr;
    }
  }

  static auto* VarList()
  {
    if (m_varList == nullptr)
      m_varList = NEW std::unordered_map<hstring, EngineVar*>();
    return m_varList;
  }

  static void SaveAll();

private:
  static void SaveBool(const hstring& _key, bool _value);
  static void SaveInt32(const hstring& _key, int32_t value);
  static void SaveFloat(const hstring& key, float value);
  static void XM_CALLCONV SaveVector3(const hstring& key, DirectX::XMVECTOR value);
  static void SaveString(const hstring& key, const hstring& string);

  [[nodiscard]] static bool LoadBool(const hstring& key, bool defaultValue);
  [[nodiscard]] static int32_t LoadInt32(const hstring& key, int32_t defaultValue);
  [[nodiscard]] static float LoadFloat(const hstring& key, float defaultValue);
  [[nodiscard]] static DirectX::XMVECTOR XM_CALLCONV LoadVector3(const hstring& key, DirectX::XMVECTOR defaultValue);
  [[nodiscard]] static hstring LoadString(const hstring& key, const hstring& defaultValue);

  inline static hstring m_keyName;
  inline static Windows::Foundation::Collections::IPropertySet m_settingsValues;
  inline static std::unordered_map<hstring, EngineVar*>* m_varList;
};

class BoolVar : public EngineVar
{
public:
  BoolVar(const hstring& _name, bool _val)
    : EngineVar(_name, EngineVarType::Bool),
    m_var(_val) {
    PersistentState::VarList()->emplace(_name, this);
  }

  void Set(bool _val) { m_var = _val; }
  [[nodiscard]] bool Get() const { return m_var; }
  BoolVar& operator=(bool _val) { m_var = _val; return *this; }
  operator bool() const { return m_var; }

protected:
  bool m_var;
};

class Int32Var : public EngineVar
{
public:
  Int32Var(const hstring& _name, int32_t val)
    : EngineVar(_name, EngineVarType::Int32),
    m_var(val) {
    PersistentState::VarList()->emplace(_name, this);
  }

  void Set(int32_t val) { m_var = val; }
  [[nodiscard]] int32_t Get() const { return m_var; }
  void operator=(int32_t val) { m_var = val; }
  operator int32_t() const { return m_var; }

protected:
  int32_t m_var;
};

class FloatVar : public EngineVar
{
public:
  FloatVar(const hstring& _name, float val)
    : EngineVar(_name, EngineVarType::Float),
    m_var(val) {
    PersistentState::VarList()->emplace(_name, this);
  }

  void Set(float val) { m_var = val; }
  [[nodiscard]] float Get() const { return m_var; }
  FloatVar& operator=(float val) { m_var = val; return *this; }
  operator float() const { return m_var; }

protected:
  float m_var;
};

class Vector3Var : public EngineVar
{
public:
  Vector3Var(const hstring& _name, DirectX::XMVECTOR val)
    : EngineVar(_name, EngineVarType::Vector3),
    m_var(val) {
    PersistentState::VarList()->emplace(_name, this);
  }

  void XM_CALLCONV Set(DirectX::XMVECTOR val) { m_var = val; }
  [[nodiscard]] DirectX::XMVECTOR XM_CALLCONV Get() const { return m_var; }
  Vector3Var& operator=(DirectX::XMVECTOR val) { m_var = val; return *this; }

protected:
  XMVECTOR m_var;
};

class StringVar : public EngineVar
{
public:
  StringVar(const hstring& _name, const hstring& val)
    : EngineVar(_name, EngineVarType::String),
    m_var(val) {
    PersistentState::VarList()->emplace(_name, this);
  }

  void XM_CALLCONV Set(const hstring& val) { m_var = val; }
  [[nodiscard]] hstring XM_CALLCONV Get() const { return m_var; }
  StringVar& operator=(const hstring& val) { m_var = val; return *this; }

protected:
  hstring m_var;
};

template <typename T>
class EnumVar : public Int32Var
{
public:
  EnumVar(const hstring& _name, T _val)
    : Int32Var(_name, I(_val))
  {
    static_assert(std::is_enum_v<T>, "EnumVar can only be used with enum types.");
    PersistentState::VarList()->emplace(_name, *this);
  }

  void Set(T _val) { m_var = I(_val); }
  [[nodiscard]] T Get() const { return static_cast<T>(m_var); }
};