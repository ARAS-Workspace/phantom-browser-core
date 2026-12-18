// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/phantom_proxy/proxy_settings.h"

#include <string_view>
#include <utility>
#include <vector>

#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "components/prefs/pref_registry_simple.h"
#include "components/proxy_config/proxy_config_dictionary.h"
#include "net/proxy_resolution/proxy_host_matching_rules.h"
#include "url/gurl.h"

namespace phantom_proxy {

namespace {

constexpr char kModeKey[] = "mode";
constexpr char kHttpKey[] = "http";
constexpr char kHttpsKey[] = "https";
constexpr char kSocksKey[] = "socks";
constexpr char kHostKey[] = "host";
constexpr char kPortKey[] = "port";
constexpr char kShareHttpKey[] = "shareHttp";
constexpr char kSocksV5Key[] = "socksV5";
constexpr char kBypassListKey[] = "bypassList";
constexpr char kPacUrlKey[] = "pacUrl";

constexpr char kInvalidHost[] = "host";
constexpr char kInvalidPort[] = "port";

ProxySettings::Server ServerFromDict(const base::DictValue& dict,
                                     std::string_view key) {
  ProxySettings::Server server;
  if (const base::DictValue* value = dict.FindDict(key)) {
    if (const std::string* host = value->FindString(kHostKey)) {
      server.host =
          std::string(base::TrimWhitespaceASCII(*host, base::TRIM_ALL));
    }
    server.port = value->FindInt(kPortKey).value_or(0);
  }
  return server;
}

base::DictValue ServerToDict(const ProxySettings::Server& server) {
  return base::DictValue()
      .Set(kHostKey, server.host)
      .Set(kPortKey, server.port);
}

bool IsValidPort(int port) {
  return port > 0 && port <= 65535;
}

net::ProxyServer ParseServer(const ProxySettings::Server& server,
                             net::ProxyServer::Scheme scheme) {
  std::string_view host = server.host;
  if (scheme == net::ProxyServer::SCHEME_HTTP) {
    if (base::StartsWith(host, "https://",
                         base::CompareCase::INSENSITIVE_ASCII)) {
      scheme = net::ProxyServer::SCHEME_HTTPS;
      host.remove_prefix(std::string_view("https://").size());
    } else if (base::StartsWith(host, "http://",
                                base::CompareCase::INSENSITIVE_ASCII)) {
      host.remove_prefix(std::string_view("http://").size());
    }
  }
  // A colon is fine in an IPv6 address only. "proxy:3128" belongs into two
  // fields.
  if (host.empty() || !IsValidPort(server.port) ||
      host.find_first_of("/@?# ") != std::string_view::npos ||
      std::ranges::count(host, ':') == 1) {
    return net::ProxyServer();
  }
  return net::ProxyServer::FromSchemeHostAndPort(
      scheme, host, static_cast<uint16_t>(server.port));
}

// Fills `out` if the field is not empty. Returns false and sets `error` if it
// cannot be used.
bool ResolveServer(const ProxySettings::Server& server,
                   net::ProxyServer::Scheme scheme,
                   std::string_view field,
                   net::ProxyServer& out,
                   ProxySettingsError& error) {
  if (server.host.empty()) {
    return true;
  }
  if (!IsValidPort(server.port)) {
    error = {std::string(field), kInvalidPort, std::string()};
    return false;
  }
  out = ParseServer(server, scheme);
  if (!out.is_valid()) {
    error = {std::string(field), kInvalidHost, std::string()};
    return false;
  }
  return true;
}

}  // namespace

// static
void ProxySettings::RegisterProfilePrefs(PrefRegistrySimple* registry) {
  registry->RegisterDictionaryPref(kProxySettingsPref);
}

// static
ProxySettings ProxySettings::FromDict(const base::DictValue& dict) {
  ProxySettings settings;
  if (const std::string* mode = dict.FindString(kModeKey)) {
    if (!ProxyPrefs::StringToProxyMode(*mode, &settings.mode)) {
      settings.mode = ProxyPrefs::MODE_SYSTEM;
    }
  }
  settings.http = ServerFromDict(dict, kHttpKey);
  settings.https = ServerFromDict(dict, kHttpsKey);
  settings.socks = ServerFromDict(dict, kSocksKey);
  settings.share_http = dict.FindBool(kShareHttpKey).value_or(true);
  settings.socks_v5 = dict.FindBool(kSocksV5Key).value_or(true);
  if (const std::string* bypass_list = dict.FindString(kBypassListKey)) {
    settings.bypass_list = *bypass_list;
  }
  if (const std::string* pac_url = dict.FindString(kPacUrlKey)) {
    settings.pac_url =
        std::string(base::TrimWhitespaceASCII(*pac_url, base::TRIM_ALL));
  }
  return settings;
}

base::DictValue ProxySettings::ToDict() const {
  return base::DictValue()
      .Set(kModeKey, ProxyPrefs::ProxyModeToString(mode))
      .Set(kHttpKey, ServerToDict(http))
      .Set(kHttpsKey, ServerToDict(https))
      .Set(kSocksKey, ServerToDict(socks))
      .Set(kShareHttpKey, share_http)
      .Set(kSocksV5Key, socks_v5)
      .Set(kBypassListKey, bypass_list)
      .Set(kPacUrlKey, pac_url);
}

ResolvedProxySettings::ResolvedProxySettings() = default;
ResolvedProxySettings::ResolvedProxySettings(ResolvedProxySettings&&) = default;
ResolvedProxySettings& ResolvedProxySettings::operator=(
    ResolvedProxySettings&&) = default;
ResolvedProxySettings::~ResolvedProxySettings() = default;

net::ProxyServer HttpServer(const ProxySettings& settings) {
  return ParseServer(settings.http, net::ProxyServer::SCHEME_HTTP);
}

net::ProxyServer HttpsServer(const ProxySettings& settings) {
  return settings.share_http
             ? net::ProxyServer()
             : ParseServer(settings.https, net::ProxyServer::SCHEME_HTTP);
}

net::ProxyServer SocksServer(const ProxySettings& settings) {
  return ParseServer(settings.socks, settings.socks_v5
                                         ? net::ProxyServer::SCHEME_SOCKS5
                                         : net::ProxyServer::SCHEME_SOCKS4);
}

base::expected<ResolvedProxySettings, ProxySettingsError> ResolveProxySettings(
    const ProxySettings& settings) {
  ResolvedProxySettings resolved;
  switch (settings.mode) {
    case ProxyPrefs::MODE_DIRECT:
      resolved.config = ProxyConfigDictionary::CreateDirect();
      return resolved;
    case ProxyPrefs::MODE_AUTO_DETECT:
      resolved.config = ProxyConfigDictionary::CreateAutoDetect();
      return resolved;
    case ProxyPrefs::MODE_SYSTEM:
      resolved.config = ProxyConfigDictionary::CreateSystem();
      return resolved;
    case ProxyPrefs::MODE_PAC_SCRIPT: {
      const GURL pac_url(settings.pac_url);
      if (!pac_url.is_valid() || !pac_url.SchemeIsHTTPOrHTTPS()) {
        return base::unexpected(
            ProxySettingsError{kPacUrlKey, kPacUrlKey, std::string()});
      }
      // Mandatory: without it the browser connects directly while the script
      // cannot be loaded.
      resolved.config = ProxyConfigDictionary::CreatePacScript(
          pac_url.spec(), /*pac_mandatory=*/true);
      return resolved;
    }
    case ProxyPrefs::MODE_FIXED_SERVERS:
      break;
    case ProxyPrefs::kModeCount:
      return base::unexpected(
          ProxySettingsError{kModeKey, kModeKey, std::string()});
  }

  ProxySettingsError error;
  if (!ResolveServer(settings.http, net::ProxyServer::SCHEME_HTTP, kHttpKey,
                     resolved.http, error) ||
      (!settings.share_http &&
       !ResolveServer(settings.https, net::ProxyServer::SCHEME_HTTP, kHttpsKey,
                      resolved.https, error)) ||
      !ResolveServer(settings.socks,
                     settings.socks_v5 ? net::ProxyServer::SCHEME_SOCKS5
                                       : net::ProxyServer::SCHEME_SOCKS4,
                     kSocksKey, resolved.socks, error)) {
    return base::unexpected(std::move(error));
  }
  const net::ProxyServer& https =
      settings.share_http ? resolved.http : resolved.https;
  if (!resolved.http.is_valid() && !https.is_valid() &&
      !resolved.socks.is_valid()) {
    return base::unexpected(
        ProxySettingsError{kHttpKey, "noServer", std::string()});
  }
  if (!resolved.socks.is_valid() && !resolved.http.is_valid()) {
    return base::unexpected(
        ProxySettingsError{kHttpKey, "httpUncovered", std::string()});
  }
  if (!resolved.socks.is_valid() && !https.is_valid()) {
    return base::unexpected(
        ProxySettingsError{kHttpsKey, "httpsUncovered", std::string()});
  }

  net::ProxyHostMatchingRules bypass_rules;
  for (const std::string& rule :
       base::SplitString(settings.bypass_list, ",; \t\r\n",
                         base::TRIM_WHITESPACE, base::SPLIT_WANT_NONEMPTY)) {
    if (!bypass_rules.AddRuleFromString(rule)) {
      return base::unexpected(
          ProxySettingsError{kBypassListKey, kBypassListKey, rule});
    }
  }

  std::string servers;
  ProxyConfigDictionary::EncodeAndAppendProxyServer("http", resolved.http,
                                                    &servers);
  ProxyConfigDictionary::EncodeAndAppendProxyServer("https", https, &servers);
  ProxyConfigDictionary::EncodeAndAppendProxyServer("socks", resolved.socks,
                                                    &servers);
  resolved.config = ProxyConfigDictionary::CreateFixedServers(
      servers, bypass_rules.ToString());
  return resolved;
}

}  // namespace phantom_proxy
