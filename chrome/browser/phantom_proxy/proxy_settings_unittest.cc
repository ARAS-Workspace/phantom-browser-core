// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/phantom_proxy/proxy_settings.h"

#include <string>

#include "base/test/values_test_util.h"
#include "components/proxy_config/proxy_config_dictionary.h"
#include "net/proxy_resolution/proxy_config.h"
#include "net/proxy_resolution/proxy_info.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"

namespace phantom_proxy {

namespace {

ProxySettings Manual() {
  ProxySettings settings;
  settings.mode = ProxyPrefs::MODE_FIXED_SERVERS;
  return settings;
}

std::string Error(const ProxySettings& settings) {
  auto resolved = ResolveProxySettings(settings);
  return resolved.has_value()
             ? "ok"
             : resolved.error().field + "/" + resolved.error().code + "/" +
                   resolved.error().detail;
}

// The proxy that the network stack picks for `url` with these settings.
std::string ProxyFor(const ProxySettings& settings, const char* url) {
  auto resolved = ResolveProxySettings(settings);
  if (!resolved.has_value()) {
    return "error";
  }
  ProxyConfigDictionary config(std::move(resolved->config));
  std::string servers;
  std::string bypass_list;
  EXPECT_TRUE(config.GetProxyServer(&servers));
  // There is no list if the field is empty.
  config.GetBypassList(&bypass_list);
  net::ProxyConfig::ProxyRules rules;
  rules.ParseFromString(servers);
  rules.bypass_rules.ParseFromString(bypass_list);
  net::ProxyInfo info;
  rules.Apply(GURL(url), &info);
  return info.ToDebugString();
}

TEST(ProxySettingsTest, SimpleModes) {
  ProxySettings settings;
  EXPECT_EQ(ProxyConfigDictionary::CreateSystem(),
            ResolveProxySettings(settings)->config);
  settings.mode = ProxyPrefs::MODE_DIRECT;
  EXPECT_EQ(ProxyConfigDictionary::CreateDirect(),
            ResolveProxySettings(settings)->config);
  settings.mode = ProxyPrefs::MODE_AUTO_DETECT;
  EXPECT_EQ(ProxyConfigDictionary::CreateAutoDetect(),
            ResolveProxySettings(settings)->config);

  // A field that the mode does not use is not checked.
  settings.http = {"not a host", 0};
  EXPECT_EQ("ok", Error(settings));
}

TEST(ProxySettingsTest, PacScript) {
  ProxySettings settings;
  settings.mode = ProxyPrefs::MODE_PAC_SCRIPT;
  settings.pac_url = "https://wpad.test/proxy.pac";
  auto resolved = ResolveProxySettings(settings);
  ASSERT_TRUE(resolved.has_value());
  ProxyConfigDictionary config(std::move(resolved->config));
  bool mandatory = false;
  EXPECT_TRUE(config.GetPacMandatory(&mandatory));
  EXPECT_TRUE(mandatory);

  for (const char* url : {"", "wpad.test/proxy.pac", "file:///tmp/proxy.pac",
                          "javascript:1", "https://"}) {
    settings.pac_url = url;
    EXPECT_EQ("pacUrl/pacUrl/", Error(settings)) << url;
  }
}

TEST(ProxySettingsTest, SocksCoversEveryScheme) {
  ProxySettings settings = Manual();
  settings.socks = {"proxy.test", 1080};
  for (const char* url :
       {"http://a.test/", "https://a.test/", "ws://a.test/", "wss://a.test/"}) {
    EXPECT_EQ("SOCKS5 proxy.test:1080", ProxyFor(settings, url)) << url;
  }
  settings.socks_v5 = false;
  EXPECT_EQ("SOCKS proxy.test:1080", ProxyFor(settings, "https://a.test/"));
}

TEST(ProxySettingsTest, HttpProxies) {
  ProxySettings settings = Manual();
  settings.http = {"one.test", 3128};
  EXPECT_EQ("PROXY one.test:3128", ProxyFor(settings, "http://a.test/"));
  EXPECT_EQ("PROXY one.test:3128", ProxyFor(settings, "https://a.test/"));

  // The HTTPS field does not count while the HTTP proxy is shared.
  settings.https = {"https://two.test", 443};
  EXPECT_EQ("PROXY one.test:3128", ProxyFor(settings, "https://a.test/"));
  EXPECT_FALSE(HttpsServer(settings).is_valid());
  settings.share_http = false;
  EXPECT_EQ("PROXY one.test:3128", ProxyFor(settings, "http://a.test/"));
  EXPECT_EQ("HTTPS two.test:443", ProxyFor(settings, "https://a.test/"));
  EXPECT_TRUE(HttpsServer(settings).is_https());
}

// A scheme without a proxy would be opened directly.
TEST(ProxySettingsTest, BothSchemesAreCovered) {
  ProxySettings settings = Manual();
  EXPECT_EQ("http/noServer/", Error(settings));
  settings.share_http = false;
  settings.http = {"one.test", 3128};
  EXPECT_EQ("https/httpsUncovered/", Error(settings));
  settings.socks = {"three.test", 1080};
  EXPECT_EQ("SOCKS5 three.test:1080", ProxyFor(settings, "https://a.test/"));
  settings.socks = {};
  settings.http = {};
  settings.https = {"two.test", 3128};
  EXPECT_EQ("http/httpUncovered/", Error(settings));
}

TEST(ProxySettingsTest, Servers) {
  const struct {
    ProxySettings::Server server;
    const char* error;
  } kTests[] = {
      {{"proxy.test", 1080}, "ok"},
      {{"192.0.2.1", 1080}, "ok"},
      {{"[2001:db8::1]", 1080}, "ok"},
      {{"2001:db8::1", 1080}, "ok"},
      {{"proxy.test", 65535}, "ok"},
      {{"proxy.test", 0}, "socks/port/"},
      {{"proxy.test", -1}, "socks/port/"},
      {{"proxy.test", 65536}, "socks/port/"},
      {{"proxy.test:1080", 1080}, "socks/host/"},
      {{"user@proxy.test", 1080}, "socks/host/"},
      {{"socks5://proxy.test", 1080}, "socks/host/"},
      {{"https://proxy.test", 1080}, "socks/host/"},
      {{"proxy.test/path", 1080}, "socks/host/"},
      {{"two words", 1080}, "socks/host/"},
  };
  for (const auto& test : kTests) {
    ProxySettings settings = Manual();
    settings.socks = test.server;
    EXPECT_EQ(test.error, Error(settings))
        << test.server.host << " " << test.server.port;
  }
}

TEST(ProxySettingsTest, BypassList) {
  ProxySettings settings = Manual();
  settings.socks = {"proxy.test", 1080};
  settings.bypass_list = ".example.org, intranet\n192.168.1.0/24;*.local";
  for (const char* url :
       {"https://www.example.org/", "http://intranet/", "http://192.168.1.7/",
        "http://printer.local/", "http://localhost/", "http://127.0.0.1/",
        "http://[::1]/"}) {
    EXPECT_EQ("DIRECT", ProxyFor(settings, url)) << url;
  }
  for (const char* url : {"https://example.com/", "http://192.168.2.7/"}) {
    EXPECT_EQ("SOCKS5 proxy.test:1080", ProxyFor(settings, url)) << url;
  }

  settings.bypass_list = "ok.test, 192.168.1.0/99";
  EXPECT_EQ("bypassList/bypassList/192.168.1.0/99", Error(settings));
}

TEST(ProxySettingsTest, DictRoundTrip) {
  ProxySettings settings = Manual();
  settings.http = {"one.test", 3128};
  settings.https = {"two.test", 3129};
  settings.socks = {"three.test", 1080};
  settings.share_http = false;
  settings.socks_v5 = false;
  settings.bypass_list = "a.test";
  settings.pac_url = "https://wpad.test/";
  EXPECT_EQ(settings.ToDict(),
            ProxySettings::FromDict(settings.ToDict()).ToDict());

  // What is missing or has another type falls back.
  EXPECT_EQ(ProxySettings().ToDict(),
            ProxySettings::FromDict(
                base::test::ParseJsonDict(
                    R"({"mode": "nonsense", "http": 7, "shareHttp": "x"})"))
                .ToDict());
}

}  // namespace

}  // namespace phantom_proxy
