// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef THIRD_PARTY_WEBRTC_OVERRIDES_API_TRANSPORT_NETWORK_TYPES_H_
#define THIRD_PARTY_WEBRTC_OVERRIDES_API_TRANSPORT_NETWORK_TYPES_H_

// The clang revision of this tree reports the deprecated field of
// TransportPacketsFeedback from its defaulted copy constructor in
// network_types.cc, so the warning is turned off for files that include it.
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#endif

#include "third_party/webrtc/api/transport/network_types.h"

#endif  // THIRD_PARTY_WEBRTC_OVERRIDES_API_TRANSPORT_NETWORK_TYPES_H_
