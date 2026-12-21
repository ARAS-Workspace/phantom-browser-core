// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_BLINK_PUBLIC_COMMON_CLIENT_HINTS_SITE_CONNECTION_H_
#define THIRD_PARTY_BLINK_PUBLIC_COMMON_CLIENT_HINTS_SITE_CONNECTION_H_

#include <stdint.h>

#include <string_view>

#include "third_party/blink/public/common/common_export.h"

namespace blink {

// A connection that the user can choose for sites to read in place of the
// measured one. navigator.connection and the ECT, RTT and Downlink headers have
// its values as they are, without the noise of the measured ones.
struct SiteConnection {
  const char* effective_type;
  uint32_t rtt_msec;
  double downlink_mbps;
};

// The connection of an effective type: "slow-2g", "2g", "3g" or "4g". Null for
// any other text, such as the empty one of a user who chose nothing. The result
// is static.
BLINK_COMMON_EXPORT const SiteConnection* GetSiteConnection(
    std::string_view effective_type);

}  // namespace blink

#endif  // THIRD_PARTY_BLINK_PUBLIC_COMMON_CLIENT_HINTS_SITE_CONNECTION_H_
