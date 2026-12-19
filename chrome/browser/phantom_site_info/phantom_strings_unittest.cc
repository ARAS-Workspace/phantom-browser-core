// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "base/i18n/language_tag.h"
#include "base/strings/string_split.h"
#include "base/strings/utf_string_conversions.h"
#include "components/phantom_strings/grit/phantom_strings.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "ui/base/l10n/chromium_language_matcher.h"
#include "ui/base/resource/data_pack.h"
#include "ui/base/resource/resource_bundle.h"
#include "ui/base/resource/resource_handle.h"
#include "ui/base/resource/resource_scale_factor.h"

namespace {

// The ids follow each other in the order of phantom_strings.grd.
constexpr int kFirst = IDS_PHANTOM_PROXY_STATUS_SYSTEM;
constexpr int kLast = IDS_PHANTOM_SITE_INFO_LIMIT;

// The texts of phantom_strings.grd in the pack of a language.
std::map<int, std::string> ReadTexts(std::string_view language) {
  std::map<int, std::string> texts;
  ui::DataPack pack(ui::k100Percent);
  if (!pack.LoadFromPath(ui::ResourceBundle::GetLocaleFilePath(language))) {
    return texts;
  }
  EXPECT_EQ(ui::ResourceHandle::UTF8, pack.GetTextEncodingType());
  for (int id = kFirst; id <= kLast; ++id) {
    const std::optional<std::string_view> text = pack.GetStringView(id);
    if (text && !text->empty()) {
      texts.emplace(id, *text);
    }
  }
  return texts;
}

size_t CountOf(std::string_view text, std::string_view part) {
  return base::SplitStringPieceUsingSubstr(text, part, base::KEEP_WHITESPACE,
                                           base::SPLIT_WANT_ALL)
             .size() -
         1;
}

bool IsSentence(std::string_view text) {
  return CountOf(text, " ") > 1;
}

}  // namespace

// A translation belongs to the English text that it was made for. After a
// change of that text the pack has the English one.
TEST(PhantomStringsTest, EachLanguageHasItsOwnTexts) {
  const std::map<int, std::string> english = ReadTexts("en-US");
  ASSERT_EQ(static_cast<size_t>(kLast - kFirst + 1), english.size());

  int languages = 0;
  for (const base::i18n::LanguageTag& tag :
       ui_l10n::GetPlatformLanguageTags()) {
    const std::string language(tag.tag_string());
    // The pseudo languages of developer builds, and the name of en-US on macOS.
    if (language == "en-XA" || language == "ar-XB" || language == "en") {
      continue;
    }
    SCOPED_TRACE(language);
    ++languages;
    const std::map<int, std::string> texts = ReadTexts(language);
    ASSERT_EQ(english.size(), texts.size());
    for (const auto& [id, text] : texts) {
      const std::string& source = english.at(id);
      if (!language.starts_with("en") && IsSentence(source)) {
        EXPECT_NE(source, text);
      }
      for (const char* placeholder : {"$1", "$2"}) {
        EXPECT_EQ(CountOf(source, placeholder), CountOf(text, placeholder))
            << text;
      }
    }
  }
  EXPECT_EQ(55, languages);
}
