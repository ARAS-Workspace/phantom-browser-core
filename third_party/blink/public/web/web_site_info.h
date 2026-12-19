// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_BLINK_PUBLIC_WEB_WEB_SITE_INFO_H_
#define THIRD_PARTY_BLINK_PUBLIC_WEB_WEB_SITE_INFO_H_

#include <map>
#include <string>

#include "third_party/blink/public/platform/web_common.h"

namespace blink {

// What the pages of this process read instead of the values of the computer.
// The default of a field leaves the real value.
struct BLINK_EXPORT WebSiteInfo {
  WebSiteInfo();
  WebSiteInfo(const WebSiteInfo&);
  WebSiteInfo& operator=(const WebSiteInfo&);
  ~WebSiteInfo();

  // Both are for the main thread. Open pages get a new time zone, locale and
  // keyboard layout at once.
  static void Set(const WebSiteInfo& info);
  static const WebSiteInfo& Get();

  // An IANA name.
  std::string time_zone;
  // A BCP 47 tag, the default locale of Intl.
  std::string locale;
  // The map of navigator.keyboard, from codes to characters.
  std::map<std::string, std::string> keyboard_layout;
  // The platform version of the user agent client hints.
  std::string platform_version;
};

}  // namespace blink

#endif  // THIRD_PARTY_BLINK_PUBLIC_WEB_WEB_SITE_INFO_H_
