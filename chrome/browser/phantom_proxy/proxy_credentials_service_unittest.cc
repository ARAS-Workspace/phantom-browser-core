// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/phantom_proxy/proxy_credentials_service.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/json/json_writer.h"
#include "base/test/task_environment.h"
#include "base/test/test_future.h"
#include "build/build_config.h"
#include "components/os_crypt/async/browser/os_crypt_async.h"
#include "components/os_crypt/async/browser/test_utils.h"
#include "components/prefs/testing_pref_service.h"
#include "net/base/auth.h"
#include "net/base/proxy_server.h"
#include "net/base/proxy_string_util.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"
#include "url/scheme_host_port.h"

#if BUILDFLAG(IS_LINUX)
#include "components/os_crypt/async/browser/posix_key_provider.h"
#endif

namespace phantom_proxy {

namespace {

constexpr char kPref[] = "phantom.proxy_credentials";

net::ProxyServer Server(std::string_view uri) {
  return net::ProxyUriToProxyServer(uri, net::ProxyServer::SCHEME_HTTP);
}

class ProxyCredentialsServiceTest : public testing::Test {
 public:
  ProxyCredentialsServiceTest() {
    ProxyCredentialsService::RegisterProfilePrefs(prefs_.registry());
  }

  std::unique_ptr<ProxyCredentialsService> CreateService() {
    return std::make_unique<ProxyCredentialsService>(
        &prefs_, os_crypt_async_.get(),
        base::BindRepeating(&ProxyCredentialsServiceTest::Apply,
                            base::Unretained(this)));
  }

  bool Set(ProxyCredentialsService& service,
           const net::ProxyServer& server,
           const net::AuthCredentials& credentials) {
    base::test::TestFuture<bool> future;
    service.Set(server, credentials, future.GetCallback());
    return future.Get();
  }

  std::string StoredPref() {
    return base::WriteJson(prefs_.GetDict(kPref)).value();
  }

 protected:
  void Apply(const std::vector<net::ProxyServer>& changed,
             base::OnceClosure done) {
    applied_.push_back(changed);
    if (hold_apply_) {
      pending_apply_ = std::move(done);
    } else {
      std::move(done).Run();
    }
  }

  base::test::TaskEnvironment task_environment_;
  TestingPrefServiceSimple prefs_;
  std::unique_ptr<os_crypt_async::OSCryptAsync> os_crypt_async_ =
      os_crypt_async::GetTestOSCryptAsyncForTesting();
  std::vector<std::vector<net::ProxyServer>> applied_;
  bool hold_apply_ = false;
  base::OnceClosure pending_apply_;
};

TEST_F(ProxyCredentialsServiceTest, ReadyWithoutStoredCredentials) {
  auto service = CreateService();
  EXPECT_TRUE(service->is_ready());
  bool called = false;
  service->RunWhenReady(base::BindOnce([](bool* c) { *c = true; }, &called));
  EXPECT_TRUE(called);
  EXPECT_TRUE(applied_.empty());
}

TEST_F(ProxyCredentialsServiceTest, StoredEncryptedAndLoaded) {
  const net::ProxyServer socks = Server("socks5://proxy.test:1080");
  const net::ProxyServer http = Server("http://proxy.test:3128");
  {
    auto service = CreateService();
    EXPECT_TRUE(
        Set(*service, socks, net::AuthCredentials(u"alice", u"s3cret-one")));
    EXPECT_TRUE(
        Set(*service, http, net::AuthCredentials(u"bob", u"s3cret-two")));
    EXPECT_EQ((std::vector<std::vector<net::ProxyServer>>{{socks}, {http}}),
              applied_);
  }
  for (const char* plain : {"alice", "bob", "s3cret"}) {
    EXPECT_EQ(std::string::npos, StoredPref().find(plain)) << plain;
  }

  applied_.clear();
  hold_apply_ = true;
  auto service = CreateService();
  EXPECT_FALSE(service->is_ready());
  base::test::TestFuture<void> ready;
  service->RunWhenReady(ready.GetCallback());
  task_environment_.RunUntilIdle();

  // It is ready when the network contexts have the credentials.
  ASSERT_EQ(1u, applied_.size());
  EXPECT_EQ(2u, applied_[0].size());
  EXPECT_FALSE(service->is_ready());
  EXPECT_FALSE(ready.IsReady());
  std::move(pending_apply_).Run();
  EXPECT_TRUE(ready.Wait());
  EXPECT_TRUE(service->is_ready());

  auto socks5 = service->GetForSocks5Proxies();
  ASSERT_EQ(1u, socks5.size());
  EXPECT_EQ(socks.host_port_pair(), socks5[0].first);
  EXPECT_TRUE(
      socks5[0].second.Equals(net::AuthCredentials(u"alice", u"s3cret-one")));
  EXPECT_TRUE(service->entries().at(http).encrypted);
}

TEST_F(ProxyCredentialsServiceTest, HttpProxyLookup) {
  auto service = CreateService();
  Set(*service, Server("http://proxy.test:3128"),
      net::AuthCredentials(u"http", u"1"));
  Set(*service, Server("https://proxy.test:443"),
      net::AuthCredentials(u"https", u"2"));
  Set(*service, Server("socks5://proxy.test:1080"),
      net::AuthCredentials(u"socks", u"3"));

  const struct {
    const char* challenger;
    std::optional<std::u16string> username;
  } kTests[] = {
      {"http://proxy.test:3128", u"http"},
      {"https://proxy.test", u"https"},
      {"http://proxy.test:443", std::nullopt},
      {"http://proxy.test:1080", std::nullopt},
      {"http://other.test:3128", std::nullopt},
  };
  for (const auto& test : kTests) {
    SCOPED_TRACE(test.challenger);
    auto credentials =
        service->GetForHttpProxy(url::SchemeHostPort(GURL(test.challenger)));
    ASSERT_EQ(test.username.has_value(), credentials.has_value());
    if (credentials) {
      EXPECT_EQ(*test.username, credentials->username());
    }
  }
}

TEST_F(ProxyCredentialsServiceTest, Remove) {
  const net::ProxyServer socks = Server("socks5://proxy.test:1080");
  auto service = CreateService();
  Set(*service, socks, net::AuthCredentials(u"alice", u"s3cret"));
  applied_.clear();

  base::test::TestFuture<void> removed;
  service->Remove(socks, removed.GetCallback());
  EXPECT_TRUE(removed.Wait());
  EXPECT_TRUE(service->entries().empty());
  EXPECT_TRUE(service->GetForSocks5Proxies().empty());
  EXPECT_EQ((std::vector<std::vector<net::ProxyServer>>{{socks}}), applied_);
  EXPECT_EQ("{}", StoredPref());

  // There is nothing to hand out for a proxy without credentials.
  base::test::TestFuture<void> removed_again;
  service->Remove(socks, removed_again.GetCallback());
  EXPECT_TRUE(removed_again.Wait());
  EXPECT_EQ(1u, applied_.size());
}

// Without a key of the system the credentials work in this session and are not
// written to the disk.
TEST_F(ProxyCredentialsServiceTest, MemoryOnlyWithoutSystemKey) {
  std::vector<std::pair<os_crypt_async::OSCryptAsync::Precedence,
                        std::unique_ptr<os_crypt_async::KeyProvider>>>
      providers;
#if BUILDFLAG(IS_LINUX)
  providers.emplace_back(/*precedence=*/5u,
                         std::make_unique<os_crypt_async::PosixKeyProvider>());
#endif
  os_crypt_async_ =
      std::make_unique<os_crypt_async::OSCryptAsync>(std::move(providers));

  const net::ProxyServer socks = Server("socks5://proxy.test:1080");
  auto service = CreateService();
  EXPECT_FALSE(Set(*service, socks, net::AuthCredentials(u"alice", u"pass")));
  EXPECT_EQ(1u, service->GetForSocks5Proxies().size());
  EXPECT_FALSE(service->entries().at(socks).encrypted);
  EXPECT_EQ("{}", StoredPref());
}

// An entry that cannot be read does not keep the proxy settings waiting.
TEST_F(ProxyCredentialsServiceTest, UnreadableEntries) {
  prefs_.SetDict(kPref, base::DictValue()
                            .Set("socks5://proxy.test:1080", "not base64")
                            .Set("http://proxy.test:3128", "AAAA")
                            .Set("nonsense://", 7));
  auto service = CreateService();
  EXPECT_FALSE(service->is_ready());
  base::test::TestFuture<void> ready;
  service->RunWhenReady(ready.GetCallback());
  EXPECT_TRUE(ready.Wait());
  EXPECT_TRUE(service->entries().empty());
  EXPECT_TRUE(applied_.empty());
}

TEST_F(ProxyCredentialsServiceTest, IsValid) {
  const net::AuthCredentials credentials(u"user", u"pass");
  EXPECT_TRUE(
      ProxyCredentialsService::IsValid(Server("http://p:1"), credentials));
  EXPECT_TRUE(
      ProxyCredentialsService::IsValid(Server("https://p:1"), credentials));
  EXPECT_TRUE(
      ProxyCredentialsService::IsValid(Server("socks5://p:1"), credentials));
  EXPECT_TRUE(ProxyCredentialsService::IsValid(
      Server("socks5://p:1"), net::AuthCredentials(u"user", u"")));
  EXPECT_FALSE(
      ProxyCredentialsService::IsValid(Server("socks4://p:1"), credentials));
  EXPECT_FALSE(
      ProxyCredentialsService::IsValid(net::ProxyServer(), credentials));
  EXPECT_FALSE(ProxyCredentialsService::IsValid(
      Server("http://p:1"), net::AuthCredentials(u"", u"pass")));

  // The limit of RFC 1929 counts bytes. HTTP has none.
  const std::u16string long_password(128, u'\u00e4');
  EXPECT_FALSE(ProxyCredentialsService::IsValid(
      Server("socks5://p:1"), net::AuthCredentials(u"user", long_password)));
  EXPECT_TRUE(ProxyCredentialsService::IsValid(
      Server("http://p:1"), net::AuthCredentials(u"user", long_password)));
}

}  // namespace

}  // namespace phantom_proxy
