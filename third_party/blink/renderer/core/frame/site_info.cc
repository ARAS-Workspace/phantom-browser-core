// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/renderer/core/frame/site_info.h"

#include "third_party/blink/renderer/core/execution_context/execution_context.h"
#include "third_party/blink/renderer/platform/weborigin/security_origin.h"

namespace blink {

WebSiteInfo::Ref GetSiteInfoFor(const ExecutionContext* context) {
  if (context && (!context->GetSecurityOrigin() ||
                  context->GetSecurityOrigin()->IsWebUI())) {
    return base::MakeRefCounted<base::RefCountedData<WebSiteInfo>>(
        WebSiteInfo());
  }
  return WebSiteInfo::Get();
}

}  // namespace blink
