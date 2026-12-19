// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_BLINK_RENDERER_CORE_FRAME_SITE_INFO_H_
#define THIRD_PARTY_BLINK_RENDERER_CORE_FRAME_SITE_INFO_H_

#include "third_party/blink/public/web/web_site_info.h"
#include "third_party/blink/renderer/core/core_export.h"

namespace blink {

class ExecutionContext;

// What the scripts of `context` read instead of the values of the computer. It
// is empty for the pages of the browser, where the settings show the real
// values. A site can hold the navigator of a frame that it removed, which has a
// null `context`. For the thread of the context.
CORE_EXPORT WebSiteInfo::Ref GetSiteInfoFor(const ExecutionContext* context);

}  // namespace blink

#endif  // THIRD_PARTY_BLINK_RENDERER_CORE_FRAME_SITE_INFO_H_
