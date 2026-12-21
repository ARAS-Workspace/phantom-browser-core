// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/renderer/core/frame/site_screen.h"

#include <algorithm>

#include "third_party/blink/public/common/scheme_registry.h"
#include "third_party/blink/public/mojom/manifest/display_mode.mojom-blink.h"
#include "third_party/blink/public/platform/task_type.h"
#include "third_party/blink/public/web/web_site_info.h"
#include "third_party/blink/public/web/web_window_features.h"
#include "third_party/blink/renderer/core/core_initializer.h"
#include "third_party/blink/renderer/core/css/media_value_change.h"
#include "third_party/blink/renderer/core/dom/document.h"
#include "third_party/blink/renderer/core/dom/events/event.h"
#include "third_party/blink/renderer/core/event_type_names.h"
#include "third_party/blink/renderer/core/frame/frame.h"
#include "third_party/blink/renderer/core/frame/local_dom_window.h"
#include "third_party/blink/renderer/core/frame/local_frame.h"
#include "third_party/blink/renderer/core/frame/screen.h"
#include "third_party/blink/renderer/core/frame/web_frame_widget_impl.h"
#include "third_party/blink/renderer/core/frame/web_local_frame_impl.h"
#include "third_party/blink/renderer/core/page/chrome_client.h"
#include "third_party/blink/renderer/core/page/page.h"
#include "third_party/blink/renderer/platform/weborigin/security_origin.h"
#include "third_party/blink/renderer/platform/widget/frame_widget.h"
#include "third_party/blink/renderer/platform/wtf/casting.h"
#include "ui/gfx/geometry/insets.h"

namespace blink {

namespace {

// Whether `frame` is of a site, on a screen that the settings can replace.
bool CanReplaceScreen(LocalFrame& frame) {
  const LocalDOMWindow* window = frame.DomWindow();
  if (!window || !frame.GetPage()) {
    return false;
  }
  // An extension also reads the real place of the window in chrome.windows.
  const SecurityOrigin* origin = window->GetSecurityOrigin();
  if (!origin || origin->IsWebUI() ||
      CommonSchemeRegistry::IsExtensionScheme(origin->Protocol().Ascii())) {
    return false;
  }
  ChromeClient& chrome_client = frame.GetChromeClient();
  // The page of a popup reads the screen to find its place.
  if (chrome_client.IsPopup()) {
    return false;
  }
  // A web view has no screen for a frame that is without a widget.
  if (chrome_client.GetWebView() && !frame.GetWidgetForLocalRoot()) {
    return false;
  }
  // The screen is empty in the page of an SVG image, and the developer tools
  // can emulate another one.
  const display::ScreenInfo& screen = chrome_client.GetScreenInfo(frame);
  const display::ScreenInfo& original =
      chrome_client.GetOriginalScreenInfo(frame);
  return !screen.rect.IsEmpty() && screen.rect == original.rect &&
         screen.orientation_type == original.orientation_type &&
         screen.orientation_angle == original.orientation_angle;
}

// The info for `frame`, null if it sees the real screen.
WebSiteInfo::Ref GetInfo(LocalFrame& frame) {
  WebSiteInfo::Ref info = WebSiteInfo::Get();
  if ((info->data.screen_size.IsEmpty() && !info->data.screen_bars) ||
      !CanReplaceScreen(frame)) {
    return nullptr;
  }
  return info;
}

const display::ScreenInfo& GetPrimary(
    const display::ScreenInfos& screen_infos) {
  const auto it = std::ranges::find(screen_infos.screen_infos, true,
                                    &display::ScreenInfo::is_primary);
  return it == screen_infos.screen_infos.end() ? screen_infos.current() : *it;
}

// `rect` without the bars of the system. They are on the sides where they are
// on `real`. With a height, the top keeps its real bar, such as the menu bar of
// macOS, and the rest is at the bottom.
gfx::Rect RemoveBars(const gfx::Rect& rect,
                     const display::ScreenInfo& real,
                     std::optional<int> height) {
  const gfx::Rect real_available =
      gfx::IntersectRects(real.rect, real.available_rect);
  const gfx::Insets real_bars = real_available.IsEmpty()
                                    ? gfx::Insets()
                                    : real.rect.InsetsFrom(real_available);
  gfx::Insets bars;
  // At least half of a small screen stays free.
  if (height) {
    const int total = std::min(*height, rect.height() / 2);
    const int top = std::min(real_bars.top(), total);
    bars.set_top_bottom(top, total - top);
  } else {
    bars.set_top_bottom(std::min(real_bars.top(), rect.height() / 4),
                        std::min(real_bars.bottom(), rect.height() / 4));
    bars.set_left_right(std::min(real_bars.left(), rect.width() / 4),
                        std::min(real_bars.right(), rect.width() / 4));
  }
  gfx::Rect available_rect = rect;
  available_rect.Inset(bars);
  return available_rect;
}

// `screen_infos` with the size and the bars of `info`, if it has them.
display::ScreenInfos ReplaceScreens(const display::ScreenInfos& screen_infos,
                                    const WebSiteInfo& info) {
  if (info.screen_size.IsEmpty()) {
    display::ScreenInfos result = screen_infos;
    if (info.screen_bars) {
      for (display::ScreenInfo& screen : result.screen_infos) {
        screen.available_rect =
            RemoveBars(screen.rect, screen, info.screen_bars);
      }
    }
    return result;
  }

  display::ScreenInfo screen = screen_infos.current();
  screen.rect = gfx::Rect(info.screen_size);
  screen.available_rect =
      RemoveBars(screen.rect, GetPrimary(screen_infos), info.screen_bars);
  // The rule of display::DisplayUtil for a desktop.
  screen.orientation_type =
      screen.rect.height() >= screen.rect.width()
          ? display::mojom::ScreenOrientation::kPortraitPrimary
          : display::mojom::ScreenOrientation::kLandscapePrimary;
  screen.orientation_angle = 0;
  screen.is_extended = false;
  screen.is_primary = true;
  screen.is_internal = false;
  screen.label.clear();
  screen.display_id = display::ScreenInfo::kInvalidDisplayId;
  return display::ScreenInfos(screen);
}

SiteScreen::Geometry GetGeometry(LocalFrame& frame,
                                 const WebSiteInfo& info,
                                 const gfx::Rect& window_rect) {
  ChromeClient& chrome_client = frame.GetChromeClient();
  const FrameWidget* widget = frame.GetWidgetForLocalRoot();
  const bool is_fullscreen =
      widget && widget->DisplayMode() == mojom::blink::DisplayMode::kFullscreen;
  return SiteScreen::Calculate(chrome_client.GetScreenInfos(frame), window_rect,
                               is_fullscreen, info.screen_size,
                               info.screen_bars);
}

SiteScreen::Geometry GetGeometry(LocalFrame& frame, const WebSiteInfo& info) {
  return GetGeometry(frame, info,
                     frame.GetChromeClient().RootWindowRect(frame));
}

// The window that the positions of events are from. RootWindowRect() is the one
// that the page asked for until the browser answers, and a page can ask again
// and again.
gfx::Rect GetCommittedWindowRect(LocalFrame& frame) {
  if (WebLocalFrameImpl* web_frame = WebLocalFrameImpl::FromFrame(frame)) {
    if (WebFrameWidgetImpl* widget = web_frame->LocalRootFrameWidget()) {
      return widget->CommittedWindowRect();
    }
  }
  return frame.GetChromeClient().RootWindowRect(frame);
}

// From a position on the screen of `geometry` to the one on the real screen.
gfx::Vector2d GetRealOffset(LocalFrame& frame,
                            const SiteScreen::Geometry& geometry) {
  return frame.GetChromeClient().GetScreenInfo(frame).rect.origin() -
         geometry.rect.origin();
}

}  // namespace

// static
SiteScreen::Geometry SiteScreen::Calculate(
    const display::ScreenInfos& screen_infos,
    const gfx::Rect& window_rect,
    bool is_fullscreen,
    const gfx::Size& size,
    std::optional<int> bars) {
  const display::ScreenInfo& current = screen_infos.current();
  if (size.IsEmpty() && !bars) {
    return {current.rect, current.available_rect, window_rect};
  }

  Geometry geometry;
  if (size.IsEmpty()) {
    geometry.rect = current.rect;
    geometry.available_rect = RemoveBars(geometry.rect, current, bars);
  } else {
    // The bars of the primary screen, so that a window on another screen has
    // the same ones.
    geometry.rect = gfx::Rect(size);
    geometry.available_rect =
        RemoveBars(geometry.rect, GetPrimary(screen_infos), bars);
  }

  // The window is (0, 0, 0, 0) until the browser sends its place.
  if (window_rect != gfx::Rect()) {
    geometry.window_rect =
        window_rect + (geometry.rect.origin() - current.rect.origin());
    geometry.window_rect.AdjustToFit(is_fullscreen ? geometry.rect
                                                   : geometry.available_rect);
  }
  return geometry;
}

// static
bool SiteScreen::HasSingleScreen(LocalFrame& frame) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  return info && !info->data.screen_size.IsEmpty();
}

// static
gfx::Rect SiteScreen::GetRect(LocalFrame& frame,
                              const display::ScreenInfo& screen_info) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  return info && !info->data.screen_size.IsEmpty()
             ? gfx::Rect(info->data.screen_size)
             : screen_info.rect;
}

// static
gfx::Rect SiteScreen::GetAvailableRect(LocalFrame& frame,
                                       const display::ScreenInfo& screen_info) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  if (!info) {
    return screen_info.available_rect;
  }
  if (info->data.screen_size.IsEmpty()) {
    return RemoveBars(screen_info.rect, screen_info, info->data.screen_bars);
  }
  return GetGeometry(frame, info->data).available_rect;
}

// static
display::ScreenInfo SiteScreen::GetScreenInfo(LocalFrame& frame) {
  ChromeClient& chrome_client = frame.GetChromeClient();
  const WebSiteInfo::Ref info = GetInfo(frame);
  if (!info) {
    return chrome_client.GetScreenInfo(frame);
  }
  return ReplaceScreens(chrome_client.GetScreenInfos(frame), info->data)
      .current();
}

// static
display::ScreenInfos SiteScreen::GetScreenInfos(
    LocalFrame& frame,
    const display::ScreenInfos& screen_infos) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  return info ? ReplaceScreens(screen_infos, info->data) : screen_infos;
}

// static
gfx::Rect SiteScreen::GetWindowRect(LocalFrame& frame) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  return info ? GetGeometry(frame, info->data).window_rect
              : frame.GetChromeClient().RootWindowRect(frame);
}

// static
gfx::Vector2d SiteScreen::GetWindowOffset(LocalFrame& frame) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  if (!info) {
    return gfx::Vector2d();
  }
  const gfx::Rect window_rect = GetCommittedWindowRect(frame);
  return GetGeometry(frame, info->data, window_rect).window_rect.origin() -
         window_rect.origin();
}

// static
gfx::Point SiteScreen::ToRealOrigin(LocalFrame& frame,
                                    const gfx::Point& origin) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  return info ? origin + GetRealOffset(frame, GetGeometry(frame, info->data))
              : origin;
}

// static
gfx::Size SiteScreen::ToRealSize(LocalFrame& frame, const gfx::Size& size) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  if (!info) {
    return size;
  }
  gfx::Size real_size = GetGeometry(frame, info->data).available_rect.size();
  real_size.SetToMin(size);
  return real_size;
}

// static
void SiteScreen::ToRealFeatures(LocalFrame& frame,
                                WebWindowFeatures& features) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  if (!info) {
    return;
  }
  const Geometry geometry = GetGeometry(frame, info->data);
  // 0 stands for the default size.
  features.width = std::min(features.width, geometry.available_rect.width());
  features.height = std::min(features.height, geometry.available_rect.height());
  const gfx::Point origin =
      gfx::Point(features.x, features.y) + GetRealOffset(frame, geometry);
  if (features.x_set) {
    features.x = origin.x();
  }
  if (features.y_set) {
    features.y = origin.y();
  }
}

// static
gfx::Rect SiteScreen::GetPendingBounds(LocalFrame& frame) {
  const WebSiteInfo::Ref info = GetInfo(frame);
  if (!info) {
    return frame.GetChromeClient().GetScreenInfo(frame).available_rect;
  }
  const Geometry geometry = GetGeometry(frame, info->data);
  return geometry.available_rect + GetRealOffset(frame, geometry);
}

// static
void SiteScreen::DidChange(const WebSiteInfo& previous) {
  const WebSiteInfo::Ref info = WebSiteInfo::Get();
  for (const Page* page : Page::OrdinaryPages()) {
    for (Frame* frame = page->MainFrame(); frame;
         frame = frame->Tree().TraverseNext()) {
      auto* local_frame = DynamicTo<LocalFrame>(frame);
      if (!local_frame || !CanReplaceScreen(*local_frame)) {
        continue;
      }
      const display::ScreenInfos& real =
          local_frame->GetChromeClient().GetScreenInfos(*local_frame);
      const display::ScreenInfo before =
          ReplaceScreens(real, previous).current();
      const display::ScreenInfo after =
          ReplaceScreens(real, info->data).current();

      // No script runs here: all events go to the queues of the pages.
      CoreInitializer& initializer = CoreInitializer::GetInstance();
      initializer.DidUpdateScreens(*local_frame, real);
      if (before.rect.size() != after.rect.size()) {
        local_frame->GetDocument()->MediaQueryAffectingValueChanged(
            MediaValueChange::kSize);
      }
      if (!Screen::AreWebExposedScreenPropertiesEqual(before, after)) {
        local_frame->DomWindow()->screen()->EnqueueEvent(
            *Event::Create(event_type_names::kChange),
            TaskType::kMiscPlatformAPI);
      }
      // This one tells the frames below the root.
      if (local_frame->IsLocalRoot() &&
          (before.orientation_type != after.orientation_type ||
           before.orientation_angle != after.orientation_angle)) {
        initializer.NotifyOrientationChanged(*local_frame);
      }
    }
  }
}

}  // namespace blink
