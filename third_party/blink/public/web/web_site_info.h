// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_BLINK_PUBLIC_WEB_WEB_SITE_INFO_H_
#define THIRD_PARTY_BLINK_PUBLIC_WEB_WEB_SITE_INFO_H_

#include <map>
#include <optional>
#include <string>

#include "base/memory/ref_counted.h"
#include "base/memory/scoped_refptr.h"
#include "base/time/time.h"
#include "third_party/blink/public/platform/web_common.h"
#include "ui/gfx/geometry/size.h"

namespace blink {

// What the pages of this process read instead of the values of the computer.
// The default of a field leaves the real value.
struct BLINK_EXPORT WebSiteInfo {
  using Ref = scoped_refptr<const base::RefCountedData<WebSiteInfo>>;

  WebSiteInfo();
  WebSiteInfo(const WebSiteInfo&);
  WebSiteInfo& operator=(const WebSiteInfo&);
  ~WebSiteInfo();

  // For the main thread. Open pages get the new values at once, except the ones
  // of the user agent client hints.
  static void Set(const WebSiteInfo& info);
  // The info of the last Set(). Workers read it on their own threads. The
  // pages of the browser itself get the real values, see GetSiteInfoFor() in
  // core/frame/site_info.h.
  static Ref Get();
  // Blocks the thread of a worker until the first Set() in this process. False
  // after `timeout`.
  static bool WaitForFirstSet(base::TimeDelta timeout);

  // An IANA name.
  std::string time_zone;
  // A BCP 47 tag, the default locale of Intl.
  std::string locale;
  // The map of navigator.keyboard, from codes to characters.
  std::map<std::string, std::string> keyboard_layout;
  // The platform version and the architecture of the user agent client hints.
  std::string platform_version;
  std::string architecture;
  // The unmasked vendor and renderer of WebGL.
  std::string webgl_vendor;
  std::string webgl_renderer;
  // The names of the adapter info of WebGPU.
  std::string webgpu_vendor;
  std::string webgpu_architecture;
  // navigator.hardwareConcurrency.
  unsigned hardware_concurrency = 0;
  // navigator.deviceMemory, in GB.
  unsigned device_memory = 0;
  // A blink::mojom::PerformanceTier for navigator.cpuPerformance.
  std::optional<int> cpu_performance_tier;
  // The size of the only screen that pages see.
  gfx::Size screen_size;
  // The height that the bars of the system take from the screen.
  std::optional<int> screen_bars;
  // The effective type of navigator.connection: "slow-2g", "2g", "3g" or "4g".
  std::string connection;
};

}  // namespace blink

#endif  // THIRD_PARTY_BLINK_PUBLIC_WEB_WEB_SITE_INFO_H_
