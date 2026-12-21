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
#include "components/prefs/pref_change_registrar.h"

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

  // Adds the text of the dialog.
  static void AddStrings(content::WebUIDataSource* data_source);

  // SettingsPageUIHandler:
  void RegisterMessages() override;
  void OnJavascriptAllowed() override;
  void OnJavascriptDisallowed() override;

 private:
  // [callback id]. Resolves with
  //   values: {field: text}, where an empty text is the real value,
  //   options: {field: [{value, name}]} for the fields that are lists,
  //   limits: {field: [min, max]} for the numbers,
  //   osVersion: the real version of the system,
  //   system, processor, scale: the kind of this computer, which a file with
  //       values has to fit.
  void HandleGetSiteInfo(const base::ListValue& args);

  // [callback id, {field: text}]. Resolves with
  //   values: {field: text} in the form that is saved,
  //   refused: the names of the fields that do not take their text.
  // Saves nothing.
  void HandleCheckSiteInfo(const base::ListValue& args);

  // [callback id, {field: text}]. Resolves with the names of the fields that do
  // not take their text. Nothing is saved if there is one.
  void HandleSetSiteInfo(const base::ListValue& args);

  // [callback id]. Resolves with the number of fields that have a value. Each
  // change of a field sends it again with the event "site-info-changed-count".
  void HandleGetChangedCount(const base::ListValue& args);

  int GetChangedCount() const;
  void SendChangedCount();

  // The values of a list with their names. The first one is the real value.
  base::ListValue GetOptions(std::string_view pref) const;

  const raw_ptr<Profile> profile_;
  PrefChangeRegistrar registrar_;
};

}  // namespace settings

#endif  // CHROME_BROWSER_UI_WEBUI_SETTINGS_SITE_INFO_HANDLER_H_
