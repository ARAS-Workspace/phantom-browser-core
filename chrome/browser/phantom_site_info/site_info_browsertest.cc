// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/site_info.h"

#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "base/command_line.h"
#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/path_service.h"
#include "base/run_loop.h"
#include "base/strings/strcat.h"
#include "base/test/run_until.h"
#include "base/threading/thread_restrictions.h"
#include "base/time/time.h"
#include "base/values.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/profiles/profile_test_util.h"
#include "chrome/browser/ui/browser.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/common/chrome_paths.h"
#include "chrome/common/chrome_switches.h"
#include "chrome/common/pref_names.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/test/base/in_process_browser_test.h"
#include "chrome/test/base/ui_test_utils.h"
#include "components/download/public/common/download_item.h"
#include "components/embedder_support/user_agent_utils.h"
#include "components/language/core/browser/pref_names.h"
#include "components/permissions/permission_request_manager.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/cpu_performance.h"
#include "content/public/browser/download_manager.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/service_worker_context.h"
#include "content/public/browser/storage_partition.h"
#include "content/public/test/browser_test.h"
#include "content/public/test/browser_test_utils.h"
#include "content/public/test/download_test_observer.h"
#include "content/public/test/file_system_chooser_test_helpers.h"
#include "content/public/test/hit_test_region_observer.h"
#include "content/public/test/test_devtools_protocol_client.h"
#include "net/dns/mock_host_resolver.h"
#include "net/nqe/effective_connection_type.h"
#include "net/test/embedded_test_server/embedded_test_server.h"
#include "net/test/embedded_test_server/http_request.h"
#include "net/test/embedded_test_server/http_response.h"
#include "services/network/public/cpp/network_quality_tracker.h"
#include "storage/browser/quota/quota_settings.h"
#include "third_party/blink/public/common/input/web_mouse_event.h"
#include "third_party/blink/public/mojom/frame/user_activation_notification_type.mojom.h"
#include "ui/base/base_window.h"
#include "ui/gfx/geometry/point.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/shell_dialogs/select_file_dialog.h"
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
    const readGpu = () => {
      const gl = new OffscreenCanvas(1, 1).getContext('webgl');
      const info = gl && gl.getExtension('WEBGL_debug_renderer_info');
      return info ? [gl.getParameter(info.UNMASKED_VENDOR_WEBGL),
                     gl.getParameter(info.UNMASKED_RENDERER_WEBGL)].join('/') :
                    'none';
    };
    const readConnection = () => {
      const {effectiveType, rtt, downlink} = navigator.connection;
      return [effectiveType, rtt, downlink].join(' ');
    };
    const readDevice = async () => [
      (await navigator.userAgentData.getHighEntropyValues(['architecture']))
          .architecture,
      navigator.hardwareConcurrency, navigator.deviceMemory, readGpu()
    ].join(' ');
    // In MB and without the usage, in each API that has a quota.
    const readQuota = async () => {
      const estimates = [
        await navigator.storage.estimate(),
        await (await navigator.storageBuckets.open('quota')).estimate()
      ];
      if (navigator.webkitTemporaryStorage) {
        estimates.push(await new Promise(
            resolve => navigator.webkitTemporaryStorage.queryUsageAndQuota(
                (usage, quota) => resolve({usage, quota}))));
      }
      return estimates.map(({usage, quota}) => (quota - usage) / 2 ** 20)
          .join(' ');
    };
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
    const first = read();
    onmessage = async e => e.ports[0].postMessage(
        await {version: readVersion, device: readDevice, quota: readQuota, read,
               connection: readConnection, first: () => first}[e.data]());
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
  // The page has the values that came with its request.
  auto header = [&request](const char* name) {
    const auto value = request.headers.find(name);
    return value == request.headers.end() ? std::string("none") : value->second;
  };
  const std::string connection = base::StrCat(
      {header("ect"), " ", header("rtt"), " ", header("downlink")});
  if (request.relative_url == "/connection") {
    response->set_content(connection);
    return response;
  }
  response->set_content_type("text/html");
  response->AddCustomHeader(
      "Accept-CH",
      "Sec-CH-UA-Platform-Version, Sec-CH-UA-Arch, Sec-CH-Device-Memory, "
      "ECT, RTT, Downlink");
  response->set_content(base::StrCat(
      {"<body data-version='", header("sec-ch-ua-platform-version"),
       "' data-device='", header("sec-ch-ua-arch"), " ",
       header("sec-ch-device-memory"), "' data-connection='", connection,
       "'><script>", kRead, kPage, "</script></body>"}));
  return response;
}

constexpr char kNewYorkGerman[] =
    "America/New_York America/New_York -300 de-DE 1.234,5";

// The latitude, the longitude and the accuracy, or the code of the error.
constexpr char kPosition[] = R"(
    new Promise(resolve => navigator.geolocation.getCurrentPosition(
        ({coords}) => resolve(
            [coords.latitude, coords.longitude, coords.accuracy].join()),
        error => resolve('error ' + error.code)))
)";

void AnswerPermissionRequests(
    content::WebContents* contents,
    permissions::PermissionRequestManager::AutoResponseType answer) {
  permissions::PermissionRequestManager::FromWebContents(contents)
      ->set_auto_response_for_test(answer);
}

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

class SiteInfoCaptureBrowserTest : public SiteInfoBrowserTest {
  void SetUpCommandLine(base::CommandLine* command_line) override {
    command_line->AppendSwitchASCII(
        switches::kAutoSelectTabCaptureSourceByTitle, "Captured");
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
  for (const auto& [host, value] : {std::pair("a.test", ""),
                                    {"b.test", "15.0.0"},
                                    {"c.test", "6.8.0 (custom)"}}) {
    SCOPED_TRACE(value);
    const std::string expected = *value ? value : real;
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

// The processor, the memory and the GPU are the same in a page, a frame of
// another site, each type of worker and the headers.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, Device) {
  Navigate(browser(), "a.test");
  const std::string real =
      content::EvalJs(web_contents(), "readDevice()").ExtractString();
  const std::string real_gpu =
      content::EvalJs(web_contents(), "readGpu()").ExtractString();

  prefs()->SetString(phantom_site_info::kArchitecturePref, "x86");
  prefs()->SetString(phantom_site_info::kHardwareConcurrencyPref, "6");
  prefs()->SetString(phantom_site_info::kDeviceMemoryPref, "8");
  prefs()->SetString(phantom_site_info::kWebGLVendorPref, "Vendor (Test)");
  prefs()->SetString(phantom_site_info::kWebGLRendererPref, "Renderer 1");
  // A machine without WebGL has no name to replace.
  const std::string gpu =
      real_gpu == "none" ? "none" : "Vendor (Test)/Renderer 1";
  EXPECT_TRUE(base::test::RunUntil(
      [&] { return content::EvalJs(web_contents(), "readGpu()") == gpu; }));
  EXPECT_EQ(6,
            content::EvalJs(web_contents(), "navigator.hardwareConcurrency"));

  Navigate(browser(), "b.test");
  Navigate(browser(), "b.test");
  const std::string chosen = base::StrCat({"x86 6 8 ", gpu});
  EXPECT_EQ("\"x86\" 8",
            content::EvalJs(web_contents(), "document.body.dataset.device"));
  EXPECT_EQ(chosen, content::EvalJs(web_contents(), "readDevice()"));
  for (const char* ask : {"askWorker('device')", "askSharedWorker('device')",
                          "askServiceWorker('device')"}) {
    EXPECT_EQ(chosen, content::EvalJs(web_contents(), ask)) << ask;
  }
  ASSERT_TRUE(content::ExecJs(
      web_contents(),
      content::JsReplace("new Promise(resolve => {"
                         "  const frame = document.createElement('iframe');"
                         "  frame.onload = resolve;"
                         "  frame.src = $1;"
                         "  document.body.append(frame);"
                         "})",
                         embedded_https_test_server().GetURL("a.test", "/"))));
  EXPECT_EQ(chosen, content::EvalJs(content::ChildFrameAt(web_contents(), 0),
                                    "readDevice()"));

  // The settings page shows the real values.
  ASSERT_TRUE(ui_test_utils::NavigateToURL(browser(),
                                           GURL(chrome::kChromeUIVersionURL)));
  EXPECT_NE(6, content::EvalJs(web_contents(), "navigator.hardwareConcurrency",
                               content::EXECUTE_SCRIPT_DEFAULT_OPTIONS,
                               /*world_id=*/1));

  for (const phantom_site_info::Field& field : phantom_site_info::GetFields()) {
    prefs()->ClearPref(field.pref);
  }
  Navigate(browser(), "a.test");
  EXPECT_EQ(real, content::EvalJs(web_contents(), "readDevice()"));
}

// An adapter has the chosen names from the next request on.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, WebGpu) {
  constexpr char kAdapter[] = R"(
      (async () => {
        const adapter = await navigator.gpu?.requestAdapter();
        return adapter ? [adapter.info.vendor, adapter.info.architecture]
                             .join('/') : 'none';
      })())";
  Navigate(browser(), "a.test");
  const std::string real =
      content::EvalJs(web_contents(), kAdapter).ExtractString();
  if (real == "none") {
    GTEST_SKIP() << "This machine has no adapter.";
  }
  prefs()->SetString(phantom_site_info::kWebGPUVendorPref, "vendor");
  prefs()->SetString(phantom_site_info::kWebGPUArchitecturePref, "family-1");
  EXPECT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(), kAdapter) == "vendor/family-1";
  }));
  prefs()->ClearPref(phantom_site_info::kWebGPUVendorPref);
  prefs()->ClearPref(phantom_site_info::kWebGPUArchitecturePref);
  EXPECT_TRUE(base::test::RunUntil(
      [&] { return content::EvalJs(web_contents(), kAdapter) == real; }));
}

// The tier of the processor follows the number of processors.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, ProcessorTier) {
  Navigate(browser(), "a.test");
  const int real_tier =
      content::EvalJs(web_contents(), "navigator.cpuPerformance").ExtractInt();
  prefs()->SetString(phantom_site_info::kHardwareConcurrencyPref, "2");
  EXPECT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(), "navigator.cpuPerformance") ==
           static_cast<int>(content::cpu_performance::GetTierForCores(2));
  }));
  prefs()->SetInteger(prefs::kCpuPerformanceTierOverride, 3);
  EXPECT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(), "navigator.cpuPerformance") == 3;
  }));
  prefs()->ClearPref(prefs::kCpuPerformanceTierOverride);
  prefs()->ClearPref(phantom_site_info::kHardwareConcurrencyPref);
  EXPECT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(), "navigator.cpuPerformance") ==
           real_tier;
  }));
}

// A service worker that starts in a new process, ahead of a page.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, ServiceWorkerInNewProcess) {
  Navigate(browser(), "a.test");
  ASSERT_TRUE(content::ExecJs(web_contents(), "askServiceWorker('read')"));
  SetNewYorkAndGerman();
  content::ServiceWorkerContext* context = browser()
                                               ->GetProfile()
                                               ->GetDefaultStoragePartition()
                                               ->GetServiceWorkerContext();
  Navigate(browser(), "b.test");
  base::RunLoop stopped;
  context->StopAllServiceWorkers(stopped.QuitClosure());
  stopped.Run();
  Navigate(browser(), "a.test");
  EXPECT_EQ(kNewYorkGerman,
            content::EvalJs(web_contents(), "askServiceWorker('first')"));
}

// The size of the screen and the height of the bars are the same in a page and
// in a frame of another site, and the window fits in them.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, Screen) {
  constexpr char kScreen[] =
      "[screen.width, screen.height, screen.availWidth, screen.availHeight,"
      " screen.availLeft, screen.isExtended, outerWidth <= screen.availWidth,"
      " screenX >= 0 && screenX + outerWidth <= screen.width,"
      " matchMedia(`(device-width: ${screen.width}px)`).matches].join(' ')";
  constexpr char kChosen[] = "1000 700 1000 650 0 false true true true";
  constexpr char kSize[] = "screen.width + 'x' + screen.height";
  Navigate(browser(), "a.test");
  const std::string real =
      content::EvalJs(web_contents(), kSize).ExtractString();
  ASSERT_NE("1000x700", real);
  ASSERT_TRUE(content::ExecJs(
      web_contents(),
      content::JsReplace("window.changes = 0;"
                         "screen.onchange = () => ++changes;"
                         "new Promise(resolve => {"
                         "  const frame = document.createElement('iframe');"
                         "  frame.onload = () => resolve();"
                         "  frame.src = $1;"
                         "  document.body.append(frame);"
                         "})",
                         embedded_https_test_server().GetURL("b.test", "/"))));
  content::RenderFrameHost* frame = content::ChildFrameAt(web_contents(), 0);

  prefs()->SetString(phantom_site_info::kScreenSizePref, "1000x700");
  prefs()->SetString(phantom_site_info::kScreenBarsPref, "50");
  EXPECT_TRUE(base::test::RunUntil(
      [&] { return content::EvalJs(web_contents(), kScreen) == kChosen; }));
  EXPECT_TRUE(base::test::RunUntil(
      [&] { return content::EvalJs(frame, kScreen) == kChosen; }));
  EXPECT_TRUE(base::test::RunUntil(
      [&] { return content::EvalJs(web_contents(), "changes") == 1; }));

  Navigate(browser(), "c.test");
  EXPECT_EQ(kChosen, content::EvalJs(web_contents(), kScreen));
  EXPECT_EQ("landscape-primary 0",
            content::EvalJs(web_contents(),
                            "screen.orientation.type + ' ' +"
                            "screen.orientation.angle"));

  // The pages of the browser see the real screen.
  ASSERT_TRUE(ui_test_utils::NavigateToURL(browser(),
                                           GURL(chrome::kChromeUIVersionURL)));
  EXPECT_EQ(real, content::EvalJs(web_contents(), kSize,
                                  content::EXECUTE_SCRIPT_DEFAULT_OPTIONS,
                                  /*world_id=*/1));

  prefs()->ClearPref(phantom_site_info::kScreenSizePref);
  prefs()->ClearPref(phantom_site_info::kScreenBarsPref);
  Navigate(browser(), "a.test");
  EXPECT_EQ(real, content::EvalJs(web_contents(), kSize));
}

// The positions of events move together with the window, in a page and in a
// frame of another site.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, ScreenEvents) {
  // The right side is outside of a screen with a width of 1000.
  browser()->GetWindow()->SetBounds(gfx::Rect(150, 50, 900, 600));
  Navigate(browser(), "a.test");
  ASSERT_TRUE(content::ExecJs(
      web_contents(),
      content::JsReplace(
          "new Promise(resolve => {"
          "  const frame = document.createElement('iframe');"
          "  frame.style = 'position: fixed; left: 0; top: 200px;"
          "                 width: 200px; height: 100px; border: 0';"
          "  frame.onload = () => resolve();"
          "  frame.src = $1;"
          "  document.body.append(frame);"
          "})",
          embedded_https_test_server().GetURL("b.test", "/"))));
  content::RenderFrameHost* frame = content::ChildFrameAt(web_contents(), 0);
  content::WaitForHitTestData(frame);
  ASSERT_TRUE(base::test::RunUntil(
      [&] { return content::EvalJs(web_contents(), "outerWidth") == 900; }));
  const int real_x = content::EvalJs(web_contents(), "screenX").ExtractInt();

  prefs()->SetString(phantom_site_info::kScreenSizePref, "1000x700");
  ASSERT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(), "screen.width") == 1000 &&
           content::EvalJs(frame, "screen.width") == 1000;
  }));
  const int x = content::EvalJs(web_contents(), "screenX").ExtractInt();
  ASSERT_EQ(100, x);
  ASSERT_LT(x, real_x);

  auto click = [&](const content::ToRenderFrameHost& target,
                   const gfx::Point& point) {
    EXPECT_TRUE(content::ExecJs(
        target,
        "window.clicked = new Promise(resolve => addEventListener('click',"
        "    e => resolve(Math.round(e.screenX)), {once: true})); 0"));
    content::SimulateMouseClickAt(web_contents(), /*modifiers=*/0,
                                  blink::WebMouseEvent::Button::kLeft, point);
    return content::EvalJs(target, "clicked").ExtractInt();
  };
  const int left = web_contents()->GetContainerBounds().x() + x - real_x;
  EXPECT_EQ(left + 300, click(web_contents(), gfx::Point(300, 50)));
  EXPECT_EQ(left + 50, click(frame, gfx::Point(50, 250)));
}

// A page cannot find the size of the real screen with a request for a large
// window.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, ScreenRequests) {
  prefs()->SetString(phantom_site_info::kScreenSizePref, "1000x700");
  prefs()->SetString(phantom_site_info::kScreenBarsPref, "50");
  Navigate(browser(), "a.test");
  // The browser does not resize the window of a tab. Until it says so, the page
  // reads what it asked for.
  EXPECT_EQ("1000x650", content::EvalJs(web_contents(),
                                        "resizeTo(99999, 99999);"
                                        "outerWidth + 'x' + outerHeight"));

  ASSERT_TRUE(content::ExecJs(
      web_contents(),
      content::JsReplace("window.popup = window.open($1, '_blank',"
                         "    'left=0,top=0,width=5000,height=5000');"
                         "0",
                         embedded_https_test_server().GetURL("a.test", "/"))));
  EXPECT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(),
                           "popup.innerWidth > 100 &&"
                           "popup.innerWidth <= 1000 &&"
                           "popup.innerHeight <= 650") == true;
  }));
}

// A page, its frames and workers and the headers of both types of requests have
// the numbers of the chosen connection, without noise.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, Connection) {
  for (const auto& [host, type, text] :
       {std::tuple("a.test", "slow-2g", "slow-2g 3000 0.05"),
        std::tuple("b.test", "2g", "2g 1800 0.1"),
        std::tuple("c.test", "3g", "3g 450 0.4"),
        std::tuple("d.test", "4g", "4g 50 10")}) {
    SCOPED_TRACE(type);
    const std::string expected = text;
    prefs()->SetString(phantom_site_info::kConnectionPref, type);
    // The first visit brings the Accept-CH header.
    Navigate(browser(), host);
    Navigate(browser(), host);
    EXPECT_EQ(expected, content::EvalJs(web_contents(),
                                        "document.body.dataset.connection"));
    EXPECT_EQ(expected,
              content::EvalJs(
                  web_contents(),
                  "fetch('/connection').then(response => response.text())"));
    EXPECT_EQ(expected, content::EvalJs(web_contents(), "readConnection()"));
    for (const char* ask :
         {"askWorker('connection')", "askSharedWorker('connection')",
          "askServiceWorker('connection')"}) {
      EXPECT_EQ(expected, content::EvalJs(web_contents(), ask)) << ask;
    }
  }

  ASSERT_TRUE(content::ExecJs(
      web_contents(),
      content::JsReplace("new Promise(resolve => {"
                         "  const frame = document.createElement('iframe');"
                         "  frame.onload = resolve;"
                         "  frame.src = $1;"
                         "  document.body.append(frame);"
                         "})",
                         embedded_https_test_server().GetURL("a.test", "/"))));
  EXPECT_EQ("4g 50 10",
            content::EvalJs(content::ChildFrameAt(web_contents(), 0),
                            "readConnection()"));
}

// A page can hold the object of a frame that it removed.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, ConnectionOfRemovedFrame) {
  prefs()->SetString(phantom_site_info::kConnectionPref, "3g");
  Navigate(browser(), "a.test");
  EXPECT_EQ("3g 450 0.4", content::EvalJs(web_contents(), R"(
      (() => {
        const frame = document.createElement('iframe');
        document.body.append(frame);
        const {connection} = frame.contentWindow.navigator;
        frame.remove();
        return [connection.effectiveType, connection.rtt, connection.downlink]
            .join(' ');
      })())"));
}

// An open page and its worker get one event for each choice, and none for the
// network behind it.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, ConnectionChange) {
  auto measure = [](net::EffectiveConnectionType type, base::TimeDelta rtt,
                    int kbps) {
    network::NetworkQualityTracker* tracker =
        g_browser_process->network_quality_tracker();
    tracker->ReportEffectiveConnectionTypeForTesting(type);
    tracker->ReportRTTsAndThroughputForTesting(rtt, kbps);
  };
  auto wait_for = [this](const char* condition) {
    return base::test::RunUntil([&] {
      return content::EvalJs(web_contents(), condition).ExtractBool();
    });
  };

  measure(net::EFFECTIVE_CONNECTION_TYPE_2G, base::Milliseconds(1600), 300);
  Navigate(browser(), "a.test");
  ASSERT_TRUE(
      wait_for("navigator.connection.effectiveType == '2g' &&"
               "    navigator.connection.rtt > 1000"));
  ASSERT_TRUE(content::ExecJs(web_contents(), R"(
      window.changes = [];
      window.workerChanges = [];
      navigator.connection.onchange = () => changes.push(readConnection());
      new Promise(resolve => {
        const source = `
            const {connection} = navigator;
            connection.onchange = () => postMessage(
                [connection.effectiveType, connection.rtt, connection.downlink]
                    .join(' '));
            postMessage('ready');`;
        window.listener =
            new Worker(URL.createObjectURL(new Blob([source])));
        listener.onmessage = e =>
            e.data == 'ready' ? resolve() : workerChanges.push(e.data);
      }))"));

  prefs()->SetString(phantom_site_info::kConnectionPref, "3g");
  EXPECT_TRUE(wait_for("changes.length > 0 && workerChanges.length > 0"));
  measure(net::EFFECTIVE_CONNECTION_TYPE_SLOW_2G, base::Seconds(3), 50);
  prefs()->SetString(phantom_site_info::kConnectionPref, "4g");
  EXPECT_TRUE(wait_for("changes.length > 1 && workerChanges.length > 1"));
  EXPECT_EQ("3g 450 0.4,4g 50 10",
            content::EvalJs(web_contents(), "changes.join()"));
  EXPECT_EQ("3g 450 0.4,4g 50 10",
            content::EvalJs(web_contents(), "workerChanges.join()"));

  // The measured connection comes back as it is now.
  prefs()->ClearPref(phantom_site_info::kConnectionPref);
  EXPECT_TRUE(
      wait_for("changes.at(-1).startsWith('slow-2g') &&"
               "    workerChanges.at(-1).startsWith('slow-2g')"));
  EXPECT_EQ(3, content::EvalJs(web_contents(), "changes.length"));
}

// The pages of the browser have the measured connection.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, ConnectionInWebUi) {
  g_browser_process->network_quality_tracker()
      ->ReportEffectiveConnectionTypeForTesting(
          net::EFFECTIVE_CONNECTION_TYPE_2G);
  prefs()->SetString(phantom_site_info::kConnectionPref, "4g");
  ASSERT_TRUE(ui_test_utils::NavigateToURL(browser(),
                                           GURL(chrome::kChromeUIVersionURL)));
  EXPECT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(), "navigator.connection.effectiveType",
                           content::EXECUTE_SCRIPT_DEFAULT_OPTIONS,
                           /*world_id=*/1) == "2g";
  }));
}

// The workers that run when the user changes the settings.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, SystemInRunningWorkers) {
  const std::string real =
      embedder_support::GetUserAgentMetadata().platform_version;
  constexpr const char* kAsk[] = {"askWorker", "askSharedWorker",
                                  "askServiceWorker"};
  Navigate(browser(), "a.test");
  for (const char* ask : kAsk) {
    EXPECT_EQ(real, content::EvalJs(web_contents(),
                                    base::StrCat({ask, "('version')"})))
        << ask;
  }
  for (const auto& [version, architecture] :
       {std::pair("15.0.0", "x86"), {"14.0.0", "arm"}}) {
    prefs()->SetString(phantom_site_info::kOsVersionPref, version);
    prefs()->SetString(phantom_site_info::kArchitecturePref, architecture);
    for (const char* ask : kAsk) {
      SCOPED_TRACE(ask);
      EXPECT_TRUE(base::test::RunUntil([&] {
        return content::EvalJs(web_contents(),
                               base::StrCat({ask, "('version')"})) == version;
      }));
      EXPECT_TRUE(
          content::EvalJs(web_contents(), base::StrCat({ask, "('device')"}))
              .ExtractString()
              .starts_with(base::StrCat({architecture, " "})));
    }
  }
}

// A site finds the quota from the error of a file that is too large.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, StorageQuotaOfErrors) {
  constexpr char kFits[] = R"(
      (async () => {
        const directory = await navigator.storage.getDirectory();
        const file = await directory.getFileHandle('file', {create: true});
        const fits = [];
        for (const size of [1900, 2100]) {
          const writable = await file.createWritable();
          try {
            await writable.truncate(size * 2 ** 20);
            await writable.abort();
            fits.push(true);
          } catch (error) {
            fits.push(error.name);
          }
        }
        return fits.join(' ');
      })())";
  // The tests have a quota of 1 GB, less than one that can be chosen.
  static storage::QuotaSettings quota_settings =
      storage::GetHardCodedSettings(int64_t{20} << 30);
  content::StoragePartition::SetDefaultQuotaSettingsForTesting(&quota_settings);
  Navigate(browser(), "a.test");
  EXPECT_EQ("true true", content::EvalJs(web_contents(), kFits));
  prefs()->SetString(phantom_site_info::kStorageQuotaPref, "2000");
  EXPECT_TRUE(base::test::RunUntil([&] {
    return content::EvalJs(web_contents(), "readQuota()")
        .ExtractString()
        .starts_with("2000 ");
  }));
  EXPECT_EQ("true QuotaExceededError", content::EvalJs(web_contents(), kFits));
}

// The distance from which an image and a frame load follows the connection.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, LazyLoading) {
  // The far ones are between the distances of 4g and 3g, which are 1250 and
  // 2500 for an image, 2500 and 3500 for a frame.
  constexpr char kLoaded[] = R"(
      (async () => {
        const add = (name, top) => {
          const element = document.createElement(name);
          element.loading = 'lazy';
          element.style = `position: absolute; left: 0; top: ${top}px;
                           width: 10px; height: 10px`;
          const loaded = new Promise(resolve => {
            element.onload = element.onerror = () => resolve(true);
          });
          element.src = `/${name}${top}`;
          document.body.append(element);
          return loaded;
        };
        const image = add('img', innerHeight + 2000);
        const frame = add('iframe', innerHeight + 3000);
        await Promise.all([add('img', 0), add('iframe', 0)]);
        const wait = new Promise(resolve => setTimeout(resolve, 500, false));
        return [await Promise.race([image, wait]),
                await Promise.race([frame, wait])].join(' ');
      })())";
  for (const auto& [connection, loaded] :
       {std::pair("4g", "false false"), {"3g", "true true"}}) {
    SCOPED_TRACE(connection);
    prefs()->SetString(phantom_site_info::kConnectionPref, connection);
    Navigate(browser(), "a.test");
    EXPECT_EQ(loaded, content::EvalJs(web_contents(), kLoaded));
  }
}

// A quota is the same in each API and in each part of the pages. It changes in
// the windows that are open, and a new one starts with it.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, StorageQuota) {
  auto has_quota = [](const content::ToRenderFrameHost& target,
                      const char* quota) {
    return base::test::RunUntil([&] {
      return content::EvalJs(target, "readQuota()") ==
             base::StrCat({quota, " ", quota, " ", quota});
    });
  };
  auto expect_in_workers = [this](const char* quota) {
    for (const char* ask : {"askWorker('quota')", "askSharedWorker('quota')",
                            "askServiceWorker('quota')"}) {
      EXPECT_EQ(base::StrCat({quota, " ", quota}),
                content::EvalJs(web_contents(), ask))
          << ask;
    }
  };

  Navigate(browser(), "a.test");
  ASSERT_TRUE(content::ExecJs(
      web_contents(),
      content::JsReplace("new Promise(resolve => {"
                         "  const frame = document.createElement('iframe');"
                         "  frame.onload = () => resolve();"
                         "  frame.src = $1;"
                         "  document.body.append(frame);"
                         "})",
                         embedded_https_test_server().GetURL("b.test", "/"))));
  content::RenderFrameHost* frame =
      content::ChildFrameAt(web_contents()->GetPrimaryMainFrame(), 0);
  ASSERT_TRUE(frame);
  EXPECT_TRUE(has_quota(web_contents(), "10240"));
  EXPECT_TRUE(has_quota(frame, "10240"));
  expect_in_workers("10240");

  prefs()->SetString(phantom_site_info::kStorageQuotaPref, "20000");
  EXPECT_TRUE(has_quota(web_contents(), "20000"));
  EXPECT_TRUE(has_quota(frame, "20000"));
  expect_in_workers("20000");

  Browser* incognito = CreateIncognitoBrowser();
  Navigate(incognito, "a.test");
  content::WebContents* incognito_contents =
      incognito->tab_strip_model()->GetActiveWebContents();
  EXPECT_EQ("20000 20000 20000",
            content::EvalJs(incognito_contents, "readQuota()"));

  prefs()->SetString(phantom_site_info::kStorageQuotaPref, "5000");
  EXPECT_TRUE(has_quota(web_contents(), "5000"));
  EXPECT_TRUE(has_quota(incognito_contents, "5000"));

  // Without the setting an incognito window has the quota of a regular one.
  prefs()->ClearPref(phantom_site_info::kStorageQuotaPref);
  EXPECT_TRUE(has_quota(web_contents(), "10240"));
  EXPECT_TRUE(has_quota(incognito_contents, "10240"));
  expect_in_workers("10240");
}

// Only a site with the permission gets the position, and only in the windows of
// the profile that has it.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, Location) {
  Navigate(browser(), "a.test");
  AnswerPermissionRequests(web_contents(),
                           permissions::PermissionRequestManager::ACCEPT_ALL);
  EXPECT_EQ("error 2", content::EvalJs(web_contents(), kPosition));

  prefs()->SetString(phantom_site_info::kLocationPref, "41.0082;28.9784");
  EXPECT_EQ("41.0082,28.9784,20", content::EvalJs(web_contents(), kPosition));
  ASSERT_TRUE(content::ExecJs(
      web_contents(),
      content::JsReplace("new Promise(resolve => {"
                         "  const frame = document.createElement('iframe');"
                         "  frame.allow = 'geolocation';"
                         "  frame.onload = () => resolve();"
                         "  frame.src = $1;"
                         "  document.body.append(frame);"
                         "})",
                         embedded_https_test_server().GetURL("b.test", "/"))));
  EXPECT_EQ("41.0082,28.9784,20",
            content::EvalJs(
                content::ChildFrameAt(web_contents()->GetPrimaryMainFrame(), 0),
                kPosition));

  // The sensors of DevTools are above the setting.
  content::TestDevToolsProtocolClient devtools;
  devtools.AttachToWebContents(web_contents());
  ASSERT_TRUE(devtools.SendCommandSync("Emulation.setGeolocationOverride",
                                       base::DictValue()
                                           .Set("latitude", 7.5)
                                           .Set("longitude", 8.5)
                                           .Set("accuracy", 9.5)));
  EXPECT_EQ("7.5,8.5,9.5", content::EvalJs(web_contents(), kPosition));
  prefs()->SetString(phantom_site_info::kLocationPref, "-33.5;151.25");
  EXPECT_EQ("7.5,8.5,9.5", content::EvalJs(web_contents(), kPosition));
  ASSERT_TRUE(devtools.SendCommandSync("Emulation.clearGeolocationOverride"));
  EXPECT_EQ("-33.5,151.25,20", content::EvalJs(web_contents(), kPosition));
  devtools.DetachProtocolClient();

  Browser* incognito = CreateIncognitoBrowser();
  Navigate(incognito, "a.test");
  content::WebContents* incognito_contents =
      incognito->tab_strip_model()->GetActiveWebContents();
  AnswerPermissionRequests(incognito_contents,
                           permissions::PermissionRequestManager::ACCEPT_ALL);
  EXPECT_EQ("-33.5,151.25,20", content::EvalJs(incognito_contents, kPosition));

  ProfileManager* profile_manager = g_browser_process->profile_manager();
  Browser* other = CreateBrowser(&profiles::testing::CreateProfileSync(
      profile_manager, profile_manager->GenerateNextProfileDirectoryPath()));
  Navigate(other, "a.test");
  content::WebContents* other_contents =
      other->tab_strip_model()->GetActiveWebContents();
  AnswerPermissionRequests(other_contents,
                           permissions::PermissionRequestManager::ACCEPT_ALL);
  EXPECT_EQ("error 2", content::EvalJs(other_contents, kPosition));

  Navigate(browser(), "c.test");
  AnswerPermissionRequests(web_contents(),
                           permissions::PermissionRequestManager::DENY_ALL);
  EXPECT_EQ("error 1", content::EvalJs(web_contents(), kPosition));
}

// A site that watches its position gets each change, without an error between
// two positions.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, WatchedLocation) {
  Navigate(browser(), "a.test");
  AnswerPermissionRequests(web_contents(),
                           permissions::PermissionRequestManager::ACCEPT_ALL);
  ASSERT_TRUE(content::ExecJs(web_contents(), R"(
      window.positions = [];
      const add = text => {
        if (positions.at(-1) !== text) {
          positions.push(text);
        }
      };
      navigator.geolocation.watchPosition(
          ({coords}) => add([coords.latitude, coords.longitude].join()),
          error => add('error ' + error.code));
  )"));
  auto has_positions = [this](const char* positions) {
    return base::test::RunUntil([&] {
      return content::EvalJs(web_contents(), "positions.join(' ')") ==
             positions;
    });
  };
  EXPECT_TRUE(has_positions("error 2"));
  prefs()->SetString(phantom_site_info::kLocationPref, "1;2");
  EXPECT_TRUE(has_positions("error 2 1,2"));
  prefs()->SetString(phantom_site_info::kLocationPref, "3;4");
  EXPECT_TRUE(has_positions("error 2 1,2 3,4"));
  prefs()->ClearPref(phantom_site_info::kLocationPref);
  EXPECT_TRUE(has_positions("error 2 1,2 3,4 error 2"));
}

// A request gets an answer while the site watches its position, and from the
// callback of another request.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, LocationRequestsTogether) {
  Navigate(browser(), "a.test");
  AnswerPermissionRequests(web_contents(),
                           permissions::PermissionRequestManager::ACCEPT_ALL);
  EXPECT_EQ("error 2 error 2",
            content::EvalJs(web_contents(), base::StrCat({R"(
      (async () => {
        const get = () => )",
                                                          kPosition, R"(;
        return [await get(), await get()].join(' ');
      })())"})));
  prefs()->SetString(phantom_site_info::kLocationPref, "1;2");
  ASSERT_TRUE(content::ExecJs(
      web_contents(),
      "new Promise(resolve => navigator.geolocation.watchPosition(resolve))"
      "    .then(() => 0)"));
  EXPECT_EQ("1,2,20", content::EvalJs(web_contents(), kPosition));
  EXPECT_EQ(1, content::EvalJs(web_contents(), R"(
      new Promise(resolve => navigator.geolocation.watchPosition(
          ({coords}) => resolve(coords.latitude)))
  )"));
}

// A site can ask again from each callback. It must not keep the browser busy.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, LocationRequestsWithoutEnd) {
  Navigate(browser(), "a.test");
  AnswerPermissionRequests(web_contents(),
                           permissions::PermissionRequestManager::ACCEPT_ALL);
  constexpr char kCountAnswers[] = R"(
      new Promise(resolve => {
        let count = 0;
        let active = true;
        const ask = () => {
          ++count;
          if (active) {
            navigator.geolocation.getCurrentPosition(ask, ask);
          }
        };
        ask();
        setTimeout(() => {
          active = false;
          resolve(count);
        }, 1500);
      })
  )";
  for (const char* location : {"", "1;2"}) {
    SCOPED_TRACE(location);
    prefs()->SetString(phantom_site_info::kLocationPref, location);
    const int count =
        content::EvalJs(web_contents(), kCountAnswers).ExtractInt();
    EXPECT_GE(count, 2);
    EXPECT_LE(count, 4);
  }
}

// A page can hold the navigator of a frame that it removed.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, DeviceOfRemovedFrame) {
  prefs()->SetString(phantom_site_info::kHardwareConcurrencyPref, "6");
  prefs()->SetString(phantom_site_info::kDeviceMemoryPref, "8");
  Navigate(browser(), "a.test");
  EXPECT_EQ("6 8", content::EvalJs(web_contents(), R"(
      (() => {
        const frame = document.createElement('iframe');
        document.body.append(frame);
        const {navigator} = frame.contentWindow;
        frame.remove();
        return [navigator.hardwareConcurrency, navigator.deviceMemory].join(' ');
      })())"));
}

// The settings page writes the values to a file, and another time it takes them
// from the file.
IN_PROC_BROWSER_TEST_F(SiteInfoBrowserTest, ExportAndImport) {
  // Clicks on an element of the settings page or of its dialog, which are in
  // shadow trees, once it is there.
  constexpr char kClick[] = R"(
      (async selector => {
        const find = (root, selector) => {
          for (const element of root?.querySelectorAll('*') ?? []) {
            const found = element.matches(selector) ? element :
                element.shadowRoot && find(element.shadowRoot, selector);
            if (found) {
              return found;
            }
          }
          return null;
        };
        while (true) {
          const dialog = find(document, 'settings-site-info-dialog');
          const element = find(dialog ? dialog.shadowRoot : document, selector);
          if (element && element.checkVisibility() &&
              !element.hasAttribute('disabled')) {
            element.click();
            return;
          }
          await new Promise(resolve => setTimeout(resolve, 50));
        }
      })($1))";
  auto click = [&](const char* selector) {
    // A file chooser opens for a click of the user only.
    web_contents()->GetPrimaryMainFrame()->NotifyUserActivation(
        blink::mojom::UserActivationNotificationType::kTest);
    EXPECT_TRUE(content::ExecJs(web_contents(),
                                content::JsReplace(kClick, selector),
                                content::EXECUTE_SCRIPT_DEFAULT_OPTIONS,
                                /*world_id=*/1))
        << selector;
  };
  auto open_dialog = [&] {
    ASSERT_TRUE(ui_test_utils::NavigateToURL(
        browser(), GURL(chrome::kChromeUISettingsURL).Resolve("privacy")));
    click("#siteInfoLinkRow");
  };
  const std::map<std::string, std::string> values = {
      {phantom_site_info::kTimeZonePref, "America/New_York"},
      {phantom_site_info::kFormatLanguagePref, "de"},
      {phantom_site_info::kKeyboardLayoutPref, "fr-FR"},
      {phantom_site_info::kOsVersionPref, "15.5.0"},
      {phantom_site_info::kArchitecturePref, "x86"},
      {phantom_site_info::kWebGLVendorPref, "Vendor (Test)"},
      {phantom_site_info::kWebGLRendererPref, "Renderer \"1\" \\ <b>"},
      {phantom_site_info::kWebGPUVendorPref, "vendor"},
      {phantom_site_info::kWebGPUArchitecturePref, "family-1"},
      {phantom_site_info::kHardwareConcurrencyPref, "6"},
      {phantom_site_info::kDeviceMemoryPref, "8"},
      {phantom_site_info::kScreenSizePref, "1000x700"},
      {phantom_site_info::kScreenBarsPref, "0"},
      {phantom_site_info::kStorageQuotaPref, "20000"},
      {phantom_site_info::kConnectionPref, "3g"},
  };
  // The location is the only one that is not in the file.
  ASSERT_EQ(phantom_site_info::GetFields().size(), values.size() + 1);
  for (const auto& [pref, value] : values) {
    prefs()->SetString(pref, value);
  }
  prefs()->SetString(phantom_site_info::kLocationPref, "41.0082;28.9784");

  open_dialog();
  content::DownloadTestObserverTerminal observer(
      browser()->GetProfile()->GetDownloadManager(), 1,
      content::DownloadTestObserver::ON_DANGEROUS_DOWNLOAD_FAIL);
  click("#export");
  observer.WaitForFinished();
  EXPECT_EQ(1u,
            observer.NumDownloadsSeenInState(download::DownloadItem::COMPLETE));
  base::FilePath path;
  ASSERT_TRUE(base::PathService::Get(chrome::DIR_DEFAULT_DOWNLOADS, &path));
  path = path.AppendASCII("phantom-site-info.json");
  {
    base::ScopedAllowBlockingForTesting allow_blocking;
    std::string text;
    ASSERT_TRUE(base::ReadFileToString(path, &text));
    EXPECT_TRUE(text.contains("America/New_York"));
    EXPECT_FALSE(text.contains("41.0082")) << text;
    EXPECT_FALSE(text.contains("28.9784")) << text;
  }

  click("#reset");
  click("#save");
  ASSERT_TRUE(base::test::RunUntil([&] {
    return prefs()->GetString(phantom_site_info::kLocationPref).empty();
  }));
  prefs()->SetString(phantom_site_info::kLocationPref, "1;2");

  open_dialog();
  ui::SelectFileDialog::SetFactory(
      std::make_unique<content::FakeSelectFileDialogFactory>(
          std::vector<base::FilePath>{path}));
  // The same file again and again.
  click("#import");
  click("#undoImport");
  click("#import");
  // A click does nothing here, but it waits for the text.
  click("#importStatus > div");
  ui::SelectFileDialog::SetFactory(nullptr);
  for (const auto& [pref, value] : values) {
    EXPECT_EQ("", prefs()->GetString(pref)) << pref;
  }
  click("#save");
  ASSERT_TRUE(base::test::RunUntil([&] {
    return !prefs()->GetString(phantom_site_info::kConnectionPref).empty();
  }));
  for (const auto& [pref, value] : values) {
    EXPECT_EQ(value, prefs()->GetString(pref)) << pref;
  }
  EXPECT_EQ("1;2", prefs()->GetString(phantom_site_info::kLocationPref));

  Navigate(browser(), "a.test");
  EXPECT_EQ(6,
            content::EvalJs(web_contents(), "navigator.hardwareConcurrency"));
  EXPECT_EQ("1000x700", content::EvalJs(web_contents(),
                                        "screen.width + 'x' + screen.height"));
}

// The capabilities and the settings of a captured tab have the size of the
// screen.
IN_PROC_BROWSER_TEST_F(SiteInfoCaptureBrowserTest, Capabilities) {
  constexpr char kCapture[] = R"(
      (async () => {
        const stream = await navigator.mediaDevices.getDisplayMedia(
            {selfBrowserSurface: 'include'});
        const [track] = stream.getVideoTracks();
        const {width, height, aspectRatio} = track.getCapabilities();
        const settings = track.getSettings();
        track.stop();
        return Math.max(width.max, height.max, aspectRatio.max,
                        settings.width, settings.height) / devicePixelRatio;
      })())";
  Navigate(browser(), "a.test");
  // The switch finds the tab by its title.
  content::TitleWatcher title_watcher(web_contents(), u"Captured");
  ASSERT_TRUE(content::ExecJs(web_contents(), "document.title = 'Captured'"));
  EXPECT_EQ(u"Captured", title_watcher.WaitAndGetTitle());
  prefs()->SetString(phantom_site_info::kScreenSizePref, "1000x700");
  EXPECT_TRUE(base::test::RunUntil(
      [&] { return content::EvalJs(web_contents(), "screen.width") == 1000; }));
  EXPECT_GE(1000, content::EvalJs(web_contents(), kCapture).ExtractDouble());
}
