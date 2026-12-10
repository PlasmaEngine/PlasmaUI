// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

/// \file
/// xxHash32 and xxHash64 (the published algorithms by Yann Collet), for widget ids and cache keys. The results match
/// every other xxHash implementation, so ids stay the same across platforms and releases.

namespace plUiHash
{
  PLUI_BASE_API std::uint32_t XxHash32(const void* pData, std::size_t uiSize, std::uint32_t uiSeed = 0);
  PLUI_BASE_API std::uint64_t XxHash64(const void* pData, std::size_t uiSize, std::uint64_t uiSeed = 0);

  inline std::uint32_t XxHash32(plUiStringView s, std::uint32_t uiSeed = 0) { return XxHash32(s.data(), s.size(), uiSeed); }
  inline std::uint64_t XxHash64(plUiStringView s, std::uint64_t uiSeed = 0) { return XxHash64(s.data(), s.size(), uiSeed); }
} // namespace plUiHash
