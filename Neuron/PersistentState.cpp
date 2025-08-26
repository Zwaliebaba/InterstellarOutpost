#include "pch.h"
#include "PersistentState.h"

using namespace DirectX;
using namespace Windows::Foundation;
using namespace Collections;

void PersistentState::Startup(_In_ const IPropertySet& _settingsValues, _In_ const hstring& _key)
{
  m_settingsValues = _settingsValues;
  m_keyName = _key;

  for (auto& var : *VarList())
  {
    switch (var.second->Type())
    {
      case EngineVarType::Bool:
      {
        auto bvar = static_cast<BoolVar*>(var.second);
        bvar->Set(LoadBool(var.first, false));
      }
      break;
      case EngineVarType::Int32:
      {
        auto ivar = static_cast<Int32Var*>(var.second);
        ivar->Set(LoadInt32(var.first, 0));
      }
      break;
      case EngineVarType::Float:
      {
        auto fvar = static_cast<FloatVar*>(var.second);
        fvar->Set(LoadFloat(var.first, 0.0f));
      }
      break;
      case EngineVarType::Vector3:
      {
        auto vvar = static_cast<Vector3Var*>(var.second);
        vvar->Set(LoadVector3(var.first, XMVectorZero()));
      }
      break;
      case EngineVarType::String:
      {
        auto svar = static_cast<StringVar*>(var.second);
        svar->Set(LoadString(var.first, L""));
      }
      break;
      case EngineVarType::Enum:
      {
        auto ivar = static_cast<Int32Var*>(var.second);
        ivar->Set(LoadInt32(var.first, 0));
      }
      break;
    }
  }
}

void PersistentState::SaveAll()
{
  for (auto& var : *VarList())
  {
    switch (var.second->Type())
    {
      case EngineVarType::Bool:
      {
        auto bvar = static_cast<BoolVar*>(var.second);
        SaveBool(var.first, bvar->Get());
      }
      break;
      case EngineVarType::Int32:
      {
        auto ivar = static_cast<Int32Var*>(var.second);
        SaveInt32(var.first, ivar->Get());
      }
      break;
      case EngineVarType::Float:
      {
        auto fvar = static_cast<FloatVar*>(var.second);
        SaveFloat(var.first, fvar->Get());
      }
      break;
      case EngineVarType::Vector3:
      {
        auto vvar = static_cast<Vector3Var*>(var.second);
        SaveVector3(var.first, vvar->Get());
      }
      break;
      case EngineVarType::String:
      {
        auto svar = static_cast<StringVar*>(var.second);
        SaveString(var.first, svar->Get());
      }
      break;
      case EngineVarType::Enum:
      {
        auto evar = static_cast<Int32Var*>(var.second);
        SaveInt32(var.first, evar->Get());
      }
      break;
    }
  }
}

void PersistentState::SaveBool(const hstring& _key, bool _value)
{
  m_settingsValues.Insert(m_keyName + _key, box_value(_value));
}

void PersistentState::SaveInt32(const hstring& _key, int32_t value)
{
  m_settingsValues.Insert(m_keyName + _key, box_value(value));
}

void PersistentState::SaveFloat(const hstring& key, float value)
{
  m_settingsValues.Insert(m_keyName + key, box_value(value));
}

void XM_CALLCONV PersistentState::SaveVector3(const hstring& key, XMVECTOR value)
{
  float x = XMVectorGetX(value);
  float y = XMVectorGetY(value);
  float z = XMVectorGetZ(value);
  m_settingsValues.Insert(m_keyName + key, PropertyValue::CreateSingleArray({x, y, z}));
}

void PersistentState::SaveString(const hstring& key, const hstring& string)
{
  m_settingsValues.Insert(m_keyName + key, box_value(string));
}

bool PersistentState::LoadBool(const hstring& key, bool defaultValue)
{
  return unbox_value_or(m_settingsValues.TryLookup(m_keyName + key), defaultValue);
}

int32_t PersistentState::LoadInt32(const hstring& key, int32_t defaultValue)
{
  return unbox_value_or(m_settingsValues.TryLookup(m_keyName + key), defaultValue);
}

float PersistentState::LoadFloat(const hstring& key, float defaultValue)
{
  return unbox_value_or(m_settingsValues.TryLookup(m_keyName + key), defaultValue);
}

XMVECTOR XM_CALLCONV PersistentState::LoadVector3(const hstring& key, XMVECTOR defaultValue)
{
  auto propertyValue = unbox_value_or(m_settingsValues.TryLookup(m_keyName + key), IPropertyValue{});
  if (propertyValue != nullptr)
  {
    com_array<float> array3;
    propertyValue.GetSingleArray(array3);
    return XMVectorSet(array3[0], array3[1], array3[2], 0.0f);
  }
  return defaultValue;
}

hstring PersistentState::LoadString(const hstring& key, const hstring& defaultValue)
{
  return winrt::unbox_value_or<hstring>(m_settingsValues.TryLookup(m_keyName + key), defaultValue);
}