// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiLog.h>
#include <UiBase/UiSmallArray.h>
#include <UiBase/UiString.h>
#include <UiBase/UiTypes.h>
#include <UiTest/UiTest.h>

#include <cstdlib>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>

PLUI_CREATE_SIMPLE_TEST_GROUP(Containers);

// --- Containers with exactly the members UiTypes.h promises, and nothing else ---
//
// An engine may replace each alias with its own container (see UiConfig.h). Plasma UI code is written against the
// member set below, so the generic code here compiles against these limited containers as well as the standard ones.
// A use outside the set is a compile error in this file.

namespace limited
{
  template <typename T>
  class Array
  {
  public:
    using value_type = T;
    using iterator = T*;
    using const_iterator = const T*;

    std::size_t size() const { return m_v.size(); }
    bool empty() const { return m_v.empty(); }
    T* data() { return m_v.data(); }
    const T* data() const { return m_v.data(); }
    T& operator[](std::size_t i) { return m_v[i]; }
    const T& operator[](std::size_t i) const { return m_v[i]; }
    T* begin() { return m_v.data(); }
    T* end() { return m_v.data() + m_v.size(); }
    const T* begin() const { return m_v.data(); }
    const T* end() const { return m_v.data() + m_v.size(); }
    T& front() { return m_v.front(); }
    T& back() { return m_v.back(); }
    void push_back(const T& v) { m_v.push_back(v); }
    void push_back(T&& v) { m_v.push_back(std::move(v)); }
    template <typename... Args>
    T& emplace_back(Args&&... args) { return m_v.emplace_back(std::forward<Args>(args)...); }
    void pop_back() { m_v.pop_back(); }
    void resize(std::size_t n) { m_v.resize(n); }
    void reserve(std::size_t n) { m_v.reserve(n); }
    void clear() { m_v.clear(); }
    T* insert(const T* pos, const T& v) { return m_v.data() + (m_v.insert(m_v.begin() + (pos - m_v.data()), v) - m_v.begin()); }
    T* erase(const T* first, const T* last)
    {
      const auto i = first - m_v.data();
      m_v.erase(m_v.begin() + i, m_v.begin() + (last - m_v.data()));
      return m_v.data() + i;
    }

  private:
    std::vector<T> m_v;
  };

  class String
  {
  public:
    using value_type = char;
    static constexpr std::size_t npos = std::string::npos;

    String() = default;
    String(const char* sz) : m_s(sz) {}
    String(plUiStringView s) : m_s(s) {}

    std::size_t size() const { return m_s.size(); }
    bool empty() const { return m_s.empty(); }
    const char* data() const { return m_s.data(); }
    char& operator[](std::size_t i) { return m_s[i]; }
    const char* begin() const { return m_s.data(); }
    const char* end() const { return m_s.data() + m_s.size(); }
    char& back() { return m_s.back(); }
    void push_back(char c) { m_s.push_back(c); }
    void pop_back() { m_s.pop_back(); }
    void resize(std::size_t n) { m_s.resize(n); }
    void reserve(std::size_t n) { m_s.reserve(n); }
    void clear() { m_s.clear(); }
    String& append(const char* p, std::size_t n) { m_s.append(p, n); return *this; }
    String& append(plUiStringView s) { m_s.append(s); return *this; }
    String& operator+=(plUiStringView s) { m_s += s; return *this; }
    String& operator+=(char c) { m_s += c; return *this; }
    const char* c_str() const { return m_s.c_str(); }
    std::size_t find(plUiStringView s, std::size_t uiPos = 0) const { return m_s.find(s, uiPos); }
    String substr(std::size_t uiPos, std::size_t uiCount = npos) const { return String(plUiStringView(m_s).substr(uiPos, uiCount)); }
    int compare(plUiStringView s) const { return m_s.compare(s); }
    operator plUiStringView() const { return m_s; }

  private:
    std::string m_s;
  };

  template <typename K, typename V>
  class HashMap
  {
  public:
    using Map = std::map<K, V, std::less<>>;
    using iterator = typename Map::iterator;
    using const_iterator = typename Map::const_iterator;

    iterator find(const K& k) { return m_m.find(k); }
    const_iterator find(const K& k) const { return m_m.find(k); }
    iterator begin() { return m_m.begin(); }
    iterator end() { return m_m.end(); }
    const_iterator begin() const { return m_m.begin(); }
    const_iterator end() const { return m_m.end(); }
    template <typename... Args>
    std::pair<iterator, bool> emplace(Args&&... args) { return m_m.emplace(std::forward<Args>(args)...); }
    template <typename M>
    std::pair<iterator, bool> insert_or_assign(const K& k, M&& v) { return m_m.insert_or_assign(k, std::forward<M>(v)); }
    std::size_t erase(const K& k) { return m_m.erase(k); }
    void clear() { m_m.clear(); }
    std::size_t size() const { return m_m.size(); }
    bool contains(const K& k) const { return m_m.contains(k); }

  private:
    Map m_m;
  };

  template <typename K>
  class HashSet
  {
  public:
    using Set = std::set<K, std::less<>>;
    using iterator = typename Set::iterator;
    using const_iterator = typename Set::const_iterator;

    const_iterator find(const K& k) const { return m_s.find(k); }
    const_iterator begin() const { return m_s.begin(); }
    const_iterator end() const { return m_s.end(); }
    std::pair<iterator, bool> insert(const K& k) { return m_s.insert(k); }
    std::size_t erase(const K& k) { return m_s.erase(k); }
    void clear() { m_s.clear(); }
    std::size_t size() const { return m_s.size(); }
    bool contains(const K& k) const { return m_s.contains(k); }

  private:
    Set m_s;
  };

  template <typename Signature>
  class Function;

  template <typename R, typename... Args>
  class Function<R(Args...)>
  {
  public:
    Function() = default;
    template <typename F>
    Function(F f) : m_f(std::make_shared<std::function<R(Args...)>>(std::move(f))) {}
    R operator()(Args... args) const { return (*m_f)(std::forward<Args>(args)...); }
    explicit operator bool() const { return m_f != nullptr; }

  private:
    std::shared_ptr<std::function<R(Args...)>> m_f;
  };
} // namespace limited

// --- Generic code over the member set, run against both the standard and the limited containers ---

namespace
{
  template <typename A>
  std::int64_t ExerciseArray()
  {
    A a;
    a.reserve(4);
    a.push_back(1);
    a.emplace_back(2);
    a.push_back(3);
    a.insert(a.begin(), 0);
    a.erase(a.begin() + 1, a.begin() + 2); // 0 2 3
    a.back() += 10;                        // 0 2 13
    a.front() = 5;                         // 5 2 13
    a.resize(4);                           // 5 2 13 0
    a.pop_back();
    std::int64_t iSum = 0;
    for (const auto& v : a)
      iSum += v;
    iSum += a[1] * 100 + static_cast<std::int64_t>(a.size()) * 1000 + (a.empty() ? 1 : 0) + (a.data() != nullptr ? 0 : 1);
    plUiSpan<const int> span(a.data(), a.size());
    iSum += span[2] * 10000;
    a.clear();
    return iSum + (a.empty() ? 0 : 1);
  }

  template <typename S>
  std::string ExerciseString()
  {
    S s = "Plasma";
    s += " UI";
    s += '!';
    s.append(" v", 2);
    s.push_back('1');
    s.pop_back();
    s.append(plUiStringView("0.5"));
    plUiString8::ReplaceAll(s, "v0", "version 0");
    plUiString8::AppendFormat(s, " ({} widgets)", 41 + 1);
    plUiUtf8::Append(s, char32_t(0xE9));
    const S sub = s.substr(0, 6);
    const std::size_t uiPos = s.find("UI");
    const plUiStringView view = s;
    const std::string sCopy(s.c_str());
    return std::format("{}|{}|{}|{}|{}", plUiView(s), plUiView(sub), uiPos, sub.compare("Plasma"), view.size() == sCopy.size());
  }

  template <typename M>
  std::int64_t ExerciseMap()
  {
    M m;
    m.emplace(1, 10);
    m.insert_or_assign(2, 20);
    m.insert_or_assign(1, 11);
    std::int64_t iSum = m.contains(2) ? 1 : 0;
    if (auto it = m.find(1); it != m.end())
      iSum += it->second;
    for (const auto& [k, v] : m)
      iSum += k * 100 + v;
    m.erase(2);
    iSum += static_cast<std::int64_t>(m.size()) * 10000;
    m.clear();
    return iSum + static_cast<std::int64_t>(m.size());
  }

  template <typename S>
  std::int64_t ExerciseSet()
  {
    S s;
    s.insert(4);
    s.insert(4);
    s.insert(7);
    std::int64_t iSum = s.contains(7) ? 1 : 0;
    iSum += s.find(9) == s.end() ? 10 : 0;
    for (int v : s)
      iSum += v * 100;
    s.erase(4);
    iSum += static_cast<std::int64_t>(s.size()) * 10000;
    s.clear();
    return iSum + static_cast<std::int64_t>(s.size());
  }

  template <template <typename> typename F>
  int ExerciseFunction()
  {
    int iCalls = 0;
    F<int(int)> fn = [&](int i)
    {
      ++iCalls;
      return i * 2;
    };
    F<void()> none;
    return (fn ? fn(20) : 0) + (none ? 1000 : 0) + iCalls;
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(Containers, MemberSet)
{
  PLUI_TEST_INT(ExerciseArray<plUiArray<int>>(), 133220);
  PLUI_TEST_INT(ExerciseArray<limited::Array<int>>(), 133220);
  PLUI_TEST_INT((ExerciseArray<plUiSmallArray<int, 2>>()), 133220);
  PLUI_TEST_INT((ExerciseArray<plUiSmallArray<int, 16>>()), 133220);

  const std::string sExpected = "Plasma UI! version 0.5 (42 widgets)\xC3\xA9|Plasma|7|0|true";
  PLUI_TEST_STRING(ExerciseString<plUiString>(), sExpected);
  PLUI_TEST_STRING(ExerciseString<limited::String>(), sExpected);

  PLUI_TEST_INT((ExerciseMap<plUiHashMap<int, int>>()), 10343);
  PLUI_TEST_INT((ExerciseMap<limited::HashMap<int, int>>()), 10343);

  PLUI_TEST_INT((ExerciseSet<plUiHashSet<int>>()), 11111);
  PLUI_TEST_INT((ExerciseSet<limited::HashSet<int>>()), 11111);

  PLUI_TEST_INT(ExerciseFunction<plUiFunction>(), 41);
  PLUI_TEST_INT(ExerciseFunction<limited::Function>(), 41);
}

PLUI_CREATE_SIMPLE_TEST(Containers, SmallArray)
{
  plUiSmallArray<std::string, 2> a;
  PLUI_TEST_BOOL(a.IsInline());
  a.push_back("one");
  a.push_back("two");
  PLUI_TEST_BOOL(a.IsInline());
  a.push_back("three");
  PLUI_TEST_BOOL(!a.IsInline());
  PLUI_TEST_STRING(a[2], "three");

  // Copies and moves keep the elements, inline or not.
  plUiSmallArray<std::string, 2> copy = a;
  PLUI_TEST_INT(copy.size(), 3);
  plUiSmallArray<std::string, 2> moved = std::move(copy);
  PLUI_TEST_STRING(moved[0], "one");

  plUiSmallArray<std::string, 4> inl = {"x", "y"};
  plUiSmallArray<std::string, 4> inlMoved = std::move(inl);
  PLUI_TEST_BOOL(inlMoved.IsInline());
  PLUI_TEST_STRING(inlMoved[1], "y");

  a.erase(a.begin(), a.begin() + 2);
  PLUI_TEST_INT(a.size(), 1);
  PLUI_TEST_STRING(a[0], "three");

  plUiSpan<const std::string> span = a;
  PLUI_TEST_INT(span.size(), 1);

  // Elements are destroyed exactly once.
  static int s_iAlive = 0;
  struct Counted
  {
    Counted() { ++s_iAlive; }
    Counted(const Counted&) { ++s_iAlive; }
    ~Counted() { --s_iAlive; }
  };
  {
    plUiSmallArray<Counted, 2> c;
    c.resize(5);
    c.resize(1);
    plUiSmallArray<Counted, 2> c2 = c;
    PLUI_TEST_INT(s_iAlive, 2);
  }
  PLUI_TEST_INT(s_iAlive, 0);
}

namespace
{
  std::uint64_t s_uiAllocated = 0;

  // Only for the 8-byte elements below, which malloc aligns.
  void* CountingAlloc(std::size_t uiSize, std::size_t, void*)
  {
    s_uiAllocated += uiSize;
    return std::malloc(uiSize);
  }

  void CountingFree(void* pPtr, void*)
  {
    std::free(pPtr);
  }
} // namespace

PLUI_CREATE_SIMPLE_TEST(Containers, AllocatorHook)
{
  s_uiAllocated = 0;
  plUiSetAllocator(&CountingAlloc, &CountingFree, nullptr);
  {
    plUiArray<std::uint64_t> a;
    a.resize(100);
  }
  plUiSetAllocator(nullptr, nullptr, nullptr);
  PLUI_TEST_BOOL(s_uiAllocated >= 800);
}

PLUI_CREATE_SIMPLE_TEST(Containers, LogHandler)
{
  struct Captured
  {
    plUiLogLevel m_Level = plUiLogLevel::Debug;
    std::string m_sText;
  } captured;

  plUiSetLogHandler([](plUiLogLevel level, plUiStringView sMessage, void* pUserData)
    {
      auto* p = static_cast<Captured*>(pUserData);
      p->m_Level = level;
      p->m_sText = sMessage;
    },
    &captured);
  plUiLog::Warning("Could not open '{}' ({} bytes)", "theme.json", 12);
  plUiSetLogHandler([](plUiLogLevel, plUiStringView, void*) {}); // the runner's quiet handler

  PLUI_TEST_INT(captured.m_Level, plUiLogLevel::Warning);
  PLUI_TEST_STRING(captured.m_sText, "Could not open 'theme.json' (12 bytes)");
}

PLUI_CREATE_SIMPLE_TEST(Containers, Results)
{
  auto fails = []() -> plUiResult { return PLUI_FAILURE; };
  auto forwards = [&]() -> plUiResult
  {
    PLUI_SUCCEED_OR_RETURN(fails());
    return PLUI_SUCCESS;
  };
  PLUI_TEST_BOOL(forwards().Failed());
  PLUI_TEST_BOOL(plUiResult(PLUI_SUCCESS).Succeeded());
  PLUI_TEST_INT(PLUI_BIT(5), 32);
  const int arr[7] = {};
  PLUI_TEST_INT(PLUI_ARRAY_SIZE(arr), 7);
}
