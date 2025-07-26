// Used for ints, floats and doubles, taking into account endianness

inline void reverseCopy(char* _dest, const char* _src, size_t count)
{
  _src += count;
  while (count--)
    *(_dest++) = *(--_src);
}

template <class T>
std::istream& ReadNetworkValue(std::istream& input, T& v)
{
if constexpr (std::is_convertible_v<T, char*>)
  return input.read(static_cast<char*>(&v), sizeof(T));
else
  return input.read(reinterpret_cast<char*>(&v), sizeof(T));
}

template <class T>
std::ostream& WriteNetworkValue(std::ostream& output, T v)
{
if constexpr (std::is_convertible_v<T, char*>)
  return output.write(static_cast<char*>(&v), sizeof(T));
else
  return output.write(reinterpret_cast<char*>(&v), sizeof(T));
}

inline std::istream& ReadNetworkValue(std::istream& input, bool& v)
{
  v = input.get() != 0;
  return input;
}

inline std::ostream& WriteNetworkValue(std::ostream& output, bool v) { return output.put(v != 0); }

inline std::istream& ReadNetworkValue(std::istream& input, char& v)
{
  v = input.get();
  return input;
}

inline std::ostream& WriteNetworkValue(std::ostream& output, char v) { return output.put(v); }

template <class T>
void WriteNumbersData(std::ostream& output, const T* data, unsigned numElems, unsigned maxDataSize)
{
  ASSERT(numElems * sizeof(T) < maxDataSize);
  WritePackedInt(output, numElems);
  for (unsigned i = 0; i < numElems; i++)
    WriteNetworkValue(output, data[i]);
}

template <class T>
T* ReadNumbersData(std::istream& input, unsigned* numElems, unsigned maxDataSize)
{
  *numElems = ReadPackedInt(input);
  ASSERT(input && *numElems * sizeof(T) < maxDataSize);

  T* data = new T[*numElems];
  for (unsigned i = 0; i < *numElems; i++)
    ReadNetworkValue(input, data[i]);

  return data;
}
