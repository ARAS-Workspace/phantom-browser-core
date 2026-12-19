// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMPONENTS_PHANTOM_SITE_INFO_SITE_INFO_H_
#define COMPONENTS_PHANTOM_SITE_INFO_SITE_INFO_H_

#include <string>
#include <string_view>
#include <vector>

#include "base/time/time.h"

class PrefRegistrySimple;

namespace phantom_site_info {

// The IANA name of the time zone that pages get. Empty for the time zone of the
// computer.
inline constexpr char kTimeZonePref[] = "phantom.site_info.time_zone";
// The language tag that pages format dates and numbers for. Empty for the
// language of the browser's own interface.
inline constexpr char kFormatLanguagePref[] =
    "phantom.site_info.format_language";
// The id of the keyboard layout that navigator.keyboard has. Empty for the one
// of the computer.
inline constexpr char kKeyboardLayoutPref[] =
    "phantom.site_info.keyboard_layout";
// The version of the operating system in the client hints. Empty for the one of
// the computer.
inline constexpr char kOsVersionPref[] = "phantom.site_info.os_version";

// A value of kFormatLanguagePref: the first preferred language.
inline constexpr char kFirstLanguage[] = "first";
// A value of kOsVersionPref: the major version of the computer.
inline constexpr char kMajorVersion[] = "major";

struct TimeZone {
  std::string id;
  // The offset from UTC, with daylight saving time.
  base::TimeDelta offset;
};

void RegisterProfilePrefs(PrefRegistrySimple* registry);

// Whether `id` can be a value of kTimeZonePref.
bool IsValidTimeZone(const std::string& id);

// The time zones to choose from, by their offset at `time`. UTC is the first.
std::vector<TimeZone> GetTimeZones(base::Time time);

// The language tag for a value of kFormatLanguagePref. Empty if the pages have
// the one of the browser. `accept_languages` is a list such as "en-US,en".
std::string GetFormatLanguage(const std::string& value,
                              std::string_view accept_languages);

// The versions to choose from on a computer that has `version`, such as
// "27.2.1". Empty where the client hints have no version, which is Linux.
std::vector<std::string> GetOsVersions(const std::string& version);

// The version for a value of kOsVersionPref.
std::string GetOsVersion(const std::string& value, const std::string& version);

}  // namespace phantom_site_info

#endif  // COMPONENTS_PHANTOM_SITE_INFO_SITE_INFO_H_
