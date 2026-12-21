// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/keyboard_layouts.h"

#include <map>
#include <set>
#include <string>

#include "base/strings/utf_string_conversions.h"
#include "build/build_config.h"
#include "testing/gmock/include/gmock/gmock.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace phantom_site_info {

// Each layout has the same keys, with one printable character each.
TEST(KeyboardLayoutsTest, Complete) {
  std::set<std::string> ids;
  for (const KeyboardLayout& layout : GetKeyboardLayouts()) {
    SCOPED_TRACE(layout.id);
    EXPECT_TRUE(ids.insert(layout.id).second);
    const auto map = GetKeyboardLayout(layout.id);
    for (const char* code : {"KeyA", "KeyZ", "Digit0", "Digit9"}) {
      EXPECT_TRUE(map.contains(code)) << code;
    }
    EXPECT_GE(map.size(), 47u);
    EXPECT_LE(map.size(), 50u);
    for (const auto& [code, key] : map) {
      const std::u16string character = base::UTF8ToUTF16(key);
      ASSERT_EQ(1u, character.size()) << code;
      // The browser has no combining mark in its map.
      EXPECT_FALSE(character[0] >= 0x0300 && character[0] <= 0x036f) << code;
    }
  }
  EXPECT_GE(ids.size(), 53u);
  EXPECT_THAT(GetKeyboardLayout(""), testing::IsEmpty());
  EXPECT_THAT(GetKeyboardLayout("xx"), testing::IsEmpty());
}

TEST(KeyboardLayoutsTest, Languages) {
  std::map<std::string, KeyboardLayout> layouts;
  for (KeyboardLayout& layout : GetKeyboardLayouts()) {
    layouts[layout.id] = layout;
  }
  EXPECT_EQ("tr-TR", layouts["tr-TR"].language);
  EXPECT_EQ(u"Q", layouts["tr-TR"].label);
  EXPECT_EQ("tr-TR", layouts["tr-TR-f"].language);
  EXPECT_EQ(u"F", layouts["tr-TR-f"].label);
  EXPECT_EQ("es-419", layouts["es-419"].language);
  EXPECT_EQ("sr-Latn-RS", layouts["sr-Latn-RS"].language);
  EXPECT_EQ("ro-RO", layouts["ro-RO-sr13392"].language);
  EXPECT_EQ(u"", layouts["de-DE"].label);

  // Two layouts of a language differ, or the list would have one of them.
  for (const auto& [id, layout] : layouts) {
    if (id != layout.language) {
      EXPECT_NE(GetKeyboardLayout(layout.language), GetKeyboardLayout(id))
          << id;
    }
  }
}

TEST(KeyboardLayoutsTest, Keys) {
  auto us = GetKeyboardLayout("en-US");
  EXPECT_EQ(48u, us.size());
  EXPECT_EQ("q", us["KeyQ"]);
  EXPECT_EQ("[", us["BracketLeft"]);
  EXPECT_EQ("\\", us["Backslash"]);

  auto german = GetKeyboardLayout("de-DE");
  EXPECT_EQ("z", german["KeyY"]);
  EXPECT_EQ("\u00f6", german["Semicolon"]);
#if BUILDFLAG(IS_MAC)
  EXPECT_EQ("^", german["IntlBackslash"]);
  EXPECT_EQ("\u00b4", german["Equal"]);
#else
  EXPECT_EQ("^", german["Backquote"]);
  EXPECT_EQ("'", german["Equal"]);
  EXPECT_FALSE(GetKeyboardLayout("fr-CA").contains("BracketRight"));
#endif

  EXPECT_EQ("f", GetKeyboardLayout("tr-TR-f")["KeyQ"]);
  EXPECT_EQ("a", GetKeyboardLayout("fr-BE")["KeyQ"]);

  auto turkish = GetKeyboardLayout("tr-TR");
  EXPECT_EQ("\u0131", turkish["KeyI"]);
  EXPECT_EQ("\u011f", turkish["BracketLeft"]);
#if BUILDFLAG(IS_MAC)
  EXPECT_EQ("\"", turkish["IntlBackslash"]);
#else
  EXPECT_EQ("\"", turkish["Backquote"]);
#endif
}

}  // namespace phantom_site_info
