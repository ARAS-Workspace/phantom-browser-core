// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/webui/settings/site_info_handler.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "base/values.h"
#include "build/build_config.h"
#include "chrome/test/base/testing_browser_process.h"
#include "chrome/test/base/testing_profile.h"
#include "chrome/test/base/testing_profile_manager.h"
#include "components/embedder_support/user_agent_utils.h"
#include "components/phantom_site_info/site_info.h"
#include "components/prefs/pref_service.h"
#include "content/public/test/browser_task_environment.h"
#include "content/public/test/test_web_ui.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "third_party/blink/public/common/user_agent/user_agent_metadata.h"

namespace settings {

class SiteInfoHandlerTest : public testing::Test {
 protected:
  void SetUp() override {
    ASSERT_TRUE(profile_manager_.SetUp());
    profile_ = profile_manager_.CreateTestingProfile("Profile 1");
    web_ui_.AddMessageHandler(std::make_unique<SiteInfoHandler>(profile_));
  }

  void TearDown() override { profile_ = nullptr; }

  PrefService& prefs() { return *profile_->GetPrefs(); }

  const base::Value& Send(const std::string& message, base::ListValue args) {
    args.Insert(args.begin(), base::Value("callback"));
    web_ui_.HandleReceivedMessage(message, args);
    return *GetLastCall().arg3();
  }

  const content::TestWebUI::CallData& GetLastCall() {
    return *web_ui_.call_data().back();
  }

  // The fields that are refused.
  base::ListValue Set(base::DictValue values) {
    return Send("setSiteInfo", base::ListValue().Append(std::move(values)))
        .GetList()
        .Clone();
  }

 private:
  content::BrowserTaskEnvironment task_environment_;
  TestingProfileManager profile_manager_{TestingBrowserProcess::GetGlobal()};
  raw_ptr<TestingProfile> profile_ = nullptr;
  content::TestWebUI web_ui_;
};

// Another window can have saved the fields that are not in a message.
TEST_F(SiteInfoHandlerTest, SavesTheGivenFields) {
  EXPECT_TRUE(Set(base::DictValue()
                      .Set("timeZone", "Asia/Tokyo")
                      .Set("hardwareConcurrency", "8"))
                  .empty());
  EXPECT_TRUE(Set(base::DictValue()
                      .Set("screenSize", "1440 x 900")
                      .Set("hardwareConcurrency", ""))
                  .empty());
  EXPECT_EQ("Asia/Tokyo",
            prefs().GetString(phantom_site_info::kTimeZonePref));
  EXPECT_EQ("1440x900", prefs().GetString(phantom_site_info::kScreenSizePref));
  EXPECT_EQ("",
            prefs().GetString(phantom_site_info::kHardwareConcurrencyPref));
  EXPECT_TRUE(Set(base::DictValue()).empty());
}

TEST_F(SiteInfoHandlerTest, SavesNothingWithARefusedField) {
  EXPECT_EQ(base::ListValue().Append("hardwareConcurrency"),
            Set(base::DictValue()
                    .Set("timeZone", "Asia/Tokyo")
                    .Set("hardwareConcurrency", "1")));
  EXPECT_EQ("", prefs().GetString(phantom_site_info::kTimeZonePref));
}

// A file with values is checked before its values are in the dialog.
TEST_F(SiteInfoHandlerTest, ChecksWithoutSaving) {
  const base::DictValue& checked =
      Send("checkSiteInfo",
           base::ListValue().Append(base::DictValue()
                                        .Set("timeZone", "Asia/Tokyo")
                                        .Set("screenSize", "1440 x 900")
                                        .Set("webgpuVendor", "")
                                        .Set("hardwareConcurrency", "1")
                                        .Set("deviceMemory", "12")
                                        .Set("another", "1")))
          .GetDict();
  EXPECT_EQ(base::DictValue()
                .Set("timeZone", "Asia/Tokyo")
                .Set("screenSize", "1440x900")
                .Set("webgpuVendor", ""),
            *checked.FindDict("values"));
  EXPECT_EQ(
      base::ListValue().Append("hardwareConcurrency").Append("deviceMemory"),
      *checked.FindList("refused"));
  for (const phantom_site_info::Field& field : phantom_site_info::GetFields()) {
    EXPECT_EQ("", prefs().GetString(field.pref)) << field.name;
  }
}

// A file tells the kind of computer that it is from.
TEST_F(SiteInfoHandlerTest, Computer) {
  prefs().SetString(phantom_site_info::kArchitecturePref, "x86");
  prefs().SetString(phantom_site_info::kOsVersionPref, "1.2.3");
  const base::DictValue& info =
      Send("getSiteInfo", base::ListValue()).GetDict();
  const blink::UserAgentMetadata real =
      embedder_support::GetUserAgentMetadata();
  EXPECT_EQ(real.platform_version, *info.FindString("osVersion"));
  EXPECT_EQ(real.architecture, *info.FindString("processor"));
#if BUILDFLAG(IS_MAC)
  EXPECT_EQ("macOS", *info.FindString("system"));
#else
  EXPECT_EQ("Linux", *info.FindString("system"));
#endif
  EXPECT_EQ(1.0, info.FindDouble("scale"));
}

// The privacy page shows how many values are not the real ones.
TEST_F(SiteInfoHandlerTest, ChangedCount) {
  auto get_count = [this] {
    return Send("getSiteInfoChangedCount", base::ListValue()).GetInt();
  };
  EXPECT_EQ(0, get_count());
  prefs().SetString(phantom_site_info::kTimeZonePref, "Asia/Tokyo");
  // Another window saves.
  const content::TestWebUI::CallData& event = GetLastCall();
  EXPECT_EQ("cr.webUIListenerCallback", event.function_name());
  EXPECT_EQ("site-info-changed-count", event.arg1()->GetString());
  EXPECT_EQ(1, event.arg2()->GetInt());
  Set(base::DictValue().Set("screenSize", "1440x900").Set("location", "1;2"));
  EXPECT_EQ(3, get_count());
  // A damaged value is not in use.
  prefs().SetString(phantom_site_info::kScreenSizePref, "large");
  EXPECT_EQ(2, get_count());
  Set(base::DictValue().Set("timeZone", "").Set("location", ""));
  EXPECT_EQ(0, get_count());
}

// A list finds an entry by the first letters of its name.
TEST_F(SiteInfoHandlerTest, TimeZones) {
  const base::DictValue& info =
      Send("getSiteInfo", base::ListValue()).GetDict();
  const base::ListValue* zones =
      info.FindListByDottedPath("options.timeZone");
  ASSERT_TRUE(zones);
  std::vector<std::string> names;
  for (const base::Value& zone : *zones) {
    const std::string& value = *zone.GetDict().FindString("value");
    const std::string& name = *zone.GetDict().FindString("name");
    names.push_back(name);
    if (value == "Europe/Istanbul") {
      EXPECT_EQ("Europe/Istanbul (UTC+03:00)", name);
    } else if (value == "Asia/Kathmandu" || value == "Asia/Katmandu") {
      EXPECT_TRUE(name.ends_with(" (UTC+05:45)")) << name;
    }
  }
  ASSERT_GT(names.size(), 300u);
  // The first one is the time zone of the computer.
  EXPECT_EQ("UTC", names[1]);
  EXPECT_LT(names[2], names.back());
  EXPECT_TRUE(names[2].starts_with("Africa/")) << names[2];
}

}  // namespace settings
