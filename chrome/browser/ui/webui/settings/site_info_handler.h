// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_SETTINGS_SITE_INFO_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_SETTINGS_SITE_INFO_HANDLER_H_

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/values.h"
#include "chrome/browser/ui/webui/settings/settings_page_ui_handler.h"

class Profile;

namespace content {
class WebUIDataSource;
}

namespace settings {

// Reads and writes the settings of the dialog for what sites read of this
// computer without a permission.
class SiteInfoHandler : public SettingsPageUIHandler {
 public:
  explicit SiteInfoHandler(Profile* profile);
  SiteInfoHandler(const SiteInfoHandler&) = delete;
  SiteInfoHandler& operator=(const SiteInfoHandler&) = delete;
  ~SiteInfoHandler() override;

  // Adds the text of the dialog, in Turkish or in English.
  static void AddStrings(content::WebUIDataSource* data_source);
  static std::u16string GetText(std::string_view name);

  // SettingsPageUIHandler:
  void RegisterMessages() override;
  void OnJavascriptAllowed() override {}
  void OnJavascriptDisallowed() override {}

 private:
  // [callback id]. Resolves with {"value", "options"} for each setting. The
  // first option is the real value of the computer.
  void HandleGetSiteInfo(const base::ListValue& args);

  // [{setting: value}]. They are in effect at once.
  void HandleSetSiteInfo(const base::ListValue& args);

  // The options of a setting, as pairs of a value and a name.
  using Options = std::vector<std::pair<std::string, std::u16string>>;
  Options GetOptions(std::string_view setting) const;

  const raw_ptr<Profile> profile_;
};

}  // namespace settings

#endif  // CHROME_BROWSER_UI_WEBUI_SETTINGS_SITE_INFO_HANDLER_H_
