// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiHash.h>

#include <UiBase/UiBaseDLL.h>
#include <UiBase/UiJson.h>
#include <UiBase/UiString.h>
#include <UiTest/UiTest.h>

#include <cstring>
#include <limits>

PLUI_CREATE_SIMPLE_TEST_GROUP(Text);

PLUI_CREATE_SIMPLE_TEST(Text, StringHelpers)
{
  PLUI_TEST_BOOL(plUiString8::IsEqualNoCase("Plasma", "pLASMA"));
  PLUI_TEST_BOOL(!plUiString8::IsEqualNoCase("Plasma", "Plasm"));
  PLUI_TEST_BOOL(plUiString8::CompareNoCase("apple", "Banana") < 0);
  PLUI_TEST_INT(plUiString8::CompareNoCase("ABC", "abc"), 0);
  PLUI_TEST_BOOL(plUiString8::CompareNoCase("abc", "ab") > 0);
  PLUI_TEST_INT(plUiString8::FindNoCase("Open Recent File", "recent"), 5);
  PLUI_TEST_BOOL(plUiString8::FindNoCase("Open", "close") == plUiStringView::npos);
  PLUI_TEST_BOOL(plUiString8::StartsWithNoCase("--Access-Tree", "--access"));
  PLUI_TEST_BOOL(plUiString8::EndsWith("Theme.json", ".json"));
  PLUI_TEST_STRING(plUiString8::Trim(" \t value \r\n"), "value");
  PLUI_TEST_STRING(plUiString8::Trim("   "), "");

  std::vector<std::string> parts;
  plUiString8::Split("a,,b", ',', [&](plUiStringView s) { parts.emplace_back(s); });
  PLUI_TEST_INT(parts.size(), 3);
  PLUI_TEST_STRING(parts[1], "");
  PLUI_TEST_STRING(parts[2], "b");

  plUiString s("one two one");
  PLUI_TEST_INT(plUiString8::ReplaceAll(s, "one", "three"), 2);
  PLUI_TEST_STRING(s, "three two three");
  PLUI_TEST_INT(plUiString8::ReplaceAll(s, "four", "x"), 0);

  PLUI_TEST_STRING(plUiString8::Format("{} of {}", 3, 5), "3 of 5");
  plUiString8::AppendFormat(s, " ({:.1f})", 1.26);
  PLUI_TEST_STRING(s, "three two three (1.3)");
}

PLUI_CREATE_SIMPLE_TEST(Text, NumberParsing)
{
  PLUI_TEST_INT(plUiString8::ParseInt(" 42 ").value_or(0), 42);
  PLUI_TEST_INT(plUiString8::ParseInt("+7").value_or(0), 7);
  PLUI_TEST_INT(plUiString8::ParseInt("-9000000000").value_or(0), -9000000000ll);
  PLUI_TEST_BOOL(!plUiString8::ParseInt("4 2").has_value());
  PLUI_TEST_BOOL(!plUiString8::ParseInt("").has_value());
  PLUI_TEST_BOOL(!plUiString8::ParseInt("12px").has_value());
  PLUI_TEST_DOUBLE(plUiString8::ParseDouble("1.5e2").value_or(0.0), 150.0, 0.0);
  PLUI_TEST_DOUBLE(plUiString8::ParseDouble("-0.25").value_or(0.0), -0.25, 0.0);
  PLUI_TEST_BOOL(!plUiString8::ParseDouble("1.5.2").has_value());
}

PLUI_CREATE_SIMPLE_TEST(Text, Utf8)
{
  // "aé€😀": 1, 2, 3 and 4 bytes.
  const plUiStringView s = "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80";
  PLUI_TEST_INT(plUiUtf8::CountCharacters(s), 4);
  PLUI_TEST_BOOL(plUiUtf8::IsValid(s));

  std::vector<char32_t> chars;
  for (char32_t c : plUiUtf8::Characters(s))
    chars.push_back(c);
  PLUI_TEST_INT(chars.size(), 4);
  PLUI_TEST_INT(chars[1], 0xE9);
  PLUI_TEST_INT(chars[2], 0x20AC);
  PLUI_TEST_INT(chars[3], 0x1F600);

  // Walking backwards finds the same characters.
  std::size_t uiOffset = s.size();
  PLUI_TEST_INT(plUiUtf8::DecodePrevious(s, uiOffset), 0x1F600);
  PLUI_TEST_INT(uiOffset, 6);
  PLUI_TEST_INT(plUiUtf8::DecodePrevious(s, uiOffset), 0x20AC);
  PLUI_TEST_INT(plUiUtf8::DecodePrevious(s, uiOffset), 0xE9);
  PLUI_TEST_INT(uiOffset, 1);

  std::string out;
  for (char32_t c : chars)
    plUiUtf8::Append(out, c);
  PLUI_TEST_STRING(out, s);

  // Invalid input: a stray continuation byte, an overlong '/', a surrogate, a truncated sequence.
  PLUI_TEST_BOOL(!plUiUtf8::IsValid("\x80"));
  PLUI_TEST_BOOL(!plUiUtf8::IsValid("\xC0\xAF"));
  PLUI_TEST_BOOL(!plUiUtf8::IsValid("\xED\xA0\x80"));
  PLUI_TEST_BOOL(!plUiUtf8::IsValid("\xE2\x82"));
  PLUI_TEST_BOOL(plUiUtf8::IsValid("\xEF\xBF\xBD")); // U+FFFD written out is fine
  PLUI_TEST_INT(plUiUtf8::CountCharacters("a\xE2\x82"), 3); // each bad byte is one replacement character

  // The iterator and the pointer form agree with DecodeNext() character by character, offsets included, on mixed,
  // invalid and truncated input.
  for (const plUiStringView sCase : {plUiStringView("a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80z"), plUiStringView("\x80x\xC0\xAF\xED\xA0\x80"), plUiStringView("ab\xE2\x82"), plUiStringView("")})
  {
    std::size_t uiExpected = 0;
    const char* pText = sCase.data();
    std::uint32_t uiCount = 0;
    for (auto it = plUiUtf8::Characters(sCase).begin(); it != plUiUtf8::Characters(sCase).end(); ++it, ++uiCount)
    {
      PLUI_TEST_INT(it.GetOffset(), uiExpected);
      PLUI_TEST_INT(static_cast<std::size_t>(pText - sCase.data()), uiExpected);
      const char32_t cExpected = plUiUtf8::DecodeNext(sCase, uiExpected);
      PLUI_TEST_INT(*it, cExpected);
      PLUI_TEST_INT(*it, cExpected); // dereferencing twice gives the same character
      PLUI_TEST_INT(plUiUtf8::DecodeNext(pText, sCase.data() + sCase.size()), cExpected);
    }
    PLUI_TEST_INT(uiExpected, sCase.size());
    PLUI_TEST_INT(uiCount, plUiUtf8::CountCharacters(sCase));
  }

  const std::u16string u16 = plUiUtf8::ToUtf16(s);
  PLUI_TEST_INT(u16.size(), 5); // the emoji is a surrogate pair
  PLUI_TEST_INT(u16[3], 0xD83D);
  PLUI_TEST_STRING(plUiUtf8::FromUtf16(u16), s);
  PLUI_TEST_STRING(plUiUtf8::FromUtf16(u"\xD800x"), "\xEF\xBF\xBDx");

#if PLUI_PLATFORM_WINDOWS
  PLUI_TEST_STRING(plUiUtf8::FromWide(plUiUtf8::ToWide(s)), s);
#endif
}

namespace
{
  struct HashCase
  {
    std::uint32_t m_uiLength;
    std::uint32_t m_uiSeed;
    std::uint32_t m_uiHash32;
    std::uint64_t m_uiHash64;
  };

  // From the reference implementation (xxhash.h 0.8), over bytes i * 37 + 11. Widget ids are xxHash32 values, so these
  // must never change.
  constexpr HashCase s_HashCases[] = {
    {0, 0x00000000u, 0x02CC5D05u, 0xEF46DB3751D8E999ull},
    {1, 0x00000000u, 0x3FE5A29Du, 0xF592C0C7639C4CB6ull},
    {3, 0x00000000u, 0x4021AF28u, 0x22C08528601D4F27ull},
    {4, 0x00000000u, 0x1EB8F11Au, 0xFB1E5CF2F1AE4D95ull},
    {5, 0x00000000u, 0x07B9DB7Du, 0x9D213ECA1F68F273ull},
    {7, 0x00000000u, 0x02226FE7u, 0x5613AC510496C04Eull},
    {8, 0x00000000u, 0x9D02A89Cu, 0x57CB2B7521F3E21Aull},
    {12, 0x00000000u, 0xD40FA400u, 0x2F53B00266039E64ull},
    {15, 0x00000000u, 0x162986EBu, 0x90A9714EB00E8D29ull},
    {16, 0x00000000u, 0x96AC9FA6u, 0xC6843CEF99721174ull},
    {17, 0x00000000u, 0x3CDFB1A2u, 0xF72E5E622B272AD6ull},
    {31, 0x00000000u, 0xDF853FBFu, 0xE4A0E629E519A4AEull},
    {32, 0x00000000u, 0xDA8072DCu, 0xCC6B8AAADA790B2Dull},
    {33, 0x00000000u, 0x3C8FD07Du, 0x35EC49850475A832ull},
    {40, 0x00000000u, 0x3ECC6A67u, 0x3B21ED23EEA85C2Dull},
    {63, 0x00000000u, 0x00BF10C5u, 0xBF9F0BA3CF95B28Aull},
    {64, 0x00000000u, 0x043913C6u, 0x155CCCE4BF32BEFCull},
    {100, 0x00000000u, 0xEDE8E390u, 0x4826E367566EA023ull},
    {128, 0x00000000u, 0x387AE0C9u, 0x01166E04DA0EA4A8ull},
    {0, 0x5BD1E995u, 0xE899D547u, 0xBF63FD8D79FC70AEull},
    {1, 0x5BD1E995u, 0xFD2F119Bu, 0x18884C52F3EAA78Full},
    {3, 0x5BD1E995u, 0xBE1509EDu, 0x0306786C7FA09442ull},
    {4, 0x5BD1E995u, 0x856C0F78u, 0xC779C208DF9707AAull},
    {5, 0x5BD1E995u, 0x7A637F03u, 0x150FD0859A530947ull},
    {7, 0x5BD1E995u, 0x61D8E3D9u, 0x2CC9EDA9AEDB8D63ull},
    {8, 0x5BD1E995u, 0xAF6D3727u, 0x3443841DBF3BD992ull},
    {12, 0x5BD1E995u, 0x1A2033CEu, 0x2657D873D684AF6Dull},
    {15, 0x5BD1E995u, 0xB02DE304u, 0xCDEF5F3A643E688Dull},
    {16, 0x5BD1E995u, 0xC893DF8Cu, 0x6979FB0BB5AC1170ull},
    {17, 0x5BD1E995u, 0x9F8CE94Bu, 0x2C4ECA5165ED3932ull},
    {31, 0x5BD1E995u, 0x92916502u, 0xC6A3035B9671C41Bull},
    {32, 0x5BD1E995u, 0x35E97FBFu, 0x59079556F1EA7C4Cull},
    {33, 0x5BD1E995u, 0x53665B72u, 0x7ADA75940F90FF2Dull},
    {40, 0x5BD1E995u, 0x8B170B20u, 0x2945F4686B61556Bull},
    {63, 0x5BD1E995u, 0xFF97405Cu, 0x8F09D5C4B74C38B6ull},
    {64, 0x5BD1E995u, 0x92533651u, 0x739888E85F71864Eull},
    {100, 0x5BD1E995u, 0x9FC52177u, 0xB7351DD4A1D2B0C6ull},
    {128, 0x5BD1E995u, 0xCB707E84u, 0xA7217C20226F3874ull},
  };
} // namespace

PLUI_CREATE_SIMPLE_TEST(Text, XxHash)
{
  std::uint8_t data[128];
  for (std::uint32_t i = 0; i < 128; ++i)
    data[i] = static_cast<std::uint8_t>(i * 37 + 11);

  for (const HashCase& c : s_HashCases)
  {
    PLUI_TEST_BOOL_MSG(plUiHash::XxHash32(data, c.m_uiLength, c.m_uiSeed) == c.m_uiHash32, "xxHash32 of {} bytes, seed {:#x}", c.m_uiLength, c.m_uiSeed);
    PLUI_TEST_BOOL_MSG(plUiHash::XxHash64(data, c.m_uiLength, c.m_uiSeed) == c.m_uiHash64, "xxHash64 of {} bytes, seed {:#x}", c.m_uiLength, c.m_uiSeed);
  }

  // The published test vectors.
  PLUI_TEST_INT(plUiHash::XxHash32("abc"), 0x32D153FFu);
  PLUI_TEST_BOOL(plUiHash::XxHash64("abc") == 0x44BC2CF5AD770999ull);

  // Unaligned input hashes the same.
  std::uint8_t shifted[129];
  std::memcpy(shifted + 1, data, 128);
  PLUI_TEST_INT(plUiHash::XxHash32(shifted + 1, 100, 0), 0xEDE8E390u);
}

PLUI_CREATE_SIMPLE_TEST(Text, JsonRead)
{
  plUiJsonValue v;
  // Raw strings stay out of the check macros: MSVC's preprocessor misreads them there.
  const plUiStringView sText = R"( {"name": "Plasma \"UI\" \u00e9", "zoom": 1.25, "count": -3, "on": true,
    "list": [1, [2], {}], "none": null, "emoji": "\ud83d\ude00"} )";
  PLUI_TEST_RESULT(plUiJsonValue::Parse(sText, v));
  PLUI_TEST_BOOL(v.IsObject());
  PLUI_TEST_STRING(v.Find("name")->GetString(), "Plasma \"UI\" \xC3\xA9");
  PLUI_TEST_DOUBLE(v.Find("zoom")->GetNumber(), 1.25, 0.0);
  PLUI_TEST_DOUBLE(v.Find("count")->GetNumber(), -3.0, 0.0);
  PLUI_TEST_BOOL(v.Find("on")->GetBool());
  PLUI_TEST_INT(v.Find("list")->GetArray().size(), 3);
  PLUI_TEST_BOOL(v.Find("list")->GetArray()[2].IsObject());
  PLUI_TEST_BOOL(v.Find("none")->IsNull());
  PLUI_TEST_STRING(v.Find("emoji")->GetString(), "\xF0\x9F\x98\x80");
  PLUI_TEST_BOOL(v.Find("missing") == nullptr);
  PLUI_TEST_STRING(v.Find("zoom")->GetString("fallback"), "fallback");

  // A byte order mark is skipped.
  PLUI_TEST_RESULT(plUiJsonValue::Parse("\xEF\xBB\xBF[]", v));

  // Broken input fails and leaves the value alone.
  plUiJsonValue kept = plUiJsonValue(7.0);
  const char* broken[] = {"", "{", "[1,]", "{\"a\" 1}", "01", "1.", "-", "\"tab\there\"", "tru", "{} x", "\"\\x\"", "[1 2]"};
  for (const char* sz : broken)
  {
    PLUI_TEST_BOOL_MSG(plUiJsonValue::Parse(sz, kept).Failed(), "'{}' should not parse", sz);
  }
  PLUI_TEST_DOUBLE(kept.GetNumber(), 7.0, 0.0);

  // Deep nesting stops at a limit rather than running out of stack.
  const std::string sDeep(100000, '[');
  PLUI_TEST_BOOL(plUiJsonValue::Parse(sDeep, v).Failed());
}

PLUI_CREATE_SIMPLE_TEST(Text, JsonWrite)
{
  plUiJsonValue v;
  v.Set("b", true);
  v.Set("a", "line\nbreak \"quoted\" \x01");
  v.Set("n", 0.1);
  v.Set("big", std::int64_t(1) << 53);
  plUiJsonValue list;
  list.Append(1);
  list.Append(plUiJsonValue());
  v.Set("list", list);
  v.Set("inf", std::numeric_limits<double>::infinity());

  const plUiStringView sExpected = R"({"a":"line\nbreak \"quoted\" \u0001","b":true,"big":9007199254740992,"inf":null,"list":[1,null],"n":0.1})";
  PLUI_TEST_STRING(v.ToString(), sExpected);
  PLUI_TEST_STRING(plUiJsonValue::MakeObject().ToString(2), "{}");

  plUiJsonValue small;
  small.Set("k", plUiJsonValue::ArrayType{1, 2});
  PLUI_TEST_STRING(small.ToString(2), "{\n  \"k\": [\n    1,\n    2\n  ]\n}");

  // Written text reads back the same.
  plUiJsonValue back;
  PLUI_TEST_RESULT(plUiJsonValue::Parse(v.ToString(2), back));
  PLUI_TEST_STRING(back.ToString(), v.ToString());

  // Copies share until one is changed.
  plUiJsonValue copy = list;
  copy.Append(3);
  PLUI_TEST_INT(list.GetArray().size(), 2);
  PLUI_TEST_INT(copy.GetArray().size(), 3);
}

PLUI_CREATE_SIMPLE_TEST(Text, PathHelpers)
{
  plUiString sPath("Settings");
  plUiPath::Append(sPath, "App", "/Theme.json");
  PLUI_TEST_STRING(sPath, "Settings/App/Theme.json");
  plUiString sEmpty;
  plUiPath::Append(sEmpty, "Fonts");
  PLUI_TEST_STRING(sEmpty, "Fonts");

  plUiString sClean("C:\\Data\\.\\Fonts\\..\\Themes//Dark.json");
  plUiPath::MakeClean(sClean);
  PLUI_TEST_STRING(sClean, "C:/Data/Themes/Dark.json");
  sClean = "../../Code/./Fonts/";
  plUiPath::MakeClean(sClean);
  PLUI_TEST_STRING(sClean, "../../Code/Fonts/");
  sClean = "/a/../../b";
  plUiPath::MakeClean(sClean);
  PLUI_TEST_STRING(sClean, "/b");
  sClean = "\\\\server\\share\\x";
  plUiPath::MakeClean(sClean);
  PLUI_TEST_STRING(sClean, "//server/share/x");

  PLUI_TEST_STRING(plUiPath::GetParentDirectory("a/b/c.txt"), "a/b");
  PLUI_TEST_STRING(plUiPath::GetParentDirectory("/c.txt"), "/");
  PLUI_TEST_STRING(plUiPath::GetParentDirectory("c.txt"), "");
  PLUI_TEST_STRING(plUiPath::GetFileNameAndExtension("a\\b/c.txt"), "c.txt");
  PLUI_TEST_STRING(plUiPath::GetFileExtension("a/b.tar.gz"), "gz");
  PLUI_TEST_STRING(plUiPath::GetFileExtension("a.b/c"), "");

  plUiString sFile("notes/today");
  plUiPath::ChangeFileExtension(sFile, ".md");
  PLUI_TEST_STRING(sFile, "notes/today.md");
  plUiPath::ChangeFileExtension(sFile, "txt");
  PLUI_TEST_STRING(sFile, "notes/today.txt");
}

PLUI_CREATE_SIMPLE_TEST(Text, FormatTo)
{
  char szBuf[32];
  const plUiStringView sFormatted = plUiString8::FormatTo(szBuf, "{} verts, {:.2f} ms", 1234, 0.084f);
  PLUI_TEST_STRING(sFormatted, "1234 verts, 0.08 ms");
  PLUI_TEST_INT(szBuf[sFormatted.size()], '\0');

  char szSmall[6];
  const plUiStringView sTrunc = plUiString8::FormatTo(szSmall, "123456789");
  PLUI_TEST_STRING(sTrunc, "12345");
  PLUI_TEST_INT(szSmall[5], '\0');

  char szSpanBuf[16];
  const plUiStringView sSpan = plUiString8::FormatTo(plUiSpan<char>(szSpanBuf, sizeof(szSpanBuf)), "{} of {}", 2, 7);
  PLUI_TEST_STRING(sSpan, "2 of 7");
  PLUI_TEST_INT(szSpanBuf[sSpan.size()], '\0');

  PLUI_TEST_BOOL(plUiString8::FormatTo(plUiSpan<char>(), "{}", 42).empty());
}
