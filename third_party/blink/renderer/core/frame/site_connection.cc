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

WebEffectiveConnectionType GetEffectiveConnectionTypeFor(
    const ExecutionContext* context) {
  if (const SiteConnection* chosen = GetSiteConnectionFor(context)) {
    for (const WebEffectiveConnectionType type :
         {WebEffectiveConnectionType::kTypeSlow2G,
          WebEffectiveConnectionType::kType2G,
          WebEffectiveConnectionType::kType3G,
          WebEffectiveConnectionType::kType4G}) {
      if (NetworkStateNotifier::EffectiveConnectionTypeToString(type) ==
          chosen->effective_type) {
        return type;
      }
    }
  }
  return GetNetworkStateNotifier().EffectiveType();
}

}  // namespace blink
