// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/keyboard_layouts.h"

#include "base/strings/utf_string_conversions.h"
#include "build/build_config.h"
#include "testing/gmock/include/gmock/gmock.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace phantom_site_info {

// Each layout has the same keys, with one printable character each.
TEST(KeyboardLayoutsTest, Complete) {
  const std::vector<std::string> ids = GetKeyboardLayoutIds();
  EXPECT_THAT(ids, testing::IsSupersetOf({"en-US", "de-DE", "tr-TR"}));
  for (const std::string& id : ids) {
    SCOPED_TRACE(id);
    const auto map = GetKeyboardLayout(id);
    EXPECT_GE(map.size(), 47u);
    EXPECT_LE(map.size(), 50u);
    for (const auto& [code, key] : map) {
      const std::u16string character = base::UTF8ToUTF16(key);
      ASSERT_EQ(1u, character.size()) << code;
      // The browser has no combining mark in its map.
      EXPECT_FALSE(character[0] >= 0x0300 && character[0] <= 0x036f) << code;
    }
  }
  EXPECT_THAT(GetKeyboardLayout(""), testing::IsEmpty());
  EXPECT_THAT(GetKeyboardLayout("xx"), testing::IsEmpty());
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
