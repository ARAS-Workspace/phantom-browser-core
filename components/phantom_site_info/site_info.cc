// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/site_info.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <tuple>
#include <vector>

#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/strings/stringprintf.h"
#include "base/strings/utf_string_conversions.h"
#include "build/build_config.h"
#include "components/phantom_site_info/keyboard_layouts.h"
#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"
#include "third_party/icu/source/common/unicode/strenum.h"
#include "third_party/icu/source/common/unicode/uchar.h"
#include "third_party/icu/source/common/unicode/unistr.h"
#include "third_party/icu/source/i18n/unicode/timezone.h"
#include "third_party/icu/source/i18n/unicode/ucal.h"

namespace phantom_site_info {

namespace {

constexpr char kUtc[] = "UTC";

constexpr size_t kMaxVersionLength = 64;
constexpr size_t kMaxGpuNameLength = 256;
constexpr size_t kMaxGpuIdLength = 64;

// Sites start a worker for each processor but one, so one processor gives them
// no worker.
constexpr int kMinProcessors = 2;
constexpr int kMaxProcessors = 128;
constexpr int kMinScreenSide = 600;
constexpr int kMaxScreenSide = 7680;
constexpr int kMaxScreenBars = 300;
// The quota of a computer is 1 GiB at least.
constexpr int kMinQuota = 1024;
constexpr int kMaxQuota = 16 * 1024 * 1024;
constexpr int64_t kBytesPerMB = 1024 * 1024;

constexpr Field kFields[] = {
    {"timeZone", kTimeZonePref},
    {"formatLanguage", kFormatLanguagePref},
    {"keyboardLayout", kKeyboardLayoutPref},
    {"osVersion", kOsVersionPref},
    {"architecture", kArchitecturePref},
    {"webglVendor", kWebGLVendorPref},
    {"webglRenderer", kWebGLRendererPref},
    {"webgpuVendor", kWebGPUVendorPref},
    {"webgpuArchitecture", kWebGPUArchitecturePref},
    {"hardwareConcurrency", kHardwareConcurrencyPref, kMinProcessors,
     kMaxProcessors},
    {"deviceMemory", kDeviceMemoryPref},
    {"screenSize", kScreenSizePref, kMinScreenSide, kMaxScreenSide},
    {"screenBars", kScreenBarsPref, 0, kMaxScreenBars},
    {"storageQuota", kStorageQuotaPref, kMinQuota, kMaxQuota},
    {"location", kLocationPref},
    {"connection", kConnectionPref},
};

std::unique_ptr<icu::TimeZone> CreateTimeZone(const std::string& id) {
  return std::unique_ptr<icu::TimeZone>(
      icu::TimeZone::createTimeZone(icu::UnicodeString::fromUTF8(id)));
}

bool IsPrintable(std::string_view text) {
  return std::ranges::all_of(text,
                             [](char c) { return c >= 0x20 && c < 0x7f; });
}

// The number in ASCII: digits, with a minus and a point where it has them.
// Empty if the text has another character.
std::string ToAsciiNumber(std::string_view text) {
  const icu::UnicodeString characters =
      icu::UnicodeString::fromUTF8(std::string(text));
  std::string number;
  for (int32_t i = 0; i < characters.length();
       i = characters.moveIndex32(i, 1)) {
    const UChar32 c = characters.char32At(i);
    if (const int digit = u_charDigitValue(c); digit >= 0) {
      number += static_cast<char>('0' + digit);
    } else if (c == '.' || c == ',' || c == 0x066b) {
      number += '.';
    } else if (i == 0 && (c == '-' || c == 0x2212)) {
      number += '-';
    } else if (i != 0 || c != '+') {
      return std::string();
    }
  }
  return number;
}

// An integer of `min` to `max`, without a sign.
std::optional<int> ToInteger(std::string_view text, int min, int max) {
  const std::string number = ToAsciiNumber(text);
  int value = 0;
  if (number.empty() ||
      !std::ranges::all_of(number, base::IsAsciiDigit<char>) ||
      !base::StringToInt(number, &value) || value < min || value > max) {
    return std::nullopt;
  }
  return value;
}

// Degrees of -`max` to `max`, with 7 decimals, which is about a centimeter.
std::optional<double> ToDegrees(std::string_view text, double max) {
  const std::string number = ToAsciiNumber(text);
  double value = 0;
  if (!base::StringToDouble(number, &value) || std::abs(value) > max) {
    return std::nullopt;
  }
  // The sum has no negative zero.
  return std::round(value * 1e7) / 1e7 + 0.0;
}

std::string DegreesToString(double degrees) {
  std::string text = base::StringPrintf("%.7f", degrees);
  text.erase(text.find_last_not_of('0') + 1);
  if (text.ends_with('.')) {
    text.pop_back();
  }
  return text;
}

std::optional<Location> ToLocation(std::string_view text) {
  const std::vector<std::string_view> parts = base::SplitStringPiece(
      text, ";", base::TRIM_WHITESPACE, base::SPLIT_WANT_ALL);
  if (parts.size() != 2) {
    return std::nullopt;
  }
  const std::optional<double> latitude = ToDegrees(parts[0], 90);
  const std::optional<double> longitude = ToDegrees(parts[1], 180);
  if (!latitude || !longitude) {
    return std::nullopt;
  }
  return Location{*latitude, *longitude};
}

std::optional<std::pair<int, int>> ToScreenSize(std::string_view text) {
  const std::vector<std::string_view> parts = base::SplitStringPiece(
      text, "x", base::TRIM_WHITESPACE, base::SPLIT_WANT_ALL);
  if (parts.size() != 2) {
    return std::nullopt;
  }
  const std::optional<int> width =
      ToInteger(parts[0], kMinScreenSide, kMaxScreenSide);
  const std::optional<int> height =
      ToInteger(parts[1], kMinScreenSide, kMaxScreenSide);
  if (!width || !height) {
    return std::nullopt;
  }
  return std::pair(*width, *height);
}

std::optional<std::string> NormalizeInteger(std::string_view text,
                                            int min,
                                            int max) {
  const std::optional<int> value = ToInteger(text, min, max);
  return value ? std::optional(base::NumberToString(*value)) : std::nullopt;
}

std::optional<std::string> KeepIf(bool valid, std::string_view text) {
  return valid ? std::optional<std::string>(text) : std::nullopt;
}

// The version in the client hints of macOS has three numbers. The system itself
// shows less, such as "15.5".
std::string ToVersion(std::string_view text) {
#if BUILDFLAG(IS_MAC)
  const std::vector<std::string_view> numbers = base::SplitStringPiece(
      text, ".", base::KEEP_WHITESPACE, base::SPLIT_WANT_ALL);
  if (numbers.size() < 3 &&
      std::ranges::all_of(numbers, [](std::string_view number) {
        return !number.empty() &&
               std::ranges::all_of(number, base::IsAsciiDigit<char>);
      })) {
    return base::StrCat({text, numbers.size() == 1 ? ".0.0" : ".0"});
  }
#endif
  return std::string(text);
}

// The names of WebGPU are words in lowercase with a hyphen between them.
bool IsGpuId(std::string_view text) {
  return text.size() <= kMaxGpuIdLength && !text.starts_with('-') &&
         !text.ends_with('-') && !text.contains("--") &&
         std::ranges::all_of(text, [](char c) {
           return base::IsAsciiLower(c) || base::IsAsciiDigit(c) || c == '-';
         });
}

}  // namespace

Values::Values() = default;
Values::Values(const Values&) = default;
Values& Values::operator=(const Values&) = default;
Values::~Values() = default;

void RegisterProfilePrefs(PrefRegistrySimple* registry) {
  for (const Field& field : kFields) {
    registry->RegisterStringPref(field.pref, std::string());
  }
}

base::span<const Field> GetFields() {
  return kFields;
}

std::optional<std::string> Normalize(std::string_view pref,
                                     std::string_view input) {
  const std::string_view text =
      base::TrimWhitespaceASCII(input, base::TRIM_ALL);
  if (text.empty()) {
    return std::string();
  }
  if (pref == kTimeZonePref) {
    return KeepIf(text != UCAL_UNKNOWN_ZONE_ID &&
                      *CreateTimeZone(std::string(text)) !=
                          icu::TimeZone::getUnknown(),
                  text);
  }
  if (pref == kFormatLanguagePref) {
    return KeepIf(text.size() <= kMaxVersionLength &&
                      std::ranges::all_of(
                          text,
                          [](char c) {
                            return base::IsAsciiAlphaNumeric(c) || c == '-';
                          }),
                  text);
  }
  if (pref == kKeyboardLayoutPref) {
    return KeepIf(!GetKeyboardLayout(text).empty(), text);
  }
  if (pref == kOsVersionPref) {
    // The header has the version between quotes.
    return KeepIf(text.size() <= kMaxVersionLength && IsPrintable(text) &&
                      !text.contains('"') && !text.contains('\\') &&
                      std::ranges::any_of(text, base::IsAsciiDigit<char>),
                  ToVersion(text));
  }
  if (pref == kArchitecturePref) {
    return KeepIf(text == "arm" || text == "x86", text);
  }
  if (pref == kWebGLVendorPref || pref == kWebGLRendererPref) {
    return KeepIf(text.size() <= kMaxGpuNameLength && IsPrintable(text), text);
  }
  if (pref == kWebGPUVendorPref || pref == kWebGPUArchitecturePref) {
    const std::string id = base::ToLowerASCII(text);
    return KeepIf(IsGpuId(id), id);
  }
  if (pref == kHardwareConcurrencyPref) {
    return NormalizeInteger(text, kMinProcessors, kMaxProcessors);
  }
  if (pref == kDeviceMemoryPref) {
    const std::optional<int> memory = ToInteger(text, 1, 1024);
    return KeepIf(memory && std::ranges::contains(GetDeviceMemories(), *memory),
                  base::NumberToString(memory.value_or(0)));
  }
  if (pref == kScreenSizePref) {
    const auto size = ToScreenSize(text);
    return size ? std::optional(
                      base::StrCat({base::NumberToString(size->first), "x",
                                    base::NumberToString(size->second)}))
                : std::nullopt;
  }
  if (pref == kScreenBarsPref) {
    return NormalizeInteger(text, 0, kMaxScreenBars);
  }
  if (pref == kStorageQuotaPref) {
    return NormalizeInteger(text, kMinQuota, kMaxQuota);
  }
  if (pref == kLocationPref) {
    const std::optional<Location> location = ToLocation(text);
    return location ? std::optional(base::StrCat(
                          {DegreesToString(location->latitude), ";",
                           DegreesToString(location->longitude)}))
                    : std::nullopt;
  }
  if (pref == kConnectionPref) {
    return KeepIf(
        text == "slow-2g" || text == "2g" || text == "3g" || text == "4g",
        text);
  }
  return std::nullopt;
}

Values GetValues(const PrefService& prefs) {
  auto get = [&prefs](const char* pref) {
    return Normalize(pref, prefs.GetString(pref)).value_or(std::string());
  };
  auto get_integer = [&get](const char* pref) {
    int value = 0;
    base::StringToInt(get(pref), &value);
    return value;
  };
  Values values;
  values.time_zone = get(kTimeZonePref);
  values.format_language = get(kFormatLanguagePref);
  values.keyboard_layout = get(kKeyboardLayoutPref);
  values.os_version = get(kOsVersionPref);
  values.architecture = get(kArchitecturePref);
  values.webgl_vendor = get(kWebGLVendorPref);
  values.webgl_renderer = get(kWebGLRendererPref);
  values.webgpu_vendor = get(kWebGPUVendorPref);
  values.webgpu_architecture = get(kWebGPUArchitecturePref);
  values.hardware_concurrency = get_integer(kHardwareConcurrencyPref);
  values.device_memory = get_integer(kDeviceMemoryPref);
  if (const auto size = ToScreenSize(get(kScreenSizePref))) {
    std::tie(values.screen_width, values.screen_height) = *size;
  }
  if (!get(kScreenBarsPref).empty()) {
    values.screen_bars = get_integer(kScreenBarsPref);
  }
  values.storage_quota = get_integer(kStorageQuotaPref) * kBytesPerMB;
  values.location = ToLocation(get(kLocationPref));
  values.connection = get(kConnectionPref);
  return values;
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
  std::ranges::sort(zones, {}, &TimeZone::id);
  zones.insert(zones.begin(), {kUtc, base::TimeDelta()});
  return zones;
}

std::vector<int> GetDeviceMemories() {
#if BUILDFLAG(IS_MAC)
  return {8, 16, 32};
#else
  return {2, 4, 8, 16, 32};
#endif
}

std::string GetFormatLanguage(const std::string& value,
                              std::string_view accept_languages) {
  return value == kFirstLanguage ? std::string(accept_languages.substr(
                                       0, accept_languages.find(',')))
                                 : value;
}

}  // namespace phantom_site_info
