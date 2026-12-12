// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <string>

#include "chrome/common/webui_url_constants.h"
#include "chrome/test/base/chrome_test_utils.h"
#include "chrome/test/base/platform_browser_test.h"
#include "components/version_info/version_info.h"
#include "content/public/browser/web_contents.h"
#include "content/public/test/browser_test.h"
#include "content/public/test/browser_test_utils.h"
#include "phantom/phantom_version.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "url/gurl.h"

namespace {

class VersionUIBrowserTest : public PlatformBrowserTest {
 protected:
  content::WebContents* web_contents() {
    return chrome_test_utils::GetActiveWebContents(this);
  }
};

// chrome://version lists the Phantom Browser version from phantom/VERSION in
// its own row right below the Chromium version row, and the Chromium row
// keeps the Chromium version.
IN_PROC_BROWSER_TEST_F(VersionUIBrowserTest, PhantomRowBelowChromiumRow) {
  ASSERT_TRUE(content::NavigateToURL(web_contents(),
                                     GURL(chrome::kChromeUIVersionURL)));
  EXPECT_EQ(PHANTOM_VERSION_STRING,
            content::EvalJs(web_contents(),
                            "document.getElementById('phantom-version')"
                            ".textContent.trim()"));
  EXPECT_EQ("Phantom",
            content::EvalJs(web_contents(),
                            "document.getElementById('phantom-version')"
                            ".previousElementSibling.textContent.trim()"));
  EXPECT_EQ(true, content::EvalJs(
                      web_contents(),
                      "document.getElementById('version').parentElement"
                      ".nextElementSibling.contains("
                      "document.getElementById('phantom-version'))"));
  EXPECT_EQ(true,
            content::EvalJs(
                web_contents(),
                content::JsReplace(
                    "document.getElementById('version').textContent"
                    ".includes($1)",
                    std::string(version_info::GetVersionNumber()))));
}

}  // namespace
