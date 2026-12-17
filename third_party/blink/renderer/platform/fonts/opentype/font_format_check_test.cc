// Copyright 2021 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "third_party/blink/renderer/platform/fonts/opentype/font_format_check.h"

#include "base/containers/heap_array.h"
#include "skia/ext/skia_utils_base.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "third_party/blink/renderer/platform/testing/unit_test_helpers.h"
#include "ui/gfx/skia_span_util.h"

namespace blink {

class FontFormatCheckTest : public testing::Test {
 protected:
  void EnsureFontData(String font_file_name) {
    EnsureFontDataFromPath(test::PlatformTestDataPath(font_file_name));
  }

  void EnsureFontDataFromPath(const String& font_file_path) {
    sk_sp<SkData> font_file_data(
        SkData::MakeFromFileName(font_file_path.Utf8().data()));
    ASSERT_FALSE(font_file_data->isEmpty());
    font_data_ = font_file_data;
  }

  // Loads a font with an 'avar' version 1 table and writes `version` as the
  // major version of that table.
  void SetAvarMajorVersion(uint8_t version) {
    EnsureFontDataFromPath(test::BlinkWebTestsDir() +
                           "/third_party/Homecomputer/Sixtyfour.ttf");
    auto font_bytes =
        base::HeapArray<uint8_t>::CopiedFrom(skia::as_byte_span(*font_data_));
    constexpr uint32_t kAvarTag = SkSetFourByteTag('a', 'v', 'a', 'r');
    size_t avar_offset = 0;
    uint16_t num_tables = (font_bytes[4] << 8) | font_bytes[5];
    for (uint16_t i = 0; i < num_tables; ++i) {
      size_t record = 12 + i * 16;
      uint32_t tag =
          SkSetFourByteTag(font_bytes[record], font_bytes[record + 1],
                           font_bytes[record + 2], font_bytes[record + 3]);
      if (tag == kAvarTag) {
        avar_offset = (font_bytes[record + 8] << 24) |
                      (font_bytes[record + 9] << 16) |
                      (font_bytes[record + 10] << 8) | font_bytes[record + 11];
        break;
      }
    }
    ASSERT_NE(avar_offset, 0u);
    ASSERT_EQ(font_bytes[avar_offset], 0);
    ASSERT_EQ(font_bytes[avar_offset + 1], 1);
    font_bytes[avar_offset + 1] = version;
    font_data_ = gfx::MakeSkDataFromSpanWithCopy(font_bytes);
  }

  sk_sp<SkData> font_data_;
};

TEST_F(FontFormatCheckTest, NoCOLR) {
  EnsureFontData("roboto-a.ttf");
  FontFormatCheck format_check(font_data_);
  ASSERT_FALSE(format_check.IsColrCpalColorFontV0());
  ASSERT_FALSE(format_check.IsColrCpalColorFontV1());
}

TEST_F(FontFormatCheckTest, COLRV1) {
  EnsureFontData("colrv1_test.ttf");
  FontFormatCheck format_check(font_data_);
  ASSERT_TRUE(format_check.IsColrCpalColorFontV1());
  ASSERT_FALSE(format_check.IsColrCpalColorFontV0());
}

TEST_F(FontFormatCheckTest, COLRV0) {
  EnsureFontData("colrv0_test.ttf");
  FontFormatCheck format_check(font_data_);
  ASSERT_TRUE(format_check.IsColrCpalColorFontV0());
  ASSERT_FALSE(format_check.IsColrCpalColorFontV1());
}

TEST_F(FontFormatCheckTest, EbdtEblc) {
  EnsureFontDataFromPath(test::BlinkWebTestsDir() +
                         "/resources/EbdtMono/ebdt_fmt1.ttf");
  FontFormatCheck format_check(font_data_);
  ASSERT_TRUE(format_check.IsEbdtEblcMonochromeFont());
  ASSERT_FALSE(format_check.IsCbdtCblcColorFont());
  ASSERT_FALSE(format_check.IsColrCpalColorFontV0());
  ASSERT_FALSE(format_check.IsColrCpalColorFontV1());
}

TEST_F(FontFormatCheckTest, NoEbdtEblc) {
  EnsureFontData("roboto-a.ttf");
  FontFormatCheck format_check(font_data_);
  ASSERT_FALSE(format_check.IsEbdtEblcMonochromeFont());
}

TEST_F(FontFormatCheckTest, Avar1) {
  SetAvarMajorVersion(1);
  FontFormatCheck format_check(font_data_);
  ASSERT_FALSE(format_check.IsAvar2Font());
}

TEST_F(FontFormatCheckTest, Avar2) {
  SetAvarMajorVersion(2);
  FontFormatCheck format_check(font_data_);
  ASSERT_TRUE(format_check.IsAvar2Font());
}

TEST_F(FontFormatCheckTest, AvarVersion3) {
  SetAvarMajorVersion(3);
  FontFormatCheck format_check(font_data_);
  ASSERT_TRUE(format_check.IsAvar2Font());
}

}  // namespace blink
