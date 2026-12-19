// Copyright 2014 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef SERVICES_DEVICE_GEOLOCATION_GEOLOCATION_IMPL_H_
#define SERVICES_DEVICE_GEOLOCATION_GEOLOCATION_IMPL_H_

#include "base/memory/raw_ptr.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "services/device/public/mojom/geolocation.mojom.h"
#include "services/device/public/mojom/geolocation_client_id.mojom.h"
#include "services/device/public/mojom/geolocation_context.mojom.h"
#include "url/origin.h"

namespace device {

class GeolocationContext;

// Implements the Geolocation Mojo interface.
class GeolocationImpl : public mojom::Geolocation {
 public:
  // |context| must outlive this object.
  GeolocationImpl(mojo::PendingReceiver<mojom::Geolocation> receiver,
                  const url::Origin& requesting_origin,
                  mojom::GeolocationClientId client_id,
                  GeolocationContext* context,
                  bool has_precise_permission);

  GeolocationImpl(const GeolocationImpl&) = delete;
  GeolocationImpl& operator=(const GeolocationImpl&) = delete;

  ~GeolocationImpl() override;

  // Starts listening for updates.
  void StartListeningForUpdates();

  // Pauses and resumes sending updates to the client of this instance.
  void PauseUpdates();
  void ResumeUpdates();

  // Enables and disables geolocation override.
  void SetOverride(const mojom::GeopositionResult& result);
  void ClearOverride();

  // Called by GeolocationContext when the permission has changed.
  void OnPermissionUpdated(mojom::GeolocationPermissionLevel permission_level);

  const url::Origin& origin() const { return origin_; }

 private:
  // mojom::Geolocation:
  void SetHighAccuracyHint(bool high_accuracy) override;
  void QueryNextPosition(QueryNextPositionCallback callback) override;
  void QueryCachedPosition(QueryCachedPositionCallback callback) override;

  void OnConnectionError();

  void OnLocationUpdate(const mojom::GeopositionResult& result);
  void ReportCurrentPosition();
  void AnswerPendingQuery();

  // The binding between this object and the other end of the pipe.
  mojo::Receiver<mojom::Geolocation> receiver_;

  // The requesting Origin.
  const url::Origin origin_;

  const mojom::GeolocationClientId client_id_;

  // Owns this object.
  raw_ptr<GeolocationContext> context_;

  // The callback passed to QueryNextPosition.
  QueryNextPositionCallback position_callback_;

  // Set if SetOverride() has been called and ClearOverride() has not
  // subsequently been called, `nullptr` otherwise. Every other position that
  // this class reports comes from `context_`: there is no platform location
  // provider.
  mojom::GeopositionResultPtr position_override_;

  mojom::GeopositionResultPtr current_result_;

  // Runs while a query waits for the same position again.
  base::OneShotTimer repeat_timer_;
  base::TimeTicks last_report_time_;

  // True if the client has requested high accuracy.
  bool high_accuracy_hint_;

  // True if requesting precise geolocation accuracy is permitted by the current
  // permission level.
  bool has_precise_permission_;
};

}  // namespace device

#endif  // SERVICES_DEVICE_GEOLOCATION_GEOLOCATION_IMPL_H_
