// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/public/common/client_hints/site_connection.h"

#include "testing/gtest/include/gtest/gtest.h"

namespace blink {

TEST(SiteConnectionTest, EachTypeHasItsConnection) {
  for (const char* type : {"slow-2g", "2g", "3g", "4g"}) {
    const SiteConnection* connection = GetSiteConnection(type);
    ASSERT_TRUE(connection) << type;
    EXPECT_STREQ(type, connection->effective_type);
  }
}

TEST(SiteConnectionTest, OtherTextHasNone) {
  for (const char* text : {"", "5g", "4G", "4g ", "slow"}) {
    EXPECT_FALSE(GetSiteConnection(text)) << text;
  }
}

}  // namespace blink
