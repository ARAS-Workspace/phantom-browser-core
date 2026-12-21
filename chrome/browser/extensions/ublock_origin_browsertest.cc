// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>

#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/path_service.h"
#include "base/threading/thread_restrictions.h"
#include "chrome/browser/extensions/component_loader.h"
#include "chrome/browser/extensions/extension_browsertest.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/toolbar/toolbar_actions_model.h"
#include "chrome/common/chrome_paths.h"
#include "chrome/test/base/ui_test_utils.h"
#include "content/public/test/browser_test.h"
#include "content/public/test/browser_test_utils.h"
#include "extensions/browser/disable_reason.h"
#include "extensions/browser/extension_prefs.h"
#include "extensions/browser/extension_registry.h"
#include "extensions/browser/extension_system.h"
#include "extensions/browser/extension_util.h"
#include "extensions/browser/management_policy.h"
#include "extensions/browser/ui_util.h"
#include "extensions/common/constants.h"
#include "extensions/common/extension.h"
#include "extensions/common/manifest.h"
#include "net/dns/mock_host_resolver.h"
#include "net/test/embedded_test_server/embedded_test_server.h"
#include "net/test/embedded_test_server/http_request.h"
#include "net/test/embedded_test_server/http_response.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"

namespace extensions {

namespace {

constexpr char kId[] = "oepggjpphbadmdadldddjegckankaiof";

std::unique_ptr<net::test_server::HttpResponse> Respond(
    const net::test_server::HttpRequest& request) {
  auto response = std::make_unique<net::test_server::BasicHttpResponse>();
  response->set_content_type("text/html");
  response->AddCustomHeader("Access-Control-Allow-Origin", "*");
  response->set_content("<html><body>ok</body></html>");
  return response;
}

}  // namespace

class UblockOriginBrowserTest : public ExtensionBrowserTest {
 public:
  void SetUp() override {
    // Component extensions with a background page do not load in browser tests
    // without this.
    ComponentLoader::EnableBackgroundExtensionsForTesting();
    ExtensionBrowserTest::SetUp();
  }

  void SetUpOnMainThread() override {
    ExtensionBrowserTest::SetUpOnMainThread();
    host_resolver()->AddRule("*", "127.0.0.1");
    embedded_test_server()->RegisterRequestHandler(
        base::BindRepeating(&Respond));
    ASSERT_TRUE(embedded_test_server()->Start());
  }

 protected:
  // Returns "ok" when a page can fetch `host` and "blocked" when it cannot.
  std::string Fetch(const std::string& host) {
    return content::EvalJs(
               browser()->tab_strip_model()->GetActiveWebContents(),
               content::JsReplace(
                   "fetch($1).then(() => 'ok', () => 'blocked')",
                   embedded_test_server()->GetURL(host, "/pixel").spec()))
        .ExtractString();
  }

  // Fetches from `host` ten times a second until a fetch fails.
  [[nodiscard]] bool WaitUntilBlocked(const std::string& host) {
    return content::ExecJs(
        browser()->tab_strip_model()->GetActiveWebContents(),
        content::JsReplace(
            "(async () => {"
            "  while (await fetch($1).then(() => true, () => false)) {"
            "    await new Promise(resolve => setTimeout(resolve, 100));"
            "  }"
            "})()",
            embedded_test_server()->GetURL(host, "/pixel").spec()));
  }
};

IN_PROC_BROWSER_TEST_F(UblockOriginBrowserTest, IsBuiltInAndCanBeTurnedOff) {
  EXPECT_STREQ(kId, extension_misc::kUblockOriginExtensionId);
  const Extension* extension =
      ExtensionRegistry::Get(profile())->enabled_extensions().GetByID(kId);
  ASSERT_TRUE(extension);
  EXPECT_EQ("uBlock Origin", extension->name());
  EXPECT_TRUE(Manifest::IsComponentLocation(extension->location()));
  EXPECT_TRUE(ui_util::ShouldDisplayInExtensionSettings(*extension));
  EXPECT_TRUE(util::IsIncognitoEnabled(kId, profile()));
  EXPECT_TRUE(ToolbarActionsModel::Get(profile())->IsActionPinned(kId));

  const ManagementPolicy* policy =
      ExtensionSystem::Get(profile())->management_policy();
  EXPECT_TRUE(policy->UserMayModifySettings(extension, nullptr));
  EXPECT_FALSE(policy->MustRemainEnabled(extension, nullptr));
  EXPECT_TRUE(policy->MustRemainInstalled(extension, nullptr));
  EXPECT_FALSE(
      policy->ExtensionMayModifySettings(extension, extension, nullptr));
}

// uBlock Origin is a separate program under its own license: its directory
// holds the manifest the browser reads, the license and the list of changes,
// and no filter list that forbids commercial redistribution.
IN_PROC_BROWSER_TEST_F(UblockOriginBrowserTest, PackageIsSelfContained) {
  base::ScopedAllowBlockingForTesting allow_blocking;
  base::FilePath directory;
  ASSERT_TRUE(base::PathService::Get(chrome::DIR_RESOURCES, &directory));
  directory = directory.AppendASCII("ublock_origin");

  std::string manifest;
  ASSERT_TRUE(base::ReadFileToString(directory.AppendASCII("manifest.json"),
                                     &manifest));
  EXPECT_NE(std::string::npos, manifest.find("\"key\""));
  EXPECT_EQ(std::string::npos, manifest.find("__MSG_"));
  EXPECT_TRUE(base::PathExists(directory.AppendASCII("LICENSE.txt")));
  EXPECT_TRUE(base::PathExists(directory.AppendASCII("MODIFICATIONS.txt")));
  EXPECT_FALSE(base::PathExists(directory.AppendASCII("assets")
                                    .AppendASCII("thirdparties")
                                    .AppendASCII("pgl.yoyo.org")));
}

IN_PROC_BROWSER_TEST_F(UblockOriginBrowserTest, BlocksListedHost) {
  ASSERT_TRUE(ui_test_utils::NavigateToURL(
      browser(), embedded_test_server()->GetURL("example.com", "/")));
  // The filter lists of the package load after the browser window opens.
  ASSERT_TRUE(WaitUntilBlocked("adnxs.com"));
  EXPECT_EQ("blocked", Fetch("adnxs.com"));
  EXPECT_EQ("ok", Fetch("example.org"));

  // The same host answers with the extension off, so it was the extension that
  // blocked it.
  DisableExtension(kId);
  ASSERT_TRUE(ui_test_utils::NavigateToURL(
      browser(), embedded_test_server()->GetURL("example.com", "/")));
  EXPECT_EQ("ok", Fetch("adnxs.com"));
}

// The call is the one the switch on the extensions page makes.
IN_PROC_BROWSER_TEST_F(UblockOriginBrowserTest, PRE_StaysOffAfterRestart) {
  ASSERT_TRUE(
      ExtensionRegistry::Get(profile())->enabled_extensions().Contains(kId));
  ASSERT_TRUE(ui_test_utils::NavigateToURL(browser(),
                                           GURL("chrome://extensions/")));
  ASSERT_TRUE(content::ExecJs(
      browser()->tab_strip_model()->GetActiveWebContents(),
      content::JsReplace("chrome.management.setEnabled($1, false)", kId)));
  EXPECT_TRUE(
      ExtensionRegistry::Get(profile())->disabled_extensions().Contains(kId));
  EXPECT_TRUE(ExtensionPrefs::Get(profile())->HasDisableReason(
      kId, disable_reason::DISABLE_USER_ACTION));
}

IN_PROC_BROWSER_TEST_F(UblockOriginBrowserTest, StaysOffAfterRestart) {
  EXPECT_TRUE(
      ExtensionRegistry::Get(profile())->disabled_extensions().Contains(kId));
  EnableExtension(kId);
  EXPECT_TRUE(
      ExtensionRegistry::Get(profile())->enabled_extensions().Contains(kId));
}

}  // namespace extensions
