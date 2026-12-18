// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/settings/proxy_handler.h"

#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "base/barrier_closure.h"
#include "base/containers/map_util.h"
#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/net/proxy_credentials_service_factory.h"
#include "chrome/browser/phantom_proxy/proxy_credentials_service.h"
#include "chrome/browser/phantom_proxy/proxy_settings.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/common/pref_names.h"
#include "components/prefs/pref_service.h"
#include "components/proxy_config/proxy_config_dictionary.h"
#include "components/proxy_config/proxy_config_pref_names.h"
#include "content/public/browser/web_ui.h"
#include "net/base/auth.h"
#include "net/base/proxy_server.h"
#include "third_party/blink/public/common/peerconnection/webrtc_ip_handling_policy.h"

namespace settings {

namespace {

using phantom_proxy::ProxyCredentialsService;
using phantom_proxy::ProxySettings;

constexpr char kUsernameKey[] = "username";
// In: the new password; absent if the user did not touch the field.
constexpr char kPasswordKey[] = "password";
// Out: whether there is a stored password.
constexpr char kHasPasswordKey[] = "hasPassword";
// Out: false if the password ends with the session.
constexpr char kPasswordKeptKey[] = "passwordKept";
constexpr char kProtectWebRtcKey[] = "protectWebRtc";

base::DictValue ErrorValue(std::string_view field,
                           std::string_view code,
                           std::string_view detail = {}) {
  return base::DictValue()
      .Set("field", field)
      .Set("code", code)
      .Set("detail", detail);
}

// Adds what is stored for `server` to its fields.
void AddCredentials(const ProxyCredentialsService* service,
                    const net::ProxyServer& server,
                    base::DictValue& fields) {
  const ProxyCredentialsService::Entry* entry =
      service && server.is_valid()
          ? base::FindOrNull(service->entries(), server)
          : nullptr;
  fields.Set(kUsernameKey,
             entry ? base::UTF16ToUTF8(entry->credentials.username()) : "");
  fields.Set(kHasPasswordKey, entry && !entry->credentials.password().empty());
  fields.Set(kPasswordKeptKey, !entry || entry->encrypted);
}

}  // namespace

ProxyHandler::ProxyHandler(Profile* profile) : profile_(profile) {}

ProxyHandler::~ProxyHandler() = default;

void ProxyHandler::RegisterMessages() {
  web_ui()->RegisterMessageCallback(
      "getProxySettings",
      base::BindRepeating(&ProxyHandler::HandleGetProxySettings,
                          base::Unretained(this)));
  web_ui()->RegisterMessageCallback(
      "setProxySettings",
      base::BindRepeating(&ProxyHandler::HandleSetProxySettings,
                          base::Unretained(this)));
}

void ProxyHandler::OnJavascriptDisallowed() {
  weak_factory_.InvalidateWeakPtrs();
}

void ProxyHandler::HandleGetProxySettings(const base::ListValue& args) {
  AllowJavascript();
  const PrefService* prefs = profile_->GetPrefs();
  ProxySettings settings = ProxySettings::FromDict(
      prefs->GetDict(phantom_proxy::kProxySettingsPref));

  // The mode that is in effect wins over the stored fields. An extension or the
  // command line can control the pref; the dialog shows the user's own value.
  settings.mode = ProxyPrefs::MODE_SYSTEM;
  if (const base::Value* config =
          prefs->GetUserPrefValue(proxy_config::prefs::kProxy);
      config && config->is_dict()) {
    ProxyConfigDictionary(config->GetDict().Clone()).GetMode(&settings.mode);
  }

  const ProxyCredentialsService* service =
      phantom_proxy::ProxyCredentialsServiceFactory::GetForBrowserContext(
          profile_);
  base::DictValue fields = settings.ToDict();
  AddCredentials(service, phantom_proxy::HttpServer(settings),
                 *fields.EnsureDict("http"));
  AddCredentials(service, phantom_proxy::HttpsServer(settings),
                 *fields.EnsureDict("https"));
  AddCredentials(service, phantom_proxy::SocksServer(settings),
                 *fields.EnsureDict("socks"));
  fields.Set(kProtectWebRtcKey,
             prefs->GetString(prefs::kWebRTCIPHandlingPolicy) ==
                 blink::kWebRTCIPHandlingDisableNonProxiedUdp);
  ResolveJavascriptCallback(args[0], fields);
}

void ProxyHandler::HandleSetProxySettings(const base::ListValue& args) {
  AllowJavascript();
  const std::string& callback_id = args[0].GetString();
  const base::DictValue& fields = args[1].GetDict();
  const ProxySettings settings = ProxySettings::FromDict(fields);

  auto resolved = phantom_proxy::ResolveProxySettings(settings);
  if (!resolved.has_value()) {
    const phantom_proxy::ProxySettingsError& error = resolved.error();
    ResolveJavascriptCallback(
        args[0], ErrorValue(error.field, error.code, error.detail));
    return;
  }

  ProxyCredentialsService* service =
      phantom_proxy::ProxyCredentialsServiceFactory::GetForBrowserContext(
          profile_);

  // The credentials of a manual setup. They are left alone in the other modes,
  // so the setup works again when the user returns to it.
  std::map<net::ProxyServer, net::AuthCredentials> changed;
  std::vector<net::ProxyServer> removed;
  if (service && settings.mode == ProxyPrefs::MODE_FIXED_SERVERS) {
    std::map<net::ProxyServer, net::AuthCredentials> used;
    const std::pair<const char*, net::ProxyServer> kServers[] = {
        {"http", resolved->http},
        {"https", resolved->https},
        {"socks", resolved->socks}};
    for (const auto& [field, server] : kServers) {
      const base::DictValue* dict = fields.FindDict(field);
      const std::string* username =
          dict ? dict->FindString(kUsernameKey) : nullptr;
      if (!server.is_valid() || !username || username->empty() ||
          server.scheme() == net::ProxyServer::SCHEME_SOCKS4) {
        continue;
      }
      const ProxyCredentialsService::Entry* stored =
          base::FindOrNull(service->entries(), server);
      const std::string* password = dict->FindString(kPasswordKey);
      net::AuthCredentials credentials(
          base::UTF8ToUTF16(*username),
          password
              ? base::UTF8ToUTF16(*password)
              : (stored ? stored->credentials.password() : std::u16string()));
      if (!ProxyCredentialsService::IsValid(server, credentials)) {
        ResolveJavascriptCallback(args[0], ErrorValue(field, "credentials"));
        return;
      }
      used.insert_or_assign(server, credentials);
      if (!stored || !stored->credentials.Equals(credentials)) {
        changed.insert_or_assign(server, credentials);
      }
    }
    for (const auto& [server, entry] : service->entries()) {
      if (!used.contains(server)) {
        removed.push_back(server);
      }
    }
  }

  base::RepeatingClosure barrier = base::BarrierClosure(
      changed.size() + removed.size(),
      base::BindOnce(&ProxyHandler::ApplySettings, weak_factory_.GetWeakPtr(),
                     callback_id, settings.ToDict(),
                     std::move(resolved->config),
                     fields.FindBool(kProtectWebRtcKey).value_or(false)));
  for (const auto& [server, credentials] : changed) {
    service->Set(server, credentials,
                 base::IgnoreArgs<bool>(base::OnceClosure(barrier)));
  }
  for (const net::ProxyServer& server : removed) {
    service->Remove(server, barrier);
  }
}

void ProxyHandler::ApplySettings(const std::string& callback_id,
                                 base::DictValue fields,
                                 base::DictValue config,
                                 bool protect_webrtc) {
  ProxyPrefs::ProxyMode mode = ProxyPrefs::MODE_SYSTEM;
  ProxyConfigDictionary(config.Clone()).GetMode(&mode);

  PrefService* prefs = profile_->GetPrefs();
  prefs->SetDict(phantom_proxy::kProxySettingsPref, std::move(fields));

  // Without a proxy of the user, WebRTC works as the web expects it.
  if (protect_webrtc && (mode == ProxyPrefs::MODE_FIXED_SERVERS ||
                         mode == ProxyPrefs::MODE_PAC_SCRIPT)) {
    prefs->SetString(prefs::kWebRTCIPHandlingPolicy,
                     blink::kWebRTCIPHandlingDisableNonProxiedUdp);
  } else {
    prefs->ClearPref(prefs::kWebRTCIPHandlingPolicy);
  }

  // The requests of the browser itself, such as component updates, belong to no
  // profile. They read the pref from the local state.
  for (PrefService* target : {prefs, g_browser_process->local_state()}) {
    if (mode == ProxyPrefs::MODE_SYSTEM) {
      target->ClearPref(proxy_config::prefs::kProxy);
    } else {
      target->SetDict(proxy_config::prefs::kProxy, config.Clone());
    }
  }
  ResolveJavascriptCallback(base::Value(callback_id), base::DictValue());
}

}  // namespace settings
