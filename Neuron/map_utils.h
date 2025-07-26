#ifndef __MAP_UTILS_H
#define __MAP_UTILS_H

#include <map>
#include <vector>

template <class K, class V>
K fst(const std::pair<K, V>& _pair) { return _pair.first; }

template <class K, class V>
K snd(const std::pair<K, V>& _pair) { return _pair.second; }

template <class K, class V>
std::vector<K> Keys(const std::map<K, V> _map)
{
  std::vector<K> result;
  std::transform(_map.begin(), _map.end(), std::back_inserter(result), fst<K, V>);
  return result;
}

template <class K, class V>
std::vector<K> Values(const std::map<K, V> _map)
{
  std::vector<K> result;
  std::transform(_map.begin(), _map.end(), std::back_inserter(result), snd<K, V>);
  return result;
}

#endif // MAP_UTILS_H
