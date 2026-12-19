// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/site_info.h"

#include <algorithm>
#include <string>

#include "build/build_config.h"
#include "components/prefs/testing_pref_service.h"
#include "testing/gmock/include/gmock/gmock.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace phantom_site_info {

namespace {

using testing::ElementsAre;
using testing::Optional;
using testing::StrEq;

class SiteInfoTest : public testing::Test {
 protected:
  SiteInfoTest() { RegisterProfilePrefs(prefs_.registry()); }

  // Each of `inputs` is stored as it is.
  void ExpectKept(const char* pref, std::vector<std::string> inputs) {
    for (const std::string& input : inputs) {
      EXPECT_THAT(Normalize(pref, input), Optional(input)) << pref;
    }
  }

  void ExpectRefused(const char* pref, std::vector<std::string> inputs) {
    for (const std::string& input : inputs) {
      EXPECT_EQ(std::nullopt, Normalize(pref, input)) << pref << " " << input;
    }
  }

  TestingPrefServiceSimple prefs_;
};

}  // namespace

TEST_F(SiteInfoTest, EmptyIsTheComputer) {
  for (const Field& field : GetFields()) {
    EXPECT_THAT(Normalize(field.pref, ""), Optional(StrEq("")));
    EXPECT_THAT(Normalize(field.pref, "  "), Optional(StrEq("")));
    EXPECT_EQ("", prefs_.GetString(field.pref));
  }
  EXPECT_EQ(std::nullopt, Normalize("another.pref", "1"));
}

// A stored value is a valid input with the same result.
TEST_F(SiteInfoTest, NormalizeTwice) {
  for (const auto& [pref, input] : {std::pair(kOsVersionPref, " 15.5.0 "),
                                    {kWebGPUVendorPref, "Apple"},
                                    {kHardwareConcurrencyPref, "08"},
                                    {kScreenSizePref, "1440 x 0900"},
                                    {kLocationPref, "41,00820 ; +28.97840"}}) {
    const std::optional<std::string> once = Normalize(pref, input);
    ASSERT_TRUE(once) << pref;
    EXPECT_NE(input, *once);
    EXPECT_EQ(once, Normalize(pref, *once));
  }
}

TEST_F(SiteInfoTest, Lists) {
  ExpectKept(kTimeZonePref, {"UTC", "Europe/Istanbul"});
  ExpectRefused(kTimeZonePref, {"Europe/Atlantis", "bogus", "Etc/Unknown"});
  ExpectKept(kFormatLanguagePref, {"first", "de", "pt-BR"});
  ExpectRefused(kFormatLanguagePref, {"de DE", "de\"", std::string(65, 'a')});
  ExpectKept(kKeyboardLayoutPref, {"en-US", "tr-TR"});
  ExpectRefused(kKeyboardLayoutPref, {"xx"});
  ExpectKept(kArchitecturePref, {"arm", "x86"});
  ExpectRefused(kArchitecturePref, {"ARM", "riscv"});
  ExpectKept(kConnectionPref, {"slow-2g", "2g", "3g", "4g"});
  ExpectRefused(kConnectionPref, {"5g", "wifi"});
}

TEST_F(SiteInfoTest, Text) {
  ExpectKept(kOsVersionPref, {"15.5.0", "6.8.0-45-generic", "15.5.0.1"});
  for (const char* version : {"27", "15.5", "15.", "v15"}) {
    const std::string_view text = version;
    const char* expected = version;
#if BUILDFLAG(IS_MAC)
    expected = text == "27" ? "27.0.0" : text == "15.5" ? "15.5.0" : version;
#endif
    EXPECT_EQ(expected, Normalize(kOsVersionPref, version));
  }
  // "major" is a value of an earlier build.
  ExpectRefused(kOsVersionPref, {"major", "15\"", "15\\", "15\n0",
                                 "\u0661\u0665", std::string(65, '1')});
  const std::string renderer =
      "ANGLE (Apple, ANGLE Metal Renderer: Apple M1, Unspecified Version)";
  ExpectKept(kWebGLRendererPref, {renderer, std::string(256, 'a')});
  ExpectRefused(kWebGLRendererPref, {std::string(257, 'a'), "a\tb", "\u00e9"});
  ExpectKept(kWebGLVendorPref, {"Google Inc. (Apple)"});
  ExpectKept(kWebGPUVendorPref, {"apple", "nvidia"});
  ExpectKept(kWebGPUArchitecturePref, {"metal-3", "gen-12lp"});
  ExpectRefused(kWebGPUArchitecturePref,
                {"metal 3", "-metal", "metal-", "metal--3", "metal_3"});
}

TEST_F(SiteInfoTest, Numbers) {
  ExpectKept(kHardwareConcurrencyPref, {"2", "8", "128"});
  ExpectRefused(kHardwareConcurrencyPref,
                {"0", "1", "129", "-4", "4.5", "4,0", "1e1", "0x8", "four",
                 "99999999999"});
  ExpectKept(kScreenSizePref, {"600x600", "1440x900", "7680x4320"});
  ExpectRefused(kScreenSizePref, {"1440", "1440x", "x900", "599x900",
                                  "1440x7681", "1440x900x2", "1440*900"});
  ExpectKept(kScreenBarsPref, {"0", "95", "300"});
  ExpectRefused(kScreenBarsPref, {"301", "-1"});
  ExpectKept(kStorageQuotaPref, {"1024", "10240", "16777216"});
  ExpectRefused(kStorageQuotaPref, {"1023", "16777217", "10 GB"});
  // The digits of Arabic, Persian and Hindi.
  EXPECT_THAT(Normalize(kHardwareConcurrencyPref, "\u0661\u0662"),
              Optional(StrEq("12")));
  EXPECT_THAT(Normalize(kHardwareConcurrencyPref, "\u06f8"),
              Optional(StrEq("8")));
  EXPECT_THAT(Normalize(kHardwareConcurrencyPref, "\u0967\u0966"),
              Optional(StrEq("10")));
}

TEST_F(SiteInfoTest, DeviceMemory) {
#if BUILDFLAG(IS_MAC)
  EXPECT_THAT(GetDeviceMemories(), ElementsAre(8, 16, 32));
  ExpectRefused(kDeviceMemoryPref, {"2", "4"});
#else
  EXPECT_THAT(GetDeviceMemories(), ElementsAre(2, 4, 8, 16, 32));
#endif
  ExpectKept(kDeviceMemoryPref, {"8", "16", "32"});
  ExpectRefused(kDeviceMemoryPref, {"1", "12", "64", "0.5"});
}

TEST_F(SiteInfoTest, Location) {
  auto location = [](const char* input) {
    return Normalize(kLocationPref, input).value_or("refused");
  };
  EXPECT_EQ("41.0082;28.9784", location("41.0082;28.9784"));
  EXPECT_EQ("41.0082;28.9784", location("41,0082; 28,9784"));
  EXPECT_EQ("-33.8688;-70.5", location("\u221233.8688;-70.50"));
  EXPECT_EQ("41.01;28.98", location("\u0664\u0661\u066b\u0660\u0661;28.98"));
  EXPECT_EQ("90;-180", location("90;-180"));
  EXPECT_EQ("0;0", location("-0;0.00000001"));
  EXPECT_EQ("1.2345679;0", location("1.23456789;0"));
  ExpectRefused(kLocationPref,
                {"41.0082", "41.0082;", ";28.9784", "90.1;0", "0;180.1",
                 "1.234,5;0", "41N;29E", "nan;0", "inf;0", "1e1;0", "0x1;0",
                 "1;2;3", "4 1;0", "1-2;0"});
}

TEST_F(SiteInfoTest, Values) {
  const Values none = GetValues(prefs_);
  EXPECT_EQ("", none.os_version);
  EXPECT_EQ(0, none.hardware_concurrency);
  EXPECT_EQ(0, none.screen_width);
  EXPECT_EQ(std::nullopt, none.screen_bars);
  EXPECT_EQ(0, none.storage_quota);
  EXPECT_FALSE(none.location);

  prefs_.SetString(kOsVersionPref, "15.5.0");
  prefs_.SetString(kArchitecturePref, "x86");
  prefs_.SetString(kHardwareConcurrencyPref, "8");
  prefs_.SetString(kDeviceMemoryPref, "16");
  prefs_.SetString(kScreenSizePref, "1440x900");
  prefs_.SetString(kScreenBarsPref, "0");
  prefs_.SetString(kStorageQuotaPref, "2048");
  prefs_.SetString(kLocationPref, "41.0082;28.9784");
  const Values chosen = GetValues(prefs_);
  EXPECT_EQ("15.5.0", chosen.os_version);
  EXPECT_EQ("x86", chosen.architecture);
  EXPECT_EQ(8, chosen.hardware_concurrency);
  EXPECT_EQ(16, chosen.device_memory);
  EXPECT_EQ(1440, chosen.screen_width);
  EXPECT_EQ(900, chosen.screen_height);
  EXPECT_THAT(chosen.screen_bars, Optional(0));
  EXPECT_EQ(int64_t{2048} * 1024 * 1024, chosen.storage_quota);
  ASSERT_TRUE(chosen.location);
  EXPECT_DOUBLE_EQ(41.0082, chosen.location->latitude);
  EXPECT_DOUBLE_EQ(28.9784, chosen.location->longitude);

  // A damaged file of prefs.
  prefs_.SetString(kOsVersionPref, "15\"");
  prefs_.SetString(kHardwareConcurrencyPref, "1000000");
  prefs_.SetString(kScreenSizePref, "1x1");
  prefs_.SetString(kLocationPref, "north");
  const Values damaged = GetValues(prefs_);
  EXPECT_EQ("", damaged.os_version);
  EXPECT_EQ(0, damaged.hardware_concurrency);
  EXPECT_EQ(0, damaged.screen_width);
  EXPECT_FALSE(damaged.location);
}

TEST_F(SiteInfoTest, TimeZones) {
  base::Time winter;
  base::Time summer;
  ASSERT_TRUE(base::Time::FromUTCString("2026-12-19 12:00:00", &winter));
  ASSERT_TRUE(base::Time::FromUTCString("2026-07-01 12:00:00", &summer));

  const std::vector<TimeZone> zones = GetTimeZones(winter);
  ASSERT_GT(zones.size(), 300u);
  EXPECT_EQ("UTC", zones[0].id);
  EXPECT_TRUE(std::ranges::is_sorted(zones.begin() + 1, zones.end(), {},
                                     &TimeZone::id));
  for (const TimeZone& zone : zones) {
    ExpectKept(kTimeZonePref, {zone.id});
  }

  auto offset = [](const std::vector<TimeZone>& list, const char* id) {
    auto it = std::ranges::find(list, id, &TimeZone::id);
    return it == list.end() ? base::TimeDelta::Max() : it->offset;
  };
  EXPECT_EQ(base::Hours(-5), offset(zones, "America/New_York"));
  EXPECT_EQ(base::Hours(3), offset(zones, "Europe/Istanbul"));
  EXPECT_EQ(base::Hours(-4), offset(GetTimeZones(summer), "America/New_York"));
}

TEST_F(SiteInfoTest, FormatLanguage) {
  EXPECT_EQ("", GetFormatLanguage("", "en-US,en"));
  EXPECT_EQ("de", GetFormatLanguage("de", "en-US,en"));
  EXPECT_EQ("en-US", GetFormatLanguage(kFirstLanguage, "en-US,en"));
  EXPECT_EQ("tr", GetFormatLanguage(kFirstLanguage, "tr"));
}

}  // namespace phantom_site_info
