// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiHash.h>

#include <bit>
#include <cstring>

// xxHash32 and xxHash64 as published in the xxHash specification. Input is read as little-endian, so the result is
// the same on every platform.

namespace
{
  constexpr std::uint32_t P32_1 = 0x9E3779B1u;
  constexpr std::uint32_t P32_2 = 0x85EBCA77u;
  constexpr std::uint32_t P32_3 = 0xC2B2AE3Du;
  constexpr std::uint32_t P32_4 = 0x27D4EB2Fu;
  constexpr std::uint32_t P32_5 = 0x165667B1u;

  constexpr std::uint64_t P64_1 = 0x9E3779B185EBCA87ull;
  constexpr std::uint64_t P64_2 = 0xC2B2AE3D27D4EB4Full;
  constexpr std::uint64_t P64_3 = 0x165667B19E3779F9ull;
  constexpr std::uint64_t P64_4 = 0x85EBCA77C2B2AE63ull;
  constexpr std::uint64_t P64_5 = 0x27D4EB2F165667C5ull;

  inline std::uint32_t Read32(const std::uint8_t* p)
  {
    std::uint32_t v;
    std::memcpy(&v, p, 4);
    if constexpr (std::endian::native == std::endian::big)
      v = ((v & 0xFFu) << 24) | ((v & 0xFF00u) << 8) | ((v >> 8) & 0xFF00u) | (v >> 24);
    return v;
  }

  inline std::uint64_t Read64(const std::uint8_t* p)
  {
    if constexpr (std::endian::native == std::endian::big)
      return static_cast<std::uint64_t>(Read32(p)) | (static_cast<std::uint64_t>(Read32(p + 4)) << 32);
    std::uint64_t v;
    std::memcpy(&v, p, 8);
    return v;
  }

  inline std::uint32_t Round32(std::uint32_t uiAcc, std::uint32_t uiInput)
  {
    uiAcc += uiInput * P32_2;
    uiAcc = std::rotl(uiAcc, 13);
    return uiAcc * P32_1;
  }

  inline std::uint64_t Round64(std::uint64_t uiAcc, std::uint64_t uiInput)
  {
    uiAcc += uiInput * P64_2;
    uiAcc = std::rotl(uiAcc, 31);
    return uiAcc * P64_1;
  }

  inline std::uint64_t Merge64(std::uint64_t uiAcc, std::uint64_t uiVal)
  {
    uiAcc ^= Round64(0, uiVal);
    return uiAcc * P64_1 + P64_4;
  }
} // namespace

std::uint32_t plUiHash::XxHash32(const void* pData, std::size_t uiSize, std::uint32_t uiSeed)
{
  const std::uint8_t* p = static_cast<const std::uint8_t*>(pData);
  const std::uint8_t* const pEnd = p + uiSize;
  std::uint32_t h;

  if (uiSize >= 16)
  {
    const std::uint8_t* const pLimit = pEnd - 16;
    std::uint32_t v1 = uiSeed + P32_1 + P32_2;
    std::uint32_t v2 = uiSeed + P32_2;
    std::uint32_t v3 = uiSeed;
    std::uint32_t v4 = uiSeed - P32_1;
    do
    {
      v1 = Round32(v1, Read32(p));
      v2 = Round32(v2, Read32(p + 4));
      v3 = Round32(v3, Read32(p + 8));
      v4 = Round32(v4, Read32(p + 12));
      p += 16;
    } while (p <= pLimit);
    h = std::rotl(v1, 1) + std::rotl(v2, 7) + std::rotl(v3, 12) + std::rotl(v4, 18);
  }
  else
  {
    h = uiSeed + P32_5;
  }

  h += static_cast<std::uint32_t>(uiSize);

  while (p + 4 <= pEnd)
  {
    h += Read32(p) * P32_3;
    h = std::rotl(h, 17) * P32_4;
    p += 4;
  }
  while (p < pEnd)
  {
    h += (*p) * P32_5;
    h = std::rotl(h, 11) * P32_1;
    ++p;
  }

  h ^= h >> 15;
  h *= P32_2;
  h ^= h >> 13;
  h *= P32_3;
  h ^= h >> 16;
  return h;
}

std::uint64_t plUiHash::XxHash64(const void* pData, std::size_t uiSize, std::uint64_t uiSeed)
{
  const std::uint8_t* p = static_cast<const std::uint8_t*>(pData);
  const std::uint8_t* const pEnd = p + uiSize;
  std::uint64_t h;

  if (uiSize >= 32)
  {
    const std::uint8_t* const pLimit = pEnd - 32;
    std::uint64_t v1 = uiSeed + P64_1 + P64_2;
    std::uint64_t v2 = uiSeed + P64_2;
    std::uint64_t v3 = uiSeed;
    std::uint64_t v4 = uiSeed - P64_1;
    do
    {
      v1 = Round64(v1, Read64(p));
      v2 = Round64(v2, Read64(p + 8));
      v3 = Round64(v3, Read64(p + 16));
      v4 = Round64(v4, Read64(p + 24));
      p += 32;
    } while (p <= pLimit);
    h = std::rotl(v1, 1) + std::rotl(v2, 7) + std::rotl(v3, 12) + std::rotl(v4, 18);
    h = Merge64(h, v1);
    h = Merge64(h, v2);
    h = Merge64(h, v3);
    h = Merge64(h, v4);
  }
  else
  {
    h = uiSeed + P64_5;
  }

  h += static_cast<std::uint64_t>(uiSize);

  while (p + 8 <= pEnd)
  {
    h ^= Round64(0, Read64(p));
    h = std::rotl(h, 27) * P64_1 + P64_4;
    p += 8;
  }
  if (p + 4 <= pEnd)
  {
    h ^= static_cast<std::uint64_t>(Read32(p)) * P64_1;
    h = std::rotl(h, 23) * P64_2 + P64_3;
    p += 4;
  }
  while (p < pEnd)
  {
    h ^= (*p) * P64_5;
    h = std::rotl(h, 11) * P64_1;
    ++p;
  }

  h ^= h >> 33;
  h *= P64_2;
  h ^= h >> 29;
  h *= P64_3;
  h ^= h >> 32;
  return h;
}
