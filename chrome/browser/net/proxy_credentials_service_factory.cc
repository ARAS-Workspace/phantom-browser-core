// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/net/proxy_credentials_service_factory.h"

#include <utility>
#include <vector>

#include "base/barrier_closure.h"
#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/time/time.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/net/system_network_context_manager.h"
#include "chrome/browser/phantom_proxy/proxy_credentials_service.h"
#include "chrome/browser/phantom_proxy/proxy_settings.h"
#include "chrome/browser/profiles/profile.h"
#include "components/pref_registry/pref_registry_syncable.h"
#include "content/public/browser/storage_partition.h"
#include "mojo/public/cpp/bindings/callback_helpers.h"
#include "net/base/proxy_server.h"
#include "services/network/public/mojom/clear_data_filter.mojom.h"
#include "services/network/public/mojom/network_context.mojom.h"
#include "url/origin.h"
#include "url/scheme_host_port.h"
#include "url/url_constants.h"

namespace phantom_proxy {

namespace {

// Gives `network_context` the credentials of `changed`, drops what it cached
// for these proxies and ends its connections: an open connection keeps the
// credentials it was opened with.
void ApplyToNetworkContext(
    const std::vector<net::ProxyServer>& changed,
    const std::vector<std::pair<net::HostPortPair, net::AuthCredentials>>&
        socks5_credentials,
    base::RepeatingClosure done,
    network::mojom::NetworkContext* network_context) {
  auto http_proxies = network::mojom::ClearDataFilter::New();
  for (const net::ProxyServer& server : changed) {
    if (server.scheme() == net::ProxyServer::SCHEME_SOCKS5) {
      std::optional<net::AuthCredentials> credentials;
      for (const auto& [proxy, value] : socks5_credentials) {
        if (proxy == server.host_port_pair()) {
          credentials = value;
        }
      }
      network_context->SetSocks5ProxyCredentials(
          server.host_port_pair(), credentials, base::DoNothing());
    } else {
      http_proxies->origins.push_back(url::Origin::Create(
          url::SchemeHostPort(server.scheme() == net::ProxyServer::SCHEME_HTTPS
                                  ? url::kHttpsScheme
                                  : url::kHttpScheme,
                              server.GetHost(), server.GetPort())
              .GetURL()));
    }
  }
  if (!http_proxies->origins.empty()) {
    network_context->ClearHttpAuthCache(base::Time::Min(), base::Time::Max(),
                                        std::move(http_proxies),
                                        base::DoNothing());
  }
  // The calls above use the same pipe, so they are done when this one is.
  network_context->CloseAllConnections(
      mojo::WrapCallbackWithDefaultInvokeIfNotRun(base::OnceClosure(done)));
}

void ApplyToProfile(Profile* profile,
                    const std::vector<net::ProxyServer>& changed,
                    base::OnceClosure done) {
  ProxyCredentialsService* service =
      ProxyCredentialsServiceFactory::GetForBrowserContext(profile);
  const auto socks5_credentials = service->GetForSocks5Proxies();

  std::vector<network::mojom::NetworkContext*> network_contexts;
  auto collect = [&](content::StoragePartition* partition) {
    network_contexts.push_back(partition->GetNetworkContext());
  };
  profile->ForEachLoadedStoragePartition(collect);
  for (Profile* otr_profile : profile->GetAllOffTheRecordProfiles()) {
    otr_profile->ForEachLoadedStoragePartition(collect);
  }

  // The requests of the browser itself, such as component updates. The settings
  // page gives this network context the same proxy.
  if (SystemNetworkContextManager* system =
          g_browser_process->system_network_context_manager()) {
    network_contexts.push_back(system->GetContext());
  }

  base::RepeatingClosure barrier =
      base::BarrierClosure(network_contexts.size(), std::move(done));
  for (network::mojom::NetworkContext* network_context : network_contexts) {
    ApplyToNetworkContext(changed, socks5_credentials, barrier,
                          network_context);
  }
}

}  // namespace

// static
ProxyCredentialsService* ProxyCredentialsServiceFactory::GetForBrowserContext(
    content::BrowserContext* context) {
  return static_cast<ProxyCredentialsService*>(
      GetInstance()->GetServiceForBrowserContext(context, /*create=*/true));
}

// static
ProxyCredentialsServiceFactory* ProxyCredentialsServiceFactory::GetInstance() {
  static base::NoDestructor<ProxyCredentialsServiceFactory> instance;
  return instance.get();
}

ProxyCredentialsServiceFactory::ProxyCredentialsServiceFactory()
    : ProfileKeyedServiceFactory(
          "PhantomProxyCredentialsService",
          ProfileSelections::Builder()
              .WithRegular(ProfileSelection::kRedirectedToOriginal)
              .WithGuest(ProfileSelection::kRedirectedToOriginal)
              .Build()) {}

ProxyCredentialsServiceFactory::~ProxyCredentialsServiceFactory() = default;

void ProxyCredentialsServiceFactory::RegisterProfilePrefs(
    user_prefs::PrefRegistrySyncable* registry) {
  ProxyCredentialsService::RegisterProfilePrefs(registry);
  ProxySettings::RegisterProfilePrefs(registry);
}

std::unique_ptr<KeyedService>
ProxyCredentialsServiceFactory::BuildServiceInstanceForBrowserContext(
    content::BrowserContext* context) const {
  Profile* profile = Profile::FromBrowserContext(context);
  return std::make_unique<ProxyCredentialsService>(
      profile->GetPrefs(), g_browser_process->os_crypt_async(),
      base::BindRepeating(&ApplyToProfile, base::Unretained(profile)));
}

bool ProxyCredentialsServiceFactory::ServiceIsNULLWhileTesting() const {
  return true;
}

}  // namespace phantom_proxy
