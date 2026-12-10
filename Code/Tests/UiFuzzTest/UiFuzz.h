// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiHash.h>
#include <UiBase/UiLog.h>
#include <UiBase/UiMath.h>
#include <UiTest/UiTest.h>
#include <UiBase/UiString.h>
#include <UiBase/UiTime.h>

#include <cstdlib>

/// \brief Seed, budget and random numbers of one fuzz harness.
///
/// Without environment variables a harness runs uiDefaultIterations iterations from a fixed seed, so the suite is quick
/// and repeatable. PLASMAUI_FUZZ_SECONDS=<s> runs each harness for at least that many seconds instead, and
/// PLASMAUI_FUZZ_SEED=<n> replays the run a failure reported. Every failure message names the seed and the iteration.
class plUiFuzz
{
public:
  plUiFuzz(const char* szName, std::uint32_t uiDefaultIterations)
    : m_szName(szName)
  {
    m_uiSeed = 0x9E3779B97F4A7C15ull ^ plUiHash::XxHash64(szName);
    if (const char* szSeed = std::getenv("PLASMAUI_FUZZ_SEED"))
      m_uiSeed = std::strtoull(szSeed, nullptr, 0);
    if (m_uiSeed == 0)
      m_uiSeed = 1;
    m_uiState = m_uiSeed;

    m_uiMinIterations = uiDefaultIterations;
    if (const char* szSeconds = std::getenv("PLASMAUI_FUZZ_SECONDS"))
      m_fSeconds = std::strtod(szSeconds, nullptr);

    m_Start = plUiTime::Now();
    plUiString sMessage;
    if (m_fSeconds > 0.0)
      sMessage = plUiString8::Format("Fuzz '{}': seed {}, {} s", szName, m_uiSeed, m_fSeconds);
    else
      sMessage = plUiString8::Format("Fuzz '{}': seed {}, {} iterations", szName, m_uiSeed, uiDefaultIterations);
    Report(sMessage);
  }

  ~plUiFuzz()
  {
    plUiString sMessage;
    sMessage = plUiString8::Format("Fuzz '{}': {} iterations in {:.2f} s", m_szName, m_uiIteration - 1, plUiTime::ToSeconds(plUiTime::Now() - m_Start));
    Report(sMessage);
  }

  /// Prints a line to the test output, which shows in the console and the test report.
  static void Report(plUiStringView sMessage)
  {
    plUiTest::Output(sMessage);
  }

  /// Starts the next iteration. Returns false when the budget is spent or a check failed.
  bool Next()
  {
    if (m_bFailed)
      return false;

    ++m_uiIteration;
    if (m_fSeconds > 0.0)
      return plUiTime::ToSeconds(plUiTime::Now() - m_Start) < m_fSeconds;
    return m_uiIteration <= m_uiMinIterations;
  }

  std::uint32_t GetIteration() const { return m_uiIteration; }

  /// Records a failed invariant once, with the seed and iteration to replay it, and stops the run.
  bool Check(bool bCondition, const char* szWhat)
  {
    if (!bCondition && !m_bFailed)
    {
      m_bFailed = true;
      PLUI_TEST_FAILURE("Fuzz invariant", "'{}' failed at iteration {} (replay with PLASMAUI_FUZZ_SEED={})", szWhat, m_uiIteration, m_uiSeed);
    }
    return bCondition;
  }

  // --- random numbers (xorshift64*) ---

  std::uint64_t U64()
  {
    m_uiState ^= m_uiState >> 12;
    m_uiState ^= m_uiState << 25;
    m_uiState ^= m_uiState >> 27;
    return m_uiState * 0x2545F4914F6CDD1Dull;
  }

  std::uint32_t U32() { return static_cast<std::uint32_t>(U64() >> 32); }

  /// [0, uiRange), 0 when uiRange is 0.
  std::uint32_t Below(std::uint32_t uiRange) { return uiRange == 0 ? 0 : static_cast<std::uint32_t>((U64() >> 32) % uiRange); }

  /// [iMin, iMax]
  std::int32_t Range(std::int32_t iMin, std::int32_t iMax) { return iMin + static_cast<std::int32_t>(Below(static_cast<std::uint32_t>(iMax - iMin + 1))); }

  bool Chance(std::uint32_t uiPercent) { return Below(100) < uiPercent; }

  /// [fMin, fMax)
  float Float(float fMin, float fMax) { return fMin + (fMax - fMin) * static_cast<float>((U64() >> 40) * (1.0 / 16777216.0)); }

  template <typename T, std::uint32_t N>
  const T& Pick(const T (&items)[N])
  {
    return items[Below(N)];
  }

  /// A code point a host might deliver: mostly ASCII, some Latin, CJK and emoji, and now and then a control
  /// character, a lone surrogate or a value past U+10FFFF.
  std::uint32_t CodePoint()
  {
    switch (Below(20))
    {
      case 0: return Below(32);
      case 1: return 0xD800 + Below(0x800);
      case 2: return 0x110000 + Below(0x1000);
      case 3: return 0x7F + Below(0x40);
      case 4: case 5: return 0xA0 + Below(0x160);
      case 6: case 7: return 0x4E00 + Below(0x5000);
      case 8: return 0x1F600 + Below(0x50);
      default: return 32 + Below(95);
    }
  }

  /// Random 7-bit bytes, control characters included. Text that is not valid UTF-8 is not fuzzed: the string classes
  /// assert on it, and every host converts what it receives to UTF-8 first.
  void Ascii(plUiString& out_sText, std::uint32_t uiMaxLength)
  {
    char buffer[257];
    const std::uint32_t uiLength = Below(plUiMath::Min(uiMaxLength, 256u) + 1);
    for (std::uint32_t i = 0; i < uiLength; ++i)
    {
      buffer[i] = static_cast<char>(Range(1, 127));
    }
    buffer[uiLength] = '\0';
    out_sText = plUiStringView(buffer, uiLength);
  }

  /// Valid UTF-8 built from CodePoint(), skipping what cannot be encoded.
  void Utf8(plUiString& out_sText, std::uint32_t uiMaxCodePoints)
  {
    out_sText.clear();
    const std::uint32_t uiCount = Below(uiMaxCodePoints + 1);
    for (std::uint32_t i = 0; i < uiCount; ++i)
    {
      const std::uint32_t uiCp = CodePoint();
      if (uiCp == 0 || (uiCp >= 0xD800 && uiCp <= 0xDFFF) || uiCp > 0x10FFFF)
        continue;
      plUiUtf8::Append(out_sText, uiCp);
    }
  }

private:
  const char* m_szName;
  std::uint64_t m_uiSeed = 1;
  std::uint64_t m_uiState = 1;
  std::uint32_t m_uiIteration = 0;
  std::uint32_t m_uiMinIterations = 0;
  double m_fSeconds = 0.0;
  bool m_bFailed = false;
  plUiTimePoint m_Start;
};
