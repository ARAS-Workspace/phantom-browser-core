// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "services/device/geolocation/geolocation_context.h"

#include <string>
#include <utility>

#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
#include "base/test/task_environment.h"
#include "base/test/test_future.h"
#include "base/time/time.h"
#include "mojo/public/cpp/bindings/remote.h"
#include "services/device/public/mojom/geolocation.mojom.h"
#include "services/device/public/mojom/geolocation_client_id.mojom.h"
#include "services/device/public/mojom/geolocation_context.mojom.h"
#include "services/device/public/mojom/geoposition.mojom.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"
#include "url/origin.h"

namespace device {
namespace {

using ResultFuture = base::test::TestFuture<mojom::GeopositionResultPtr>;

constexpr char kNoPosition[] = "error 2 Position update is unavailable";

mojom::GeopositionPtr MakePosition(double latitude, double longitude) {
  auto position = mojom::Geoposition::New();
  position->latitude = latitude;
  position->longitude = longitude;
  position->accuracy = 20;
  return position;
}

mojom::GeopositionResultPtr MakeOverride(double latitude, double longitude) {
  mojom::GeopositionPtr position = MakePosition(latitude, longitude);
  position->timestamp = base::Time::Now();
  return mojom::GeopositionResult::NewPosition(std::move(position));
}

// A position must have the time of now.
std::string Describe(const mojom::GeopositionResultPtr& result) {
  if (result->is_error()) {
    const mojom::GeopositionError& error = *result->get_error();
    return base::StrCat(
        {"error ", base::NumberToString(static_cast<int>(error.error_code)),
         " ", error.error_message});
  }
  const mojom::Geoposition& position = *result->get_position();
  EXPECT_EQ(base::Time::Now(), position.timestamp);
  return base::StrCat({base::NumberToString(position.latitude), ",",
                       base::NumberToString(position.longitude), ",",
                       base::NumberToString(position.accuracy)});
}

class GeolocationContextTest : public testing::Test {
 protected:
  GeolocationContextTest() { Bind(context_, geolocation_); }

  void Bind(GeolocationContext& context,
            mojo::Remote<mojom::Geolocation>& geolocation) {
    context.BindGeolocation(geolocation.BindNewPipeAndPassReceiver(), origin_,
                            mojom::GeolocationClientId::kGeolocationServiceImpl,
                            /*has_precise_permission=*/true);
  }

  std::string QueryNext() {
    ResultFuture future;
    geolocation_->QueryNextPosition(future.GetCallback());
    return Describe(future.Get());
  }

  std::string QueryCached() {
    ResultFuture future;
    geolocation_->QueryCachedPosition(future.GetCallback());
    return Describe(future.Get());
  }

  // Leaves a query without an answer, as a site that watches its position does.
  void Watch(ResultFuture& future) {
    geolocation_->QueryNextPosition(future.GetCallback());
    EXPECT_FALSE(IsAnswered(future));
  }

  bool IsAnswered(ResultFuture& future) {
    // The answer comes ahead of the flush, in the same pipe.
    geolocation_.FlushForTesting();
    return future.IsReady();
  }

  base::test::TaskEnvironment task_environment_{
      base::test::TaskEnvironment::TimeSource::MOCK_TIME};
  const url::Origin origin_ = url::Origin::Create(GURL("https://a.test"));
  GeolocationContext context_;
  mojo::Remote<mojom::Geolocation> geolocation_;
};

TEST_F(GeolocationContextTest, NoPosition) {
  EXPECT_EQ(kNoPosition, QueryNext());
  EXPECT_EQ(kNoPosition, QueryCached());
}

TEST_F(GeolocationContextTest, Position) {
  context_.SetPosition(MakePosition(41.5, -28.25));
  EXPECT_EQ("41.5,-28.25,20", QueryNext());
  task_environment_.FastForwardBy(base::Hours(1));
  EXPECT_EQ("41.5,-28.25,20", QueryCached());
}

// A site that watches its position gets each new one, without an error between
// them.
TEST_F(GeolocationContextTest, WatchedPosition) {
  context_.SetPosition(MakePosition(1, 2));
  EXPECT_EQ("1,2,20", QueryNext());

  ResultFuture moved;
  Watch(moved);
  context_.SetPosition(MakePosition(1, 2));
  EXPECT_FALSE(IsAnswered(moved));
  task_environment_.FastForwardBy(base::Hours(1));
  context_.SetPosition(MakePosition(3, 4));
  EXPECT_EQ("3,4,20", Describe(moved.Get()));

  ResultFuture cleared;
  Watch(cleared);
  context_.SetPosition(nullptr);
  EXPECT_EQ(kNoPosition, Describe(cleared.Get()));

  ResultFuture returned;
  Watch(returned);
  context_.SetPosition(MakePosition(3, 4));
  EXPECT_EQ("3,4,20", Describe(returned.Get()));
}

// A site that asks again from its callback gets an answer each second.
TEST_F(GeolocationContextTest, NewRequest) {
  for (const bool has_position : {false, true}) {
    SCOPED_TRACE(has_position);
    GeolocationContext context;
    if (has_position) {
      context.SetPosition(MakePosition(1, 2));
    }
    const std::string expected = has_position ? "1,2,20" : kNoPosition;
    geolocation_.reset();
    Bind(context, geolocation_);
    EXPECT_EQ(expected, QueryNext());

    ResultFuture again;
    Watch(again);
    geolocation_->SetHighAccuracyHint(false);
    geolocation_->SetHighAccuracyHint(false);
    EXPECT_FALSE(IsAnswered(again));
    task_environment_.FastForwardBy(base::Milliseconds(999));
    EXPECT_FALSE(IsAnswered(again));
    task_environment_.FastForwardBy(base::Milliseconds(1));
    EXPECT_TRUE(IsAnswered(again));
    EXPECT_EQ(expected, Describe(again.Get()));

    // The second hint and a hint without a query leave nothing for later.
    geolocation_->SetHighAccuracyHint(true);
    ResultFuture later;
    Watch(later);
    task_environment_.FastForwardBy(base::Hours(1));
    EXPECT_FALSE(IsAnswered(later));
    geolocation_->SetHighAccuracyHint(false);
    EXPECT_TRUE(IsAnswered(later));
    EXPECT_EQ(expected, Describe(later.Get()));
  }
}

TEST_F(GeolocationContextTest, OverrideDuringNewRequest) {
  context_.SetPosition(MakePosition(1, 2));
  EXPECT_EQ("1,2,20", QueryNext());
  ResultFuture future;
  Watch(future);
  geolocation_->SetHighAccuracyHint(false);
  EXPECT_FALSE(IsAnswered(future));
  // An override ends an open query with an error.
  context_.SetOverride(MakeOverride(7, 8));
  EXPECT_EQ("error 2 ", Describe(future.Get()));
  EXPECT_EQ("7,8,20", QueryNext());
  ResultFuture next;
  Watch(next);
  task_environment_.FastForwardBy(base::Hours(1));
  EXPECT_FALSE(IsAnswered(next));
}

TEST_F(GeolocationContextTest, OverrideIsAbovePosition) {
  context_.SetPosition(MakePosition(1, 2));
  context_.SetOverride(MakeOverride(7, 8));
  EXPECT_EQ("7,8,20", QueryNext());
  EXPECT_EQ("7,8,20", QueryCached());

  ResultFuture future;
  Watch(future);
  context_.SetPosition(MakePosition(3, 4));
  EXPECT_FALSE(IsAnswered(future));
  context_.OnPermissionUpdated(origin_,
                               mojom::GeolocationPermissionLevel::kPrecise);
  EXPECT_EQ("7,8,20", Describe(future.Get()));

  ResultFuture after_override;
  Watch(after_override);
  context_.ClearOverride();
  EXPECT_EQ("3,4,20", Describe(after_override.Get()));
  EXPECT_EQ("3,4,20", QueryCached());
}

TEST_F(GeolocationContextTest, ContextsAreApart) {
  GeolocationContext other_context;
  mojo::Remote<mojom::Geolocation> other_geolocation;
  Bind(other_context, other_geolocation);

  context_.SetPosition(MakePosition(1, 2));
  EXPECT_EQ("1,2,20", QueryNext());
  ResultFuture future;
  other_geolocation->QueryNextPosition(future.GetCallback());
  EXPECT_EQ(kNoPosition, Describe(future.Get()));
}

}  // namespace
}  // namespace device
