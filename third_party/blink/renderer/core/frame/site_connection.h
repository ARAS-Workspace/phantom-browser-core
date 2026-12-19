// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_BLINK_RENDERER_CORE_FRAME_SITE_CONNECTION_H_
#define THIRD_PARTY_BLINK_RENDERER_CORE_FRAME_SITE_CONNECTION_H_

#include "third_party/blink/public/platform/web_effective_connection_type.h"
#include "third_party/blink/renderer/core/core_export.h"

namespace blink {

class ExecutionContext;
struct SiteConnection;

// The connection that the user chose for the scripts and the request headers of
// `context`. Null where they have the one of NetworkStateNotifier: nothing is
// chosen, or the developer tools emulate a network. For the thread of the
// context.
CORE_EXPORT const SiteConnection* GetSiteConnectionFor(
    const ExecutionContext* context);

// The type of the same connection.
CORE_EXPORT WebEffectiveConnectionType GetEffectiveConnectionTypeFor(
    const ExecutionContext* context);

}  // namespace blink

#endif  // THIRD_PARTY_BLINK_RENDERER_CORE_FRAME_SITE_CONNECTION_H_
