// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiJson.h>
#include <UiBase/UiString.h>

#include <charconv>
#include <cmath>

namespace
{
  const plUiJsonValue::ArrayType s_EmptyArray;
  const plUiJsonValue::ObjectType s_EmptyObject;

  constexpr std::uint32_t kMaxDepth = 256;

  class JsonParser
  {
  public:
    explicit JsonParser(plUiStringView s)
      : m_s(s)
    {
    }

    bool ParseDocument(plUiJsonValue& out)
    {
      // A UTF-8 byte order mark is allowed at the start.
      if (m_s.substr(0, 3) == "\xEF\xBB\xBF")
        m_uiPos = 3;
      SkipSpace();
      if (!ParseValue(out, 0))
        return false;
      SkipSpace();
      return m_uiPos == m_s.size();
    }

  private:
    plUiStringView m_s;
    std::size_t m_uiPos = 0;

    bool AtEnd() const { return m_uiPos >= m_s.size(); }
    char Peek() const { return AtEnd() ? '\0' : m_s[m_uiPos]; }

    void SkipSpace()
    {
      while (!AtEnd() && (Peek() == ' ' || Peek() == '\t' || Peek() == '\r' || Peek() == '\n'))
        ++m_uiPos;
    }

    bool Consume(plUiStringView sWord)
    {
      if (m_s.substr(m_uiPos, sWord.size()) != sWord)
        return false;
      m_uiPos += sWord.size();
      return true;
    }

    bool ParseValue(plUiJsonValue& out, std::uint32_t uiDepth)
    {
      if (uiDepth > kMaxDepth)
        return false;

      switch (Peek())
      {
        case 'n':
          out = plUiJsonValue();
          return Consume("null");
        case 't':
          out = plUiJsonValue(true);
          return Consume("true");
        case 'f':
          out = plUiJsonValue(false);
          return Consume("false");
        case '"':
        {
          std::string s;
          if (!ParseString(s))
            return false;
          out = plUiJsonValue(std::move(s));
          return true;
        }
        case '[':
          return ParseArray(out, uiDepth);
        case '{':
          return ParseObject(out, uiDepth);
        default:
          return ParseNumber(out);
      }
    }

    bool ParseNumber(plUiJsonValue& out)
    {
      // JSON grammar: -?(0|[1-9][0-9]*)(\.[0-9]+)?([eE][+-]?[0-9]+)?
      const std::size_t uiStart = m_uiPos;
      auto isDigit = [&]() { return Peek() >= '0' && Peek() <= '9'; };
      if (Peek() == '-')
        ++m_uiPos;
      if (Peek() == '0')
        ++m_uiPos;
      else if (isDigit())
      {
        while (isDigit())
          ++m_uiPos;
      }
      else
        return false;
      if (Peek() == '.')
      {
        ++m_uiPos;
        if (!isDigit())
          return false;
        while (isDigit())
          ++m_uiPos;
      }
      if (Peek() == 'e' || Peek() == 'E')
      {
        ++m_uiPos;
        if (Peek() == '+' || Peek() == '-')
          ++m_uiPos;
        if (!isDigit())
          return false;
        while (isDigit())
          ++m_uiPos;
      }

      double f = 0.0;
      const char* pBegin = m_s.data() + uiStart;
      const char* pEnd = m_s.data() + m_uiPos;
      const auto res = std::from_chars(pBegin, pEnd, f);
      if (res.ptr != pEnd || (res.ec != std::errc() && res.ec != std::errc::result_out_of_range))
        return false;
      out = plUiJsonValue(f);
      return true;
    }

    static int HexValue(char c)
    {
      if (c >= '0' && c <= '9')
        return c - '0';
      if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
      if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
      return -1;
    }

    bool ParseHex4(char32_t& out)
    {
      if (m_uiPos + 4 > m_s.size())
        return false;
      out = 0;
      for (int i = 0; i < 4; ++i)
      {
        const int v = HexValue(m_s[m_uiPos++]);
        if (v < 0)
          return false;
        out = (out << 4) | static_cast<char32_t>(v);
      }
      return true;
    }

    bool ParseString(std::string& out)
    {
      ++m_uiPos; // opening quote
      while (true)
      {
        if (AtEnd())
          return false;
        const char c = m_s[m_uiPos++];
        if (c == '"')
          return true;
        if (static_cast<unsigned char>(c) < 0x20)
          return false;
        if (c != '\\')
        {
          out.push_back(c);
          continue;
        }
        if (AtEnd())
          return false;
        switch (m_s[m_uiPos++])
        {
          case '"': out.push_back('"'); break;
          case '\\': out.push_back('\\'); break;
          case '/': out.push_back('/'); break;
          case 'b': out.push_back('\b'); break;
          case 'f': out.push_back('\f'); break;
          case 'n': out.push_back('\n'); break;
          case 'r': out.push_back('\r'); break;
          case 't': out.push_back('\t'); break;
          case 'u':
          {
            char32_t cp = 0;
            if (!ParseHex4(cp))
              return false;
            if (cp >= 0xD800 && cp <= 0xDBFF && m_s.substr(m_uiPos, 2) == "\\u")
            {
              const std::size_t uiSaved = m_uiPos;
              m_uiPos += 2;
              char32_t low = 0;
              if (ParseHex4(low) && low >= 0xDC00 && low <= 0xDFFF)
                cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
              else
                m_uiPos = uiSaved;
            }
            plUiUtf8::Append(out, cp); // a lone surrogate becomes U+FFFD
            break;
          }
          default:
            return false;
        }
      }
    }

    bool ParseArray(plUiJsonValue& out, std::uint32_t uiDepth)
    {
      ++m_uiPos;
      plUiJsonValue::ArrayType elements;
      SkipSpace();
      if (Peek() == ']')
      {
        ++m_uiPos;
        out = plUiJsonValue(std::move(elements));
        return true;
      }
      while (true)
      {
        SkipSpace();
        plUiJsonValue element;
        if (!ParseValue(element, uiDepth + 1))
          return false;
        elements.push_back(std::move(element));
        SkipSpace();
        if (Peek() == ',')
        {
          ++m_uiPos;
          continue;
        }
        if (Peek() == ']')
        {
          ++m_uiPos;
          out = plUiJsonValue(std::move(elements));
          return true;
        }
        return false;
      }
    }

    bool ParseObject(plUiJsonValue& out, std::uint32_t uiDepth)
    {
      ++m_uiPos;
      plUiJsonValue::ObjectType members;
      SkipSpace();
      if (Peek() == '}')
      {
        ++m_uiPos;
        out = plUiJsonValue(std::move(members));
        return true;
      }
      while (true)
      {
        SkipSpace();
        if (Peek() != '"')
          return false;
        std::string sKey;
        if (!ParseString(sKey))
          return false;
        SkipSpace();
        if (Peek() != ':')
          return false;
        ++m_uiPos;
        SkipSpace();
        plUiJsonValue value;
        if (!ParseValue(value, uiDepth + 1))
          return false;
        members.insert_or_assign(std::move(sKey), std::move(value)); // the last duplicate wins
        SkipSpace();
        if (Peek() == ',')
        {
          ++m_uiPos;
          continue;
        }
        if (Peek() == '}')
        {
          ++m_uiPos;
          out = plUiJsonValue(std::move(members));
          return true;
        }
        return false;
      }
    }
  };

  void AppendNewLine(std::string& ref_sOut, std::uint32_t uiIndent, std::uint32_t uiDepth)
  {
    if (uiIndent == 0)
      return;
    ref_sOut.push_back('\n');
    ref_sOut.append(static_cast<std::size_t>(uiIndent) * uiDepth, ' ');
  }
} // namespace

const plUiJsonValue::ArrayType& plUiJsonValue::GetArray() const
{
  return IsArray() ? *std::get<std::shared_ptr<ArrayType>>(m_Value) : s_EmptyArray;
}

const plUiJsonValue::ObjectType& plUiJsonValue::GetMembers() const
{
  return IsObject() ? *std::get<std::shared_ptr<ObjectType>>(m_Value) : s_EmptyObject;
}

plUiJsonValue::ArrayType& plUiJsonValue::GetArray()
{
  if (!IsArray())
    m_Value = std::make_shared<ArrayType>();
  auto& p = std::get<std::shared_ptr<ArrayType>>(m_Value);
  if (p.use_count() > 1)
    p = std::make_shared<ArrayType>(*p);
  return *p;
}

plUiJsonValue::ObjectType& plUiJsonValue::GetMembers()
{
  if (!IsObject())
    m_Value = std::make_shared<ObjectType>();
  auto& p = std::get<std::shared_ptr<ObjectType>>(m_Value);
  if (p.use_count() > 1)
    p = std::make_shared<ObjectType>(*p);
  return *p;
}

const plUiJsonValue* plUiJsonValue::Find(plUiStringView sKey) const
{
  if (!IsObject())
    return nullptr;
  const ObjectType& o = GetMembers();
  auto it = o.find(sKey);
  return it != o.end() ? &it->second : nullptr;
}

void plUiJsonValue::Set(plUiStringView sKey, plUiJsonValue value)
{
  PLUI_ASSERT(IsNull() || IsObject(), "Set needs an object");
  GetMembers().insert_or_assign(std::string(sKey), std::move(value));
}

void plUiJsonValue::Append(plUiJsonValue value)
{
  PLUI_ASSERT(IsNull() || IsArray(), "Append needs an array");
  GetArray().push_back(std::move(value));
}

plUiResult plUiJsonValue::Parse(plUiStringView sText, plUiJsonValue& out_value)
{
  plUiJsonValue value;
  JsonParser parser(sText);
  if (!parser.ParseDocument(value))
    return PLUI_FAILURE;
  out_value = std::move(value);
  return PLUI_SUCCESS;
}

void plUiJsonValue::Write(std::string& ref_sOut, std::uint32_t uiIndent) const
{
  WriteIndented(ref_sOut, uiIndent, 0);
}

std::string plUiJsonValue::ToString(std::uint32_t uiIndent) const
{
  std::string s;
  Write(s, uiIndent);
  return s;
}

void plUiJsonValue::WriteIndented(std::string& ref_sOut, std::uint32_t uiIndent, std::uint32_t uiDepth) const
{
  switch (GetType())
  {
    case Type::Null:
      ref_sOut += "null";
      break;
    case Type::Bool:
      ref_sOut += GetBool() ? "true" : "false";
      break;
    case Type::Number:
      plUiJson::AppendNumber(ref_sOut, GetNumber());
      break;
    case Type::String:
      plUiJson::AppendString(ref_sOut, GetString());
      break;
    case Type::Array:
    {
      const ArrayType& a = GetArray();
      ref_sOut.push_back('[');
      for (std::size_t i = 0; i < a.size(); ++i)
      {
        if (i > 0)
          ref_sOut.push_back(',');
        AppendNewLine(ref_sOut, uiIndent, uiDepth + 1);
        a[i].WriteIndented(ref_sOut, uiIndent, uiDepth + 1);
      }
      if (!a.empty())
        AppendNewLine(ref_sOut, uiIndent, uiDepth);
      ref_sOut.push_back(']');
      break;
    }
    case Type::Object:
    {
      const ObjectType& o = GetMembers();
      ref_sOut.push_back('{');
      bool bFirst = true;
      for (const auto& [sKey, value] : o)
      {
        if (!bFirst)
          ref_sOut.push_back(',');
        bFirst = false;
        AppendNewLine(ref_sOut, uiIndent, uiDepth + 1);
        plUiJson::AppendString(ref_sOut, sKey);
        ref_sOut += uiIndent > 0 ? ": " : ":";
        value.WriteIndented(ref_sOut, uiIndent, uiDepth + 1);
      }
      if (!o.empty())
        AppendNewLine(ref_sOut, uiIndent, uiDepth);
      ref_sOut.push_back('}');
      break;
    }
  }
}

void plUiJson::AppendString(std::string& ref_sOut, plUiStringView s)
{
  static constexpr char kHex[] = "0123456789abcdef";
  ref_sOut.push_back('"');
  for (const char c : s)
  {
    switch (c)
    {
      case '"': ref_sOut += "\\\""; break;
      case '\\': ref_sOut += "\\\\"; break;
      case '\b': ref_sOut += "\\b"; break;
      case '\f': ref_sOut += "\\f"; break;
      case '\n': ref_sOut += "\\n"; break;
      case '\r': ref_sOut += "\\r"; break;
      case '\t': ref_sOut += "\\t"; break;
      default:
        if (static_cast<unsigned char>(c) < 0x20)
        {
          ref_sOut += "\\u00";
          ref_sOut.push_back(kHex[(c >> 4) & 0xF]);
          ref_sOut.push_back(kHex[c & 0xF]);
        }
        else
          ref_sOut.push_back(c);
    }
  }
  ref_sOut.push_back('"');
}

void plUiJson::AppendNumber(std::string& ref_sOut, double f)
{
  if (!std::isfinite(f))
  {
    ref_sOut += "null";
    return;
  }
  char buffer[32];
  const auto res = std::to_chars(buffer, buffer + sizeof(buffer), f);
  ref_sOut.append(buffer, res.ptr);
}
