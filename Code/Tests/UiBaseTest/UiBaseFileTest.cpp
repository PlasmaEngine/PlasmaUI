// Copyright (c) 2026 Plasma Technology
// SPDX-License-Identifier: MIT

#include <UiBase/UiBytes.h>
#include <UiBase/UiFile.h>
#include <UiBase/UiString.h>
#include <UiTest/UiTest.h>

PLUI_CREATE_SIMPLE_TEST_GROUP(File);

PLUI_CREATE_SIMPLE_TEST(File, ReadWriteReplace)
{
  plUiString sFolder(plUiFile::GetTempFolder("PlasmaUiBaseTest"));
  // A non-ASCII folder name checks the UTF-8 to native path conversion.
  plUiPath::Append(sFolder, "Nested \xC3\xA9", "Deeper");
  PLUI_TEST_RESULT(plUiFile::CreateDirectories(sFolder));
  PLUI_TEST_BOOL(plUiFile::ExistsDirectory(sFolder));
  PLUI_TEST_RESULT(plUiFile::CreateDirectories(sFolder)); // already there

  plUiString sFile(sFolder);
  plUiPath::Append(sFile, "Data.bin");
  plUiString sTemp(sFolder);
  plUiPath::Append(sTemp, "Data.bin.tmp");
  plUiFile::RemoveFile(sFile).IgnoreResult();
  PLUI_TEST_BOOL(!plUiFile::ExistsFile(sFile));
  PLUI_TEST_RESULT(plUiFile::RemoveFile(sFile)); // removing nothing succeeds

  plUiArray<std::uint8_t> bytes;
  PLUI_TEST_BOOL(plUiFile::ReadBytes(sFile, bytes).Failed());

  // More than one read chunk, with zero bytes in it.
  plUiArray<std::uint8_t> data(40000);
  for (std::size_t i = 0; i < data.size(); ++i)
    data[i] = static_cast<std::uint8_t>(i * 7);
  PLUI_TEST_RESULT(plUiFile::WriteBytes(sFile, data.data(), data.size()));
  PLUI_TEST_BOOL(plUiFile::ExistsFile(sFile));
  PLUI_TEST_BOOL(!plUiFile::ExistsDirectory(sFile));
  PLUI_TEST_RESULT(plUiFile::ReadBytes(sFile, bytes));
  PLUI_TEST_BOOL(bytes == data);

  PLUI_TEST_RESULT(plUiFile::WriteText(sTemp, "new \xE2\x82\xAC"));
  PLUI_TEST_RESULT(plUiFile::ReplaceAtomically(sTemp, sFile));
  PLUI_TEST_BOOL(!plUiFile::ExistsFile(sTemp));
  plUiString sText;
  PLUI_TEST_RESULT(plUiFile::ReadText(sFile, sText));
  PLUI_TEST_STRING(sText, "new \xE2\x82\xAC");

  // An empty file reads as empty, not as a failure.
  PLUI_TEST_RESULT(plUiFile::WriteText(sFile, ""));
  PLUI_TEST_RESULT(plUiFile::ReadText(sFile, sText));
  PLUI_TEST_BOOL(sText.empty());

  PLUI_TEST_RESULT(plUiFile::RemoveFile(sFile));
  PLUI_TEST_BOOL(!plUiFile::ExistsFile(sFile));

  // ToPath and FromPath round-trip, with '/' between parts.
  PLUI_TEST_STRING(plUiFile::FromPath(plUiFile::ToPath(sFile)), sFile);
}

PLUI_CREATE_SIMPLE_TEST(File, Locations)
{
  const plUiString sApp(plUiFile::GetApplicationDirectory());
  PLUI_TEST_BOOL(!sApp.empty());
  PLUI_TEST_BOOL(plUiFile::ExistsDirectory(sApp));
  PLUI_TEST_BOOL(sApp.find('\\') == plUiString::npos);

  const plUiString sUser(plUiFile::GetUserDataFolder("Sub"));
  PLUI_TEST_BOOL(plUiString8::EndsWithNoCase(sUser, "/Sub"));
#if !PLUI_PLATFORM_WEB
  PLUI_TEST_BOOL(plUiFile::ExistsDirectory(plUiPath::GetParentDirectory(sUser)));
#endif

  const plUiString sTemp(plUiFile::GetTempFolder());
  PLUI_TEST_BOOL(plUiFile::ExistsDirectory(sTemp));
}

PLUI_CREATE_SIMPLE_TEST(File, Environment)
{
  PLUI_TEST_STRING(plUiEnvironment::GetVariable("PLUI_SURELY_NOT_SET_7F3A", "fallback"), "fallback");
  PLUI_TEST_BOOL(plUiEnvironment::GetVariable("PLUI_SURELY_NOT_SET_7F3A").empty());
  PLUI_TEST_BOOL(!plUiEnvironment::GetVariable("PATH").empty());
}

PLUI_CREATE_SIMPLE_TEST(File, Bytes)
{
  plUiArray<std::uint8_t> bytes;
  plUiByteWriter writer(bytes);
  writer << std::uint16_t(0x1234) << std::int32_t(-2) << 1.5f << std::uint64_t(0x0102030405060708ull);
  writer.WriteBytes("ab", 2);

  // Little-endian, no padding.
  PLUI_TEST_INT(bytes.size(), 2 + 4 + 4 + 8 + 2);
  PLUI_TEST_INT(bytes[0], 0x34);
  PLUI_TEST_INT(bytes[1], 0x12);
  PLUI_TEST_INT(bytes[2], 0xFE);
  PLUI_TEST_INT(bytes[16], 0x02); // the 64-bit value starts at byte 10

  plUiByteReader reader(bytes);
  std::uint16_t u16 = 0;
  std::int32_t i32 = 0;
  float f = 0.0f;
  std::uint64_t u64 = 0;
  reader >> u16 >> i32 >> f >> u64;
  char ab[2] = {};
  PLUI_TEST_RESULT(reader.ReadBytes(ab, 2));
  PLUI_TEST_BOOL(!reader.Failed());
  PLUI_TEST_INT(u16, 0x1234);
  PLUI_TEST_INT(i32, -2);
  PLUI_TEST_FLOAT(f, 1.5f, 0.0f);
  PLUI_TEST_BOOL(u64 == 0x0102030405060708ull);
  PLUI_TEST_BOOL(ab[0] == 'a' && ab[1] == 'b');
  PLUI_TEST_INT(reader.GetRemaining(), 0);

  // Reading past the end fails, leaves the value alone and makes later reads fail too.
  std::uint8_t uiByte = 9;
  PLUI_TEST_BOOL(reader.Read(uiByte).Failed());
  PLUI_TEST_INT(uiByte, 9);
  PLUI_TEST_BOOL(reader.Failed());

  plUiByteReader shortReader(plUiSpan<const std::uint8_t>(bytes.data(), 3));
  PLUI_TEST_BOOL(shortReader.Read(i32).Failed());
  PLUI_TEST_BOOL(shortReader.Read(uiByte).Failed());
}
