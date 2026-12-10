// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <format>
#include <optional>

/// \file
/// Text helpers over plUiStringView. All text in Plasma UI is UTF-8. "NoCase" compares ASCII letters without case;
/// other characters must match exactly.

namespace plUiString8
{
  constexpr char ToLowerAscii(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }
  constexpr char ToUpperAscii(char c) { return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c; }

  PLUI_BASE_API bool IsEqualNoCase(plUiStringView a, plUiStringView b);

  /// <0, 0 or >0 as a sorts before, with or after b, ignoring ASCII case.
  PLUI_BASE_API int CompareNoCase(plUiStringView a, plUiStringView b);

  constexpr bool StartsWith(plUiStringView s, plUiStringView sPrefix) { return s.substr(0, sPrefix.size()) == sPrefix; }
  constexpr bool EndsWith(plUiStringView s, plUiStringView sSuffix) { return s.size() >= sSuffix.size() && s.substr(s.size() - sSuffix.size()) == sSuffix; }
  PLUI_BASE_API bool StartsWithNoCase(plUiStringView s, plUiStringView sPrefix);
  PLUI_BASE_API bool EndsWithNoCase(plUiStringView s, plUiStringView sSuffix);

  /// The byte offset of the first sNeedle in s at or after uiStart, ignoring ASCII case; npos when there is none.
  PLUI_BASE_API std::size_t FindNoCase(plUiStringView s, plUiStringView sNeedle, std::size_t uiStart = 0);

  /// s without leading and trailing spaces, tabs, carriage returns and line feeds.
  PLUI_BASE_API plUiStringView Trim(plUiStringView s);

  /// Calls fnPart for each part of s between separators, empty parts included.
  template <typename Fn>
  void Split(plUiStringView s, char cSeparator, Fn&& fnPart)
  {
    std::size_t uiStart = 0;
    while (true)
    {
      const std::size_t uiEnd = s.find(cSeparator, uiStart);
      if (uiEnd == plUiStringView::npos)
      {
        fnPart(s.substr(uiStart));
        return;
      }
      fnPart(s.substr(uiStart, uiEnd - uiStart));
      uiStart = uiEnd + 1;
    }
  }

  /// Replaces every sFrom in ref_s with sTo; returns how many were replaced.
  template <typename S>
  std::uint32_t ReplaceAll(S& ref_s, plUiStringView sFrom, plUiStringView sTo)
  {
    if (sFrom.empty())
      return 0;
    const plUiStringView s(ref_s.data(), ref_s.size());
    S result;
    std::uint32_t uiCount = 0;
    std::size_t uiPos = 0;
    for (std::size_t uiFound; (uiFound = s.find(sFrom, uiPos)) != plUiStringView::npos; uiPos = uiFound + sFrom.size())
    {
      result.append(s.data() + uiPos, uiFound - uiPos);
      result.append(sTo.data(), sTo.size());
      ++uiCount;
    }
    if (uiCount == 0)
      return 0;
    result.append(s.data() + uiPos, s.size() - uiPos);
    ref_s = std::move(result);
    return uiCount;
  }

  /// Whole-text number parsing: the text must be the number, with no other characters (spaces around it are trimmed).
  PLUI_BASE_API std::optional<std::int64_t> ParseInt(plUiStringView s);
  PLUI_BASE_API std::optional<double> ParseDouble(plUiStringView s);

  /// The parts joined into one string: Concat("Code/", sName, ".h").
  template <typename... Parts>
  plUiString Concat(const Parts&... parts)
  {
    plUiString s;
    (s.append(plUiStringView(parts)), ...);
    return s;
  }

  /// Appends std::format output to any string with append() or push_back().
  template <typename S, typename... Args>
  void AppendFormat(S& ref_s, std::format_string<Args...> fmt, Args&&... args)
  {
    std::format_to(std::back_inserter(ref_s), fmt, std::forward<Args>(args)...);
  }

  /// A std::format result as a plUiString.
  template <typename... Args>
  plUiString Format(std::format_string<Args...> fmt, Args&&... args)
  {
    plUiString s;
    std::format_to(std::back_inserter(s), fmt, std::forward<Args>(args)...);
    return s;
  }

  /// Formats into out_buf without allocating, null-terminates when !out_buf.empty(), and returns a view of the written bytes.
  template <typename... Args>
  plUiStringView FormatTo(plUiSpan<char> out_buf, std::format_string<Args...> fmt, Args&&... args)
  {
    if (out_buf.empty())
      return {};
    const auto res = std::format_to_n(out_buf.data(), static_cast<std::ptrdiff_t>(out_buf.size() - 1), fmt, std::forward<Args>(args)...);
    const std::size_t uiLen = static_cast<std::size_t>(res.out - out_buf.data());
    out_buf[uiLen] = '\0';
    return plUiStringView(out_buf.data(), uiLen);
  }

  /// Formats into a fixed-size char buffer without allocating, null-terminates when N > 0, and returns a view of the written bytes.
  template <std::size_t N, typename... Args>
  plUiStringView FormatTo(char (&out_buf)[N], std::format_string<Args...> fmt, Args&&... args)
  {
    if constexpr (N == 0)
      return {};
    return FormatTo(plUiSpan<char>(out_buf, N), fmt, std::forward<Args>(args)...);
  }
} // namespace plUiString8

/// \file
/// UTF-8 decoding and encoding. Invalid bytes decode as U+FFFD, one byte at a time, so iteration always moves on.
namespace plUiUtf8
{
  inline constexpr char32_t kReplacement = 0xFFFD;

  /// Whether the byte starts a character (it is not a continuation byte).
  constexpr bool IsStartByte(char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }

  /// Decodes the character at ref_uiOffset and moves ref_uiOffset past it. ref_uiOffset must be < s.size().
  PLUI_BASE_API char32_t DecodeNext(plUiStringView s, std::size_t& ref_uiOffset);

  /// Decodes the character at ref_pText, which must be before pEnd, and moves ref_pText past it (never beyond pEnd).
  inline char32_t DecodeNext(const char*& ref_pText, const char* pEnd)
  {
    // ASCII, almost all UI text, without the call
    const unsigned char c0 = static_cast<unsigned char>(*ref_pText);
    if (c0 < 0x80)
    {
      ++ref_pText;
      return c0;
    }

    std::size_t uiOffset = 0;
    const char32_t c = DecodeNext(plUiStringView(ref_pText, static_cast<std::size_t>(pEnd - ref_pText)), uiOffset);
    ref_pText += uiOffset;
    return c;
  }

  /// Moves ref_uiOffset back to the start of the character before it. ref_uiOffset must be > 0.
  PLUI_BASE_API char32_t DecodePrevious(plUiStringView s, std::size_t& ref_uiOffset);

  /// Appends the UTF-8 bytes of a code point to ref_s (U+FFFD for surrogates and values above U+10FFFF).
  template <typename S>
  void Append(S& ref_s, char32_t c)
  {
    if (c >= 0xD800 && c <= 0xDFFF)
      c = kReplacement;
    if (c < 0x80)
      ref_s.push_back(static_cast<char>(c));
    else if (c < 0x800)
    {
      ref_s.push_back(static_cast<char>(0xC0 | (c >> 6)));
      ref_s.push_back(static_cast<char>(0x80 | (c & 0x3F)));
    }
    else if (c < 0x10000)
    {
      ref_s.push_back(static_cast<char>(0xE0 | (c >> 12)));
      ref_s.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
      ref_s.push_back(static_cast<char>(0x80 | (c & 0x3F)));
    }
    else if (c <= 0x10FFFF)
    {
      ref_s.push_back(static_cast<char>(0xF0 | (c >> 18)));
      ref_s.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
      ref_s.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
      ref_s.push_back(static_cast<char>(0x80 | (c & 0x3F)));
    }
    else
      Append(ref_s, kReplacement);
  }

  /// Removes up to uiCount whole characters from the end of ref_s.
  template <typename S>
  void PopBack(S& ref_s, std::size_t uiCount = 1)
  {
    std::size_t uiEnd = ref_s.size();
    for (; uiCount > 0 && uiEnd > 0; --uiCount)
      DecodePrevious(plUiStringView(ref_s.data(), ref_s.size()), uiEnd);
    ref_s.resize(uiEnd);
  }

  /// The number of characters (code points) in s.
  PLUI_BASE_API std::size_t CountCharacters(plUiStringView s);

  /// Whether s is well-formed UTF-8.
  PLUI_BASE_API bool IsValid(plUiStringView s);

  /// Iterates the characters of a string: for (char32_t c : plUiUtf8::Characters(s)).
  class Characters
  {
  public:
    explicit Characters(plUiStringView s)
      : m_s(s)
    {
    }

    class Iterator
    {
    public:
      Iterator(plUiStringView s, std::size_t uiOffset)
        : m_s(s)
        , m_uiOffset(uiOffset)
      {
        Decode();
      }
      char32_t operator*() const { return m_cCurrent; }
      Iterator& operator++()
      {
        m_uiOffset = m_uiNext;
        Decode();
        return *this;
      }
      bool operator!=(const Iterator& other) const { return m_uiOffset != other.m_uiOffset; }

      /// The byte offset of the current character.
      std::size_t GetOffset() const { return m_uiOffset; }

    private:
      // Each character is decoded once, when the iterator reaches it; ASCII without a call.
      void Decode()
      {
        m_uiNext = m_uiOffset;
        if (m_uiOffset >= m_s.size())
        {
          m_cCurrent = 0;
          return;
        }

        const unsigned char c0 = static_cast<unsigned char>(m_s[m_uiOffset]);
        if (c0 < 0x80)
        {
          m_cCurrent = c0;
          m_uiNext = m_uiOffset + 1;
          return;
        }

        m_cCurrent = DecodeNext(m_s, m_uiNext);
      }

      plUiStringView m_s;
      std::size_t m_uiOffset;
      std::size_t m_uiNext = 0;
      char32_t m_cCurrent = 0;
    };

    Iterator begin() const { return Iterator(m_s, 0); }
    Iterator end() const { return Iterator(m_s, m_s.size()); }

  private:
    plUiStringView m_s;
  };

  /// UTF-16 for the platform APIs that take it (Windows, JavaScript offsets).
  PLUI_BASE_API std::u16string ToUtf16(plUiStringView s);
  PLUI_BASE_API plUiString FromUtf16(std::u16string_view s);

#if PLUI_PLATFORM_WINDOWS
  /// The same as ToUtf16 and FromUtf16, with Windows' wchar_t.
  PLUI_BASE_API std::wstring ToWide(plUiStringView s);
  PLUI_BASE_API plUiString FromWide(std::wstring_view s);
#endif
} // namespace plUiUtf8

/// \file
/// Path text helpers. Paths use '/' between parts; MakeClean turns '\' into '/'. Nothing here touches the file system.
namespace plUiPath
{
  /// Appends sPart to ref_sPath with exactly one '/' between them.
  PLUI_BASE_API void Append(plUiString& ref_sPath, plUiStringView sPart);

  /// Appends each part in turn, as Append.
  template <typename... Parts>
  void Append(plUiString& ref_sPath, plUiStringView sPart, plUiStringView sNext, Parts&&... parts)
  {
    Append(ref_sPath, sPart);
    Append(ref_sPath, sNext, std::forward<Parts>(parts)...);
  }

  /// Uses '/' throughout, removes empty and "." parts and resolves ".." where there is a part before it to remove.
  /// A leading "/" or "//" (a network path) and a trailing "/" are kept.
  PLUI_BASE_API void MakeClean(plUiString& ref_sPath);

  /// The folder sPath is in, without a trailing '/': "a/b/c.txt" gives "a/b", "/c.txt" gives "/", "c.txt" gives "".
  PLUI_BASE_API plUiStringView GetParentDirectory(plUiStringView sPath);

  /// The last part of sPath: "a/b/c.txt" gives "c.txt".
  PLUI_BASE_API plUiStringView GetFileNameAndExtension(plUiStringView sPath);

  /// The extension of the last part, without the dot: "a/b.tar.gz" gives "gz", "a.b/c" gives "".
  PLUI_BASE_API plUiStringView GetFileExtension(plUiStringView sPath);

  /// Replaces the extension of the last part with sExtension (with or without a leading dot), or adds it when there is none.
  PLUI_BASE_API void ChangeFileExtension(plUiString& ref_sPath, plUiStringView sExtension);
} // namespace plUiPath
