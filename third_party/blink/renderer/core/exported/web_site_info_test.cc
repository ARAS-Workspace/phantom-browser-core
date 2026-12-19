// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/public/web/web_site_info.h"

#include <memory>
#include <string>

#include "base/synchronization/waitable_event.h"
#include "base/task/thread_pool.h"
#include "base/test/bind.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "third_party/blink/renderer/bindings/core/v8/script_evaluation_result.h"
#include "third_party/blink/renderer/bindings/core/v8/v8_binding_for_core.h"
#include "third_party/blink/renderer/core/dom/document.h"
#include "third_party/blink/renderer/core/frame/local_dom_window.h"
#include "third_party/blink/renderer/core/frame/local_frame.h"
#include "third_party/blink/renderer/core/frame/navigator_device_memory.h"
#include "third_party/blink/renderer/core/frame/settings.h"
#include "third_party/blink/renderer/core/inspector/locale_controller.h"
#include "third_party/blink/renderer/core/script/classic_script.h"
#include "third_party/blink/renderer/core/testing/dummy_page_holder.h"
#include "third_party/blink/renderer/core/timezone/timezone_controller.h"
#include "third_party/blink/renderer/core/timing/memory_info.h"
#include "third_party/blink/renderer/platform/bindings/v8_binding.h"
#include "third_party/blink/renderer/platform/testing/task_environment.h"

namespace blink {

class WebSiteInfoTest : public testing::Test {
 protected:
  void SetUp() override {
    page_holder_ = std::make_unique<DummyPageHolder>();
    page_holder_->GetFrame().GetSettings()->SetScriptEnabled(true);
    host_time_zone_ = TimeZone();
    // The time zone and the locale of the computer.
    TimeZoneController::ChangeTimeZoneForTesting("Europe/Istanbul");
    host_locale_ = Locale();
  }

  void TearDown() override {
    WebSiteInfo::Set(WebSiteInfo());
    EXPECT_EQ("Europe/Istanbul", TimeZone());
    EXPECT_EQ(host_locale_, Locale());
    TimeZoneController::ChangeTimeZoneForTesting(host_time_zone_);
  }

  String Eval(const String& source) {
    ScriptState* script_state =
        ToScriptStateForMainWorld(page_holder_->GetDocument().GetFrame());
    ScriptState::Scope scope(script_state);
    v8::Local<v8::Value> value =
        ClassicScript::CreateUnspecifiedScript(source)
            ->RunScriptAndReturnValue(page_holder_->GetFrame().DomWindow())
            .GetSuccessValueOrEmpty();
    return ToCoreString(
        script_state->GetIsolate(),
        value->ToString(script_state->GetContext()).ToLocalChecked());
  }

  String TimeZone() {
    return Eval("Intl.DateTimeFormat().resolvedOptions().timeZone");
  }

  String Locale() {
    return Eval("Intl.DateTimeFormat().resolvedOptions().locale");
  }

  size_t HeapLimit() {
    return MakeGarbageCollected<MemoryInfo>(MemoryInfo::Precision::kPrecise)
        ->jsHeapSizeLimit();
  }

  test::TaskEnvironment task_environment_;
  std::unique_ptr<DummyPageHolder> page_holder_;
  String host_time_zone_;
  String host_locale_;
};

TEST_F(WebSiteInfoTest, TimeZone) {
  EXPECT_EQ("Europe/Istanbul", TimeZone());

  WebSiteInfo info;
  info.time_zone = "America/New_York";
  WebSiteInfo::Set(info);
  EXPECT_EQ("America/New_York", TimeZone());
  EXPECT_EQ("300", Eval("new Date(2026, 11, 19).getTimezoneOffset()"));

  // A new time zone of the computer does not reach the pages.
  TimeZoneController::ChangeTimeZoneForTesting("Asia/Tokyo");
  EXPECT_EQ("America/New_York", TimeZone());
  TimeZoneController::ChangeTimeZoneForTesting("Europe/Istanbul");

  info.time_zone = "UTC";
  WebSiteInfo::Set(info);
  EXPECT_EQ("UTC", TimeZone());
}

TEST_F(WebSiteInfoTest, UnknownTimeZone) {
  WebSiteInfo info;
  info.time_zone = "Europe/Atlantis";
  WebSiteInfo::Set(info);
  EXPECT_EQ("Europe/Istanbul", TimeZone());
}

// The developer tools can still set a time zone and a locale, and the ones of
// the settings come back after them.
TEST_F(WebSiteInfoTest, DeveloperToolsOverride) {
  WebSiteInfo info;
  info.time_zone = "America/New_York";
  info.locale = "de";
  WebSiteInfo::Set(info);

  auto result = TimeZoneController::SetTimeZoneOverride("Asia/Tokyo");
  ASSERT_EQ(TimeZoneController::TimeZoneOverrideStatus::kSuccess,
            result.status);
  EXPECT_TRUE(LocaleController::instance()
                  .SetLocaleOverride("fr", /*is_claiming_override=*/true)
                  .empty());
  EXPECT_EQ("Asia/Tokyo", TimeZone());
  EXPECT_EQ("fr", Locale());

  info.time_zone = "UTC";
  info.locale = "en-GB";
  WebSiteInfo::Set(info);
  EXPECT_EQ("Asia/Tokyo", TimeZone());
  EXPECT_EQ("fr", Locale());

  result.handle.reset();
  LocaleController::instance().SetLocaleOverride(
      "", /*is_claiming_override=*/false);
  EXPECT_EQ("UTC", TimeZone());
  EXPECT_EQ("en-GB", Locale());
}

TEST_F(WebSiteInfoTest, Locale) {
  WebSiteInfo info;
  info.locale = "de";
  WebSiteInfo::Set(info);
  EXPECT_EQ("de", Locale());
  EXPECT_EQ("1.234,5", Eval("(1234.5).toLocaleString()"));
}

// document.lastModified is in the same time zone as Date.
TEST_F(WebSiteInfoTest, LastModified) {
  const String kOffset =
      "Math.round((Date.parse(document.lastModified + ' UTC') - Date.now()) / "
      "60000)";
  EXPECT_EQ("180", Eval(kOffset));

  WebSiteInfo info;
  info.time_zone = "Asia/Kolkata";
  WebSiteInfo::Set(info);
  EXPECT_EQ("330", Eval(kOffset));
}

// The memory of the settings sets the limit that V8 has on such a computer.
TEST_F(WebSiteInfoTest, Device) {
  const LocalDOMWindow* window = page_holder_->GetFrame().DomWindow();
  const String real_concurrency = Eval("navigator.hardwareConcurrency");
  const float real_memory = NavigatorDeviceMemory::GetForContext(window);
  const size_t real_limit = HeapLimit();

  WebSiteInfo info;
  info.hardware_concurrency = 6;
  info.device_memory = 4;
  WebSiteInfo::Set(info);
  EXPECT_EQ("6", Eval("navigator.hardwareConcurrency"));
  EXPECT_EQ(4, NavigatorDeviceMemory::GetForContext(window));
  EXPECT_EQ(4, NavigatorDeviceMemory::GetForContext(nullptr));
  EXPECT_EQ(2248146944u, HeapLimit());
  // V8 has the same limit for 8 GB and for more.
  info.device_memory = 8;
  WebSiteInfo::Set(info);
  EXPECT_EQ(4395630592u, HeapLimit());

  WebSiteInfo::Set(WebSiteInfo());
  EXPECT_EQ(real_concurrency, Eval("navigator.hardwareConcurrency"));
  EXPECT_EQ(real_memory, NavigatorDeviceMemory::GetForContext(window));
  EXPECT_EQ(real_limit, HeapLimit());
}

TEST_F(WebSiteInfoTest, OtherThread) {
  WebSiteInfo info;
  info.webgl_renderer = "Renderer 1";
  WebSiteInfo::Set(info);
  std::string read;
  base::WaitableEvent done;
  base::ThreadPool::PostTask(
      FROM_HERE, {base::WithBaseSyncPrimitives()},
      base::BindLambdaForTesting([&] {
        EXPECT_TRUE(WebSiteInfo::WaitForFirstSet(base::Seconds(1)));
        read = WebSiteInfo::Get()->data.webgl_renderer;
        done.Signal();
      }));
  done.Wait();
  EXPECT_EQ("Renderer 1", read);
}

}  // namespace blink
