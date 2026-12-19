// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/public/web/web_site_info.h"

#include "third_party/blink/renderer/core/inspector/locale_controller.h"
#include "third_party/blink/renderer/core/timezone/timezone_controller.h"
#include "third_party/blink/renderer/platform/wtf/std_lib_extras.h"
#include "third_party/blink/renderer/platform/wtf/text/wtf_string.h"
#include "third_party/blink/renderer/platform/wtf/wtf.h"

namespace blink {

namespace {

WebSiteInfo& Current() {
  DCHECK(IsMainThread());
  DEFINE_STATIC_LOCAL(WebSiteInfo, info, ());
  return info;
}

}  // namespace

WebSiteInfo::WebSiteInfo() = default;
WebSiteInfo::WebSiteInfo(const WebSiteInfo&) = default;
WebSiteInfo& WebSiteInfo::operator=(const WebSiteInfo&) = default;
WebSiteInfo::~WebSiteInfo() = default;

// static
void WebSiteInfo::Set(const WebSiteInfo& info) {
  Current() = info;
  TimeZoneController::SetSiteTimeZone(String::FromUtf8(info.time_zone));
  LocaleController::instance().SetSiteLocale(String::FromUtf8(info.locale));
}

// static
const WebSiteInfo& WebSiteInfo::Get() {
  return Current();
}

}  // namespace blink
