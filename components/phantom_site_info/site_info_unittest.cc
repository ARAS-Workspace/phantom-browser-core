// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/site_info.h"

#include <algorithm>

#include "base/time/time.h"
#include "testing/gmock/include/gmock/gmock.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace phantom_site_info {

TEST(SiteInfoTest, ValidTimeZone) {
  EXPECT_TRUE(IsValidTimeZone(""));
  EXPECT_TRUE(IsValidTimeZone("UTC"));
  EXPECT_TRUE(IsValidTimeZone("Europe/Istanbul"));
  EXPECT_FALSE(IsValidTimeZone("Europe/Atlantis"));
  EXPECT_FALSE(IsValidTimeZone("bogus"));
}

TEST(SiteInfoTest, TimeZones) {
  base::Time winter;
  base::Time summer;
  ASSERT_TRUE(base::Time::FromUTCString("2026-12-19 12:00:00", &winter));
  ASSERT_TRUE(base::Time::FromUTCString("2026-07-01 12:00:00", &summer));

  const std::vector<TimeZone> zones = GetTimeZones(winter);
  ASSERT_GT(zones.size(), 300u);
  EXPECT_EQ("UTC", zones[0].id);
  EXPECT_TRUE(std::ranges::is_sorted(zones.begin() + 1, zones.end(), {},
                                     &TimeZone::offset));
  EXPECT_THAT(zones,
              testing::Each(testing::Field(
                  &TimeZone::id, testing::ResultOf(&IsValidTimeZone, true))));

  auto offset = [](const std::vector<TimeZone>& list, const char* id) {
    auto it = std::ranges::find(list, id, &TimeZone::id);
    return it == list.end() ? base::TimeDelta::Max() : it->offset;
  };
  EXPECT_EQ(base::Hours(-5), offset(zones, "America/New_York"));
  EXPECT_EQ(base::Hours(3), offset(zones, "Europe/Istanbul"));
  EXPECT_EQ(base::Hours(-4), offset(GetTimeZones(summer), "America/New_York"));
}

TEST(SiteInfoTest, OsVersion) {
  EXPECT_EQ("27.2.1", GetOsVersion("", "27.2.1"));
  EXPECT_EQ("27.0.0", GetOsVersion(kMajorVersion, "27.2.1"));
  EXPECT_EQ("15.0.0", GetOsVersion("15.0.0", "27.2.1"));
  // Linux has no version, and a chosen one does not change that.
  EXPECT_EQ("", GetOsVersion(kMajorVersion, ""));
  EXPECT_EQ("", GetOsVersion("15.0.0", ""));

  // The major version of the computer is an entry of its own.
  EXPECT_THAT(GetOsVersions("26.1.0"), testing::Contains("15.0.0"));
  EXPECT_THAT(GetOsVersions("26.1.0"),
              testing::Not(testing::Contains("26.0.0")));
  EXPECT_THAT(GetOsVersions(""), testing::IsEmpty());
}

TEST(SiteInfoTest, FormatLanguage) {
  EXPECT_EQ("", GetFormatLanguage("", "en-US,en"));
  EXPECT_EQ("de", GetFormatLanguage("de", "en-US,en"));
  EXPECT_EQ("en-US", GetFormatLanguage(kFirstLanguage, "en-US,en"));
  EXPECT_EQ("tr", GetFormatLanguage(kFirstLanguage, "tr"));
}

}  // namespace phantom_site_info
