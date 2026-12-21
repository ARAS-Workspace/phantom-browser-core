// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/phantom_proxy/proxy_credentials_service.h"

#include <utility>

#include "base/base64.h"
#include "base/containers/map_util.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/strings/utf_string_conversions.h"
#include "base/values.h"
#include "build/build_config.h"
#include "components/os_crypt/async/browser/os_crypt_async.h"
#include "components/os_crypt/async/common/encryptor.h"
#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"
#include "components/prefs/scoped_user_pref_update.h"
#include "net/base/proxy_string_util.h"
#include "url/scheme_host_port.h"
#include "url/url_constants.h"

namespace phantom_proxy {

namespace {

// {proxy URI: base64 of the encrypted [username, password]}
constexpr char kCredentialsPref[] = "phantom.proxy_credentials";

// RFC 1929 gives the length one byte.
constexpr size_t kMaxSocks5CredentialLength = 255;

// Returns the base64 of the encrypted credentials, or an empty string if they
// cannot be encrypted with a key of the system.
std::string Encrypt(const os_crypt_async::Encryptor& encryptor,
                    const net::AuthCredentials& credentials) {
  std::optional<std::string> json =
      base::WriteJson(base::ListValue()
                          .Append(base::UTF16ToUTF8(credentials.username()))
                          .Append(base::UTF16ToUTF8(credentials.password())));
  std::string encrypted;
  if (!json || !encryptor.IsEncryptionAvailable() ||
      !encryptor.EncryptString(*json, &encrypted)) {
    return std::string();
  }
#if BUILDFLAG(IS_LINUX)
  // The tag of PosixKeyProvider, the fallback without a keyring. Its key is a
  // constant (components/os_crypt/async/browser/posix_key_provider.cc).
  if (encrypted.starts_with("v10")) {
    return std::string();
  }
#endif
  return base::Base64Encode(encrypted);
}

std::optional<net::AuthCredentials> Decrypt(
    const os_crypt_async::Encryptor& encryptor,
    const std::string& data) {
  std::string encrypted;
  std::string json;
  if (!base::Base64Decode(data, &encrypted) ||
      !encryptor.DecryptString(encrypted, &json)) {
    return std::nullopt;
  }
  std::optional<base::ListValue> list =
      base::JSONReader::ReadList(json, base::JSON_PARSE_RFC);
  if (!list || list->size() != 2 || !(*list)[0].is_string() ||
      !(*list)[1].is_string()) {
    return std::nullopt;
  }
  return net::AuthCredentials(base::UTF8ToUTF16((*list)[0].GetString()),
                              base::UTF8ToUTF16((*list)[1].GetString()));
}

}  // namespace

// static
void ProxyCredentialsService::RegisterProfilePrefs(
    PrefRegistrySimple* registry) {
  registry->RegisterDictionaryPref(kCredentialsPref);
}

ProxyCredentialsService::ProxyCredentialsService(
    PrefService* prefs,
    os_crypt_async::OSCryptAsync* os_crypt_async,
    ApplyCallback apply)
    : prefs_(prefs), os_crypt_async_(os_crypt_async), apply_(std::move(apply)) {
  if (prefs_->GetDict(kCredentialsPref).empty()) {
    ready_ = true;
    return;
  }
  os_crypt_async_->GetInstance(
      base::BindOnce(&ProxyCredentialsService::OnEncryptorForLoad,
                     weak_factory_.GetWeakPtr()));
}

ProxyCredentialsService::~ProxyCredentialsService() = default;

// static
bool ProxyCredentialsService::IsValid(const net::ProxyServer& server,
                                      const net::AuthCredentials& credentials) {
  if (credentials.username().empty()) {
    return false;
  }
  switch (server.scheme()) {
    case net::ProxyServer::SCHEME_HTTP:
    case net::ProxyServer::SCHEME_HTTPS:
      return true;
    case net::ProxyServer::SCHEME_SOCKS5:
      return base::UTF16ToUTF8(credentials.username()).size() <=
                 kMaxSocks5CredentialLength &&
             base::UTF16ToUTF8(credentials.password()).size() <=
                 kMaxSocks5CredentialLength;
    case net::ProxyServer::SCHEME_INVALID:
    case net::ProxyServer::SCHEME_SOCKS4:
    case net::ProxyServer::SCHEME_QUIC:
      return false;
  }
}

void ProxyCredentialsService::RunWhenReady(base::OnceClosure callback) {
  if (ready_) {
    std::move(callback).Run();
    return;
  }
  ready_subscriptions_.push_back(ready_callbacks_.Add(std::move(callback)));
}

void ProxyCredentialsService::Set(
    const net::ProxyServer& server,
    const net::AuthCredentials& credentials,
    base::OnceCallback<void(bool encrypted)> callback) {
  CHECK(IsValid(server, credentials));
  os_crypt_async_->GetInstance(base::BindOnce(
      &ProxyCredentialsService::OnEncryptorForSet, weak_factory_.GetWeakPtr(),
      server, credentials, std::move(callback)));
}

void ProxyCredentialsService::OnEncryptorForSet(
    const net::ProxyServer& server,
    const net::AuthCredentials& credentials,
    base::OnceCallback<void(bool encrypted)> callback,
    scoped_refptr<os_crypt_async::Encryptor> encryptor) {
  std::string data = Encrypt(*encryptor, credentials);
  const bool encrypted = !data.empty();
  {
    const std::string uri = net::ProxyServerToProxyUri(server);
    ScopedDictPrefUpdate update(prefs_, kCredentialsPref);
    if (encrypted) {
      update->Set(uri, std::move(data));
    } else {
      update->Remove(uri);
    }
  }
  entries_.insert_or_assign(server, Entry{credentials, encrypted});
  Apply({server}, base::BindOnce(std::move(callback), encrypted));
}

void ProxyCredentialsService::Remove(const net::ProxyServer& server,
                                     base::OnceClosure callback) {
  ScopedDictPrefUpdate(prefs_, kCredentialsPref)
      ->Remove(net::ProxyServerToProxyUri(server));
  if (!entries_.erase(server)) {
    std::move(callback).Run();
    return;
  }
  Apply({server}, std::move(callback));
}

std::optional<net::AuthCredentials> ProxyCredentialsService::GetForHttpProxy(
    const url::SchemeHostPort& challenger) const {
  const bool is_https = challenger.scheme() == url::kHttpsScheme;
  if (!is_https && challenger.scheme() != url::kHttpScheme) {
    return std::nullopt;
  }
  const Entry* entry = base::FindOrNull(
      entries_,
      net::ProxyServer(is_https ? net::ProxyServer::SCHEME_HTTPS
                                : net::ProxyServer::SCHEME_HTTP,
                       net::HostPortPair::FromSchemeHostPort(challenger)));
  if (!entry) {
    return std::nullopt;
  }
  return entry->credentials;
}

std::vector<std::pair<net::HostPortPair, net::AuthCredentials>>
ProxyCredentialsService::GetForSocks5Proxies() const {
  std::vector<std::pair<net::HostPortPair, net::AuthCredentials>> result;
  for (const auto& [server, entry] : entries_) {
    if (server.scheme() == net::ProxyServer::SCHEME_SOCKS5) {
      result.emplace_back(server.host_port_pair(), entry.credentials);
    }
  }
  return result;
}

void ProxyCredentialsService::Shutdown() {
  weak_factory_.InvalidateWeakPtrs();
  apply_.Reset();
  os_crypt_async_ = nullptr;
  prefs_ = nullptr;
}

void ProxyCredentialsService::OnEncryptorForLoad(
    scoped_refptr<os_crypt_async::Encryptor> encryptor) {
  std::vector<net::ProxyServer> loaded;
  for (const auto [uri, data] : prefs_->GetDict(kCredentialsPref)) {
    const net::ProxyServer server =
        net::ProxyUriToProxyServer(uri, net::ProxyServer::SCHEME_HTTP);
    std::optional<net::AuthCredentials> credentials =
        data.is_string() ? Decrypt(*encryptor, data.GetString()) : std::nullopt;
    // An entry that was set while this load was pending is newer.
    if (credentials && IsValid(server, *credentials) &&
        entries_.try_emplace(server, *credentials, /*encrypted=*/true).second) {
      loaded.push_back(server);
    }
  }
  Apply(loaded, base::BindOnce(&ProxyCredentialsService::BecomeReady,
                               weak_factory_.GetWeakPtr()));
}

void ProxyCredentialsService::BecomeReady() {
  ready_ = true;
  ready_callbacks_.Notify();
  ready_subscriptions_.clear();
}

void ProxyCredentialsService::Apply(
    const std::vector<net::ProxyServer>& changed,
    base::OnceClosure done) {
  if (changed.empty()) {
    std::move(done).Run();
    return;
  }
  apply_.Run(changed, std::move(done));
}

}  // namespace phantom_proxy
