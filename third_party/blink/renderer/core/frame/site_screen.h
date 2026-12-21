// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_BLINK_RENDERER_CORE_FRAME_SITE_SCREEN_H_
#define THIRD_PARTY_BLINK_RENDERER_CORE_FRAME_SITE_SCREEN_H_

#include <optional>

#include "third_party/blink/renderer/core/core_export.h"
#include "third_party/blink/renderer/platform/wtf/allocator/allocator.h"
#include "ui/display/screen_info.h"
#include "ui/display/screen_infos.h"
#include "ui/gfx/geometry/point.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/size.h"
#include "ui/gfx/geometry/vector2d.h"

namespace blink {

class LocalFrame;
struct WebSiteInfo;
struct WebWindowFeatures;

// The screen that pages see when the settings have the size of the screen or
// the height of the system bars, see WebSiteInfo.
//
// With a size, a page has one screen at (0, 0), and its window is moved and cut
// to fit there. This is only for what scripts and style sheets read and for the
// positions and sizes that scripts ask for. Popups, captures, the compositor
// and the browser process use the real screens.
//
// All functions with a frame give the real values for the pages of the browser
// and of extensions, for the popups of form controls, and while the developer
// tools emulate a screen.
class CORE_EXPORT SiteScreen {
  STATIC_ONLY(SiteScreen);

 public:
  // All in DIPs.
  struct Geometry {
    gfx::Rect rect;
    gfx::Rect available_rect;
    gfx::Rect window_rect;
  };

  // The current one of `screen_infos` and the window as a page sees them. An
  // empty `size` and no `bars` leave the real values.
  static Geometry Calculate(const display::ScreenInfos& screen_infos,
                            const gfx::Rect& window_rect,
                            bool is_fullscreen,
                            const gfx::Size& size,
                            std::optional<int> bars);

  // Whether `frame` sees a screen of the size in the settings.
  static bool HasSingleScreen(LocalFrame& frame);

  // The rects of `screen_info`, a real screen, for `frame`.
  static gfx::Rect GetRect(LocalFrame& frame,
                           const display::ScreenInfo& screen_info);
  static gfx::Rect GetAvailableRect(LocalFrame& frame,
                                    const display::ScreenInfo& screen_info);

  // The screen of the window.
  static display::ScreenInfo GetScreenInfo(LocalFrame& frame);

  // `screen_infos`, the real screens, for `frame`. A single screen has the
  // invalid display id.
  static display::ScreenInfos GetScreenInfos(
      LocalFrame& frame,
      const display::ScreenInfos& screen_infos);

  static gfx::Rect GetWindowRect(LocalFrame& frame);

  // From the real origin of the window to the one that `frame` sees. Events
  // move by it.
  static gfx::Vector2d GetWindowOffset(LocalFrame& frame);

  // What `frame` asks for, on the real screen. A size is at most the available
  // one that the page sees.
  static gfx::Point ToRealOrigin(LocalFrame& frame, const gfx::Point& origin);
  static gfx::Size ToRealSize(LocalFrame& frame, const gfx::Size& size);
  static void ToRealFeatures(LocalFrame& frame, WebWindowFeatures& features);

  // The part of the real screen where a window can be until the browser answers
  // a request to move or resize it. A page reads the outcome at once, so it
  // does not depend on the real size.
  static gfx::Rect GetPendingBounds(LocalFrame& frame);

  // Tells the open pages. `previous` is the info before WebSiteInfo::Get().
  static void DidChange(const WebSiteInfo& previous);
};

}  // namespace blink

#endif  // THIRD_PARTY_BLINK_RENDERER_CORE_FRAME_SITE_SCREEN_H_
