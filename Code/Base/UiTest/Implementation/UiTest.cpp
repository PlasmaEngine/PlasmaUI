// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLog.h>
#include <UiTest/UiTest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <vector>

#if PLUI_PLATFORM_WINDOWS
#  include <UiBase/UiWindows.h>
#endif

namespace
{
  struct TestEntry
  {
    const char* m_szGroup;
    const char* m_szName;
    plUiTest::TestFunc m_Func;
    const char* m_szFile;
    int m_iLine;
  };

  struct RunState
  {
    std::uint32_t m_uiFailures = 0; // failed checks in the running test
    bool m_bColor = true;
    std::string m_sSuiteName = "UiTest";
  };

  // Function-local statics: tests register from static initialisers in any order.
  std::vector<TestEntry>& Tests()
  {
    static std::vector<TestEntry> s_Tests;
    return s_Tests;
  }

  RunState& State()
  {
    static RunState s_State;
    return s_State;
  }

  void Print(const char* szColor, std::string_view sText)
  {
    if (State().m_bColor && szColor != nullptr)
      std::fprintf(stdout, "\x1b[%sm%.*s\x1b[0m", szColor, static_cast<int>(sText.size()), sText.data());
    else
      std::fwrite(sText.data(), 1, sText.size(), stdout);
#if PLUI_PLATFORM_WINDOWS
    if (IsDebuggerPresent())
    {
      const std::string s(sText);
      OutputDebugStringA(s.c_str());
    }
#endif
  }

  constexpr const char* kRed = "31";
  constexpr const char* kGreen = "32";
  constexpr const char* kYellow = "33";
} // namespace

int plUiTest::Register(const char* szGroup, const char* szName, TestFunc func, const char* szFile, int iLine)
{
  Tests().push_back({szGroup, szName, func, szFile, iLine});
  return static_cast<int>(Tests().size());
}

void plUiTest::Fail(const char* szFile, int iLine, std::string_view sCheck, std::string_view sDetail)
{
  ++State().m_uiFailures;
  std::string s = std::format("  {}({}): failed: {}", szFile, iLine, sCheck);
  if (!sDetail.empty())
    s += std::format(" ({})", sDetail);
  s += '\n';
  Print(kRed, s);

#if PLUI_PLATFORM_WINDOWS
  if (IsDebuggerPresent())
    DebugBreak();
#endif
}

void plUiTest::Output(std::string_view sLine)
{
  Print(nullptr, std::format("  {}\n", sLine));
}

std::string plUiTest::GetTempFolder()
{
  std::error_code ec;
  std::filesystem::path path = std::filesystem::temp_directory_path(ec);
  if (ec)
    path = ".";
  path /= std::format("PlasmaUI-{}", State().m_sSuiteName);
  std::filesystem::create_directories(path, ec);
  return path.generic_string();
}

int plUiTest::Run(const char* szSuiteName, int argc, char** argv)
{
  RunState& state = State();
  state.m_sSuiteName = szSuiteName;

  std::string sFilter;
  bool bList = false;
  for (int i = 1; i < argc; ++i)
  {
    const std::string_view sArg = argv[i];
    if (sArg == "-nocolor")
      state.m_bColor = false;
    else if (sArg == "-list")
      bList = true;
    else if (sArg == "-filter" && i + 1 < argc)
      sFilter = argv[++i];
    // -run, -close, -noGui and -noSave need nothing.
  }

#if PLUI_PLATFORM_WINDOWS
  if (state.m_bColor)
  {
    // Turn on escape sequences; without a console (output redirected) there is no colour.
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD uiMode = 0;
    if (hOut == INVALID_HANDLE_VALUE || !GetConsoleMode(hOut, &uiMode) || !SetConsoleMode(hOut, uiMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
      state.m_bColor = false;
  }
#endif

  std::vector<TestEntry> tests = Tests();
  std::stable_sort(tests.begin(), tests.end(), [](const TestEntry& a, const TestEntry& b)
    {
      const int iGroup = std::string_view(a.m_szGroup).compare(b.m_szGroup);
      return iGroup != 0 ? iGroup < 0 : std::string_view(a.m_szName) < std::string_view(b.m_szName);
    });

  std::erase_if(tests, [&](const TestEntry& t)
    { return !sFilter.empty() && std::format("{}.{}", t.m_szGroup, t.m_szName).find(sFilter) == std::string::npos; });

  if (bList)
  {
    for (const TestEntry& t : tests)
      Print(nullptr, std::format("{}.{}\n", t.m_szGroup, t.m_szName));
    return 0;
  }

  // Start from an empty temp folder so files from an earlier run cannot hide a bug.
  {
    std::error_code ec;
    std::filesystem::remove_all(GetTempFolder(), ec);
  }

  // Warnings and errors that tests provoke on purpose stay out of the report; only checks count.
  plUiSetLogHandler([](plUiLogLevel, plUiStringView, void*) {});

  Print(nullptr, std::format("{}: {} tests\n", szSuiteName, tests.size()));

  std::uint32_t uiFailedTests = 0;
  const auto runStart = std::chrono::steady_clock::now();
  for (const TestEntry& t : tests)
  {
    state.m_uiFailures = 0;
    const auto start = std::chrono::steady_clock::now();
    t.m_Func();
    const double fMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();

    if (state.m_uiFailures == 0)
    {
      Print(kGreen, "PASS");
      Print(nullptr, std::format("  {}.{} ({:.1f} ms)\n", t.m_szGroup, t.m_szName, fMs));
    }
    else
    {
      ++uiFailedTests;
      Print(kRed, "FAIL");
      Print(nullptr, std::format("  {}.{} ({} failed checks)\n", t.m_szGroup, t.m_szName, state.m_uiFailures));
    }
  }
  const double fSeconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - runStart).count();

  plUiSetLogHandler(nullptr);

  if (tests.empty())
  {
    Print(kYellow, "No tests matched.\n");
    return 1;
  }
  if (uiFailedTests == 0)
  {
    Print(kGreen, std::format("All tests passed. ({} tests, {:.2f} s)\n", tests.size(), fSeconds));
    return 0;
  }
  Print(kRed, std::format("{} of {} tests failed.\n", uiFailedTests, tests.size()));
  return 1;
}
