// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/renderer/core/frame/site_screen.h"

#include <memory>
#include <optional>

#include "testing/gtest/include/gtest/gtest.h"
#include "third_party/blink/public/common/input/web_pointer_event.h"
#include "third_party/blink/public/common/input/web_pointer_properties.h"
#include "third_party/blink/public/common/scheme_registry.h"
#include "third_party/blink/public/web/web_site_info.h"
#include "third_party/blink/public/web/web_window_features.h"
#include "third_party/blink/renderer/bindings/core/v8/script_evaluation_result.h"
#include "third_party/blink/renderer/bindings/core/v8/v8_binding_for_core.h"
#include "third_party/blink/renderer/bindings/core/v8/v8_mouse_event_init.h"
#include "third_party/blink/renderer/core/dom/document.h"
#include "third_party/blink/renderer/core/dom/element.h"
#include "third_party/blink/renderer/core/dom/events/event.h"
#include "third_party/blink/renderer/core/dom/events/native_event_listener.h"
#include "third_party/blink/renderer/core/dom/events/simulated_click_options.h"
#include "third_party/blink/renderer/core/event_type_names.h"
#include "third_party/blink/renderer/core/events/mouse_event.h"
#include "third_party/blink/renderer/core/events/simulated_event_util.h"
#include "third_party/blink/renderer/core/events/touch_event.h"
#include "third_party/blink/renderer/core/events/web_input_event_conversion.h"
#include "third_party/blink/renderer/core/frame/local_dom_window.h"
#include "third_party/blink/renderer/core/frame/local_frame.h"
#include "third_party/blink/renderer/core/frame/local_frame_view.h"
#include "third_party/blink/renderer/core/frame/screen.h"
#include "third_party/blink/renderer/core/frame/settings.h"
#include "third_party/blink/renderer/core/input/event_handler.h"
#include "third_party/blink/renderer/core/input/touch.h"
#include "third_party/blink/renderer/core/input/touch_list.h"
#include "third_party/blink/renderer/core/layout/layout_view.h"
#include "third_party/blink/renderer/core/loader/empty_clients.h"
#include "third_party/blink/renderer/core/script/classic_script.h"
#include "third_party/blink/renderer/core/testing/dummy_page_holder.h"
#include "third_party/blink/renderer/core/testing/sim/sim_request.h"
#include "third_party/blink/renderer/core/testing/sim/sim_test.h"
#include "third_party/blink/renderer/platform/bindings/exception_state.h"
#include "third_party/blink/renderer/platform/bindings/v8_binding.h"
#include "third_party/blink/renderer/platform/heap/garbage_collected.h"
#include "third_party/blink/renderer/platform/heap/persistent.h"
#include "third_party/blink/renderer/platform/testing/task_environment.h"
#include "third_party/blink/renderer/platform/testing/unit_test_helpers.h"
#include "third_party/blink/renderer/platform/weborigin/kurl.h"
#include "third_party/blink/renderer/platform/weborigin/security_origin.h"
#include "ui/gfx/geometry/point_f.h"
#include "url/url_util.h"

namespace blink {

namespace {

constexpr gfx::Size kSize(1440, 900);

// A screen with a menu bar of 37 and a Dock of 70, and one on its right with a
// menu bar of 25. The window is on the first one.
display::ScreenInfos CreateScreenInfos() {
  display::ScreenInfo first;
  first.display_id = 1;
  first.rect = gfx::Rect(0, 0, 1512, 982);
  first.available_rect = gfx::Rect(0, 37, 1512, 875);
  first.orientation_type = display::mojom::ScreenOrientation::kLandscapePrimary;
  first.is_extended = true;
  first.is_primary = true;
  first.is_internal = true;
  first.label = "Built-in";

  display::ScreenInfo second = first;
  second.display_id = 2;
  second.rect = gfx::Rect(1512, -200, 2560, 1440);
  second.available_rect = gfx::Rect(1512, -175, 2560, 1415);
  second.is_primary = false;
  second.is_internal = false;
  second.label = "Monitor";

  display::ScreenInfos screen_infos(first);
  screen_infos.screen_infos.push_back(second);
  return screen_infos;
}

WebSiteInfo CreateInfo(const gfx::Size& size,
                       std::optional<int> bars = std::nullopt) {
  WebSiteInfo info;
  info.screen_size = size;
  info.screen_bars = bars;
  return info;
}

class CountingListener final : public NativeEventListener {
 public:
  void Invoke(ExecutionContext*, Event*) override { ++count_; }
  int count() const { return count_; }

 private:
  int count_ = 0;
};

}  // namespace

TEST(SiteScreenCalculateTest, Screen) {
  display::ScreenInfos screen_infos = CreateScreenInfos();
  auto calculate = [&](const gfx::Size& size, std::optional<int> bars) {
    return SiteScreen::Calculate(screen_infos, gfx::Rect(),
                                 /*is_fullscreen=*/false, size, bars);
  };

  SiteScreen::Geometry geometry = calculate(gfx::Size(), std::nullopt);
  EXPECT_EQ(gfx::Rect(0, 0, 1512, 982), geometry.rect);
  EXPECT_EQ(gfx::Rect(0, 37, 1512, 875), geometry.available_rect);

  geometry = calculate(kSize, std::nullopt);
  EXPECT_EQ(gfx::Rect(0, 0, 1440, 900), geometry.rect);
  EXPECT_EQ(gfx::Rect(0, 37, 1440, 793), geometry.available_rect);

  geometry = calculate(kSize, 95);
  EXPECT_EQ(gfx::Rect(0, 0, 1440, 900), geometry.rect);
  EXPECT_EQ(gfx::Rect(0, 37, 1440, 805), geometry.available_rect);

  geometry = calculate(gfx::Size(), 95);
  EXPECT_EQ(gfx::Rect(0, 0, 1512, 982), geometry.rect);
  EXPECT_EQ(gfx::Rect(0, 37, 1512, 887), geometry.available_rect);

  // Less than the menu bar.
  EXPECT_EQ(gfx::Rect(0, 20, 1512, 962),
            calculate(gfx::Size(), 20).available_rect);
  EXPECT_EQ(gfx::Rect(0, 0, 1440, 900), calculate(kSize, 0).available_rect);

  // The other screen changes nothing with a size.
  screen_infos.current_display_id = 2;
  geometry = calculate(kSize, std::nullopt);
  EXPECT_EQ(gfx::Rect(0, 0, 1440, 900), geometry.rect);
  EXPECT_EQ(gfx::Rect(0, 37, 1440, 793), geometry.available_rect);
  geometry = calculate(gfx::Size(), 95);
  EXPECT_EQ(gfx::Rect(1512, -200, 2560, 1440), geometry.rect);
  EXPECT_EQ(gfx::Rect(1512, -175, 2560, 1345), geometry.available_rect);

  // A Dock at the side.
  screen_infos = CreateScreenInfos();
  screen_infos.mutable_current().available_rect = gfx::Rect(80, 37, 1432, 945);
  EXPECT_EQ(gfx::Rect(80, 37, 1360, 863),
            calculate(kSize, std::nullopt).available_rect);
  EXPECT_EQ(gfx::Rect(0, 37, 1440, 805), calculate(kSize, 95).available_rect);

  screen_infos.mutable_current().available_rect = gfx::Rect();
  EXPECT_EQ(gfx::Rect(0, 0, 1440, 900),
            calculate(kSize, std::nullopt).available_rect);
}

TEST(SiteScreenCalculateTest, Window) {
  display::ScreenInfos screen_infos = CreateScreenInfos();
  auto calculate = [&](const gfx::Rect& window_rect,
                       bool is_fullscreen = false) {
    return SiteScreen::Calculate(screen_infos, window_rect, is_fullscreen,
                                 kSize, std::nullopt)
        .window_rect;
  };

  EXPECT_EQ(gfx::Rect(), calculate(gfx::Rect()));
  EXPECT_EQ(gfx::Rect(100, 100, 800, 600),
            calculate(gfx::Rect(100, 100, 800, 600)));
  // Maximized, and partly outside of the screen.
  EXPECT_EQ(gfx::Rect(0, 37, 1440, 793),
            calculate(gfx::Rect(0, 37, 1512, 875)));
  EXPECT_EQ(gfx::Rect(0, 37, 800, 600),
            calculate(gfx::Rect(-100, 37, 800, 600)));
  EXPECT_EQ(gfx::Rect(640, 100, 800, 600),
            calculate(gfx::Rect(1000, 100, 800, 600)));
  // Full screen below the notch.
  EXPECT_EQ(gfx::Rect(0, 0, 1440, 900),
            calculate(gfx::Rect(0, 37, 1512, 945), /*is_fullscreen=*/true));

  screen_infos.current_display_id = 2;
  EXPECT_EQ(gfx::Rect(100, 100, 800, 600),
            calculate(gfx::Rect(1612, -100, 800, 600)));
  EXPECT_EQ(
      gfx::Rect(0, 0, 1440, 900),
      calculate(gfx::Rect(1512, -200, 2560, 1440), /*is_fullscreen=*/true));
}

TEST(SiteScreenCalculateTest, EverythingFits) {
  display::ScreenInfos screen_infos = CreateScreenInfos();
  for (int64_t display_id : {1, 2}) {
    screen_infos.current_display_id = display_id;
    const gfx::Rect real = screen_infos.current().rect;
    for (const gfx::Size& size :
         {gfx::Size(), gfx::Size(600, 600), kSize, gfx::Size(900, 1440),
          gfx::Size(7680, 7680)}) {
      for (std::optional<int> bars :
           {std::optional<int>(), std::optional<int>(0), std::optional<int>(95),
            std::optional<int>(300)}) {
        if (size.IsEmpty() && !bars) {
          continue;
        }
        for (const gfx::Rect& window_rect :
             {real, gfx::Rect(real.origin(), gfx::Size(500, 400)),
              gfx::Rect(real.CenterPoint(), gfx::Size(1200, 700)),
              gfx::Rect(real.x() - 300, real.y() + 60, 800, 600)}) {
          SCOPED_TRACE(size.ToString() + " " + window_rect.ToString());
          for (bool is_fullscreen : {false, true}) {
            const SiteScreen::Geometry geometry = SiteScreen::Calculate(
                screen_infos, window_rect, is_fullscreen, size, bars);
            EXPECT_TRUE(geometry.rect.Contains(geometry.available_rect));
            EXPECT_GE(geometry.available_rect.width(),
                      geometry.rect.width() / 2);
            EXPECT_GE(geometry.available_rect.height(),
                      geometry.rect.height() / 2);
            EXPECT_TRUE(
                (is_fullscreen ? geometry.rect : geometry.available_rect)
                    .Contains(geometry.window_rect));
          }
        }
      }
    }
  }
}

namespace {

class ScreenChromeClient final : public EmptyChromeClient {
 public:
  bool IsPopup() override { return is_popup; }
  const display::ScreenInfo& GetScreenInfo(LocalFrame&) const override {
    return screen_infos.current();
  }
  const display::ScreenInfos& GetScreenInfos(LocalFrame&) const override {
    return screen_infos;
  }
  const display::ScreenInfo& GetOriginalScreenInfo(LocalFrame&) const override {
    return original_screen_infos.current();
  }
  gfx::Rect RootWindowRect(LocalFrame&) override { return window_rect; }
  void MoveWindowTo(const gfx::Point& origin, LocalFrame&) override {
    requested_origin = origin;
  }
  void ResizeWindowTo(const gfx::Size& size, LocalFrame&) override {
    requested_size = size;
  }

  bool is_popup = false;
  display::ScreenInfos screen_infos = CreateScreenInfos();
  display::ScreenInfos original_screen_infos = CreateScreenInfos();
  gfx::Rect window_rect{1000, 100, 800, 600};
  gfx::Point requested_origin;
  gfx::Size requested_size;
};

constexpr char kRead[] =
    "[screen.width, screen.height, screen.availLeft, screen.availTop,"
    " screen.availWidth, screen.availHeight, screen.isExtended, outerWidth,"
    " outerHeight, screenX, screenY].join(' ')";
constexpr char kReal[] = "1512 982 0 37 1512 875 true 800 600 1000 100";

}  // namespace

class SiteScreenTest : public testing::Test {
 protected:
  void SetUp() override {
    client_ = MakeGarbageCollected<ScreenChromeClient>();
    page_holder_ = DummyPageHolder::CreateAndCommitNavigation(
        KURL("https://a.test/"), gfx::Size(800, 600), client_);
    GetFrame().GetSettings()->SetScriptEnabled(true);
    ASSERT_EQ(kReal, Eval(kRead));
  }

  void TearDown() override { WebSiteInfo::Set(WebSiteInfo()); }

  LocalFrame& GetFrame() { return page_holder_->GetFrame(); }
  LocalDOMWindow& GetWindow() { return *GetFrame().DomWindow(); }

  String Eval(const String& source) {
    ScriptState* script_state = ToScriptStateForMainWorld(&GetFrame());
    ScriptState::Scope scope(script_state);
    v8::Local<v8::Value> value = ClassicScript::CreateUnspecifiedScript(source)
                                     ->RunScriptAndReturnValue(&GetWindow())
                                     .GetSuccessValueOrEmpty();
    return ToCoreString(
        script_state->GetIsolate(),
        value->ToString(script_state->GetContext()).ToLocalChecked());
  }

  test::TaskEnvironment task_environment_;
  Persistent<ScreenChromeClient> client_;
  std::unique_ptr<DummyPageHolder> page_holder_;
};

TEST_F(SiteScreenTest, Page) {
  EXPECT_EQ("true", Eval("matchMedia('(device-width: 1512px)').matches"));

  WebSiteInfo::Set(CreateInfo(kSize, 95));
  EXPECT_EQ("1440 900 0 37 1440 805 false 800 600 640 100", Eval(kRead));
  EXPECT_EQ("true", Eval("matchMedia('(device-width: 1440px) and "
                         "(device-height: 900px)').matches"));

  WebSiteInfo::Set(CreateInfo(gfx::Size(), 0));
  EXPECT_EQ("1512 982 0 0 1512 982 true 800 600 712 100", Eval(kRead));

  WebSiteInfo::Set(WebSiteInfo());
  EXPECT_EQ(kReal, Eval(kRead));
  EXPECT_EQ("true", Eval("matchMedia('(device-width: 1512px)').matches"));
}

TEST_F(SiteScreenTest, PagesWithTheRealScreen) {
  WebSiteInfo::Set(CreateInfo(kSize));
  EXPECT_NE(kReal, Eval(kRead));

  client_->is_popup = true;
  EXPECT_EQ(kReal, Eval(kRead));
  client_->is_popup = false;
  EXPECT_NE(kReal, Eval(kRead));

  // The developer tools emulate a size or an orientation.
  client_->original_screen_infos.mutable_current().rect =
      gfx::Rect(0, 0, 1920, 1080);
  EXPECT_EQ(kReal, Eval(kRead));
  client_->original_screen_infos = CreateScreenInfos();
  client_->original_screen_infos.mutable_current().orientation_angle = 90;
  EXPECT_EQ(kReal, Eval(kRead));
  client_->original_screen_infos = CreateScreenInfos();
  EXPECT_NE(kReal, Eval(kRead));

  url::ScopedSchemeRegistryForTests scoped_registry;
  url::AddStandardScheme("chrome", url::SCHEME_WITH_HOST);
  url::AddStandardScheme("chrome-untrusted", url::SCHEME_WITH_HOST);
  url::AddStandardScheme("chrome-extension", url::SCHEME_WITH_HOST);
  CommonSchemeRegistry::RegisterURLSchemeAsExtension("chrome-extension");
  for (const char* scheme :
       {"chrome", "chrome-untrusted", "chrome-extension"}) {
    GetWindow().GetSecurityContext().SetSecurityOriginForTesting(
        SecurityOrigin::CreateFromValidTuple(scheme, "host", 0));
    EXPECT_EQ(kReal, Eval(kRead)) << scheme;
  }
  // The schemes are not registered when the page goes away.
  GetWindow().GetSecurityContext().SetSecurityOriginForTesting(
      SecurityOrigin::CreateFromValidTuple("https", "a.test", 443));
  CommonSchemeRegistry::RemoveURLSchemeAsExtensionForTest("chrome-extension");
}

// The page of an SVG image has no screen.
TEST_F(SiteScreenTest, EmptyScreen) {
  client_->screen_infos.mutable_current().rect = gfx::Rect();
  client_->original_screen_infos.mutable_current().rect = gfx::Rect();
  WebSiteInfo::Set(CreateInfo(kSize));
  EXPECT_EQ("0 0", Eval("screen.width + ' ' + screen.height"));
}

TEST_F(SiteScreenTest, ChangeEvent) {
  auto* listener = MakeGarbageCollected<CountingListener>();
  GetWindow().screen()->addEventListener(event_type_names::kChange, listener,
                                         /*use_capture=*/false);
  WebSiteInfo info = CreateInfo(kSize);
  WebSiteInfo::Set(info);
  EXPECT_EQ(0, listener->count());
  test::RunPendingTasks();
  EXPECT_EQ(1, listener->count());

  // The same screen with another value for something else.
  info.device_memory = 8;
  WebSiteInfo::Set(info);
  test::RunPendingTasks();
  EXPECT_EQ(1, listener->count());

  WebSiteInfo::Set(WebSiteInfo());
  test::RunPendingTasks();
  EXPECT_EQ(2, listener->count());
}

TEST_F(SiteScreenTest, Events) {
  WebPointerProperties pointer(1);
  pointer.SetPositionInScreen(1100.5, 300);
  MouseEventInit* real = MouseEventInit::Create();
  MouseEvent::SetCoordinatesFromWebPointerProperties(pointer, &GetWindow(),
                                                     real);
  EXPECT_EQ(1100.5, real->screenX());
  EXPECT_EQ(300, real->screenY());

  WebSiteInfo::Set(CreateInfo(kSize));
  MouseEventInit* moved = MouseEventInit::Create();
  MouseEvent::SetCoordinatesFromWebPointerProperties(pointer, &GetWindow(),
                                                     moved);
  EXPECT_EQ(740.5, moved->screenX());
  EXPECT_EQ(300, moved->screenY());

  // A plugin gets the position on the real screen.
  page_holder_->GetFrameView().UpdateAllLifecyclePhasesForTest();
  const auto* event =
      MakeGarbageCollected<MouseEvent>(event_type_names::kMousemove, moved);
  WebMouseEventBuilder plugin_event(page_holder_->GetDocument().GetLayoutView(),
                                    *event);
  EXPECT_EQ(gfx::PointF(1100, 300), plugin_event.PositionInScreen());
}

TEST_F(SiteScreenTest, Requests) {
  client_->screen_infos.current_display_id = 2;
  client_->original_screen_infos.current_display_id = 2;
  client_->window_rect = gfx::Rect(1612, -100, 800, 600);
  GetWindow().moveTo(50, 60);
  EXPECT_EQ(gfx::Point(50, 60), client_->requested_origin);
  GetWindow().moveBy(10, 20);
  EXPECT_EQ(gfx::Point(1622, -80), client_->requested_origin);
  GetWindow().resizeTo(5000, 5000, ASSERT_NO_EXCEPTION);
  EXPECT_EQ(gfx::Size(5000, 5000), client_->requested_size);
  GetWindow().resizeBy(-100, 0, ASSERT_NO_EXCEPTION);
  EXPECT_EQ(gfx::Size(700, 600), client_->requested_size);
  EXPECT_EQ(gfx::Rect(1512, -175, 2560, 1415),
            SiteScreen::GetPendingBounds(GetFrame()));

  WebSiteInfo::Set(CreateInfo(kSize));
  EXPECT_EQ("100 100", Eval("screenX + ' ' + screenY"));
  GetWindow().moveTo(50, 60);
  EXPECT_EQ(gfx::Point(1562, -140), client_->requested_origin);
  GetWindow().moveBy(10, 20);
  EXPECT_EQ(gfx::Point(1622, -80), client_->requested_origin);
  GetWindow().resizeTo(5000, 5000, ASSERT_NO_EXCEPTION);
  EXPECT_EQ(gfx::Size(1440, 793), client_->requested_size);
  GetWindow().resizeBy(-100, 0, ASSERT_NO_EXCEPTION);
  EXPECT_EQ(gfx::Size(700, 600), client_->requested_size);
  EXPECT_EQ(gfx::Rect(1512, -163, 1440, 793),
            SiteScreen::GetPendingBounds(GetFrame()));

  WebWindowFeatures features;
  features.x = 10;
  features.x_set = true;
  features.y = 20;
  features.height = 2000;
  features.height_set = true;
  SiteScreen::ToRealFeatures(GetFrame(), features);
  EXPECT_EQ(1522, features.x);
  EXPECT_EQ(20, features.y);
  EXPECT_EQ(0, features.width);
  EXPECT_EQ(793, features.height);

  // The result of a request does not tell that the window is larger.
  client_->window_rect = client_->screen_infos.current().available_rect;
  EXPECT_EQ("1440 793", Eval("outerWidth + ' ' + outerHeight"));
  GetWindow().resizeBy(-100, 0, ASSERT_NO_EXCEPTION);
  EXPECT_EQ(gfx::Size(1340, 793), client_->requested_size);
}

// With the widget of a web view.
class SiteScreenWidgetTest : public SimTest {
 protected:
  void SetUp() override {
    SimTest::SetUp();
    SimRequest request("https://example.com/", "text/html");
    LoadURL("https://example.com/");
    request.Complete(
        "<!DOCTYPE html><body style='margin: 0'>"
        "<div id='target' style='width: 100px; height: 100px'></div>");
    Compositor().BeginFrame();
    GetWebFrameWidget().UpdateScreenInfo(CreateScreenInfos());
    GetWebFrameWidget().SetScreenRects(gfx::Rect(0, 124, 1000, 600),
                                       gfx::Rect(0, 37, 1000, 687));
  }

  void TearDown() override {
    WebSiteInfo::Set(WebSiteInfo());
    SimTest::TearDown();
  }
};

// A page reads the result of a request before the browser answers.
TEST_F(SiteScreenWidgetTest, PendingWindow) {
  EXPECT_EQ(1000, Window().outerWidth());
  WebSiteInfo::Set(CreateInfo(kSize));
  Window().resizeTo(99999, 99999, ASSERT_NO_EXCEPTION);
  EXPECT_EQ(1440, Window().outerWidth());
  EXPECT_EQ(793, Window().outerHeight());
  Window().moveTo(-500, -500);
  EXPECT_EQ(0, Window().screenX());
  EXPECT_EQ(37, Window().screenY());

  // Larger than the real screen.
  WebSiteInfo::Set(CreateInfo(gfx::Size(2560, 1440)));
  Window().resizeTo(99999, 99999, ASSERT_NO_EXCEPTION);
  EXPECT_EQ(2560, Window().outerWidth());
  EXPECT_EQ(1333, Window().outerHeight());
}

namespace {

class TouchListener final : public NativeEventListener {
 public:
  void Invoke(ExecutionContext*, Event* event) override {
    screen_x_ = To<TouchEvent>(event)->touches()->item(0)->screenX();
  }
  double screen_x() const { return screen_x_; }

 private:
  double screen_x_ = 0;
};

}  // namespace

// A touch and a click from an accessibility tool move with the window.
TEST_F(SiteScreenWidgetTest, OtherEvents) {
  GetWebFrameWidget().SetScreenRects(gfx::Rect(900, 180, 300, 200),
                                     gfx::Rect(900, 100, 800, 600));
  Element* target = GetDocument().getElementById(AtomicString("target"));
  auto* listener = MakeGarbageCollected<TouchListener>();
  target->addEventListener(event_type_names::kTouchstart, listener,
                           /*use_capture=*/false);
  auto touch = [&] {
    EventHandler& event_handler = GetDocument().GetFrame()->GetEventHandler();
    for (WebInputEvent::Type type :
         {WebInputEvent::Type::kPointerDown, WebInputEvent::Type::kPointerUp}) {
      WebPointerEvent event(
          type,
          WebPointerProperties(1, WebPointerProperties::PointerType::kTouch,
                               WebPointerProperties::Button::kLeft,
                               gfx::PointF(50, 50), gfx::PointF(950, 230)),
          1, 1);
      event.SetFrameScale(1);
      event_handler.HandlePointerEvent(event, Vector<WebPointerEvent>(),
                                       Vector<WebPointerEvent>());
      event_handler.DispatchBufferedTouchEvents();
    }
    return listener->screen_x();
  };
  auto click = [&] {
    return To<MouseEvent>(SimulatedEventUtil::CreateEvent(
                              event_type_names::kClick, *target,
                              /*underlying_event=*/nullptr,
                              SimulatedClickCreationScope::kFromAccessibility))
        ->screenX();
  };
  EXPECT_EQ(950, touch());
  EXPECT_EQ(950, click());

  // The right side of the window is at 1440.
  WebSiteInfo::Set(CreateInfo(kSize));
  EXPECT_EQ(640, Window().screenX());
  EXPECT_EQ(690, touch());
  EXPECT_EQ(690, click());

  // The events are from the window that the browser has, and not from the one
  // that the page asked for.
  Window().moveTo(640, 100);
  EXPECT_EQ(690, touch());
  EXPECT_EQ(690, click());
}

TEST_F(SiteScreenWidgetTest, WindowOnOtherScreen) {
  auto* listener = MakeGarbageCollected<CountingListener>();
  Window().screen()->addEventListener(event_type_names::kChange, listener,
                                      /*use_capture=*/false);
  display::ScreenInfos screen_infos = CreateScreenInfos();
  screen_infos.current_display_id = 2;
  GetWebFrameWidget().UpdateScreenInfo(screen_infos);
  EXPECT_EQ(1, listener->count());
  EXPECT_EQ(2560, Window().screen()->width());

  WebSiteInfo::Set(CreateInfo(kSize));
  test::RunPendingTasks();
  EXPECT_EQ(2, listener->count());
  screen_infos.current_display_id = 1;
  GetWebFrameWidget().UpdateScreenInfo(screen_infos);
  test::RunPendingTasks();
  EXPECT_EQ(2, listener->count());
  EXPECT_EQ(1440, Window().screen()->width());
}

}  // namespace blink
