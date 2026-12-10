// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <bit>
#include <cstring>
#include <type_traits>

/// \file
/// Binary serialisation into and out of byte arrays. Values are written as their little-endian bytes with no padding or
/// type information, so the reader must read the same types in the same order.

static_assert(std::endian::native == std::endian::little, "plUiByteWriter and plUiByteReader write values as they are in memory, which assumes a little-endian target.");

/// \brief Appends values to a byte array.
class plUiByteWriter
{
public:
  explicit plUiByteWriter(plUiArray<std::uint8_t>& ref_bytes)
    : m_Bytes(ref_bytes)
  {
  }

  void WriteBytes(const void* pData, std::size_t uiSize)
  {
    const auto* p = static_cast<const std::uint8_t*>(pData);
    m_Bytes.insert(m_Bytes.end(), p, p + uiSize);
  }

  /// Writes an integer, floating-point or enum value.
  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  void Write(T value)
  {
    WriteBytes(&value, sizeof(T));
  }

  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  plUiByteWriter& operator<<(T value)
  {
    Write(value);
    return *this;
  }

private:
  plUiArray<std::uint8_t>& m_Bytes;
};

/// \brief Reads values from a span of bytes. A read past the end fails, leaves the value as it was, and makes every
/// later read fail too, so a caller can read a whole record and check Failed() once.
class plUiByteReader
{
public:
  explicit plUiByteReader(plUiSpan<const std::uint8_t> bytes)
    : m_Bytes(bytes)
  {
  }

  plUiResult ReadBytes(void* pData, std::size_t uiSize)
  {
    if (m_bFailed || uiSize > GetRemaining())
    {
      m_bFailed = true;
      return PLUI_FAILURE;
    }
    if (uiSize > 0)
      std::memcpy(pData, m_Bytes.data() + m_uiOffset, uiSize);
    m_uiOffset += uiSize;
    return PLUI_SUCCESS;
  }

  /// Reads an integer, floating-point or enum value.
  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  plUiResult Read(T& out_value)
  {
    return ReadBytes(&out_value, sizeof(T));
  }

  template <typename T>
    requires std::is_arithmetic_v<T> || std::is_enum_v<T>
  plUiByteReader& operator>>(T& out_value)
  {
    Read(out_value).IgnoreResult();
    return *this;
  }

  std::size_t GetRemaining() const { return m_Bytes.size() - m_uiOffset; }

  /// Whether any read so far ran past the end.
  bool Failed() const { return m_bFailed; }

private:
  plUiSpan<const std::uint8_t> m_Bytes;
  std::size_t m_uiOffset = 0;
  bool m_bFailed = false;
};
