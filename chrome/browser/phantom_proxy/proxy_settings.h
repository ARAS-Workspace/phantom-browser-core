// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_PHANTOM_PROXY_PROXY_SETTINGS_H_
#define CHROME_BROWSER_PHANTOM_PROXY_PROXY_SETTINGS_H_

#include <string>

#include "base/types/expected.h"
#include "base/values.h"
#include "components/proxy_config/proxy_prefs.h"
#include "net/base/proxy_server.h"

class PrefRegistrySimple;

namespace phantom_proxy {

// The fields of the proxy dialog on the settings page, without the passwords.
// They are kept in a pref of their own, so the fields of a manual setup are
// still there after the proxy was off.
struct ProxySettings {
  struct Server {
    // A host name or an IP address. "https://" in front of the host of an HTTP
    // or HTTPS proxy encrypts the connection to the proxy.
    std::string host;
    int port = 0;
  };

  static void RegisterProfilePrefs(PrefRegistrySimple* registry);
  static ProxySettings FromDict(const base::DictValue& dict);
  base::DictValue ToDict() const;

  ProxyPrefs::ProxyMode mode = ProxyPrefs::MODE_SYSTEM;
  Server http;
  Server https;
  Server socks;
  // The HTTP proxy is used for https:// too.
  bool share_http = true;
  bool socks_v5 = true;
  std::string bypass_list;
  std::string pac_url;
};

// The pref with the fields.
inline constexpr char kProxySettingsPref[] = "phantom.proxy_settings";

// A field of the dialog that cannot be used, and why. `code` picks the message,
// `detail` is a part of the input that goes into it.
struct ProxySettingsError {
  std::string field;
  std::string code;
  std::string detail;
};

struct ResolvedProxySettings {
  ResolvedProxySettings();
  ResolvedProxySettings(ResolvedProxySettings&&);
  ResolvedProxySettings& operator=(ResolvedProxySettings&&);
  ~ResolvedProxySettings();

  // The value of proxy_config::prefs::kProxy.
  base::DictValue config;
  // The servers of a manual setup. Invalid if the field is empty, and `https`
  // also if the HTTP proxy is shared.
  net::ProxyServer http;
  net::ProxyServer https;
  net::ProxyServer socks;
};

// Checks the fields that `settings.mode` uses. A manual setup must cover
// http:// and https://: the browser opens a site without a proxy for its scheme
// directly, and nothing shows that.
base::expected<ResolvedProxySettings, ProxySettingsError> ResolveProxySettings(
    const ProxySettings& settings);

// The servers that the fields name, regardless of the mode. An unusable field
// gives an invalid server.
net::ProxyServer HttpServer(const ProxySettings& settings);
net::ProxyServer HttpsServer(const ProxySettings& settings);
net::ProxyServer SocksServer(const ProxySettings& settings);

}  // namespace phantom_proxy

#endif  // CHROME_BROWSER_PHANTOM_PROXY_PROXY_SETTINGS_H_
