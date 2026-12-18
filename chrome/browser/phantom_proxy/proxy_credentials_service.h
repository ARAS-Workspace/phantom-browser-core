// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_PHANTOM_PROXY_PROXY_CREDENTIALS_SERVICE_H_
#define CHROME_BROWSER_PHANTOM_PROXY_PROXY_CREDENTIALS_SERVICE_H_

#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/callback_list.h"
#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/scoped_refptr.h"
#include "base/memory/weak_ptr.h"
#include "components/keyed_service/core/keyed_service.h"
#include "net/base/auth.h"
#include "net/base/host_port_pair.h"
#include "net/base/proxy_server.h"

class PrefRegistrySimple;
class PrefService;

namespace os_crypt_async {
class Encryptor;
class OSCryptAsync;
}  // namespace os_crypt_async

namespace url {
class SchemeHostPort;
}

namespace phantom_proxy {

// Keeps the usernames and passwords of the proxies entered on the settings
// page, and hands them to the network stack. The page does not get a password
// back.
//
// They are encrypted with the key that the browser holds in the keychain of the
// system (cookies use the same one) and stored in a profile pref. On Linux
// without a keyring that key is a constant of the source code, so they stay in
// memory there and end with the session.
class ProxyCredentialsService : public KeyedService {
 public:
  // Gives the network contexts of the profile a change. `changed` are the
  // proxies whose cached credentials and connections are out of date. `done`
  // runs when every network context has it.
  using ApplyCallback =
      base::RepeatingCallback<void(const std::vector<net::ProxyServer>& changed,
                                   base::OnceClosure done)>;

  struct Entry {
    net::AuthCredentials credentials;
    bool encrypted = false;
  };
  using Entries = std::map<net::ProxyServer, Entry>;

  static void RegisterProfilePrefs(PrefRegistrySimple* registry);

  ProxyCredentialsService(PrefService* prefs,
                          os_crypt_async::OSCryptAsync* os_crypt_async,
                          ApplyCallback apply);
  ProxyCredentialsService(const ProxyCredentialsService&) = delete;
  ProxyCredentialsService& operator=(const ProxyCredentialsService&) = delete;
  ~ProxyCredentialsService() override;

  // True if `server` and `credentials` can be used: an HTTP, HTTPS or SOCKS5
  // proxy, and for SOCKS5 a username and a password of at most 255 bytes.
  static bool IsValid(const net::ProxyServer& server,
                      const net::AuthCredentials& credentials);

  // False while stored credentials are being decrypted. The proxy settings of
  // the profile wait for it, see ProxyConfigMonitor.
  bool is_ready() const { return ready_; }

  // Runs `callback` when the service is ready and the network contexts have the
  // credentials; at once if that is the case already.
  void RunWhenReady(base::OnceClosure callback);

  const Entries& entries() const { return entries_; }

  // Stores the credentials for `server`. `callback` gets whether they are
  // stored encrypted; false means that they end with the session.
  void Set(const net::ProxyServer& server,
           const net::AuthCredentials& credentials,
           base::OnceCallback<void(bool encrypted)> callback);

  // Removes the credentials for `server`, if there are any.
  void Remove(const net::ProxyServer& server, base::OnceClosure callback);

  // The credentials for the HTTP or HTTPS proxy `challenger`.
  std::optional<net::AuthCredentials> GetForHttpProxy(
      const url::SchemeHostPort& challenger) const;

  // The credentials of the SOCKS5 proxies.
  std::vector<std::pair<net::HostPortPair, net::AuthCredentials>>
  GetForSocks5Proxies() const;

  // KeyedService:
  void Shutdown() override;

 private:
  void OnEncryptorForLoad(scoped_refptr<os_crypt_async::Encryptor> encryptor);
  void OnEncryptorForSet(const net::ProxyServer& server,
                         const net::AuthCredentials& credentials,
                         base::OnceCallback<void(bool encrypted)> callback,
                         scoped_refptr<os_crypt_async::Encryptor> encryptor);
  void BecomeReady();

  // Hands `changed` to `apply_`.
  void Apply(const std::vector<net::ProxyServer>& changed,
             base::OnceClosure done);

  raw_ptr<PrefService> prefs_;
  raw_ptr<os_crypt_async::OSCryptAsync> os_crypt_async_;
  ApplyCallback apply_;

  bool ready_ = false;
  base::OnceClosureList ready_callbacks_;
  std::vector<base::CallbackListSubscription> ready_subscriptions_;

  Entries entries_;

  base::WeakPtrFactory<ProxyCredentialsService> weak_factory_{this};
};

}  // namespace phantom_proxy

#endif  // CHROME_BROWSER_PHANTOM_PROXY_PROXY_CREDENTIALS_SERVICE_H_
