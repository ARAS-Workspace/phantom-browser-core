// Copyright 2016 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/devtools/devtools_ui_bindings.h"

#include <optional>
#include <memory>
#include <string>
#include <utility>

#include "base/check.h"
#include "base/command_line.h"
#include "base/feature_list.h"
#include "base/memory/raw_ptr.h"
#include "base/test/bind.h"
#include "base/test/scoped_command_line.h"
#include "base/test/scoped_feature_list.h"
#include "chrome/browser/devtools/features.h"
#include "chrome/browser/signin/identity_test_environment_profile_adaptor.h"
#include "chrome/browser/sync/sync_service_factory.h"
#include "chrome/common/chrome_switches.h"
#include "chrome/common/pref_names.h"
#include "chrome/test/base/testing_browser_process.h"
#include "chrome/test/base/testing_profile.h"
#include "components/prefs/scoped_user_pref_update.h"
#include "components/signin/public/base/signin_switches.h"
#include "components/signin/public/identity_manager/identity_test_environment.h"
#include "components/sync/test/test_sync_service.h"
#include "content/public/browser/web_contents.h"
#include "content/public/test/browser_task_environment.h"
#include "content/public/test/mock_navigation_handle.h"
#include "content/public/test/navigation_simulator.h"
#include "content/public/test/test_web_contents_factory.h"
#include "content/public/test/web_contents_tester.h"
#include "content/public/test/url_loader_interceptor.h"
#include "net/cookies/site_for_cookies.h"
#include "testing/gmock/include/gmock/gmock.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "ui/base/interaction/element_identifier.h"
#include "ui/base/models/dialog_model.h"
#include "ui/base/models/dialog_model_host.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/base/test/test_dialog_model_host.h"
#include "url/origin.h"

class DevToolsUIBindingsTest : public testing::Test {};

class DevToolsUIBindingsLoadNetworkResourceTest : public testing::Test {
 public:
  bool GetDevicesUpdatesEnabled() {
    return bindings_->devices_updates_enabled_;
  }
  void SetUp() override {
    profile_ = std::make_unique<TestingProfile>();
    web_contents_ = web_contents_factory_.CreateWebContents(profile_.get());
    bindings_ = std::make_unique<DevToolsUIBindings>(web_contents_);
  }

  content::WebContents* web_contents() { return web_contents_; }
  DevToolsUIBindings* bindings() { return bindings_.get(); }

  void CallLoadNetworkResource(const std::string& url,
                               const std::string& headers,
                               int stream_id,
                               DevToolsUIBindings::DispatchCallback callback) {
    bindings_->LoadNetworkResource(std::move(callback), url, headers,
                                   stream_id);
  }

  base::Value DispatchMessage(const std::string& method,
                              base::ListValue params = {}) {
    base::RunLoop run_loop;
    base::Value result;
    EXPECT_TRUE(bindings_->embedder_message_dispatcher_->Dispatch(
        base::BindLambdaForTesting([&](const base::Value* value) {
          if (value) {
            result = value->Clone();
          }
          run_loop.Quit();
        }),
        method, params));
    run_loop.Run();
    return result;
  }

 protected:
  content::BrowserTaskEnvironment task_environment_;
  std::unique_ptr<TestingProfile> profile_;
  content::TestWebContentsFactory web_contents_factory_;
  raw_ptr<content::WebContents> web_contents_;
  std::unique_ptr<DevToolsUIBindings> bindings_;
};

class MockDevToolsUIBindingsDelegate : public DevToolsUIBindings::Delegate {
 public:
  explicit MockDevToolsUIBindingsDelegate(
      content::WebContents* inspected_web_contents)
      : inspected_web_contents_(inspected_web_contents) {}

  content::WebContents* GetInspectedWebContents() override {
    return inspected_web_contents_;
  }
  void ActivateWindow() override {}
  void CloseWindow() override {}
  void Inspect(scoped_refptr<content::DevToolsAgentHost> host) override {}
  void SetInspectedPageBounds(const gfx::Rect& rect) override {}
  void InspectElementCompleted() override {}
  void SetIsDocked(bool is_docked) override {}
  void OpenInNewTab(const std::string& url,
                    const std::optional<std::string>& initiator_id) override {}
  void OpenSearchResultsInNewTab(const std::string& query) override {}
  void SetWhitelistedShortcuts(const std::string& message) override {}
  void SetEyeDropperActive(bool active) override {}
  void OpenNodeFrontend() override {}
  void InspectedContentsClosing() override {}
  void OnLoadCompleted() override {}
  void ReadyForTest() override {}
  void ConnectionReady() override {}
  void SetOpenNewWindowForPopups(bool value) override {}
  infobars::ContentInfoBarManager* GetInfoBarManager() override {
    return nullptr;
  }
  void RenderProcessGone(bool crashed) override {}
  void ShowCertificateViewer(const std::string& cert_chain) override {}
  int GetDockStateForLogging() override { return 0; }
  int GetOpenedByForLogging() override { return 0; }
  int GetClosedByForLogging() override { return 0; }

 private:
  raw_ptr<content::WebContents> inspected_web_contents_;
};

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       RestrictsPrivilegedMethodsFromRemoteFrontend) {
  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      web_contents(),
      GURL("devtools://devtools/remote/serve_file/inspector.html"));

  // Should be blocked by dispatcher without enabling device updates.
  DispatchMessage("setDevicesUpdatesEnabled", base::ListValue().Append(true));

  EXPECT_FALSE(GetDevicesUpdatesEnabled());
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       RemoteFrontendCannotReadPreferences) {
  {
    ScopedDictPrefUpdate update(profile_->GetPrefs(),
                                prefs::kDevToolsPreferences);
    update->Set("script-snippets", "secret");
  }

  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      web_contents(),
      GURL("devtools://devtools/remote/serve_rev/@12345/inspector.html"));

  base::Value prefs_result = DispatchMessage("getPreferences");
  ASSERT_TRUE(prefs_result.is_dict());
  EXPECT_TRUE(prefs_result.GetDict().empty());

  base::Value pref_result = DispatchMessage(
      "getPreference", base::ListValue().Append("script-snippets"));
  EXPECT_TRUE(pref_result.is_none());
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       RemoteFrontendCannotWritePreferences) {
  {
    ScopedDictPrefUpdate update(profile_->GetPrefs(),
                                prefs::kDevToolsPreferences);
    update->Set("script-snippets", "secret");
  }

  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      web_contents(),
      GURL("devtools://devtools/remote/serve_rev/@12345/inspector.html"));

  DispatchMessage(
      "setPreference",
      base::ListValue().Append("script-snippets").Append("overwritten"));
  DispatchMessage("setPreference",
                  base::ListValue().Append("new-pref").Append("value"));
  DispatchMessage("removePreference",
                  base::ListValue().Append("script-snippets"));
  DispatchMessage("clearPreferences");

  const base::DictValue& dict =
      profile_->GetPrefs()->GetDict(prefs::kDevToolsPreferences);
  EXPECT_EQ(dict.size(), 1u);
  ASSERT_NE(dict.FindString("script-snippets"), nullptr);
  EXPECT_EQ(*dict.FindString("script-snippets"), "secret");
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       RemoteFrontendCannotEnableSync) {
  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      web_contents(),
      GURL("devtools://devtools/remote/serve_rev/@12345/inspector.html"));

  DispatchMessage("setPreference",
                  base::ListValue().Append("sync-preferences").Append("true"));
  EXPECT_FALSE(
      profile_->GetPrefs()->GetBoolean(prefs::kDevToolsSyncPreferences));

  DispatchMessage("registerPreference",
                  base::ListValue()
                      .Append("synced-pref")
                      .Append(base::DictValue().Set("synced", true)));
  DispatchMessage("setPreference",
                  base::ListValue().Append("synced-pref").Append("value"));

  EXPECT_TRUE(profile_->GetPrefs()
                  ->GetDict(prefs::kDevToolsSyncedPreferencesSyncEnabled)
                  .empty());
  EXPECT_TRUE(profile_->GetPrefs()
                  ->GetDict(prefs::kDevToolsSyncedPreferencesSyncDisabled)
                  .empty());
  EXPECT_TRUE(
      profile_->GetPrefs()->GetDict(prefs::kDevToolsPreferences).empty());
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       RemoteFrontendGetSyncInformationIsRedacted) {
  signin::IdentityTestEnvironment identity_test_env;
  SyncServiceFactory::GetInstance()->SetTestingFactory(
      profile_.get(), base::BindRepeating([](content::BrowserContext*) {
        return static_cast<std::unique_ptr<KeyedService>>(
            std::make_unique<syncer::TestSyncService>());
      }));
  auto* sync_service = static_cast<syncer::TestSyncService*>(
      SyncServiceFactory::GetForProfile(profile_.get()));
  AccountInfo account_info = identity_test_env.MakePrimaryAccountAvailable(
      "sync@devtools.dev", signin::ConsentLevel::kSignin);
  sync_service->SetSignedIn(signin::ConsentLevel::kSignin,
                            account_info);

  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      web_contents(),
      GURL("devtools://devtools/remote/serve_rev/@12345/inspector.html"));

  base::Value result_val = DispatchMessage("getSyncInformation");
  ASSERT_TRUE(result_val.is_dict());
  const base::DictValue& result = result_val.GetDict();

  EXPECT_EQ(result.FindBool("isSyncActive"), false);
  EXPECT_EQ(result.Find("accountEmail"), nullptr);
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       LocalFrontendPreferencesStillWork) {
  {
    ScopedDictPrefUpdate update(profile_->GetPrefs(),
                                prefs::kDevToolsPreferences);
    update->Set("script-snippets", "secret");
  }

  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      web_contents(), GURL("devtools://devtools/bundled/inspector.html"));

  base::Value prefs_val = DispatchMessage("getPreferences");
  ASSERT_TRUE(prefs_val.is_dict());
  const base::DictValue& prefs_result = prefs_val.GetDict();

  ASSERT_NE(prefs_result.FindString("script-snippets"), nullptr);
  EXPECT_EQ(*prefs_result.FindString("script-snippets"), "secret");

  DispatchMessage(
      "setPreference",
      base::ListValue().Append("new-pref").Append("persisted-value"));
  const base::DictValue& dict =
      profile_->GetPrefs()->GetDict(prefs::kDevToolsPreferences);
  ASSERT_NE(dict.FindString("new-pref"), nullptr);
  EXPECT_EQ(*dict.FindString("new-pref"), "persisted-value");
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       LocalToRemoteNavigationRevokesAccess) {
  {
    ScopedDictPrefUpdate update(profile_->GetPrefs(),
                                prefs::kDevToolsPreferences);
    update->Set("script-snippets", "secret");
  }

  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      web_contents(), GURL("devtools://devtools/bundled/inspector.html"));

  {
    base::Value prefs_val = DispatchMessage("getPreferences");
    ASSERT_TRUE(prefs_val.is_dict());
    const base::DictValue& prefs_result = prefs_val.GetDict();
    ASSERT_NE(prefs_result.FindString("script-snippets"), nullptr);
    EXPECT_EQ(*prefs_result.FindString("script-snippets"), "secret");
  }

  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      web_contents(),
      GURL("devtools://devtools/remote/serve_rev/@12345/inspector.html"));

  {
    base::Value prefs_result = DispatchMessage("getPreferences");
    ASSERT_TRUE(prefs_result.is_dict());
    EXPECT_TRUE(prefs_result.GetDict().empty());
  }

  {
    base::Value pref_result = DispatchMessage(
        "getPreference", base::ListValue().Append("script-snippets"));
    EXPECT_TRUE(pref_result.is_none());
  }
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       AllowsFileSchemeFromRemoteFrontendWithFlag) {
  base::test::ScopedCommandLine scoped_command_line;
  scoped_command_line.GetProcessCommandLine()->AppendSwitch(
      switches::kAllowUnsafeDevToolsRemoteFileLoading);

  GURL remote_url("devtools://devtools/remote/serve_rev/@12345/inspector.html");
  content::NavigationSimulator::NavigateAndCommitFromBrowser(web_contents(),
                                                             remote_url);

  base::RunLoop run_loop;
  base::DictValue result;

  CallLoadNetworkResource(
      "file:///etc/passwd", "", 0,
      base::BindLambdaForTesting([&](const base::Value* value) {
        result = value->GetDict().Clone();
        run_loop.Quit();
      }));
  run_loop.Run();

  auto* msg = result.FindString("messageOverride");
  EXPECT_EQ(msg, nullptr);
  EXPECT_NE(result.FindInt("statusCode"), 403);
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       AllowsFileSchemeFromLocalFrontends) {
  std::vector<GURL> local_urls = {
      GURL("devtools://devtools/bundled/devtools_app.html"),
      GURL("devtools://devtools/custom/inspector.html"),
      GURL("devtools://devtools/blank")};

  for (const GURL& local_url : local_urls) {
    content::NavigationSimulator::NavigateAndCommitFromBrowser(web_contents(),
                                                               local_url);

    base::RunLoop run_loop;
    base::DictValue result;

    CallLoadNetworkResource(
        "file:///etc/passwd", "", 0,
        base::BindLambdaForTesting([&](const base::Value* value) {
          result = value->GetDict().Clone();
          run_loop.Quit();
        }));
    run_loop.Run();

    auto* msg = result.FindString("messageOverride");
    EXPECT_EQ(msg, nullptr);
    EXPECT_NE(result.FindInt("statusCode"), 403);
  }
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       ClearExtensionsAPIOnNavigatingAway) {
  // Navigate to a valid local DevTools URL first.
  GURL devtools_url("devtools://devtools/bundled/devtools_app.html");
  content::NavigationSimulator::NavigateAndCommitFromBrowser(web_contents(),
                                                             devtools_url);
  bindings()->RegisterExtensionsAPIForTesting("http://example.test", "script");
  EXPECT_EQ(bindings()->GetExtensionsAPIForTesting().size(), 1u);

  // Navigate away to a non-DevTools URL.
  GURL print_url("https://example.test");
  content::NavigationSimulator::NavigateAndCommitFromBrowser(web_contents(),
                                                             print_url);
  EXPECT_TRUE(bindings()->GetExtensionsAPIForTesting().empty());
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       RestrictsExtensionsAPIForRemoteFrontend) {
  GURL local_url("devtools://devtools/bundled/devtools_app.html");
  content::NavigationSimulator::NavigateAndCommitFromBrowser(web_contents(),
                                                             local_url);
  bindings()->RegisterExtensionsAPIForTesting("chrome-extension://abc", "x");
  EXPECT_EQ(bindings()->GetExtensionsAPIForTesting().size(), 1u);

  // Navigating from a local frontend to a remote frontend clears registered
  // extension APIs, and subsequent registrations on the remote frontend are
  // ignored.
  GURL remote_url("devtools://devtools/remote/serve_rev/@12345/inspector.html");
  content::NavigationSimulator::NavigateAndCommitFromBrowser(web_contents(),
                                                             remote_url);
  EXPECT_TRUE(bindings()->GetExtensionsAPIForTesting().empty());

  bindings()->RegisterExtensionsAPIForTesting("chrome-extension://abc", "x");
  EXPECT_TRUE(bindings()->GetExtensionsAPIForTesting().empty());
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       BlocksFileSchemeFromUntrustedFrontends) {
  std::vector<GURL> untrusted_urls = {
      GURL("devtools://devtools/remote/serve_rev/@12345/inspector.html"),
      GURL("https://chrome-devtools-frontend.appspot.com/serve_rev/@12345/"
           "inspector.html"),
      GURL("https://example.com/index.html")};

  // Set up inspected WebContents to be a local file.
  content::WebContents* inspected_web_contents =
      web_contents_factory_.CreateWebContents(profile_.get());
  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      inspected_web_contents, GURL("file:///tmp/index.html"));

  auto delegate =
      std::make_unique<MockDevToolsUIBindingsDelegate>(inspected_web_contents);
  bindings()->SetDelegate(delegate.release());

  for (const GURL& untrusted_url : untrusted_urls) {
    content::NavigationSimulator::NavigateAndCommitFromBrowser(web_contents(),
                                                               untrusted_url);

    base::RunLoop run_loop;
    base::DictValue result;

    CallLoadNetworkResource(
        "file:///etc/passwd", "", 0,
        base::BindLambdaForTesting([&](const base::Value* value) {
          result = value->GetDict().Clone();
          run_loop.Quit();
        }));
    run_loop.Run();

    EXPECT_EQ(result.FindInt("statusCode"), 403);
    ASSERT_NE(result.FindString("messageOverride"), nullptr);
    EXPECT_EQ(*result.FindString("messageOverride"),
              "Local file loading is restricted for remote DevTools. Use "
              "--allow-unsafe-devtools-remote-file-loading to enable it.");
  }
}

TEST_F(DevToolsUIBindingsLoadNetworkResourceTest,
       UsesInspectedPageAsRequestInitiator) {
  const GURL inspected_url("http://a.test/page.html");
  const GURL resource_url("http://b.test/source.map");

  content::WebContents* inspected_web_contents =
      web_contents_factory_.CreateWebContents(profile_.get());
  content::NavigationSimulator::NavigateAndCommitFromBrowser(
      inspected_web_contents, inspected_url);
  auto delegate =
      std::make_unique<MockDevToolsUIBindingsDelegate>(inspected_web_contents);
  bindings()->SetDelegate(delegate.release());

  std::optional<network::ResourceRequest> captured_request;
  content::URLLoaderInterceptor interceptor(base::BindLambdaForTesting(
      [&](content::URLLoaderInterceptor::RequestParams* params) {
        captured_request = params->url_request;
        content::URLLoaderInterceptor::WriteResponse(
            "HTTP/1.1 200 OK\n\n", "{}", params->client.get());
        return true;
      }));

  base::RunLoop run_loop;
  CallLoadNetworkResource(
      resource_url.spec(), "", 0,
      base::BindLambdaForTesting(
          [&](const base::Value*) { run_loop.Quit(); }));
  run_loop.Run();

  ASSERT_TRUE(captured_request.has_value());
  EXPECT_EQ(captured_request->url, resource_url);
  const url::Origin inspected_origin = url::Origin::Create(inspected_url);
  EXPECT_EQ(captured_request->request_initiator, inspected_origin);
  EXPECT_TRUE(captured_request->site_for_cookies.IsEquivalent(
      net::SiteForCookies::FromOrigin(inspected_origin)));
  EXPECT_FALSE(captured_request->site_for_cookies.IsFirstParty(resource_url));
}

TEST_F(DevToolsUIBindingsTest, SanitizeFrontendURL) {
  std::vector<std::pair<std::string, std::string>> tests = {
      {"random-string", "devtools://devtools/"},
      {"http://valid.url/but/wrong", "devtools://devtools/but/wrong"},
      {"devtools://wrong-domain/", "devtools://devtools/"},
      {"devtools://devtools/bundled/devtools.html",
       "devtools://devtools/bundled/devtools.html"},
      {"devtools://devtools:1234/bundled/devtools.html#hash",
       "devtools://devtools/bundled/devtools.html#hash"},
      {"devtools://devtools/some/random/path",
       "devtools://devtools/some/random/path"},
      {"devtools://devtools/bundled/devtools.html?debugFrontend=true",
       "devtools://devtools/bundled/devtools.html?debugFrontend=true"},
      {"devtools://devtools/bundled/devtools.html"
       "?some-flag=flag&v8only=true&debugFrontend=a"
       "&another-flag=another-flag&can_dock=false&isSharedWorker=notreally"
       "&remoteFrontend=sure",
       "devtools://devtools/bundled/devtools.html"
       "?v8only=true&debugFrontend=true"
       "&can_dock=true&isSharedWorker=true&remoteFrontend=true"},
      {"devtools://devtools/?ws=any-value-is-fine",
       "devtools://devtools/?ws=any-value-is-fine"},
      {"devtools://devtools/"
       "?service-backend=ws://localhost:9222/services",
       "devtools://devtools/"
       "?service-backend=ws://localhost:9222/services"},
      {"devtools://devtools/?remoteBase="
       "http://example.com:1234/remote-base#hash",
       "devtools://devtools/#hash"},
      {"devtools://devtools/?ws=1%26evil%3dtrue",
       "devtools://devtools/?ws=1%26evil%3dtrue"},
      {"devtools://devtools/?ws=encoded-ok'",
       "devtools://devtools/?ws=encoded-ok%27"},
      {"devtools://devtools/bundled/inspector.html?"
       "&targetType=tab&can_dock=true",
       "devtools://devtools/bundled/inspector.html?"
       "targetType=tab&can_dock=true"},
      {"devtools://devtools/?remoteFrontendUrl="
       "https://chrome-devtools-frontend.appspot.com/serve_rev/"
       "@12345/inspector.html",
       "devtools://devtools/"},
      {"devtools://devtools/"
       "?enabledExperiments=explosionsWhileTyping;newA11yTool",
       "devtools://devtools/"
       "?enabledExperiments=explosionsWhileTyping;newA11yTool"},
      {"devtools://devtools/?enabledExperiments=invalidExperiment$",
       "devtools://devtools/"},
      {"devtools://devtools/?panel=elements",
       "devtools://devtools/?panel=elements"},
      {"devtools://devtools/?panel=network",
       "devtools://devtools/?panel=network"},
      {"devtools://devtools/?panel=console",
       "devtools://devtools/?panel=console"},
      {"devtools://devtools/?panel=sources",
       "devtools://devtools/?panel=sources"},
      {"devtools://devtools/?panel=resources",
       "devtools://devtools/?panel=resources"},
      {"devtools://devtools/?panel=timeline",
       "devtools://devtools/?panel=timeline"},
      {"devtools://devtools/?panel=heap-profiler",
       "devtools://devtools/?panel=heap-profiler"},
      {"devtools://devtools/?panel=lighthouse",
       "devtools://devtools/?panel=lighthouse"},
      {"devtools://devtools/?panel=security",
       "devtools://devtools/?panel=security"},
      {"devtools://devtools/?panel=chrome-recorder",
       "devtools://devtools/?panel=chrome-recorder"},
      {"devtools://devtools/?panel=unsupported", "devtools://devtools/"},
  };

  for (const auto& pair : tests) {
    GURL url = GURL(pair.first);
    url = DevToolsUIBindings::SanitizeFrontendURL(url);
    EXPECT_EQ(pair.second, url.spec());
  }
}

class DevToolsUIBindingsNavigationTest : public testing::Test {
 public:
  content::WebContents* CreateWebContents() {
    return web_contents_factory_.CreateWebContents(&profile_);
  }

 protected:
  content::BrowserTaskEnvironment task_environment_;
  TestingProfile profile_;
  content::TestWebContentsFactory web_contents_factory_;
};

TEST_F(DevToolsUIBindingsNavigationTest,
       BrowserInitiatedNavigationCreatesFrontendHost) {
  content::WebContents* web_contents = CreateWebContents();
  auto bindings = std::make_unique<DevToolsUIBindings>(web_contents);
  EXPECT_FALSE(bindings->has_frontend_host_for_testing());

  content::MockNavigationHandle handle(
      GURL("devtools://devtools/bundled/devtools_app.html"),
      web_contents->GetPrimaryMainFrame());
  handle.set_is_in_primary_main_frame(true);
  handle.set_is_renderer_initiated(false);

  bindings->ReadyToCommitNavigationForTesting(&handle);

  EXPECT_TRUE(bindings->has_frontend_host_for_testing());
}

TEST_F(DevToolsUIBindingsNavigationTest,
       OpenerWithoutDevToolsBindingsRejected) {
  content::WebContents* opener_contents = CreateWebContents();
  content::WebContents* web_contents = CreateWebContents();
  content::WebContentsTester::For(web_contents)->SetOpener(opener_contents);
  content::WebContentsTester::For(web_contents)
      ->SetOriginalOpener(opener_contents);

  auto bindings = std::make_unique<DevToolsUIBindings>(web_contents);

  content::MockNavigationHandle handle(
      GURL("devtools://devtools/bundled/devtools_app.html"),
      web_contents->GetPrimaryMainFrame());
  handle.set_is_in_primary_main_frame(true);
  handle.set_is_renderer_initiated(false);

  bindings->ReadyToCommitNavigationForTesting(&handle);

  EXPECT_FALSE(bindings->has_frontend_host_for_testing());
}

TEST_F(DevToolsUIBindingsNavigationTest,
       OriginalOpenerWithoutDevToolsBindingsRejectedEvenIfOpenerSevered) {
  content::WebContents* original_opener_contents = CreateWebContents();
  content::WebContents* web_contents = CreateWebContents();
  content::WebContentsTester::For(web_contents)
      ->SetOriginalOpener(original_opener_contents);
  // Ensure the live opener is null (simulating `window.opener = null`).
  EXPECT_EQ(nullptr, web_contents->GetOpener());
  EXPECT_TRUE(web_contents->HasLiveOriginalOpenerChain());

  auto bindings = std::make_unique<DevToolsUIBindings>(web_contents);

  content::MockNavigationHandle handle(
      GURL("devtools://devtools/bundled/devtools_app.html"),
      web_contents->GetPrimaryMainFrame());
  handle.set_is_in_primary_main_frame(true);
  handle.set_is_renderer_initiated(false);

  bindings->ReadyToCommitNavigationForTesting(&handle);

  EXPECT_FALSE(bindings->has_frontend_host_for_testing());
}

TEST_F(DevToolsUIBindingsNavigationTest,
       OpenerWithValidDevToolsBindingsAccepted) {
  content::WebContents* opener_contents = CreateWebContents();
  content::WebContentsTester::For(opener_contents)
      ->NavigateAndCommit(
          GURL("devtools://devtools/bundled/devtools_app.html"));
  auto opener_bindings = std::make_unique<DevToolsUIBindings>(opener_contents);
  content::MockNavigationHandle opener_handle(
      GURL("devtools://devtools/bundled/devtools_app.html"),
      opener_contents->GetPrimaryMainFrame());
  opener_handle.set_is_in_primary_main_frame(true);
  opener_handle.set_is_renderer_initiated(false);
  opener_bindings->ReadyToCommitNavigationForTesting(&opener_handle);
  ASSERT_TRUE(opener_bindings->has_frontend_host_for_testing());

  content::WebContents* web_contents = CreateWebContents();
  content::WebContentsTester::For(web_contents)->SetOpener(opener_contents);
  content::WebContentsTester::For(web_contents)
      ->SetOriginalOpener(opener_contents);

  auto bindings = std::make_unique<DevToolsUIBindings>(web_contents);

  content::MockNavigationHandle handle(
      GURL("devtools://devtools/bundled/devtools_app.html"),
      web_contents->GetPrimaryMainFrame());
  handle.set_is_in_primary_main_frame(true);
  handle.set_is_renderer_initiated(false);

  bindings->ReadyToCommitNavigationForTesting(&handle);

  EXPECT_TRUE(bindings->has_frontend_host_for_testing());
}

TEST_F(DevToolsUIBindingsNavigationTest,
       RemoteOpenerWithDevToolsBindingsRejected) {
  content::WebContents* opener_contents = CreateWebContents();
  const GURL kRemoteUrl(
      "devtools://devtools/remote/serve_rev/@12345/inspector.html");
  content::WebContentsTester::For(opener_contents)
      ->NavigateAndCommit(kRemoteUrl);
  auto opener_bindings = std::make_unique<DevToolsUIBindings>(opener_contents);
  content::MockNavigationHandle opener_handle(
      kRemoteUrl, opener_contents->GetPrimaryMainFrame());
  opener_handle.set_is_in_primary_main_frame(true);
  opener_handle.set_is_renderer_initiated(false);
  opener_bindings->ReadyToCommitNavigationForTesting(&opener_handle);
  ASSERT_TRUE(opener_bindings->has_frontend_host_for_testing());

  content::WebContents* web_contents = CreateWebContents();
  content::WebContentsTester::For(web_contents)->SetOpener(opener_contents);
  content::WebContentsTester::For(web_contents)
      ->SetOriginalOpener(opener_contents);

  auto bindings = std::make_unique<DevToolsUIBindings>(web_contents);

  content::MockNavigationHandle handle(GURL("devtools://devtools/blank"),
                                       web_contents->GetPrimaryMainFrame());
  handle.set_is_in_primary_main_frame(true);
  handle.set_is_renderer_initiated(true);

  bindings->ReadyToCommitNavigationForTesting(&handle);

  EXPECT_FALSE(bindings->has_frontend_host_for_testing());
}

TEST_F(DevToolsUIBindingsNavigationTest,
       RemoteOriginalOpenerRejectedEvenIfOpenerSevered) {
  content::WebContents* original_opener_contents = CreateWebContents();
  const GURL kRemoteUrl(
      "devtools://devtools/remote/serve_rev/@12345/inspector.html");
  content::WebContentsTester::For(original_opener_contents)
      ->NavigateAndCommit(kRemoteUrl);
  auto opener_bindings =
      std::make_unique<DevToolsUIBindings>(original_opener_contents);
  content::MockNavigationHandle opener_handle(
      kRemoteUrl, original_opener_contents->GetPrimaryMainFrame());
  opener_handle.set_is_in_primary_main_frame(true);
  opener_handle.set_is_renderer_initiated(false);
  opener_bindings->ReadyToCommitNavigationForTesting(&opener_handle);
  ASSERT_TRUE(opener_bindings->has_frontend_host_for_testing());

  content::WebContents* web_contents = CreateWebContents();
  content::WebContentsTester::For(web_contents)
      ->SetOriginalOpener(original_opener_contents);
  EXPECT_EQ(nullptr, web_contents->GetOpener());
  EXPECT_TRUE(web_contents->HasLiveOriginalOpenerChain());

  auto bindings = std::make_unique<DevToolsUIBindings>(web_contents);

  content::MockNavigationHandle handle(GURL("devtools://devtools/blank"),
                                       web_contents->GetPrimaryMainFrame());
  handle.set_is_in_primary_main_frame(true);
  handle.set_is_renderer_initiated(true);

  bindings->ReadyToCommitNavigationForTesting(&handle);

  EXPECT_FALSE(bindings->has_frontend_host_for_testing());
}

TEST_F(DevToolsUIBindingsNavigationTest,
       RendererInitiatedNavigationWithoutOpenerRejected) {
  content::WebContents* web_contents = CreateWebContents();
  EXPECT_FALSE(web_contents->HasLiveOriginalOpenerChain());

  auto bindings = std::make_unique<DevToolsUIBindings>(web_contents);

  content::MockNavigationHandle handle(GURL("devtools://devtools/blank"),
                                       web_contents->GetPrimaryMainFrame());
  handle.set_is_in_primary_main_frame(true);
  handle.set_is_renderer_initiated(true);

  bindings->ReadyToCommitNavigationForTesting(&handle);

  EXPECT_FALSE(bindings->has_frontend_host_for_testing());
}

TEST_F(DevToolsUIBindingsNavigationTest,
       RemoteFrontendRendererNavigationDoesNotBecomeLocal) {
  content::WebContents* opener_contents = CreateWebContents();
  const GURL kRemoteUrl(
      "devtools://devtools/remote/serve_rev/@12345/inspector.html");
  content::WebContentsTester::For(opener_contents)
      ->NavigateAndCommit(kRemoteUrl);
  auto opener_bindings = std::make_unique<DevToolsUIBindings>(opener_contents);
  content::MockNavigationHandle opener_handle(
      kRemoteUrl, opener_contents->GetPrimaryMainFrame());
  opener_handle.set_is_in_primary_main_frame(true);
  opener_handle.set_is_renderer_initiated(false);
  opener_bindings->ReadyToCommitNavigationForTesting(&opener_handle);
  ASSERT_TRUE(opener_bindings->has_frontend_host_for_testing());

  // Renderer-initiated navigation of the remote opener to a local URL
  // (devtools://devtools/blank) must not upgrade the opener to local.
  const GURL kBlankUrl("devtools://devtools/blank");
  content::MockNavigationHandle self_nav_handle(
      kBlankUrl, opener_contents->GetPrimaryMainFrame());
  self_nav_handle.set_is_in_primary_main_frame(true);
  self_nav_handle.set_is_renderer_initiated(true);
  opener_bindings->ReadyToCommitNavigationForTesting(&self_nav_handle);
  content::WebContentsTester::For(opener_contents)
      ->NavigateAndCommit(kBlankUrl);

  content::WebContents* popup_contents = CreateWebContents();
  content::WebContentsTester::For(popup_contents)->SetOpener(opener_contents);
  content::WebContentsTester::For(popup_contents)
      ->SetOriginalOpener(opener_contents);

  auto popup_bindings = std::make_unique<DevToolsUIBindings>(popup_contents);
  content::MockNavigationHandle popup_handle(
      kBlankUrl, popup_contents->GetPrimaryMainFrame());
  popup_handle.set_is_in_primary_main_frame(true);
  popup_handle.set_is_renderer_initiated(true);
  popup_bindings->ReadyToCommitNavigationForTesting(&popup_handle);

  EXPECT_FALSE(popup_bindings->has_frontend_host_for_testing());
}

class DevToolsUIBindingsSyncInfoTest : public testing::Test {
 public:
  void SetUp() override {
    SyncServiceFactory::GetInstance()->SetTestingFactory(
        &profile_, base::BindRepeating([](content::BrowserContext*) {
          return static_cast<std::unique_ptr<KeyedService>>(
              std::make_unique<syncer::TestSyncService>());
        }));
    sync_service_ = static_cast<syncer::TestSyncService*>(
        SyncServiceFactory::GetForProfile(&profile_));
  }

 protected:
  content::BrowserTaskEnvironment browser_task_environment_;
  signin::IdentityTestEnvironment identity_test_env_;

  TestingProfile profile_;
  raw_ptr<syncer::TestSyncService> sync_service_;
};

TEST_F(DevToolsUIBindingsSyncInfoTest, SyncDisabled) {
  sync_service_->SetSignedOut();

  base::DictValue info =
      DevToolsUIBindings::GetSyncInformationForProfile(&profile_);

  EXPECT_EQ(
      base::FeatureList::IsEnabled(switches::kEnablePreferencesAccountStorage),
      info.FindBool("isSyncActive").value());
}

TEST_F(DevToolsUIBindingsSyncInfoTest, PreferencesNotSynced) {
  sync_service_->GetUserSettings()->SetSelectedTypes(
      /*sync_everything=*/false,
      /*types=*/{syncer::UserSelectableType::kBookmarks});

  base::DictValue info =
      DevToolsUIBindings::GetSyncInformationForProfile(&profile_);

  EXPECT_THAT(info.FindBool("isSyncActive"), testing::Optional(true));
  EXPECT_THAT(info.FindBool("arePreferencesSynced"), testing::Optional(false));
}

TEST_F(DevToolsUIBindingsSyncInfoTest, ImageAlwaysProvided) {
  AccountInfo account_info = identity_test_env_.MakePrimaryAccountAvailable(
      "sync@devtools.dev", signin::ConsentLevel::kSignin);
  sync_service_->SetSignedIn(signin::ConsentLevel::kSignin, account_info);

  EXPECT_FALSE(account_info.GetAvatarImage().has_value());

  base::DictValue info =
      DevToolsUIBindings::GetSyncInformationForProfile(&profile_);

  EXPECT_EQ(*info.FindString("accountEmail"), "sync@devtools.dev");
  EXPECT_NE(info.FindString("accountImage"), nullptr);
}

class DevToolsUIBindingsHostConfigTest : public testing::Test {
 public:
  void SetUp() override { profile_ = std::make_unique<TestingProfile>(); }

  void TearDown() override { profile_.reset(); }

 protected:
  content::BrowserTaskEnvironment task_environment_;
  std::unique_ptr<TestingProfile> profile_;
};

TEST_F(DevToolsUIBindingsHostConfigTest, GetHostConfigBasic) {
  base::DictValue result =
      DevToolsUIBindings::GetHostConfigDictionary(profile_.get());

  // Check some basic keys that should always be present.
  EXPECT_TRUE(result.FindDict("devToolsProtocolMonitor"));
  EXPECT_TRUE(result.FindDict("devToolsFlexibleLayout"));

  // The AI and Google Developer Program keys are not present.
  EXPECT_FALSE(result.FindDict("aidaAvailability"));
  EXPECT_FALSE(result.FindDict("devToolsConsoleInsights"));
  EXPECT_FALSE(result.FindDict("devToolsGdpProfilesAvailability"));
}

TEST_F(DevToolsUIBindingsHostConfigTest, GetHostConfigWithFeatures) {
  // Verify initial state of features.
  base::DictValue initial_config =
      DevToolsUIBindings::GetHostConfigDictionary(profile_.get());

  const base::DictValue* initial_protocol_monitor =
      initial_config.FindDict("devToolsProtocolMonitor");
  ASSERT_TRUE(initial_protocol_monitor);
  EXPECT_FALSE(initial_protocol_monitor->FindBool("enabled").value_or(true));

  const base::DictValue* initial_instrumentation_breakpoints =
      initial_config.FindDict("devToolsInstrumentationBreakpoints");
  ASSERT_TRUE(initial_instrumentation_breakpoints);
  EXPECT_FALSE(
      initial_instrumentation_breakpoints->FindBool("enabled").value_or(true));

  const base::DictValue* initial_source_map_scopes =
      initial_config.FindDict("devToolsSourceMapScopesInSourcesPanel");
  ASSERT_TRUE(initial_source_map_scopes);
  EXPECT_FALSE(
      initial_source_map_scopes->FindBool("enabled").value_or(true));

  // Enable features.
  base::test::ScopedFeatureList scoped_feature_list;
  scoped_feature_list.InitWithFeatures(
      {::features::kDevToolsProtocolMonitor,
       ::features::kDevToolsInstrumentationBreakpoints,
       ::features::kDevToolsSourceMapScopesInSourcesPanel},
      {});

  // Verify state of features after enabling them.
  base::DictValue result =
      DevToolsUIBindings::GetHostConfigDictionary(profile_.get());

  const base::DictValue* protocol_monitor =
      result.FindDict("devToolsProtocolMonitor");
  ASSERT_TRUE(protocol_monitor);
  EXPECT_TRUE(protocol_monitor->FindBool("enabled").value_or(false));

  const base::DictValue* instrumentation_breakpoints =
      result.FindDict("devToolsInstrumentationBreakpoints");
  ASSERT_TRUE(instrumentation_breakpoints);
  EXPECT_TRUE(
      instrumentation_breakpoints->FindBool("enabled").value_or(false));

  const base::DictValue* source_map_scopes =
      result.FindDict("devToolsSourceMapScopesInSourcesPanel");
  ASSERT_TRUE(source_map_scopes);
  EXPECT_TRUE(source_map_scopes->FindBool("enabled").value_or(false));
}

class DevToolsUIBindingsDirectoryPermissionDialogTest : public testing::Test {
 protected:
  class DialogModelHostForTesting : public ui::DialogModelHost {
   public:
    using DialogModelHost::GetPassKey;
  };

  std::unique_ptr<ui::DialogModel> CreateDialogModel() {
    return DevToolsUIBindings::CreateDirectoryPermissionDialogForTesting(
        "/tmp/example-project",
        base::BindLambdaForTesting([&](bool allowed) { result_ = allowed; }));
  }

  std::unique_ptr<ui::TestDialogModelHost> CreateDialogModelHost() {
    return std::make_unique<ui::TestDialogModelHost>(CreateDialogModel());
  }

  bool CallbackWasCalled() const { return result_.has_value(); }
  bool Result() const {
    CHECK(result_.has_value());
    return *result_;
  }

 private:
  std::optional<bool> result_;
};

TEST_F(DevToolsUIBindingsDirectoryPermissionDialogTest, Accept) {
  auto host = CreateDialogModelHost();

  ui::TestDialogModelHost::Accept(std::move(host));

  ASSERT_TRUE(CallbackWasCalled());
  EXPECT_TRUE(Result());
}

TEST_F(DevToolsUIBindingsDirectoryPermissionDialogTest, Cancel) {
  auto host = CreateDialogModelHost();

  ui::TestDialogModelHost::Cancel(std::move(host));

  ASSERT_TRUE(CallbackWasCalled());
  EXPECT_FALSE(Result());
}

TEST_F(DevToolsUIBindingsDirectoryPermissionDialogTest, Close) {
  auto host = CreateDialogModelHost();

  ui::TestDialogModelHost::Close(std::move(host));

  ASSERT_TRUE(CallbackWasCalled());
  EXPECT_FALSE(Result());
}

TEST_F(DevToolsUIBindingsDirectoryPermissionDialogTest, DestroyWithoutAction) {
  auto host = CreateDialogModelHost();

  ui::TestDialogModelHost::DestroyWithoutAction(std::move(host));

  EXPECT_FALSE(CallbackWasCalled());
}

TEST_F(DevToolsUIBindingsDirectoryPermissionDialogTest,
       CancelButtonInitiallyFocused) {
  auto host = CreateDialogModelHost();

  ui::ElementIdentifier cancel_id =
      host->GetId(ui::TestDialogModelHost::ButtonId::kCancel);
  EXPECT_TRUE(cancel_id);
  EXPECT_EQ(host->GetInitiallyFocusedField(), cancel_id);
}

TEST_F(DevToolsUIBindingsDirectoryPermissionDialogTest,
       DefaultButtonOverriddenToNone) {
  auto dialog = CreateDialogModel();

  EXPECT_EQ(
      dialog->override_default_button(DialogModelHostForTesting::GetPassKey()),
      ui::mojom::DialogButton::kNone);
}

TEST_F(DevToolsUIBindingsDirectoryPermissionDialogTest, EnableInputProtection) {
  auto host = CreateDialogModelHost();

  EXPECT_TRUE(host->GetEnableInputProtection());
}
