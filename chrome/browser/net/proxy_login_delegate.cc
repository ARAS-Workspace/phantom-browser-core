// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/net/proxy_login_delegate.h"

#include <optional>
#include <utility>

#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/location.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/net/proxy_credentials_service_factory.h"
#include "chrome/browser/net/system_network_context_manager.h"
#include "chrome/browser/phantom_proxy/proxy_credentials_service.h"
#include "net/base/network_anonymization_key.h"
#include "services/network/public/mojom/network_context.mojom.h"

namespace phantom_proxy {

// static
std::unique_ptr<ProxyLoginDelegate> ProxyLoginDelegate::MaybeCreate(
    content::BrowserContext* browser_context,
    const net::AuthChallengeInfo& auth_info,
    bool first_auth_attempt,
    LoginAuthRequiredCallback& callback) {
  if (!auth_info.is_proxy || !first_auth_attempt) {
    return nullptr;
  }
  ProxyCredentialsService* service =
      ProxyCredentialsServiceFactory::GetForBrowserContext(browser_context);
  if (!service) {
    return nullptr;
  }
  std::optional<net::AuthCredentials> credentials =
      service->GetForHttpProxy(auth_info.challenger);
  if (!credentials) {
    return nullptr;
  }
  // The requests of the browser itself use another network context and cannot
  // answer a challenge. This one is for the same proxy, see ProxyHandler.
  if (SystemNetworkContextManager* system =
          g_browser_process->system_network_context_manager()) {
    system->GetContext()->AddAuthCacheEntry(auth_info,
                                            net::NetworkAnonymizationKey(),
                                            *credentials, base::DoNothing());
  }
  return std::make_unique<ProxyLoginDelegate>(*credentials,
                                              std::move(callback));
}

ProxyLoginDelegate::ProxyLoginDelegate(const net::AuthCredentials& credentials,
                                       LoginAuthRequiredCallback callback)
    : callback_(std::move(callback)) {
  // The caller gets this object before the answer.
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&ProxyLoginDelegate::Answer,
                                weak_factory_.GetWeakPtr(), credentials));
}

ProxyLoginDelegate::~ProxyLoginDelegate() = default;

void ProxyLoginDelegate::Answer(const net::AuthCredentials& credentials) {
  // This can delete `this`.
  std::move(callback_).Run(credentials);
}

}  // namespace phantom_proxy
