// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/site_info.h"

#include <algorithm>
#include <memory>
#include <tuple>

#include "base/strings/strcat.h"
#include "components/prefs/pref_registry_simple.h"
#include "third_party/icu/source/common/unicode/strenum.h"
#include "third_party/icu/source/common/unicode/unistr.h"
#include "third_party/icu/source/i18n/unicode/timezone.h"

namespace phantom_site_info {

namespace {

constexpr char kUtc[] = "UTC";

// The major versions of macOS that the browser runs on.
constexpr const char* kOsVersions[] = {"27.0.0", "26.0.0", "15.0.0", "14.0.0",
                                       "13.0.0"};

std::unique_ptr<icu::TimeZone> CreateTimeZone(const std::string& id) {
  return std::unique_ptr<icu::TimeZone>(
      icu::TimeZone::createTimeZone(icu::UnicodeString::fromUTF8(id)));
}

std::string GetMajor(std::string_view version) {
  return base::StrCat({version.substr(0, version.find('.')), ".0.0"});
}

}  // namespace

void RegisterProfilePrefs(PrefRegistrySimple* registry) {
  registry->RegisterStringPref(kTimeZonePref, std::string());
  registry->RegisterStringPref(kFormatLanguagePref, std::string());
  registry->RegisterStringPref(kKeyboardLayoutPref, std::string());
  registry->RegisterStringPref(kOsVersionPref, std::string());
}

bool IsValidTimeZone(const std::string& id) {
  return id.empty() || *CreateTimeZone(id) != icu::TimeZone::getUnknown();
}

std::vector<TimeZone> GetTimeZones(base::Time time) {
  std::vector<TimeZone> zones;
  UErrorCode status = U_ZERO_ERROR;
  std::unique_ptr<icu::StringEnumeration> ids(
      icu::TimeZone::createTimeZoneIDEnumeration(
          UCAL_ZONE_TYPE_CANONICAL_LOCATION, nullptr, nullptr, status));
  if (U_SUCCESS(status)) {
    while (const icu::UnicodeString* id = ids->snext(status)) {
      TimeZone zone;
      id->toUTF8String(zone.id);
      int32_t raw = 0;
      int32_t daylight = 0;
      CreateTimeZone(zone.id)->getOffset(time.InMillisecondsFSinceUnixEpoch(),
                                         /*local=*/false, raw, daylight,
                                         status);
      zone.offset = base::Milliseconds(raw + daylight);
      zones.push_back(std::move(zone));
    }
  }
  std::ranges::sort(zones, {}, [](const TimeZone& zone) {
    return std::tie(zone.offset, zone.id);
  });
  zones.insert(zones.begin(), {kUtc, base::TimeDelta()});
  return zones;
}

std::string GetFormatLanguage(const std::string& value,
                              std::string_view accept_languages) {
  return value == kFirstLanguage ? std::string(accept_languages.substr(
                                       0, accept_languages.find(',')))
                                 : value;
}

std::vector<std::string> GetOsVersions(const std::string& version) {
  std::vector<std::string> versions;
  if (!version.empty()) {
    for (const char* other : kOsVersions) {
      if (other != GetMajor(version)) {
        versions.push_back(other);
      }
    }
  }
  return versions;
}

std::string GetOsVersion(const std::string& value, const std::string& version) {
  if (value.empty() || version.empty()) {
    return version;
  }
  return value == kMajorVersion ? GetMajor(version) : value;
}

}  // namespace phantom_site_info
