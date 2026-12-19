// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/public/common/client_hints/site_connection.h"

namespace blink {

namespace {

// Numbers that a browser reports for a measured connection: the round-trip time
// has steps of 50 ms up to 3000 ms, and the throughput steps of 50 kbps up to
// 10 Mbps. The slower three are the typical ones of their type in
// net/nqe/network_quality_estimator_params.cc after that rounding. The typical
// 4G of that file is a slow one, so it has the numbers of a fast connection.
constexpr SiteConnection kConnections[] = {
    {"slow-2g", 3000, 0.05},
    {"2g", 1800, 0.1},
    {"3g", 450, 0.4},
    {"4g", 50, 10},
};

}  // namespace

const SiteConnection* GetSiteConnection(std::string_view effective_type) {
  for (const SiteConnection& connection : kConnections) {
    if (connection.effective_type == effective_type) {
      return &connection;
    }
  }
  return nullptr;
}

}  // namespace blink
