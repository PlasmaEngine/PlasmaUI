// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiString.h>

#include <charconv>

// --- plUiString8 ---

bool plUiString8::IsEqualNoCase(plUiStringView a, plUiStringView b)
{
  if (a.size() != b.size())
    return false;
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    if (ToLowerAscii(a[i]) != ToLowerAscii(b[i]))
      return false;
  }
  return true;
}

int plUiString8::CompareNoCase(plUiStringView a, plUiStringView b)
{
  const std::size_t uiCount = a.size() < b.size() ? a.size() : b.size();
  for (std::size_t i = 0; i < uiCount; ++i)
  {
    const unsigned char ca = static_cast<unsigned char>(ToLowerAscii(a[i]));
    const unsigned char cb = static_cast<unsigned char>(ToLowerAscii(b[i]));
    if (ca != cb)
      return ca < cb ? -1 : 1;
  }
  return a.size() == b.size() ? 0 : (a.size() < b.size() ? -1 : 1);
}

bool plUiString8::StartsWithNoCase(plUiStringView s, plUiStringView sPrefix)
{
  return s.size() >= sPrefix.size() && IsEqualNoCase(s.substr(0, sPrefix.size()), sPrefix);
}

bool plUiString8::EndsWithNoCase(plUiStringView s, plUiStringView sSuffix)
{
  return s.size() >= sSuffix.size() && IsEqualNoCase(s.substr(s.size() - sSuffix.size()), sSuffix);
}

std::size_t plUiString8::FindNoCase(plUiStringView s, plUiStringView sNeedle, std::size_t uiStart)
{
  if (sNeedle.empty())
    return uiStart <= s.size() ? uiStart : plUiStringView::npos;
  if (sNeedle.size() > s.size())
    return plUiStringView::npos;
  for (std::size_t i = uiStart; i + sNeedle.size() <= s.size(); ++i)
  {
    if (IsEqualNoCase(s.substr(i, sNeedle.size()), sNeedle))
      return i;
  }
  return plUiStringView::npos;
}

plUiStringView plUiString8::Trim(plUiStringView s)
{
  auto isSpace = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
  while (!s.empty() && isSpace(s.front()))
    s.remove_prefix(1);
  while (!s.empty() && isSpace(s.back()))
    s.remove_suffix(1);
  return s;
}

std::optional<std::int64_t> plUiString8::ParseInt(plUiStringView s)
{
  s = Trim(s);
  if (!s.empty() && s.front() == '+')
    s.remove_prefix(1);
  std::int64_t iValue = 0;
  const auto res = std::from_chars(s.data(), s.data() + s.size(), iValue);
  if (s.empty() || res.ec != std::errc() || res.ptr != s.data() + s.size())
    return std::nullopt;
  return iValue;
}

std::optional<double> plUiString8::ParseDouble(plUiStringView s)
{
  s = Trim(s);
  if (!s.empty() && s.front() == '+')
    s.remove_prefix(1);
  double fValue = 0.0;
  const auto res = std::from_chars(s.data(), s.data() + s.size(), fValue);
  if (s.empty() || res.ec != std::errc() || res.ptr != s.data() + s.size())
    return std::nullopt;
  return fValue;
}

// --- plUiUtf8 ---

char32_t plUiUtf8::DecodeNext(plUiStringView s, std::size_t& ref_uiOffset)
{
  const auto byteAt = [&](std::size_t i) { return static_cast<unsigned char>(s[i]); };
  const unsigned char c0 = byteAt(ref_uiOffset);

  if (c0 < 0x80)
  {
    ++ref_uiOffset;
    return c0;
  }

  std::uint32_t uiLength = 0;
  char32_t cp = 0;
  char32_t cpMin = 0;
  if ((c0 & 0xE0) == 0xC0)
  {
    uiLength = 2;
    cp = c0 & 0x1F;
    cpMin = 0x80;
  }
  else if ((c0 & 0xF0) == 0xE0)
  {
    uiLength = 3;
    cp = c0 & 0x0F;
    cpMin = 0x800;
  }
  else if ((c0 & 0xF8) == 0xF0)
  {
    uiLength = 4;
    cp = c0 & 0x07;
    cpMin = 0x10000;
  }
  else
  {
    ++ref_uiOffset; // a stray continuation byte or an invalid lead byte
    return kReplacement;
  }

  if (ref_uiOffset + uiLength > s.size())
  {
    ++ref_uiOffset;
    return kReplacement;
  }
  for (std::uint32_t i = 1; i < uiLength; ++i)
  {
    const unsigned char c = byteAt(ref_uiOffset + i);
    if ((c & 0xC0) != 0x80)
    {
      ++ref_uiOffset;
      return kReplacement;
    }
    cp = (cp << 6) | (c & 0x3F);
  }

  // Overlong forms, surrogates and values past U+10FFFF are invalid.
  if (cp < cpMin || (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF)
  {
    ++ref_uiOffset;
    return kReplacement;
  }

  ref_uiOffset += uiLength;
  return cp;
}

char32_t plUiUtf8::DecodePrevious(plUiStringView s, std::size_t& ref_uiOffset)
{
  // Step back over at most three continuation bytes to the lead byte, then check that it decodes up to here.
  const std::size_t uiEnd = ref_uiOffset;
  std::size_t uiStart = uiEnd - 1;
  while (uiStart > 0 && uiEnd - uiStart < 4 && !IsStartByte(s[uiStart]))
    --uiStart;

  std::size_t uiOffset = uiStart;
  const char32_t c = DecodeNext(s, uiOffset);
  if (uiOffset == uiEnd)
  {
    ref_uiOffset = uiStart;
    return c;
  }
  // Not a whole character: the last byte stands alone.
  ref_uiOffset = uiEnd - 1;
  return kReplacement;
}

std::size_t plUiUtf8::CountCharacters(plUiStringView s)
{
  std::size_t uiCount = 0;
  for (std::size_t i = 0; i < s.size(); ++uiCount)
    DecodeNext(s, i);
  return uiCount;
}

bool plUiUtf8::IsValid(plUiStringView s)
{
  for (std::size_t i = 0; i < s.size();)
  {
    const std::size_t uiBefore = i;
    const char32_t c = DecodeNext(s, i);
    if (c == kReplacement)
    {
      // U+FFFD written out is three valid bytes; an invalid sequence advances by one.
      if (i - uiBefore != 3)
        return false;
    }
  }
  return true;
}

std::u16string plUiUtf8::ToUtf16(plUiStringView s)
{
  std::u16string r;
  r.reserve(s.size());
  for (std::size_t i = 0; i < s.size();)
  {
    const char32_t c = DecodeNext(s, i);
    if (c >= 0x10000)
    {
      const char32_t v = c - 0x10000;
      r.push_back(static_cast<char16_t>(0xD800 + (v >> 10)));
      r.push_back(static_cast<char16_t>(0xDC00 + (v & 0x3FF)));
    }
    else
      r.push_back(static_cast<char16_t>(c));
  }
  return r;
}

plUiString plUiUtf8::FromUtf16(std::u16string_view s)
{
  plUiString r;
  r.reserve(s.size());
  for (std::size_t i = 0; i < s.size(); ++i)
  {
    char32_t c = s[i];
    if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF)
    {
      c = 0x10000 + ((c - 0xD800) << 10) + (s[i + 1] - 0xDC00);
      ++i;
    }
    Append(r, c); // lone surrogates become U+FFFD
  }
  return r;
}

#if PLUI_PLATFORM_WINDOWS
std::wstring plUiUtf8::ToWide(plUiStringView s)
{
  const std::u16string u = ToUtf16(s);
  return std::wstring(u.begin(), u.end());
}

plUiString plUiUtf8::FromWide(std::wstring_view s)
{
  return FromUtf16(std::u16string_view(reinterpret_cast<const char16_t*>(s.data()), s.size()));
}
#endif

// --- plUiPath ---

namespace
{
  bool IsSeparator(char c) { return c == '/' || c == '\\'; }

  std::size_t FileNameStart(plUiStringView sPath)
  {
    const std::size_t uiSlash = sPath.find_last_of("/\\");
    return uiSlash == plUiStringView::npos ? 0 : uiSlash + 1;
  }
} // namespace

void plUiPath::Append(plUiString& ref_sPath, plUiStringView sPart)
{
  if (!ref_sPath.empty() && !sPart.empty())
  {
    const bool bEndsWithSlash = IsSeparator(ref_sPath.back());
    const bool bStartsWithSlash = IsSeparator(sPart.front());
    if (bEndsWithSlash && bStartsWithSlash)
      sPart.remove_prefix(1);
    else if (!bEndsWithSlash && !bStartsWithSlash)
      ref_sPath.push_back('/');
  }
  ref_sPath.append(sPart);
}

void plUiPath::MakeClean(plUiString& ref_sPath)
{
  for (char& c : ref_sPath)
  {
    if (c == '\\')
      c = '/';
  }

  plUiString sRoot;
  if (ref_sPath.starts_with("//"))
    sRoot = "//";
  else if (ref_sPath.starts_with("/"))
    sRoot = "/";
  const bool bTrailingSlash = ref_sPath.size() > sRoot.size() && ref_sPath.back() == '/';

  plUiArray<plUiStringView> parts;
  plUiString8::Split(plUiStringView(ref_sPath).substr(sRoot.size()), '/', [&](plUiStringView sPart) {
    if (sPart.empty() || sPart == ".")
      return;
    if (sPart == ".." && !parts.empty() && parts.back() != ".." && !parts.back().ends_with(':'))
      parts.pop_back();
    else if (sPart != ".." || sRoot.empty())
      parts.push_back(sPart);
  });

  plUiString sResult = sRoot;
  for (std::size_t i = 0; i < parts.size(); ++i)
  {
    if (i > 0)
      sResult.push_back('/');
    sResult.append(parts[i]);
  }
  if (bTrailingSlash && !parts.empty())
    sResult.push_back('/');
  ref_sPath = std::move(sResult);
}

plUiStringView plUiPath::GetParentDirectory(plUiStringView sPath)
{
  const std::size_t uiSlash = sPath.find_last_of("/\\");
  if (uiSlash == plUiStringView::npos)
    return {};
  if (uiSlash == 0)
    return sPath.substr(0, 1);
  return sPath.substr(0, uiSlash);
}

plUiStringView plUiPath::GetFileNameAndExtension(plUiStringView sPath)
{
  return sPath.substr(FileNameStart(sPath));
}

plUiStringView plUiPath::GetFileExtension(plUiStringView sPath)
{
  const plUiStringView sName = GetFileNameAndExtension(sPath);
  const std::size_t uiDot = sName.find_last_of('.');
  return uiDot == plUiStringView::npos ? plUiStringView() : sName.substr(uiDot + 1);
}

void plUiPath::ChangeFileExtension(plUiString& ref_sPath, plUiStringView sExtension)
{
  if (sExtension.starts_with('.'))
    sExtension.remove_prefix(1);

  const std::size_t uiNameStart = FileNameStart(ref_sPath);
  const std::size_t uiDot = ref_sPath.find_last_of('.');
  if (uiDot != plUiString::npos && uiDot >= uiNameStart)
    ref_sPath.resize(uiDot);
  ref_sPath.push_back('.');
  ref_sPath.append(sExtension);
}
