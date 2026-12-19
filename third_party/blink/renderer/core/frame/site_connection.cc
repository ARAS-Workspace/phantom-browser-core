// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/renderer/core/frame/site_connection.h"

#include "third_party/blink/public/common/client_hints/site_connection.h"
#include "third_party/blink/renderer/core/frame/site_info.h"
#include "third_party/blink/renderer/platform/network/network_state_notifier.h"

namespace blink {

const SiteConnection* GetSiteConnectionFor(const ExecutionContext* context) {
  if (GetNetworkStateNotifier().HasOverride()) {
    return nullptr;
  }
  return GetSiteConnection(GetSiteInfoFor(context)->data.connection);
}

}  // namespace blink
