// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/renderer/modules/netinfo/network_information.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "base/time/time.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "third_party/blink/public/platform/web_connection_type.h"
#include "third_party/blink/public/platform/web_effective_connection_type.h"
#include "third_party/blink/public/web/web_site_info.h"
#include "third_party/blink/renderer/bindings/core/v8/script_evaluation_result.h"
#include "third_party/blink/renderer/bindings/core/v8/v8_binding_for_core.h"
#include "third_party/blink/renderer/core/frame/local_dom_window.h"
#include "third_party/blink/renderer/core/frame/local_frame.h"
#include "third_party/blink/renderer/core/frame/settings.h"
#include "third_party/blink/renderer/core/script/classic_script.h"
#include "third_party/blink/renderer/core/testing/dummy_page_holder.h"
#include "third_party/blink/renderer/platform/bindings/v8_binding.h"
#include "third_party/blink/renderer/platform/network/network_state_notifier.h"
#include "third_party/blink/renderer/platform/testing/task_environment.h"
#include "third_party/blink/renderer/platform/testing/unit_test_helpers.h"

namespace blink {

class NetworkInformationTest : public testing::Test {
 protected:
  void SetUp() override {
    // The notifier is one for all tests of the process.
    GetNetworkStateNotifier().ClearOverride();
    Measure(WebEffectiveConnectionType::kType4G, 100, 5000);
    page_holder_ = std::make_unique<DummyPageHolder>();
    page_holder_->GetFrame().GetSettings()->SetScriptEnabled(true);
    Eval("var changes = 0;");
  }

  void TearDown() override {
    WebSiteInfo::Set(WebSiteInfo());
    GetNetworkStateNotifier().ClearOverride();
    Measure(WebEffectiveConnectionType::kTypeUnknown, -1, -1);
  }

  String Eval(const String& source) {
    ScriptState* script_state =
        ToScriptStateForMainWorld(&page_holder_->GetFrame());
    ScriptState::Scope scope(script_state);
    v8::Local<v8::Value> value =
        ClassicScript::CreateUnspecifiedScript(source)
            ->RunScriptAndReturnValue(page_holder_->GetFrame().DomWindow())
            .GetSuccessValueOrEmpty();
    return ToCoreString(
        script_state->GetIsolate(),
        value->ToString(script_state->GetContext()).ToLocalChecked());
  }

  String Read() {
    return Eval(
        "[navigator.connection.effectiveType, navigator.connection.rtt,"
        " navigator.connection.downlink].join(' ')");
  }

  void Listen() { Eval("navigator.connection.onchange = () => ++changes"); }

  void Measure(WebEffectiveConnectionType type, int rtt_msec, int kbps) {
    GetNetworkStateNotifier().SetNetworkQuality(
        type, base::Milliseconds(rtt_msec), base::Milliseconds(rtt_msec), kbps);
    test::RunPendingTasks();
  }

  void Choose(const std::string& connection) {
    WebSiteInfo info;
    info.connection = connection;
    WebSiteInfo::Set(info);
    test::RunPendingTasks();
  }

  test::TaskEnvironment task_environment_;
  std::unique_ptr<DummyPageHolder> page_holder_;
};

TEST_F(NetworkInformationTest, ChosenConnection) {
  const String measured = Read();
  EXPECT_TRUE(measured.starts_with("4g ")) << measured;

  for (const auto& [type, expected] :
       {std::pair("slow-2g", "slow-2g 3000 0.05"),
        std::pair("2g", "2g 1800 0.1"), std::pair("3g", "3g 450 0.4"),
        std::pair("4g", "4g 50 10")}) {
    Choose(type);
    EXPECT_EQ(expected, Read());
  }

  // The loading policies of Blink keep the measured connection.
  Choose("slow-2g");
  EXPECT_EQ(WebEffectiveConnectionType::kType4G,
            GetNetworkStateNotifier().EffectiveType());

  Choose("");
  EXPECT_EQ(measured, Read());
}

TEST_F(NetworkInformationTest, ChangeEvent) {
  Listen();
  const String measured = Read();

  WebSiteInfo info;
  info.connection = "3g";
  WebSiteInfo::Set(info);
  // The values change with the event.
  EXPECT_EQ(measured, Read());
  test::RunPendingTasks();
  EXPECT_EQ("1", Eval("changes"));
  EXPECT_EQ("3g 450 0.4", Read());

  // The network behind a chosen connection fires no event, and neither does
  // another setting.
  Measure(WebEffectiveConnectionType::kType2G, 1800, 100);
  info.webgl_vendor = "Vendor";
  WebSiteInfo::Set(info);
  test::RunPendingTasks();
  EXPECT_EQ("1", Eval("changes"));
  EXPECT_EQ("3g 450 0.4", Read());

  Choose("4g");
  EXPECT_EQ("2", Eval("changes"));
  EXPECT_EQ("4g 50 10", Read());

  Choose("");
  EXPECT_EQ("3", Eval("changes"));
  EXPECT_TRUE(Read().starts_with("2g ")) << Read();

  Measure(WebEffectiveConnectionType::kType4G, 100, 5000);
  EXPECT_EQ("4", Eval("changes"));
  EXPECT_EQ(measured, Read());
}

// The object of the page is older than the choice, and nothing listened to it.
TEST_F(NetworkInformationTest, ListenerAfterChoice) {
  EXPECT_TRUE(Read().starts_with("4g ")) << Read();
  Choose("3g");
  Listen();
  EXPECT_EQ("3g 450 0.4", Read());
  EXPECT_EQ("0", Eval("changes"));

  Eval("navigator.connection.onchange = null");
  Choose("2g");
  EXPECT_EQ("2g 1800 0.1", Read());
  Listen();
  EXPECT_EQ("2g 1800 0.1", Read());
  EXPECT_EQ("0", Eval("changes"));
}

TEST_F(NetworkInformationTest, DeveloperToolsOverride) {
  Choose("3g");
  Listen();

  GetNetworkStateNotifier().SetNetworkConnectionInfoOverride(
      /*on_line=*/true, kWebConnectionTypeWifi, /*effective_type=*/std::nullopt,
      /*http_rtt_msec=*/9000, /*max_bandwidth_mbps=*/0.0);
  test::RunPendingTasks();
  EXPECT_EQ("1", Eval("changes"));
  EXPECT_EQ("slow-2g 3000 0", Read());

  Choose("4g");
  EXPECT_EQ("1", Eval("changes"));
  EXPECT_EQ("slow-2g 3000 0", Read());

  GetNetworkStateNotifier().ClearOverride();
  test::RunPendingTasks();
  EXPECT_EQ("2", Eval("changes"));
  EXPECT_EQ("4g 50 10", Read());
}

}  // namespace blink
