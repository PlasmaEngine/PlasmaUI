// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#pragma once

#include <UiBase/UiTypes.h>

#include <map>
#include <memory>
#include <string>
#include <variant>
#include <vector>

/// \file
/// A small JSON reader and writer for settings files and the accessibility tree. Objects keep their keys sorted, so
/// written files are stable. Numbers are doubles; integers up to 2^53 round-trip exactly.

#ifdef _MSC_VER
#  pragma warning(push)
#  pragma warning(disable : 4251) // the standard library members need no export: clients build with the same library
#endif

class PLUI_BASE_API plUiJsonValue
{
public:
  enum class Type : std::uint8_t
  {
    Null,
    Bool,
    Number,
    String,
    Array,
    Object,
  };

  using ArrayType = std::vector<plUiJsonValue>;
  using ObjectType = std::map<std::string, plUiJsonValue, std::less<>>;

  plUiJsonValue() = default;
  plUiJsonValue(std::nullptr_t) {}
  plUiJsonValue(bool b) : m_Value(b) {}
  plUiJsonValue(double f) : m_Value(f) {}
  plUiJsonValue(int i) : m_Value(static_cast<double>(i)) {}
  plUiJsonValue(std::int64_t i) : m_Value(static_cast<double>(i)) {}
  plUiJsonValue(const char* sz) : m_Value(std::string(sz)) {}
  plUiJsonValue(plUiStringView s) : m_Value(std::string(s)) {}
  plUiJsonValue(std::string s) : m_Value(std::move(s)) {}
  plUiJsonValue(ArrayType a) : m_Value(std::make_shared<ArrayType>(std::move(a))) {}
  plUiJsonValue(ObjectType o) : m_Value(std::make_shared<ObjectType>(std::move(o))) {}

  static plUiJsonValue MakeArray() { return plUiJsonValue(ArrayType()); }
  static plUiJsonValue MakeObject() { return plUiJsonValue(ObjectType()); }

  Type GetType() const { return static_cast<Type>(m_Value.index()); }
  bool IsNull() const { return GetType() == Type::Null; }
  bool IsBool() const { return GetType() == Type::Bool; }
  bool IsNumber() const { return GetType() == Type::Number; }
  bool IsString() const { return GetType() == Type::String; }
  bool IsArray() const { return GetType() == Type::Array; }
  bool IsObject() const { return GetType() == Type::Object; }

  bool GetBool(bool bDefault = false) const { return IsBool() ? std::get<bool>(m_Value) : bDefault; }
  double GetNumber(double fDefault = 0.0) const { return IsNumber() ? std::get<double>(m_Value) : fDefault; }
  plUiStringView GetString(plUiStringView sDefault = {}) const { return IsString() ? plUiStringView(std::get<std::string>(m_Value)) : sDefault; }

  /// The elements or members; empty when this is not an array or object. (Not GetObject: <windows.h> defines that as a
  /// macro, which would rename the function in some files and not others.)
  const ArrayType& GetArray() const;
  const ObjectType& GetMembers() const;
  ArrayType& GetArray();
  ObjectType& GetMembers();

  /// An object member, or nullptr when there is none (or this is not an object).
  const plUiJsonValue* Find(plUiStringView sKey) const;

  /// Sets an object member (this becomes an object first if it is null).
  void Set(plUiStringView sKey, plUiJsonValue value);

  /// Appends an array element (this becomes an array first if it is null).
  void Append(plUiJsonValue value);

  /// Parses UTF-8 JSON text. Fails on any syntax error or trailing text.
  static plUiResult Parse(plUiStringView sText, plUiJsonValue& out_value);

  /// Writes compact JSON, or indented by uiIndent spaces per level.
  void Write(std::string& ref_sOut, std::uint32_t uiIndent = 0) const;
  std::string ToString(std::uint32_t uiIndent = 0) const;

private:
  // Arrays and objects are shared on copy and copied on write, so values stay cheap to pass around.
  std::variant<std::monostate, bool, double, std::string, std::shared_ptr<ArrayType>, std::shared_ptr<ObjectType>> m_Value;

  void WriteIndented(std::string& ref_sOut, std::uint32_t uiIndent, std::uint32_t uiDepth) const;
};

#ifdef _MSC_VER
#  pragma warning(pop)
#endif

namespace plUiJson
{
  /// Appends s as a quoted JSON string, escaping quotes, backslashes and control characters.
  PLUI_BASE_API void AppendString(std::string& ref_sOut, plUiStringView s);

  /// Appends a number in the shortest form that reads back the same; infinity and NaN become null.
  PLUI_BASE_API void AppendNumber(std::string& ref_sOut, double f);
} // namespace plUiJson
