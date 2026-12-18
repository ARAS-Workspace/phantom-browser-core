// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_NET_PROXY_CREDENTIALS_SERVICE_FACTORY_H_
#define CHROME_BROWSER_NET_PROXY_CREDENTIALS_SERVICE_FACTORY_H_

#include <memory>

#include "base/no_destructor.h"
#include "chrome/browser/profiles/profile_keyed_service_factory.h"

namespace phantom_proxy {

class ProxyCredentialsService;

class ProxyCredentialsServiceFactory : public ProfileKeyedServiceFactory {
 public:
  // An incognito profile gets the service of its original profile: it uses the
  // proxy settings of that profile too.
  static ProxyCredentialsService* GetForBrowserContext(
      content::BrowserContext* context);
  static ProxyCredentialsServiceFactory* GetInstance();

 private:
  friend base::NoDestructor<ProxyCredentialsServiceFactory>;

  ProxyCredentialsServiceFactory();
  ~ProxyCredentialsServiceFactory() override;

  // ProfileKeyedServiceFactory:
  void RegisterProfilePrefs(
      user_prefs::PrefRegistrySyncable* registry) override;
  std::unique_ptr<KeyedService> BuildServiceInstanceForBrowserContext(
      content::BrowserContext* context) const override;
  bool ServiceIsNULLWhileTesting() const override;
};

}  // namespace phantom_proxy

#endif  // CHROME_BROWSER_NET_PROXY_CREDENTIALS_SERVICE_FACTORY_H_
