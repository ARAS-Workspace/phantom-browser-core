// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/settings/proxy_handler.h"
#include "components/phantom_strings/grit/phantom_strings.h"
#include "content/public/browser/web_ui_data_source.h"
#include "ui/base/webui/web_ui_util.h"

namespace settings {

// static
void ProxyHandler::AddStrings(content::WebUIDataSource* data_source) {
  static constexpr webui::LocalizedString kStrings[] = {
      {"proxyStatusSystem", IDS_PHANTOM_PROXY_STATUS_SYSTEM},
      {"proxyStatusDirect", IDS_PHANTOM_PROXY_STATUS_DIRECT},
      {"proxyStatusAutoDetect", IDS_PHANTOM_PROXY_STATUS_AUTO_DETECT},
      {"proxyStatusManual", IDS_PHANTOM_PROXY_STATUS_MANUAL},
      {"proxyStatusPac", IDS_PHANTOM_PROXY_STATUS_PAC},
      {"proxyTitle", IDS_PHANTOM_PROXY_TITLE},
      {"proxyDialogTitle", IDS_PHANTOM_PROXY_DIALOG_TITLE},
      {"proxyModeDirect", IDS_PHANTOM_PROXY_MODE_DIRECT},
      {"proxyModeAutoDetect", IDS_PHANTOM_PROXY_MODE_AUTO_DETECT},
      {"proxyModeSystem", IDS_PHANTOM_PROXY_MODE_SYSTEM},
      {"proxyModeManual", IDS_PHANTOM_PROXY_MODE_MANUAL},
      {"proxyModePac", IDS_PHANTOM_PROXY_MODE_PAC},
      {"proxyOpenSystem", IDS_PHANTOM_PROXY_OPEN_SYSTEM},
      {"proxyHttpHost", IDS_PHANTOM_PROXY_HTTP_HOST},
      {"proxyHttpsHost", IDS_PHANTOM_PROXY_HTTPS_HOST},
      {"proxySocksHost", IDS_PHANTOM_PROXY_SOCKS_HOST},
      {"proxyPort", IDS_PHANTOM_PROXY_PORT},
      {"proxyShareHttp", IDS_PHANTOM_PROXY_SHARE_HTTP},
      {"proxySocksV4", IDS_PHANTOM_PROXY_SOCKS_V4},
      {"proxySocksV5", IDS_PHANTOM_PROXY_SOCKS_V5},
      {"proxyUsername", IDS_PHANTOM_PROXY_USERNAME},
      {"proxyOptional", IDS_PHANTOM_PROXY_OPTIONAL},
      {"proxyPassword", IDS_PHANTOM_PROXY_PASSWORD},
      {"proxyPasswordStored", IDS_PHANTOM_PROXY_PASSWORD_STORED},
      {"proxyBypassList", IDS_PHANTOM_PROXY_BYPASS_LIST},
      {"proxyBypassHint", IDS_PHANTOM_PROXY_BYPASS_HINT},
      {"proxySocksV4Note", IDS_PHANTOM_PROXY_SOCKS_V4_NOTE},
      {"proxySocksV5Note", IDS_PHANTOM_PROXY_SOCKS_V5_NOTE},
      {"proxyPasswordSessionNote", IDS_PHANTOM_PROXY_PASSWORD_SESSION_NOTE},
      {"proxyProtectWebRtc", IDS_PHANTOM_PROXY_PROTECT_WEB_RTC},
      {"proxyProtectWebRtcNote", IDS_PHANTOM_PROXY_PROTECT_WEB_RTC_NOTE},
      {"proxyErrorHost", IDS_PHANTOM_PROXY_ERROR_HOST},
      {"proxyErrorPort", IDS_PHANTOM_PROXY_ERROR_PORT},
      {"proxyErrorNoServer", IDS_PHANTOM_PROXY_ERROR_NO_SERVER},
      {"proxyErrorHttpUncovered", IDS_PHANTOM_PROXY_ERROR_HTTP_UNCOVERED},
      {"proxyErrorHttpsUncovered", IDS_PHANTOM_PROXY_ERROR_HTTPS_UNCOVERED},
      {"proxyErrorCredentials", IDS_PHANTOM_PROXY_ERROR_CREDENTIALS},
      {"proxyErrorPac", IDS_PHANTOM_PROXY_ERROR_PAC},
      {"proxyErrorBypass", IDS_PHANTOM_PROXY_ERROR_BYPASS},
  };
  data_source->AddLocalizedStrings(kStrings);
}

}  // namespace settings
