// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_WEBUI_SETTINGS_PROXY_HANDLER_H_
#define CHROME_BROWSER_UI_WEBUI_SETTINGS_PROXY_HANDLER_H_

#include <string>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/values.h"
#include "chrome/browser/ui/webui/settings/settings_page_ui_handler.h"

class Profile;

namespace content {
class WebUIDataSource;
}

namespace settings {

// Reads and writes the proxy settings of the browser for the proxy dialog on
// the settings page.
class ProxyHandler : public SettingsPageUIHandler {
 public:
  explicit ProxyHandler(Profile* profile);
  ProxyHandler(const ProxyHandler&) = delete;
  ProxyHandler& operator=(const ProxyHandler&) = delete;
  ~ProxyHandler() override;

  // Adds the text of the dialog, in Turkish or in English.
  static void AddStrings(content::WebUIDataSource* data_source);

  // SettingsPageUIHandler:
  void RegisterMessages() override;
  void OnJavascriptAllowed() override {}
  void OnJavascriptDisallowed() override;

 private:
  // [callback id]. Resolves with the fields of the dialog. A server has the
  // username and whether a password is stored, and never the password.
  void HandleGetProxySettings(const base::ListValue& args);

  // [callback id, fields]. Resolves with {"field", "code", "detail"} if a field
  // cannot be used, and with {} when the settings are in effect.
  void HandleSetProxySettings(const base::ListValue& args);

  // Writes the prefs. This runs when the network stack has the credentials, so
  // the first request through a proxy can answer it.
  void ApplySettings(const std::string& callback_id,
                     base::DictValue fields,
                     base::DictValue config,
                     bool protect_webrtc);

  const raw_ptr<Profile> profile_;
  base::WeakPtrFactory<ProxyHandler> weak_factory_{this};
};

}  // namespace settings

#endif  // CHROME_BROWSER_UI_WEBUI_SETTINGS_PROXY_HANDLER_H_
