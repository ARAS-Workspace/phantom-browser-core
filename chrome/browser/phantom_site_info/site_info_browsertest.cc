// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/site_info.h"

#include <memory>
#include <string>

#include "base/functional/bind.h"
#include "base/strings/strcat.h"
#include "base/test/run_until.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/test/base/in_process_browser_test.h"
#include "chrome/test/base/ui_test_utils.h"
#include "components/embedder_support/user_agent_utils.h"
#include "components/language/core/browser/pref_names.h"
#include "components/prefs/pref_service.h"
#include "content/public/test/browser_test.h"
#include "content/public/test/browser_test_utils.h"
#include "net/dns/mock_host_resolver.h"
#include "net/test/embedded_test_server/embedded_test_server.h"
#include "net/test/embedded_test_server/http_request.h"
#include "net/test/embedded_test_server/http_response.h"
#include "url/gurl.h"

namespace {

// The time zone and the locale of a page or a worker.
constexpr char kRead[] = R"(
    const read = () => {
      const options = Intl.DateTimeFormat().resolvedOptions();
      return [options.timeZone, Temporal.Now.timeZoneId(),
              -new Date(2026, 0, 1).getTimezoneOffset(), options.locale,
              (1234.5).toLocaleString()].join(' ');
    };
    const readVersion = async () => (await navigator.userAgentData
        .getHighEntropyValues(['platformVersion'])).platformVersion;
)";

constexpr char kPage[] = R"(
    let worker;
    const ask = (target, question) => new Promise(resolve => {
      const channel = new MessageChannel();
      channel.port1.onmessage = e => resolve(e.data);
      target.postMessage(question, [channel.port2]);
    });
    const askWorker = question =>
        ask(worker ||= new Worker('/worker.js'), question);
    const askSharedWorker = question =>
        ask(new SharedWorker('/worker.js').port, question);
    const askServiceWorker = async question => {
      await navigator.serviceWorker.register('/worker.js');
      return ask((await navigator.serviceWorker.ready).active, question);
    };
)";

constexpr char kWorker[] = R"(
    onmessage = async e => e.ports[0].postMessage(
        await (e.data === 'version' ? readVersion() : read()));
    onconnect = e => e.ports[0].onmessage = onmessage;
)";

std::unique_ptr<net::test_server::HttpResponse> Respond(
    const net::test_server::HttpRequest& request) {
  auto response = std::make_unique<net::test_server::BasicHttpResponse>();
  if (request.relative_url == "/worker.js") {
    response->set_content_type("text/javascript");
    response->set_content(base::StrCat({kRead, kWorker}));
    return response;
  }
  // The page has the version that came with its request.
  const auto version = request.headers.find("sec-ch-ua-platform-version");
  response->set_content_type("text/html");
  response->AddCustomHeader("Accept-CH", "Sec-CH-UA-Platform-Version");
  response->set_content(
      base::StrCat({"<body data-version='",
                    version == request.headers.end() ? "none" : version->second,
                    "'><script>", kRead, kPage, "</script></body>"}));
  return response;
}

constexpr char kNewYorkGerman[] =
    "America/New_York America/New_York -300 de-DE 1.234,5";

}  // namespace

class SiteInfoBrowserTest : public InProcessBrowserTest {
 protected:
  void SetUpOnMainThread() override {
    InProcessBrowserTest::SetUpOnMainThread();
    host_resolver()->AddRule("*", "127.0.0.1");
    embedded_https_test_server().SetSSLConfig(
        net::EmbeddedTestServer::CERT_TEST_NAMES);
    embedded_https_test_server().RegisterRequestHandler(
        base::BindRepeating(&Respond));
    ASSERT_TRUE(embedded_https_test_server().Start());
  }

  PrefService* prefs() { return browser()->GetProfile()->GetPrefs(); }

  void SetNewYorkAndGerman() {
    prefs()->SetString(language::prefs::kAcceptLanguages, "de-DE,en");
    prefs()->SetString(phantom_site_info::kTimeZonePref, "America/New_York");
    prefs()->SetString(phantom_site_info::kFormatLanguagePref,
                       phantom_site_info::kFirstLanguage);
  }

  content::WebContents* web_contents() {
    return browser()->tab_strip_model()->GetActiveWebContents();
  }

  void Navigate(Browser* target, const char* host) {
    ASSERT_TRUE(ui_test_utils::NavigateToURL(
        target, embedded_https_test_server().GetURL(host, "/")));
  }

  // Whether the page gets `value`, which comes from another process.
  bool WaitFor(const content::ToRenderFrameHost& target,
               const std::string& value) {
    return base::test::RunUntil(
        [&] { return content::EvalJs(target, "read()") == value; });
  }

  // The offset of document.lastModified, which is the time of now here.
  content::EvalJsResult LastModifiedOffset(
      const content::ToRenderFrameHost& target) {
    return content::EvalJs(
        target,
        "Math.round((Date.parse(document.lastModified + ' UTC') - Date.now()) "
        "/ 60000) + new Date().getTimezoneOffset()");
  }
};

// The pages that are open change with the settings, in each of their parts.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, OpenPage) {
  Navigate(browser(), "a.test");
  ASSERT_TRUE(content::ExecJs(
      web_contents(),
      content::JsReplace("new Promise(resolve => {"
                         "  const frame = document.createElement('iframe');"
                         "  frame.src = $1;"
                         "  frame.onload = () => resolve();"
                         "  document.body.append(frame);"
                         "})",
                         embedded_https_test_server().GetURL("b.test", "/"))));
  content::RenderFrameHost* frame =
      content::ChildFrameAt(web_contents()->GetPrimaryMainFrame(), 0);
  ASSERT_TRUE(frame);
  ASSERT_NE(frame->GetProcess(),
            web_contents()->GetPrimaryMainFrame()->GetProcess());

  const std::string real =
      content::EvalJs(web_contents(), "read()").ExtractString();
  EXPECT_EQ(real, content::EvalJs(web_contents(), "askWorker('read')"));
  ASSERT_FALSE(real.contains("New_York"));
  EXPECT_EQ(0, LastModifiedOffset(web_contents()));

  SetNewYorkAndGerman();
  EXPECT_TRUE(WaitFor(web_contents(), kNewYorkGerman));
  EXPECT_TRUE(WaitFor(frame, kNewYorkGerman));
  EXPECT_EQ(kNewYorkGerman,
            content::EvalJs(web_contents(), "askWorker('read')"));
  EXPECT_EQ(0, LastModifiedOffset(web_contents()));

  prefs()->ClearPref(phantom_site_info::kTimeZonePref);
  prefs()->ClearPref(phantom_site_info::kFormatLanguagePref);
  EXPECT_TRUE(WaitFor(web_contents(), real));
  EXPECT_TRUE(WaitFor(frame, real));
  EXPECT_EQ(real, content::EvalJs(web_contents(), "askWorker('read')"));
}

// The first script of a new page has the settings already.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, NewPage) {
  SetNewYorkAndGerman();
  Navigate(browser(), "a.test");
  EXPECT_EQ(kNewYorkGerman, content::EvalJs(web_contents(), "read()"));
  EXPECT_EQ(kNewYorkGerman,
            content::EvalJs(web_contents(), "askWorker('read')"));
  EXPECT_EQ(kNewYorkGerman,
            content::EvalJs(web_contents(), "askServiceWorker('read')"));
  EXPECT_EQ(0, LastModifiedOffset(web_contents()));

  Browser* incognito = CreateIncognitoBrowser();
  Navigate(incognito, "a.test");
  EXPECT_EQ(
      kNewYorkGerman,
      content::EvalJs(incognito->tab_strip_model()->GetActiveWebContents(),
                      "read()"));
}

// The languages of the user do not set the format by themselves, and a chosen
// one can be another.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, FormatLanguage) {
  Navigate(browser(), "a.test");
  const std::string real =
      content::EvalJs(web_contents(), "read()").ExtractString();
  prefs()->SetString(language::prefs::kAcceptLanguages, "de-DE,en");
  Navigate(browser(), "b.test");
  EXPECT_EQ("de-DE", content::EvalJs(web_contents(), "navigator.language"));
  EXPECT_EQ(real, content::EvalJs(web_contents(), "read()"));

  prefs()->SetString(phantom_site_info::kFormatLanguagePref, "ja");
  EXPECT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(),
                           "Intl.NumberFormat().resolvedOptions().locale") ==
           "ja";
  }));
  EXPECT_EQ("de-DE", content::EvalJs(web_contents(), "navigator.language"));
}

IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, KeyboardLayout) {
  constexpr char kLayout[] =
      "navigator.keyboard.getLayoutMap().then(map => map.size + ' ' +"
      "    ['KeyY', 'Semicolon', 'BracketLeft'].map(key => map.get(key)))";
  Navigate(browser(), "a.test");
  const std::string real =
      content::EvalJs(web_contents(), kLayout).ExtractString();

  prefs()->SetString(phantom_site_info::kKeyboardLayoutPref, "en-US");
  EXPECT_TRUE(base::test::RunUntil(
      [&] { return content::EvalJs(web_contents(), kLayout) == "48 y,;,["; }));
  prefs()->SetString(phantom_site_info::kKeyboardLayoutPref, "de-DE");
  EXPECT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(), kLayout)
        .ExtractString()
        .ends_with(" z,\u00f6,\u00fc");
  }));

  prefs()->ClearPref(phantom_site_info::kKeyboardLayoutPref);
  EXPECT_TRUE(base::test::RunUntil(
      [&] { return content::EvalJs(web_contents(), kLayout) == real; }));
}

// The headers and the scripts have the same version.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, OsVersion) {
  const std::string real =
      embedder_support::GetUserAgentMetadata().platform_version;
  // A shared worker and a service worker have the version of their start, so
  // each value has its own site.
  for (const auto& [host, value] :
       {std::pair("a.test", ""),
        {"b.test", phantom_site_info::kMajorVersion},
        {"c.test", "15.0.0"}}) {
    SCOPED_TRACE(value);
    const std::string expected = phantom_site_info::GetOsVersion(value, real);
    prefs()->SetString(phantom_site_info::kOsVersionPref, value);
    // The first visit brings the Accept-CH header.
    Navigate(browser(), host);
    Navigate(browser(), host);
    EXPECT_EQ(base::StrCat({"\"", expected, "\""}),
              content::EvalJs(web_contents(), "document.body.dataset.version"));
    EXPECT_EQ(expected, content::EvalJs(web_contents(), "readVersion()"));
    EXPECT_EQ(expected,
              content::EvalJs(web_contents(), "askWorker('version')"));
    EXPECT_EQ(expected,
              content::EvalJs(web_contents(), "askSharedWorker('version')"));
    EXPECT_EQ(expected,
              content::EvalJs(web_contents(), "askServiceWorker('version')"));
  }
}
