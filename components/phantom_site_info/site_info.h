// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMPONENTS_PHANTOM_SITE_INFO_SITE_INFO_H_
#define COMPONENTS_PHANTOM_SITE_INFO_SITE_INFO_H_

#include <stdint.h>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "base/containers/span.h"
#include "base/time/time.h"

class PrefRegistrySimple;
class PrefService;

namespace phantom_site_info {

// What sites read of the computer, by the choice of the user. Each setting is a
// string pref of the profile. An empty one leaves the value of the computer.

// The IANA name of the time zone.
inline constexpr char kTimeZonePref[] = "phantom.site_info.time_zone";
// The language tag that pages format dates and numbers for.
inline constexpr char kFormatLanguagePref[] =
    "phantom.site_info.format_language";
// The id of the keyboard layout that navigator.keyboard has.
inline constexpr char kKeyboardLayoutPref[] =
    "phantom.site_info.keyboard_layout";
// The version of the operating system in the client hints.
inline constexpr char kOsVersionPref[] = "phantom.site_info.os_version";
// The type of the processor in the client hints: "arm" or "x86".
inline constexpr char kArchitecturePref[] = "phantom.site_info.architecture";
// The unmasked vendor and renderer of WebGL.
inline constexpr char kWebGLVendorPref[] = "phantom.site_info.webgl_vendor";
inline constexpr char kWebGLRendererPref[] = "phantom.site_info.webgl_renderer";
// The vendor and the architecture of the adapter of WebGPU.
inline constexpr char kWebGPUVendorPref[] = "phantom.site_info.webgpu_vendor";
inline constexpr char kWebGPUArchitecturePref[] =
    "phantom.site_info.webgpu_architecture";
// navigator.hardwareConcurrency.
inline constexpr char kHardwareConcurrencyPref[] =
    "phantom.site_info.hardware_concurrency";
// navigator.deviceMemory, in GB.
inline constexpr char kDeviceMemoryPref[] = "phantom.site_info.device_memory";
// The size of the screen, such as "1440x900".
inline constexpr char kScreenSizePref[] = "phantom.site_info.screen_size";
// The height that the bars of the system take from the screen.
inline constexpr char kScreenBarsPref[] = "phantom.site_info.screen_bars";
// The storage quota without the usage, in MB.
inline constexpr char kStorageQuotaPref[] = "phantom.site_info.storage_quota";
// The latitude and the longitude, such as "41.0082;28.9784". A site with the
// location permission has no position without it.
inline constexpr char kLocationPref[] = "phantom.site_info.location";
// The type of the connection: "slow-2g", "2g", "3g" or "4g".
inline constexpr char kConnectionPref[] = "phantom.site_info.connection";

// A value of kFormatLanguagePref: the first preferred language.
inline constexpr char kFirstLanguage[] = "first";

// A setting by the name that the settings page has for it.
struct Field {
  const char* name;
  const char* pref;
  // The limits of a number, or of the sides of the screen. Zero for a text.
  int min = 0;
  int max = 0;
};

struct TimeZone {
  std::string id;
  // The offset from UTC, with daylight saving time.
  base::TimeDelta offset;
};

struct Location {
  double latitude = 0;
  double longitude = 0;
};

// The settings of a profile. An empty string, a zero and nullopt leave the
// value of the computer.
struct Values {
  Values();
  Values(const Values&);
  Values& operator=(const Values&);
  ~Values();

  std::string time_zone;
  std::string format_language;
  std::string keyboard_layout;
  std::string os_version;
  std::string architecture;
  std::string webgl_vendor;
  std::string webgl_renderer;
  std::string webgpu_vendor;
  std::string webgpu_architecture;
  int hardware_concurrency = 0;
  int device_memory = 0;
  int screen_width = 0;
  int screen_height = 0;
  std::optional<int> screen_bars;
  int64_t storage_quota = 0;  // In bytes.
  std::optional<Location> location;
  std::string connection;
};

void RegisterProfilePrefs(PrefRegistrySimple* registry);

base::span<const Field> GetFields();

// The text to store for `input`, which the user typed or chose for a field.
// Nullopt for one that the field does not take. Digits and the decimal
// separator can be the ones of any language.
std::optional<std::string> Normalize(std::string_view pref,
                                     std::string_view input);

// A pref that Normalize() refuses counts as empty.
Values GetValues(const PrefService& prefs);

// The time zones to choose from in the order of their names, with their offset
// at `time`. UTC is the first.
std::vector<TimeZone> GetTimeZones(base::Time time);

// The values of navigator.deviceMemory that a computer with this system has.
std::vector<int> GetDeviceMemories();

// The language tag for a value of kFormatLanguagePref. Empty if the pages have
// the one of the browser. `accept_languages` is a list such as "en-US,en".
std::string GetFormatLanguage(const std::string& value,
                              std::string_view accept_languages);

}  // namespace phantom_site_info

#endif  // COMPONENTS_PHANTOM_SITE_INFO_SITE_INFO_H_
