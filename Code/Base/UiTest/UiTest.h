// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <cmath>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <type_traits>

/// \file
/// The small test runner of the Plasma UI suites.
///
///   PLUI_CREATE_SIMPLE_TEST_GROUP(Strings);
///   PLUI_CREATE_SIMPLE_TEST(Strings, Trim) { PLUI_TEST_STRING(plUiString8::Trim(" a "), "a"); }
///   PLUI_TEST_ENTRY_POINT("UiBaseTest")
///
/// A failed check reports its file, line and values and the test carries on, so one run shows every failure.
/// Command line: -filter <text> runs the tests whose "Group.Name" contains the text; -list prints the tests;
/// -nocolor turns off coloured output. -run, -close, -noGui and -noSave are accepted for older scripts and change
/// nothing: the runner always runs every test once and exits. The exit code is 0 when every check passed.

namespace plUiTest
{
  using TestFunc = void (*)();

  /// Adds a test to the run; the macros below call it from static initialisers.
  int Register(const char* szGroup, const char* szName, TestFunc func, const char* szFile, int iLine);

  /// Records a failed check in the running test.
  void Fail(const char* szFile, int iLine, std::string_view sCheck, std::string_view sDetail);

  /// Runs the registered tests as the command line asks; returns the process exit code.
  int Run(const char* szSuiteName, int argc, char** argv);

  /// The folder for files a test writes; created on first use and emptied when the run starts.
  std::string GetTempFolder();

  /// Prints a line to the test output, such as the seed a fuzz run uses.
  void Output(std::string_view sLine);

  /// Values in failure messages: anything std::format can print, otherwise a placeholder.
  template <typename T>
  std::string Describe(const T& value)
  {
    if constexpr (std::is_enum_v<T>)
      return std::format("{}", static_cast<std::underlying_type_t<T>>(value));
    else if constexpr (requires { std::formatter<T, char>(); } && std::is_default_constructible_v<std::formatter<T, char>>)
      return std::format("{}", value);
    else
      return "<value>";
  }

  // Each check returns whether it passed, so a test can skip what depends on it: if (PLUI_TEST_INT(n, 3)) { ... }

  template <typename A, typename B>
  bool CheckInt(const A& a, const B& b, const char* szExpr, const char* szFile, int iLine)
  {
    const auto toInt = [](const auto& v) -> std::int64_t
    {
      using V = std::remove_cvref_t<decltype(v)>;
      if constexpr (std::is_enum_v<V>)
        return static_cast<std::int64_t>(static_cast<std::underlying_type_t<V>>(v));
      else
        return static_cast<std::int64_t>(v);
    };
    const std::int64_t ia = toInt(a);
    const std::int64_t ib = toInt(b);
    if (ia != ib)
      Fail(szFile, iLine, szExpr, std::format("{} != {}", ia, ib));
    return ia == ib;
  }

  template <typename A, typename B, typename E>
  bool CheckFloat(const A& a, const B& b, const E& epsilon, const char* szExpr, const char* szFile, int iLine)
  {
    const double fa = static_cast<double>(a);
    const double fb = static_cast<double>(b);
    const double fe = static_cast<double>(epsilon);
    if (std::abs(fa - fb) <= fe)
      return true;
    Fail(szFile, iLine, szExpr, std::format("{} != {} (epsilon {})", fa, fb, fe));
    return false;
  }

  inline bool CheckString(std::string_view a, std::string_view b, const char* szExpr, const char* szFile, int iLine)
  {
    if (a == b)
      return true;
    Fail(szFile, iLine, szExpr, std::format("\"{}\" != \"{}\"", a, b));
    return false;
  }

  template <typename A, typename B, typename E>
  bool CheckVec2(const A& a, const B& b, const E& epsilon, const char* szExpr, const char* szFile, int iLine)
  {
    const double fe = static_cast<double>(epsilon);
    const double ax = static_cast<double>(a.x), ay = static_cast<double>(a.y);
    const double bx = static_cast<double>(b.x), by = static_cast<double>(b.y);
    if (std::abs(ax - bx) <= fe && std::abs(ay - by) <= fe)
      return true;
    Fail(szFile, iLine, szExpr, std::format("({}, {}) != ({}, {}) (epsilon {})", ax, ay, bx, by, fe));
    return false;
  }

  template <typename... Args>
  bool CheckBool(bool bCondition, const char* szExpr, const char* szFile, int iLine, std::format_string<Args...> fmt, Args&&... args)
  {
    if (!bCondition)
      Fail(szFile, iLine, szExpr, std::format(fmt, std::forward<Args>(args)...));
    return bCondition;
  }
} // namespace plUiTest

#define PLUI_TEST_CONCAT_INNER(a, b) a##b
#define PLUI_TEST_CONCAT(a, b) PLUI_TEST_CONCAT_INNER(a, b)

/// Declares a group. Groups only name tests; this is kept so a file says which group it fills.
#define PLUI_CREATE_SIMPLE_TEST_GROUP(Group) static_assert(true, #Group)

/// Defines and registers a test; the body follows as a function body.
#define PLUI_CREATE_SIMPLE_TEST(Group, Name)                                                                         \
  static void PLUI_TEST_CONCAT(plUiTest_##Group##_, Name)();                                                         \
  [[maybe_unused]] static const int PLUI_TEST_CONCAT(s_plUiTestReg_##Group##_, Name) =                               \
    ::plUiTest::Register(#Group, #Name, &PLUI_TEST_CONCAT(plUiTest_##Group##_, Name), __FILE__, __LINE__);           \
  static void PLUI_TEST_CONCAT(plUiTest_##Group##_, Name)()

/// main() for a suite.
#define PLUI_TEST_ENTRY_POINT(szSuiteName)          \
  int main(int argc, char** argv)                   \
  {                                                 \
    return ::plUiTest::Run(szSuiteName, argc, argv); \
  }

#define PLUI_TEST_BOOL(condition) ::plUiTest::CheckBool(static_cast<bool>(condition), #condition, __FILE__, __LINE__, "")
#define PLUI_TEST_BOOL_MSG(condition, ...) ::plUiTest::CheckBool(static_cast<bool>(condition), #condition, __FILE__, __LINE__, __VA_ARGS__)
#define PLUI_TEST_INT(a, b) ::plUiTest::CheckInt((a), (b), #a " == " #b, __FILE__, __LINE__)
#define PLUI_TEST_FLOAT(a, b, epsilon) ::plUiTest::CheckFloat((a), (b), (epsilon), #a " == " #b, __FILE__, __LINE__)
#define PLUI_TEST_DOUBLE(a, b, epsilon) ::plUiTest::CheckFloat((a), (b), (epsilon), #a " == " #b, __FILE__, __LINE__)
#define PLUI_TEST_STRING(a, b) ::plUiTest::CheckString((a), (b), #a " == " #b, __FILE__, __LINE__)
#define PLUI_TEST_VEC2(a, b, epsilon) ::plUiTest::CheckVec2((a), (b), (epsilon), #a " == " #b, __FILE__, __LINE__)
/// Records a failure outright: PLUI_TEST_FAILURE("What", "format {}", args...).
#define PLUI_TEST_FAILURE(szWhat, ...) ::plUiTest::Fail(__FILE__, __LINE__, szWhat, std::format(__VA_ARGS__))
#define PLUI_TEST_RESULT(result) ::plUiTest::CheckBool((result).Succeeded(), #result " succeeded", __FILE__, __LINE__, "")
