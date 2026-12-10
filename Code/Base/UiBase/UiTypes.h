// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

/// \file
/// The basic types of Plasma UI: results, asserts, allocation, and the containers, strings and callables every module
/// uses. Each container alias comes from the standard library unless the config header (UiConfig.h) supplies its own.
///
/// A replacement container must offer the members Plasma UI uses, with the standard library's meaning:
///
///   arrays   size empty data [] begin end front back push_back emplace_back pop_back resize reserve clear insert erase
///   strings  the array members, plus append += c_str find substr compare, and conversion to std::string_view
///   maps     find end emplace insert_or_assign erase clear size begin end, and contains
///   sets     find end insert erase clear size begin end, and contains
///   function construction from any callable, operator(), and conversion to bool
///
/// UiBaseTest compiles Plasma UI's use of each alias against a container that offers exactly these members.

#include <UiBase/UiBaseDLL.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <initializer_list>
#include <new>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

// --- Results ---

/// Whether an operation worked. Ignoring a returned plUiResult is a compiler warning; call IgnoreResult() to say so.
struct [[nodiscard]] plUiResult
{
  enum Value : std::uint8_t
  {
    Success,
    Failure
  };

  constexpr plUiResult(Value value)
    : m_Value(value)
  {
  }

  /// Converts any result type that has Succeeded(), such as an engine's own, so its calls can return or check it.
  template <typename R>
    requires(!std::is_same_v<R, plUiResult> && requires(const R& r) { static_cast<bool>(r.Succeeded()); })
  constexpr plUiResult(const R& result)
    : m_Value(result.Succeeded() ? Success : Failure)
  {
  }

  constexpr bool Succeeded() const { return m_Value == Success; }
  constexpr bool Failed() const { return m_Value == Failure; }
  constexpr void IgnoreResult() const {}

  constexpr bool operator==(const plUiResult&) const = default;

private:
  Value m_Value;
};

#define PLUI_SUCCESS plUiResult(plUiResult::Success)
#define PLUI_FAILURE plUiResult(plUiResult::Failure)

/// Returns from the calling function with the result of expr when it failed.
#define PLUI_SUCCEED_OR_RETURN(expr)       \
  do                                       \
  {                                        \
    const plUiResult plui_result_ = (expr); \
    if (plui_result_.Failed())             \
      return plui_result_;                 \
  } while (false)

// --- Small helpers ---

#define PLUI_BIT(n) (1u << (n))
#define PLUI_ARRAY_SIZE(a) (static_cast<std::uint32_t>(std::size(a)))
#define PLUI_IGNORE_UNUSED(x) ((void)(x))
#define PLUI_CONCAT_INNER(a, b) a##b
#define PLUI_CONCAT(a, b) PLUI_CONCAT_INNER(a, b)

#define PLUI_DISALLOW_COPY_AND_ASSIGN(type) \
  type(const type&) = delete;               \
  type& operator=(const type&) = delete

/// Marks API that is replaced and goes away in the next minor version. The message names the replacement.
#define PLUI_DEPRECATED(msg) [[deprecated(msg)]]

/// Brackets code that still has to touch deprecated API, such as the code keeping a deprecated field filled.
#if defined(_MSC_VER) && !defined(__clang__)
#  define PLUI_SUPPRESS_DEPRECATED_BEGIN __pragma(warning(push)) __pragma(warning(disable : 4996))
#  define PLUI_SUPPRESS_DEPRECATED_END __pragma(warning(pop))
#else
#  define PLUI_SUPPRESS_DEPRECATED_BEGIN _Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \"-Wdeprecated-declarations\"")
#  define PLUI_SUPPRESS_DEPRECATED_END _Pragma("GCC diagnostic pop")
#endif

/// The index value meaning "none".
inline constexpr std::uint32_t plUiInvalidIndex = 0xFFFFFFFFu;

// --- Asserts ---

/// Called when an assert fails: logs the message as an error, then breaks into the debugger or stops the program.
PLUI_BASE_API void plUiAssertFailed(const char* szExpression, const char* szFile, int iLine, const char* szMessage);

#ifndef PLUI_ASSERT
#  if defined(PLUI_DISABLE_ASSERTS)
#    define PLUI_ASSERT(expr, ...) ((void)0)
#  else
/// Checks expr in every build that doesn't define PLUI_DISABLE_ASSERTS. The optional message is a string literal.
#    define PLUI_ASSERT(expr, ...) \
      ((expr) ? (void)0 : plUiAssertFailed(#expr, __FILE__, __LINE__, "" __VA_ARGS__))
#  endif
#endif

// --- Allocation ---

/// Allocation functions, set at runtime with plUiSetAllocator(). Unless the config header defines PLUI_ALLOC and
/// PLUI_FREE, every Plasma UI container allocates through them. The defaults use the C runtime's aligned allocation.
using plUiAllocFunc = void* (*)(std::size_t uiSize, std::size_t uiAlignment, void* pUserData);
using plUiFreeFunc = void (*)(void* pPtr, void* pUserData);

/// Routes allocations to fnAlloc and fnFree; nullptr for either restores the defaults. Call it before Plasma UI
/// allocates anything, and never change it while memory from the previous functions is still in use.
PLUI_BASE_API void plUiSetAllocator(plUiAllocFunc fnAlloc, plUiFreeFunc fnFree, void* pUserData = nullptr);

PLUI_BASE_API void* plUiAllocate(std::size_t uiSize, std::size_t uiAlignment);
PLUI_BASE_API void plUiDeallocate(void* pPtr);

/// Logs that an allocation of uiSize bytes failed and stops the program.
[[noreturn]] PLUI_BASE_API void plUiOutOfMemory(std::size_t uiSize);

#ifndef PLUI_ALLOC
#  define PLUI_ALLOC(size, alignment) plUiAllocate(size, alignment)
#  define PLUI_FREE(ptr) plUiDeallocate(ptr)
#endif

/// A standard library allocator over PLUI_ALLOC and PLUI_FREE, for the default containers.
template <typename T>
struct plUiStdAllocator
{
  using value_type = T;

  plUiStdAllocator() = default;
  template <typename U>
  constexpr plUiStdAllocator(const plUiStdAllocator<U>&) noexcept
  {
  }

  T* allocate(std::size_t uiCount)
  {
    // Plasma UI builds without exceptions, so running out of memory ends the program (see plUiOutOfMemory()).
    void* pMem = PLUI_ALLOC(uiCount * sizeof(T), alignof(T));
    if (pMem == nullptr)
      plUiOutOfMemory(uiCount * sizeof(T));
    return static_cast<T*>(pMem);
  }

  void deallocate(T* pPtr, std::size_t) noexcept { PLUI_FREE(pPtr); }

  template <typename U>
  constexpr bool operator==(const plUiStdAllocator<U>&) const noexcept
  {
    return true;
  }
};

/// Constructs a T in memory from PLUI_ALLOC. Free it with plUiDelete(), never with delete.
template <typename T, typename... Args>
T* plUiNew(Args&&... args)
{
  void* pMem = PLUI_ALLOC(sizeof(T), alignof(T));
  if (pMem == nullptr)
    plUiOutOfMemory(sizeof(T));
  return ::new (pMem) T(std::forward<Args>(args)...);
}

/// Destroys an object made by plUiNew(), frees its memory and sets ref_pObject to nullptr. Does nothing for nullptr.
template <typename T>
void plUiDelete(T*& ref_pObject)
{
  if (ref_pObject == nullptr)
    return;
  ref_pObject->~T();
  PLUI_FREE(ref_pObject);
  ref_pObject = nullptr;
}

// --- Containers, strings and callables ---

#ifndef PLUI_HAS_ARRAY
/// A growable array.
template <typename T>
using plUiArray = std::vector<T, plUiStdAllocator<T>>;
#endif

#ifndef PLUI_HAS_STRING
/// An owning UTF-8 string.
using plUiString = std::basic_string<char, std::char_traits<char>, plUiStdAllocator<char>>;

/// Hashes like std::string, so plUiString can key a plUiHashMap.
template <>
struct std::hash<plUiString>
{
  std::size_t operator()(const plUiString& s) const noexcept { return std::hash<std::string_view>{}(s); }
};
#endif

#ifndef PLUI_HAS_DEQUE
/// A double-ended queue. Growing at either end keeps the addresses of the elements already in it.
template <typename T>
using plUiDeque = std::deque<T, plUiStdAllocator<T>>;
#endif

#ifndef PLUI_HAS_HASH_MAP
template <typename K, typename V, typename Hash = std::hash<K>, typename Eq = std::equal_to<K>>
using plUiHashMap = std::unordered_map<K, V, Hash, Eq, plUiStdAllocator<std::pair<const K, V>>>;
#endif

#ifndef PLUI_HAS_HASH_SET
template <typename K, typename Hash = std::hash<K>, typename Eq = std::equal_to<K>>
using plUiHashSet = std::unordered_set<K, Hash, Eq, plUiStdAllocator<K>>;
#endif

#ifndef PLUI_HAS_FUNCTION
/// A callable, such as a widget callback.
template <typename Signature>
using plUiFunction = std::function<Signature>;
#endif

/// A UTF-8 string that is not owned. Every Plasma UI function that takes text takes one; any string type that converts
/// to std::string_view passes in without a copy.
using plUiStringView = std::string_view;

/// A run of elements that is not owned. Functions that take a list take one; any contiguous container passes in.
template <typename T, std::size_t Extent = std::dynamic_extent>
using plUiSpan = std::span<T, Extent>;

/// Appends every element of range to the end of ref_container.
template <typename Container, typename Range>
void plUiAppend(Container& ref_container, const Range& range)
{
  ref_container.insert(ref_container.end(), std::begin(range), std::end(range));
}

/// The value stored under key in a map, or nullptr when there is none.
template <typename Map, typename Key>
auto plUiFind(Map& ref_map, const Key& key) -> decltype(&ref_map.find(key)->second)
{
  const auto it = ref_map.find(key);
  return it != ref_map.end() ? &it->second : nullptr;
}

/// Whether container holds value.
template <typename Container, typename Value>
bool plUiContains(const Container& container, const Value& value)
{
  return std::find(std::begin(container), std::end(container), value) != std::end(container);
}

/// Removes the first element equal to value from ref_container, keeping the order of the rest. Returns whether one was found.
template <typename Container, typename Value>
bool plUiRemove(Container& ref_container, const Value& value)
{
  const auto it = std::find(ref_container.begin(), ref_container.end(), value);
  if (it == ref_container.end())
    return false;
  ref_container.erase(it);
  return true;
}

/// Replaces the contents of ref_parts with the pieces of text between any of separators, in order. Empty pieces are kept only when bKeepEmpty is set.
/// The pieces point into text.
template <typename Container>
void plUiSplit(std::string_view text, Container& ref_parts, std::initializer_list<std::string_view> separators, bool bKeepEmpty = false)
{
  ref_parts.clear();
  std::size_t uiStart = 0;
  std::size_t uiPos = 0;
  while (uiPos <= text.size())
  {
    std::size_t uiSepLength = 0;
    if (uiPos < text.size())
    {
      for (std::string_view sep : separators)
      {
        if (!sep.empty() && text.substr(uiPos, sep.size()) == sep)
        {
          uiSepLength = sep.size();
          break;
        }
      }
    }
    if (uiSepLength == 0 && uiPos < text.size())
    {
      ++uiPos;
      continue;
    }
    if (bKeepEmpty || uiPos > uiStart)
      ref_parts.push_back(typename Container::value_type(text.data() + uiStart, text.data() + uiPos));
    if (uiSepLength == 0)
      break;
    uiPos += uiSepLength;
    uiStart = uiPos;
  }
}

/// Moves the value stored under key into out_value and removes the entry. Returns false when there is none.
template <typename Map, typename Key, typename Value>
bool plUiTake(Map& ref_map, const Key& key, Value& out_value)
{
  const auto it = ref_map.find(key);
  if (it == ref_map.end())
    return false;
  out_value = std::move(it->second);
  ref_map.erase(it);
  return true;
}

/// Removes the element at uiIndex by moving the last element into its place, so the order of the others changes.
template <typename Container>
void plUiRemoveAtSwap(Container& ref_container, std::size_t uiIndex)
{
  if (uiIndex + 1 != ref_container.size())
    ref_container[uiIndex] = std::move(ref_container.back());
  ref_container.pop_back();
}

/// The text of s as a plUiStringView, for any string type that offers data() and size().
template <typename S>
constexpr plUiStringView plUiView(const S& s)
{
  return plUiStringView(s.data(), s.size());
}
