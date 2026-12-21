// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/net/proxy_config_monitor.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/values.h"
#include "chrome/browser/net/proxy_credentials_service_factory.h"
#include "chrome/browser/phantom_proxy/proxy_credentials_service.h"
#include "chrome/test/base/testing_profile.h"
#include "components/os_crypt/async/browser/os_crypt_async.h"
#include "components/os_crypt/async/browser/test_utils.h"
#include "components/proxy_config/proxy_config_dictionary.h"
#include "components/proxy_config/proxy_config_pref_names.h"
#include "components/sync_preferences/testing_pref_service_syncable.h"
#include "content/public/test/browser_task_environment.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "net/proxy_resolution/proxy_config_with_annotation.h"
#include "services/network/public/mojom/network_context.mojom.h"
#include "services/network/public/mojom/proxy_config_with_annotation.mojom.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace {

class FakeProxyConfigClient : public network::mojom::ProxyConfigClient {
 public:
  explicit FakeProxyConfigClient(
      mojo::PendingReceiver<network::mojom::ProxyConfigClient> receiver)
      : receiver_(this, std::move(receiver)) {}

  // network::mojom::ProxyConfigClient:
  void OnProxyConfigUpdated(
      const net::ProxyConfigWithAnnotation& config) override {
    configs_.push_back(config.value().ToValue().DebugString());
  }
  void FlushProxyConfig(FlushProxyConfigCallback callback) override {
    std::move(callback).Run();
  }

  const std::vector<std::string>& configs() const { return configs_; }

 private:
  std::vector<std::string> configs_;
  mojo::Receiver<network::mojom::ProxyConfigClient> receiver_;
};

class ProxyConfigMonitorTest : public testing::Test {
 public:
  ProxyConfigMonitorTest() {
    phantom_proxy::ProxyCredentialsServiceFactory::GetInstance()
        ->SetTestingFactory(
            &profile_,
            base::BindRepeating(&ProxyConfigMonitorTest::CreateService,
                                base::Unretained(this)));
    SetProxy("socks5://one.test:1080");
  }

  void SetProxy(const std::string& server) {
    profile_.GetTestingPrefService()->SetUserPref(
        proxy_config::prefs::kProxy,
        ProxyConfigDictionary::CreateFixedServers(server, std::string()));
  }

 protected:
  std::unique_ptr<KeyedService> CreateService(content::BrowserContext*) {
    return std::make_unique<phantom_proxy::ProxyCredentialsService>(
        profile_.GetPrefs(), os_crypt_async_.get(),
        base::BindRepeating(
            [](const std::vector<net::ProxyServer>&, base::OnceClosure done) {
              std::move(done).Run();
            }));
  }

  content::BrowserTaskEnvironment task_environment_;
  std::unique_ptr<os_crypt_async::OSCryptAsync> os_crypt_async_ =
      os_crypt_async::GetTestOSCryptAsyncForTesting();
  TestingProfile profile_;
};

TEST_F(ProxyConfigMonitorTest, NoWaitWithoutStoredCredentials) {
  ProxyConfigMonitor monitor(&profile_);
  auto params = network::mojom::NetworkContextParams::New();
  monitor.AddToNetworkContextParams(params.get());
  EXPECT_TRUE(params->initial_proxy_config);
}

// A network context that is created while the credentials are loading gets no
// proxy settings, which makes it hold its requests back. It gets them, with the
// latest change, when the credentials are there.
TEST_F(ProxyConfigMonitorTest, WaitsForStoredCredentials) {
  profile_.GetTestingPrefService()->SetUserPref(
      "phantom.proxy_credentials",
      base::DictValue().Set("socks5://one.test:1080", "AAAA"));
  ProxyConfigMonitor monitor(&profile_);
  auto params = network::mojom::NetworkContextParams::New();
  monitor.AddToNetworkContextParams(params.get());
  EXPECT_FALSE(params->initial_proxy_config);
  FakeProxyConfigClient client(std::move(params->proxy_config_client_receiver));
  SetProxy("socks5://two.test:1080");
  monitor.FlushForTesting();
  EXPECT_TRUE(client.configs().empty());

  task_environment_.RunUntilIdle();
  ASSERT_EQ(1u, client.configs().size());
  EXPECT_NE(std::string::npos, client.configs()[0].find("two.test:1080"))
      << client.configs()[0];

  // A network context that is created later has them from the start.
  auto later_params = network::mojom::NetworkContextParams::New();
  monitor.AddToNetworkContextParams(later_params.get());
  EXPECT_TRUE(later_params->initial_proxy_config);
}

}  // namespace
