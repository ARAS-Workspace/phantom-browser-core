// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/renderer/modules/screen_details/screen_details.h"

#include "testing/gtest/include/gtest/gtest.h"
#include "third_party/blink/public/web/web_site_info.h"
#include "third_party/blink/renderer/core/dom/events/event.h"
#include "third_party/blink/renderer/core/dom/events/native_event_listener.h"
#include "third_party/blink/renderer/core/event_type_names.h"
#include "third_party/blink/renderer/core/frame/frame_test_helpers.h"
#include "third_party/blink/renderer/core/frame/local_dom_window.h"
#include "third_party/blink/renderer/core/frame/local_frame.h"
#include "third_party/blink/renderer/core/frame/web_frame_widget_impl.h"
#include "third_party/blink/renderer/core/frame/web_local_frame_impl.h"
#include "third_party/blink/renderer/modules/screen_details/screen_detailed.h"
#include "third_party/blink/renderer/platform/heap/garbage_collected.h"
#include "third_party/blink/renderer/platform/heap/persistent.h"
#include "third_party/blink/renderer/platform/testing/task_environment.h"
#include "third_party/blink/renderer/platform/testing/unit_test_helpers.h"
#include "ui/display/screen_info.h"
#include "ui/display/screen_infos.h"

namespace blink {

namespace {

class CountingListener final : public NativeEventListener {
 public:
  void Invoke(ExecutionContext*, Event*) override { ++count_; }
  int count() const { return count_; }

 private:
  int count_ = 0;
};

}  // namespace

class ScreenDetailsTest : public testing::Test {
 protected:
  void SetUp() override {
    web_view_helper_.Initialize();
    display::ScreenInfo screen_info;
    screen_info.display_id = 1;
    screen_info.rect = gfx::Rect(0, 0, 1512, 982);
    screen_info.available_rect = gfx::Rect(0, 37, 1512, 875);
    screen_info.is_extended = true;
    screen_info.is_primary = true;
    screen_info.is_internal = true;
    screen_info.label = "Built-in";
    screen_infos_ = display::ScreenInfos(screen_info);
    screen_info.display_id = 2;
    screen_info.rect = gfx::Rect(1512, -200, 2560, 1440);
    screen_info.available_rect = screen_info.rect;
    screen_info.is_primary = false;
    screen_info.is_internal = false;
    screen_info.label = "Monitor";
    screen_infos_.screen_infos.push_back(screen_info);
    GetWidget().UpdateScreenInfo(screen_infos_);
    details_ = MakeGarbageCollected<ScreenDetails>(GetWindow());
  }

  void TearDown() override { WebSiteInfo::Set(WebSiteInfo()); }

  WebFrameWidgetImpl& GetWidget() {
    return *web_view_helper_.GetMainFrameWidget();
  }

  LocalDOMWindow* GetWindow() {
    return web_view_helper_.LocalMainFrame()->GetFrame()->DomWindow();
  }

  // The window goes to the screen with `display_id`.
  void SetCurrentScreen(int64_t display_id) {
    screen_infos_.current_display_id = display_id;
    GetWidget().UpdateScreenInfo(screen_infos_);
    details_->UpdateScreenInfos(GetWindow(), screen_infos_);
  }

  test::TaskEnvironment task_environment_;
  frame_test_helpers::WebViewHelper web_view_helper_;
  display::ScreenInfos screen_infos_;
  Persistent<ScreenDetails> details_;
};

// A page sees one screen of the size in the settings.
TEST_F(ScreenDetailsTest, SiteScreen) {
  ASSERT_EQ(2u, details_->screens().size());
  Persistent<ScreenDetailed> real = details_->currentScreen();
  EXPECT_EQ("Built-in", real->label());

  WebSiteInfo info;
  info.screen_size = gfx::Size(1440, 900);
  WebSiteInfo::Set(info);
  details_->UpdateScreenInfos(GetWindow(), screen_infos_);
  ASSERT_EQ(1u, details_->screens().size());
  Persistent<ScreenDetailed> screen = details_->currentScreen();
  // The page can keep the one from before.
  for (ScreenDetailed* seen : {screen.Get(), real.Get()}) {
    EXPECT_EQ(0, seen->left());
    EXPECT_EQ(0, seen->top());
    EXPECT_EQ(1440, seen->width());
    EXPECT_EQ(900, seen->height());
    EXPECT_EQ(37, seen->availTop());
    EXPECT_EQ(793, seen->availHeight());
    EXPECT_TRUE(seen->isPrimary());
    EXPECT_FALSE(seen->isInternal());
    EXPECT_EQ("", seen->label());
  }
  EXPECT_EQ(Screen::kInvalidDisplayId, screen->DisplayId());
  test::RunPendingTasks();

  auto* listener = MakeGarbageCollected<CountingListener>();
  details_->addEventListener(event_type_names::kScreenschange, listener,
                             /*use_capture=*/false);
  details_->addEventListener(event_type_names::kCurrentscreenchange, listener,
                             /*use_capture=*/false);
  screen->addEventListener(event_type_names::kChange, listener,
                           /*use_capture=*/false);
  SetCurrentScreen(2);
  EXPECT_EQ(screen.Get(), details_->currentScreen());
  EXPECT_EQ(37, screen->availTop());
  test::RunPendingTasks();
  EXPECT_EQ(0, listener->count());

  WebSiteInfo::Set(WebSiteInfo());
  details_->UpdateScreenInfos(GetWindow(), screen_infos_);
  ASSERT_EQ(2u, details_->screens().size());
  EXPECT_EQ("Monitor", details_->currentScreen()->label());
  EXPECT_EQ(1512, details_->currentScreen()->left());
  test::RunPendingTasks();
  EXPECT_EQ(2, listener->count());
}

}  // namespace blink
