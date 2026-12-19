// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/settings/site_info_handler.h"

#include <algorithm>
#include <cstdlib>
#include <memory>

#include "base/functional/bind.h"
#include "base/i18n/string_compare.h"
#include "base/strings/strcat.h"
#include "base/strings/string_util.h"
#include "base/strings/stringprintf.h"
#include "base/strings/utf_string_conversions.h"
#include "base/time/time.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "components/embedder_support/user_agent_utils.h"
#include "components/language/core/browser/pref_names.h"
#include "components/phantom_site_info/keyboard_layouts.h"
#include "components/phantom_site_info/site_info.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/web_ui.h"
#include "third_party/icu/source/i18n/unicode/coll.h"
#include "third_party/icu/source/i18n/unicode/timezone.h"
#include "ui/base/l10n/l10n_util.h"

namespace settings {

namespace {

constexpr char kTimeZone[] = "timeZone";
constexpr char kFormatLanguage[] = "formatLanguage";
constexpr char kKeyboardLayout[] = "keyboardLayout";
constexpr char kOsVersion[] = "osVersion";

constexpr std::pair<const char*, const char*> kSettings[] = {
    {kTimeZone, phantom_site_info::kTimeZonePref},
    {kFormatLanguage, phantom_site_info::kFormatLanguagePref},
    {kKeyboardLayout, phantom_site_info::kKeyboardLayoutPref},
    {kOsVersion, phantom_site_info::kOsVersionPref}};

std::u16string GetText(std::string_view name, const std::u16string& value) {
  return base::ReplaceStringPlaceholders(SiteInfoHandler::GetText(name), value,
                                         nullptr);
}

std::u16string GetLanguageName(const std::string& language) {
  return l10n_util::GetDisplayNameForLocale(
      language, g_browser_process->GetApplicationLocale(), /*is_for_ui=*/true);
}

std::u16string GetComputerTimeZone() {
  icu::UnicodeString id;
  std::unique_ptr<icu::TimeZone>(icu::TimeZone::createDefault())->getID(id);
  std::string result;
  return base::UTF8ToUTF16(id.toUTF8String(result));
}

// "(UTC+03:00) Europe/Istanbul"
std::u16string GetTimeZoneName(const phantom_site_info::TimeZone& zone) {
  const int minutes = zone.offset.InMinutes();
  std::string name;
  base::ReplaceChars(zone.id, "_", " ", &name);
  return base::UTF8ToUTF16(base::StringPrintf(
      "(UTC%c%02d:%02d) %s", minutes < 0 ? '-' : '+', std::abs(minutes) / 60,
      std::abs(minutes) % 60, name.c_str()));
}

// "15.0.0" to "15"
std::u16string GetMajor(std::string_view version) {
  return base::UTF8ToUTF16(version.substr(0, version.find('.')));
}

}  // namespace

SiteInfoHandler::SiteInfoHandler(Profile* profile) : profile_(profile) {}

SiteInfoHandler::~SiteInfoHandler() = default;

void SiteInfoHandler::RegisterMessages() {
  web_ui()->RegisterMessageCallback(
      "getSiteInfo", base::BindRepeating(&SiteInfoHandler::HandleGetSiteInfo,
                                         base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "setSiteInfo", base::BindRepeating(&SiteInfoHandler::HandleSetSiteInfo,
                                         base::Unretained(this)));
}

SiteInfoHandler::Options SiteInfoHandler::GetOptions(
    std::string_view setting) const {
  Options options;
  // The languages and the layouts are in the order of their names.
  auto add_by_name = [&options](const std::vector<std::string>& languages) {
    const size_t first = options.size();
    for (const std::string& language : languages) {
      options.emplace_back(language, GetLanguageName(language));
    }
    UErrorCode error = U_ZERO_ERROR;
    std::unique_ptr<icu::Collator> collator(
        icu::Collator::createInstance(error));
    if (U_SUCCESS(error)) {
      std::sort(options.begin() + first, options.end(),
                [&](const auto& a, const auto& b) {
                  return base::i18n::CompareString16WithCollator(
                             *collator, a.second, b.second) == UCOL_LESS;
                });
    }
  };

  if (setting == kTimeZone) {
    options.emplace_back(
        "", settings::GetText("siteInfoTimeZoneReal", GetComputerTimeZone()));
    for (const phantom_site_info::TimeZone& zone :
         phantom_site_info::GetTimeZones(base::Time::Now())) {
      options.emplace_back(zone.id, GetTimeZoneName(zone));
    }
  } else if (setting == kFormatLanguage) {
    options.emplace_back(
        "", settings::GetText(
                "siteInfoFormatLanguageReal",
                GetLanguageName(g_browser_process->GetApplicationLocale())));
    options.emplace_back(
        phantom_site_info::kFirstLanguage,
        settings::GetText("siteInfoFormatLanguageFirst",
                          GetLanguageName(phantom_site_info::GetFormatLanguage(
                              phantom_site_info::kFirstLanguage,
                              profile_->GetPrefs()->GetString(
                                  language::prefs::kAcceptLanguages)))));
    // The page drops the ones that Intl has no formats for.
    add_by_name(l10n_util::GetAcceptLanguagesForLocale(
        g_browser_process->GetApplicationLocale()));
  } else if (setting == kKeyboardLayout) {
    options.emplace_back("", GetText("siteInfoKeyboardLayoutReal"));
    add_by_name(phantom_site_info::GetKeyboardLayoutIds());
  } else if (setting == kOsVersion) {
    const std::string version =
        embedder_support::GetUserAgentMetadata().platform_version;
    if (version.empty()) {
      return options;
    }
    options.emplace_back("", settings::GetText("siteInfoOsVersionReal",
                                               base::UTF8ToUTF16(version)));
    options.emplace_back(
        phantom_site_info::kMajorVersion,
        settings::GetText("siteInfoOsVersionMajor", GetMajor(version)));
    for (const std::string& other : phantom_site_info::GetOsVersions(version)) {
      options.emplace_back(other, base::StrCat({u"macOS ", GetMajor(other)}));
    }
  }
  return options;
}

void SiteInfoHandler::HandleGetSiteInfo(const base::ListValue& args) {
  AllowJavascript();
  base::DictValue info;
  for (const auto& [setting, pref] : kSettings) {
    base::ListValue options;
    for (const auto& [value, name] : GetOptions(setting)) {
      options.Append(base::DictValue().Set("value", value).Set("name", name));
    }
    info.Set(setting, base::DictValue()
                          .Set("value", profile_->GetPrefs()->GetString(pref))
                          .Set("options", std::move(options)));
  }
  ResolveJavascriptCallback(args[0], info);
}

void SiteInfoHandler::HandleSetSiteInfo(const base::ListValue& args) {
  for (const auto& [setting, pref] : kSettings) {
    const std::string* value = args[0].GetDict().FindString(setting);
    if (value && std::ranges::contains(GetOptions(setting), *value,
                                       &Options::value_type::first)) {
      profile_->GetPrefs()->SetString(pref, *value);
    }
  }
}

}  // namespace settings
