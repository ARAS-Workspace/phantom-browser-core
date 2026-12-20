// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_strings/grit/phantom_strings.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "base/i18n/language_tag.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/grit/generated_resources.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "ui/base/l10n/chromium_language_matcher.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/resource/data_pack.h"
#include "ui/base/resource/resource_bundle.h"
#include "ui/base/resource/resource_handle.h"
#include "ui/base/resource/resource_scale_factor.h"

namespace {

// The ids follow each other in the order of phantom_strings.grd.
constexpr int kFirst = IDS_PHANTOM_PROXY_STATUS_SYSTEM;
constexpr int kLast = IDS_PHANTOM_SITE_INFO_LIMIT;

// The texts with the ids from `first` to `last` in the pack of a language.
std::map<int, std::string> ReadTexts(std::string_view language,
                                     int first,
                                     int last) {
  std::map<int, std::string> texts;
  ui::DataPack pack(ui::k100Percent);
  if (!pack.LoadFromPath(ui::ResourceBundle::GetLocaleFilePath(language))) {
    return texts;
  }
  EXPECT_EQ(ui::ResourceHandle::UTF8, pack.GetTextEncodingType());
  for (int id = first; id <= last; ++id) {
    const std::optional<std::string_view> text = pack.GetStringView(id);
    if (text && !text->empty()) {
      texts.emplace(id, *text);
    }
  }
  return texts;
}

// The texts of phantom_strings.grd.
std::map<int, std::string> ReadTexts(std::string_view language) {
  return ReadTexts(language, kFirst, kLast);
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

// grit puts the name of this browser in place of Chrome and Chromium. The
// translations of other names, such as Web Store, can have Chrome.
TEST(PhantomStringsTest, TranslationsHaveTheNameOfThisBrowser) {
  const std::map<int, std::string> english = ReadTexts("en-US", 0, 0xffff);
  ASSERT_GT(english.size(), 5000u);
  int checked = 0;
  for (const base::i18n::LanguageTag& tag :
       ui_l10n::GetPlatformLanguageTags()) {
    const std::string language(tag.tag_string());
    for (const auto& [id, text] : ReadTexts(language, 0, 0xffff)) {
      for (const char* name :
           {"Phantom Browser browser", "Phantom Browser'u",
            "Phantom Browser-ban", "Phantom Browser\uc744"}) {
        EXPECT_FALSE(text.contains(name))
            << language << " " << id << " " << text;
      }
      const auto source = english.find(id);
      if (source == english.end() || source->second.contains("Store") ||
          source->second.contains("DevTools") ||
          base::ToLowerASCII(source->second).contains("chrome")) {
        continue;
      }
      ++checked;
      for (const char* name : {"Chrome", "Chromu", "Chroma", "Chromo"}) {
        EXPECT_FALSE(text.contains(name))
            << language << " " << id << " " << text;
      }
    }
  }
  EXPECT_GT(checked, 250000);
  EXPECT_EQ("Phantom Browser Panels",
            l10n_util::GetStringUTF8(
                IDS_SETTINGS_SIDE_PANEL_ALIGNMENT_CHROME_PANELS));
}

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
