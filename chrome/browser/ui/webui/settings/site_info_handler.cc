// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/settings/site_info_handler.h"

#include <algorithm>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/i18n/number_formatting.h"
#include "base/i18n/rtl.h"
#include "base/i18n/string_compare.h"
#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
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
#include "components/phantom_strings/grit/phantom_strings.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/web_ui.h"
#include "third_party/blink/public/common/user_agent/user_agent_metadata.h"
#include "third_party/icu/source/i18n/unicode/coll.h"
#include "third_party/icu/source/i18n/unicode/timezone.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/strings/grit/ui_strings.h"

namespace settings {

namespace {

using phantom_site_info::Field;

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

// "Europe/Istanbul (UTC+03:00)". The name is first, so that typing it finds the
// entry of the list.
std::u16string GetTimeZoneName(const phantom_site_info::TimeZone& zone) {
  if (zone.id == "UTC") {
    return u"UTC";
  }
  const int minutes = zone.offset.InMinutes();
  std::string name;
  base::ReplaceChars(zone.id, "_", " ", &name);
  return base::UTF8ToUTF16(base::StringPrintf(
      "%s (UTC%c%02d:%02d)", name.c_str(), minutes < 0 ? '-' : '+',
      std::abs(minutes) / 60, std::abs(minutes) % 60));
}

using Option = std::pair<std::string, std::u16string>;

// The languages in the order of their names.
std::vector<Option> GetLanguages() {
  std::vector<Option> options;
  for (const std::string& language : l10n_util::GetAcceptLanguagesForLocale(
           g_browser_process->GetApplicationLocale())) {
    options.emplace_back(language, GetLanguageName(language));
  }
  return options;
}

std::vector<Option> GetKeyboardLayouts() {
  std::vector<Option> options;
  for (const auto& [id, language, label] :
       phantom_site_info::GetKeyboardLayouts()) {
    std::u16string name = l10n_util::GetDisplayNameForLocale(
        language, g_browser_process->GetApplicationLocale(),
        /*is_for_ui=*/false);
    if (!label.empty()) {
      base::StrAppend(&name, {u" \u2013 ", label});
    }
    base::i18n::AdjustStringForLocaleDirection(&name);
    options.emplace_back(id, std::move(name));
  }
  return options;
}

void SortByName(std::vector<Option>& options) {
  UErrorCode error = U_ZERO_ERROR;
  std::unique_ptr<icu::Collator> collator(icu::Collator::createInstance(error));
  if (U_SUCCESS(error)) {
    std::ranges::sort(options, [&](const Option& a, const Option& b) {
      return base::i18n::CompareString16WithCollator(*collator, a.second,
                                                     b.second) == UCOL_LESS;
    });
  }
}

struct CheckedValues {
  std::vector<std::pair<const Field*, std::string>> accepted;
  base::ListValue refused;
};

// Other names in `input` have no effect.
CheckedValues CheckValues(const base::DictValue& input) {
  CheckedValues result;
  for (const Field& field : phantom_site_info::GetFields()) {
    const std::string* text = input.FindString(field.name);
    if (!text) {
      continue;
    }
    if (std::optional<std::string> value =
            phantom_site_info::Normalize(field.pref, *text)) {
      result.accepted.emplace_back(&field, *std::move(value));
    } else {
      result.refused.Append(field.name);
    }
  }
  return result;
}

}  // namespace

SiteInfoHandler::SiteInfoHandler(Profile* profile) : profile_(profile) {}

SiteInfoHandler::~SiteInfoHandler() = default;

void SiteInfoHandler::RegisterMessages() {
  web_ui()->RegisterMessageCallback(
      "getSiteInfo", base::BindRepeating(&SiteInfoHandler::HandleGetSiteInfo,
                                         base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "checkSiteInfo",
      base::BindRepeating(&SiteInfoHandler::HandleCheckSiteInfo,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "setSiteInfo", base::BindRepeating(&SiteInfoHandler::HandleSetSiteInfo,
                                         base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "getSiteInfoChangedCount",
      base::BindRepeating(&SiteInfoHandler::HandleGetChangedCount,
                          base::Unretained(this)));
}

void SiteInfoHandler::OnJavascriptAllowed() {
  registrar_.Init(profile_->GetPrefs());
  for (const Field& field : phantom_site_info::GetFields()) {
    registrar_.Add(field.pref,
                   base::BindRepeating(&SiteInfoHandler::SendChangedCount,
                                       base::Unretained(this)));
  }
}

void SiteInfoHandler::OnJavascriptDisallowed() {
  registrar_.Reset();
}

base::ListValue SiteInfoHandler::GetOptions(std::string_view pref) const {
  std::vector<Option> options;
  if (pref == phantom_site_info::kTimeZonePref) {
    options.emplace_back(
        "", l10n_util::GetStringFUTF16(IDS_PHANTOM_SITE_INFO_SAME_VALUE,
                                       GetComputerTimeZone()));
    for (const phantom_site_info::TimeZone& zone :
         phantom_site_info::GetTimeZones(base::Time::Now())) {
      options.emplace_back(zone.id, GetTimeZoneName(zone));
    }
  } else if (pref == phantom_site_info::kFormatLanguagePref) {
    // The page drops the ones that Intl has no formats for.
    options = GetLanguages();
    SortByName(options);
    const std::string first = phantom_site_info::GetFormatLanguage(
        phantom_site_info::kFirstLanguage,
        profile_->GetPrefs()->GetString(language::prefs::kAcceptLanguages));
    options.insert(
        options.begin(),
        {Option("", l10n_util::GetStringFUTF16(
                        IDS_PHANTOM_SITE_INFO_FORMAT_LANGUAGE_REAL,
                        GetLanguageName(
                            g_browser_process->GetApplicationLocale()))),
         Option(phantom_site_info::kFirstLanguage,
                l10n_util::GetStringFUTF16(
                    IDS_PHANTOM_SITE_INFO_FORMAT_LANGUAGE_FIRST,
                    GetLanguageName(first)))});
  } else if (pref == phantom_site_info::kKeyboardLayoutPref) {
    options = GetKeyboardLayouts();
    SortByName(options);
  } else if (pref == phantom_site_info::kArchitecturePref) {
    options = {{"arm", u"ARM"}, {"x86", u"x86"}};
  } else if (pref == phantom_site_info::kDeviceMemoryPref) {
    for (const int memory : phantom_site_info::GetDeviceMemories()) {
      options.emplace_back(base::NumberToString(memory),
                           l10n_util::GetStringFUTF16(
                               IDS_APP_GIBIBYTES, base::FormatNumber(memory)));
    }
  } else if (pref == phantom_site_info::kConnectionPref) {
    options = {
        {"", l10n_util::GetStringUTF16(IDS_PHANTOM_SITE_INFO_CONNECTION_REAL)},
        {"4g", u"4g"},
        {"3g", u"3g"},
        {"2g", u"2g"},
        {"slow-2g", u"slow-2g"}};
  } else {
    return base::ListValue();
  }
  if (!options[0].first.empty()) {
    options.emplace(options.begin(), "",
                    l10n_util::GetStringUTF16(IDS_PHANTOM_SITE_INFO_SAME));
  }

  base::ListValue list;
  for (const auto& [value, name] : options) {
    list.Append(base::DictValue().Set("value", value).Set("name", name));
  }
  return list;
}

void SiteInfoHandler::HandleGetSiteInfo(const base::ListValue& args) {
  AllowJavascript();
  base::DictValue values;
  base::DictValue options;
  base::DictValue limits;
  for (const Field& field : phantom_site_info::GetFields()) {
    values.Set(field.name,
               phantom_site_info::Normalize(
                   field.pref, profile_->GetPrefs()->GetString(field.pref))
                   .value_or(std::string()));
    if (base::ListValue list = GetOptions(field.pref); !list.empty()) {
      options.Set(field.name, std::move(list));
    }
    if (field.max) {
      limits.Set(field.name,
                 base::ListValue().Append(field.min).Append(field.max));
    }
  }
  const blink::UserAgentMetadata computer =
      embedder_support::GetUserAgentMetadata();
  ResolveJavascriptCallback(
      args[0], base::DictValue()
                   .Set("values", std::move(values))
                   .Set("options", std::move(options))
                   .Set("limits", std::move(limits))
                   .Set("osVersion", computer.platform_version)
                   .Set("system", computer.platform)
                   .Set("processor", computer.architecture)
                   .Set("scale", web_ui()->GetDeviceScaleFactor()));
}

void SiteInfoHandler::HandleCheckSiteInfo(const base::ListValue& args) {
  AllowJavascript();
  CheckedValues checked = CheckValues(args[1].GetDict());
  base::DictValue values;
  for (auto& [field, value] : checked.accepted) {
    values.Set(field->name, std::move(value));
  }
  ResolveJavascriptCallback(args[0],
                            base::DictValue()
                                .Set("values", std::move(values))
                                .Set("refused", std::move(checked.refused)));
}

void SiteInfoHandler::HandleSetSiteInfo(const base::ListValue& args) {
  AllowJavascript();
  const CheckedValues checked = CheckValues(args[1].GetDict());
  if (checked.refused.empty()) {
    for (const auto& [field, value] : checked.accepted) {
      profile_->GetPrefs()->SetString(field->pref, value);
    }
  }
  ResolveJavascriptCallback(args[0], checked.refused);
}

void SiteInfoHandler::HandleGetChangedCount(const base::ListValue& args) {
  AllowJavascript();
  ResolveJavascriptCallback(args[0], GetChangedCount());
}

int SiteInfoHandler::GetChangedCount() const {
  return std::ranges::count_if(
      phantom_site_info::GetFields(), [this](const Field& field) {
        const std::optional<std::string> value = phantom_site_info::Normalize(
            field.pref, profile_->GetPrefs()->GetString(field.pref));
        return value && !value->empty();
      });
}

void SiteInfoHandler::SendChangedCount() {
  FireWebUIListener("site-info-changed-count", GetChangedCount());
}

}  // namespace settings
