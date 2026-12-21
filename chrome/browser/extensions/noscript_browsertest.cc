// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>
#include <string>

#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/path_service.h"
#include "base/run_loop.h"
#include "base/task/single_thread_task_runner.h"
#include "base/threading/thread_restrictions.h"
#include "base/time/time.h"
#include "chrome/browser/extensions/component_loader.h"
#include "chrome/browser/extensions/extension_browsertest.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/common/chrome_paths.h"
#include "chrome/test/base/ui_test_utils.h"
#include "content/public/common/isolated_world_ids.h"
#include "content/public/test/browser_test.h"
#include "content/public/test/browser_test_utils.h"
#include "extensions/browser/background_script_executor.h"
#include "extensions/browser/disable_reason.h"
#include "extensions/browser/extension_prefs.h"
#include "extensions/browser/extension_registry.h"
#include "extensions/browser/extension_system.h"
#include "extensions/browser/management_policy.h"
#include "extensions/browser/ui_util.h"
#include "extensions/common/constants.h"
#include "extensions/common/extension.h"
#include "extensions/common/manifest.h"
#include "extensions/common/mojom/api_permission_id.mojom.h"
#include "extensions/common/mojom/manifest.mojom.h"
#include "extensions/common/permissions/permissions_data.h"
#include "net/dns/mock_host_resolver.h"
#include "net/test/embedded_test_server/embedded_test_server.h"
#include "net/test/embedded_test_server/http_request.h"
#include "net/test/embedded_test_server/http_response.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"

namespace extensions {

namespace {

constexpr char kId[] = "ejheapokdimmiebhkkekagbfmnkapoie";

// A page with a script of its own and one from a file. Each leaves a word in
// the title.
std::unique_ptr<net::test_server::HttpResponse> Respond(
    const net::test_server::HttpRequest& request) {
  auto response = std::make_unique<net::test_server::BasicHttpResponse>();
  if (request.relative_url == "/file.js") {
    response->set_content_type("text/javascript");
    response->set_content("document.title += ' file';");
  } else {
    response->set_content_type("text/html");
    response->set_content(
        "<html><head><title>page</title></head><body>"
        "<script>document.title += ' inline';</script>"
        "<script src='/file.js'></script></body></html>");
  }
  return response;
}

}  // namespace

class NoScriptBrowserTest : public ExtensionBrowserTest {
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
  // Opens the page on `host` and returns its title.
  std::string Load(const std::string& host) {
    EXPECT_TRUE(ui_test_utils::NavigateToURL(
        browser(), embedded_test_server()->GetURL(host, "/")));
    // The page may not run scripts, so this one is not in its world.
    return content::EvalJs(browser()->tab_strip_model()->GetActiveWebContents(),
                           "document.title",
                           content::EXECUTE_SCRIPT_DEFAULT_OPTIONS,
                           content::ISOLATED_WORLD_ID_CONTENT_END)
        .ExtractString();
  }

  // Loads the page again until it has `title`: NoScript needs a moment to start
  // and to write its rules.
  [[nodiscard]] bool WaitForTitle(const std::string& host,
                                  const std::string& title) {
    for (int i = 0; i < 100; ++i) {
      if (Load(host) == title) {
        return true;
      }
      base::RunLoop run_loop;
      base::SingleThreadTaskRunner::GetCurrentDefault()->PostDelayedTask(
          FROM_HERE, run_loop.QuitClosure(), base::Milliseconds(100));
      run_loop.Run();
    }
    return false;
  }

  bool IsEnabled() {
    return ExtensionRegistry::Get(profile())->enabled_extensions().Contains(
        kId);
  }
};

IN_PROC_BROWSER_TEST_F(NoScriptBrowserTest, IsBuiltInAndOff) {
  EXPECT_STREQ(kId, extension_misc::kNoScriptExtensionId);
  EXPECT_FALSE(IsEnabled());
  const Extension* extension =
      ExtensionRegistry::Get(profile())->disabled_extensions().GetByID(kId);
  ASSERT_TRUE(extension);
  EXPECT_EQ("NoScript", extension->name());
  EXPECT_TRUE(Manifest::IsComponentLocation(extension->location()));
  EXPECT_TRUE(ui_util::ShouldDisplayInExtensionSettings(*extension));
  EXPECT_TRUE(ExtensionPrefs::Get(profile())->HasDisableReason(
      kId, disable_reason::DISABLE_USER_ACTION));
  EXPECT_FALSE(extension->permissions_data()->HasAPIPermission(
      mojom::APIPermissionID::kDebugger));

  const ManagementPolicy* policy =
      ExtensionSystem::Get(profile())->management_policy();
  EXPECT_TRUE(policy->UserMayModifySettings(extension, nullptr));
  EXPECT_TRUE(policy->MustRemainInstalled(extension, nullptr));

  EXPECT_EQ("page inline file", Load("example.com"));
}

// The built-in extensions that the user controls do not have the access of
// other component extensions to chrome:// pages and to other extensions.
IN_PROC_BROWSER_TEST_F(NoScriptBrowserTest, HasOrdinaryPageAccess) {
  for (const char* id : {extension_misc::kNoScriptExtensionId,
                         extension_misc::kUblockOriginExtensionId}) {
    const Extension* extension =
        ExtensionRegistry::Get(profile())->GetInstalledExtension(id);
    ASSERT_TRUE(extension) << id;
    for (const char* url :
         {"chrome://settings/", "chrome://extensions/",
          "chrome-extension://mhjfbmdgcfjbbpaeojofohoefgiehjai/index.html"}) {
      EXPECT_TRUE(
          extension->permissions_data()->IsRestrictedUrl(GURL(url), nullptr))
          << id << " " << url;
    }
    EXPECT_FALSE(extension->permissions_data()->IsRestrictedUrl(
        GURL("https://example.com/"), nullptr));
  }
  EXPECT_TRUE(PermissionsData::CanExecuteScriptEverywhere(
      extension_misc::kPdfExtensionId, mojom::ManifestLocation::kComponent));
}

IN_PROC_BROWSER_TEST_F(NoScriptBrowserTest, BlocksUntilTrusted) {
  EnableExtension(kId);
  ASSERT_TRUE(WaitForTitle("example.com", "page"));
  // The release trusts this one from the start, this package does not.
  EXPECT_EQ("page", Load("google.com"));

  ASSERT_TRUE(BackgroundScriptExecutor::ExecuteScriptAsync(
      profile(), kId,
      "(async () => {"
      "  await ns.initializing;"
      "  const policy = ns.policy.dry();"
      "  policy.sites.trusted.push('example.com');"
      "  await Settings.update({policy});"
      "})()"));
  ASSERT_TRUE(WaitForTitle("example.com", "page inline file"));
  EXPECT_EQ("page", Load("other.test"));

  DisableExtension(kId);
  EXPECT_EQ("page inline file", Load("other.test"));
}

// The call is the one the switch on the extensions page makes.
IN_PROC_BROWSER_TEST_F(NoScriptBrowserTest, PRE_StaysOnAfterRestart) {
  ASSERT_FALSE(IsEnabled());
  ASSERT_TRUE(
      ui_test_utils::NavigateToURL(browser(), GURL("chrome://extensions/")));
  ASSERT_TRUE(content::ExecJs(
      browser()->tab_strip_model()->GetActiveWebContents(),
      content::JsReplace("chrome.management.setEnabled($1, true)", kId)));
  EXPECT_TRUE(IsEnabled());
}

IN_PROC_BROWSER_TEST_F(NoScriptBrowserTest, StaysOnAfterRestart) {
  EXPECT_TRUE(IsEnabled());
}

// NoScript is a separate program under its own license: its directory holds the
// manifest the browser reads, the license and the list of changes.
IN_PROC_BROWSER_TEST_F(NoScriptBrowserTest, PackageIsSelfContained) {
  base::ScopedAllowBlockingForTesting allow_blocking;
  base::FilePath directory;
  ASSERT_TRUE(base::PathService::Get(chrome::DIR_RESOURCES, &directory));
  directory = directory.AppendASCII("noscript");

  std::string manifest;
  ASSERT_TRUE(base::ReadFileToString(directory.AppendASCII("manifest.json"),
                                     &manifest));
  EXPECT_NE(std::string::npos, manifest.find("\"key\""));
  EXPECT_EQ(std::string::npos, manifest.find("__MSG_"));
  EXPECT_EQ(std::string::npos, manifest.find("debugger"));
  EXPECT_TRUE(base::PathExists(directory.AppendASCII("LICENSE.txt")));
  EXPECT_TRUE(base::PathExists(directory.AppendASCII("MODIFICATIONS.txt")));
  EXPECT_FALSE(
      base::PathExists(directory.AppendASCII("nscl").AppendASCII("test")));
}

}  // namespace extensions
