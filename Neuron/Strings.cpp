#include "pch.h"
#include <fstream>
#include <nlohmann/json.hpp>
#include "FileSys.h"
#include "Strings.h"

using json = nlohmann::json;

void Strings::Load(const std::wstring &_file)
{
  std::ifstream f;

  std::wstring path = FileSys::GetHomeDirectory() + _file;
  f.open(path, std::ifstream::in);

  if (f.is_open())
  {
    json data;
    try
    {
      data = json::parse(f);
    }
    catch (json::parse_error &e)
    {
      Fatal("JSON parse error: {}", e.what());
    }
    auto string_map = data.get<std::unordered_map<std::string, std::string>>();
    sm_strings.merge(string_map);
  }
}

std::string Strings::Get(std::string_view _key)
{
  if (auto it = sm_strings.find(std::string(_key)); it != sm_strings.end())
    return it->second;
  return std::string(_key);
}
