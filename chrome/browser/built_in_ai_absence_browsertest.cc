// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <string>

#include "base/strings/strcat.h"
#include "chrome/test/base/chrome_test_utils.h"
#include "chrome/test/base/platform_browser_test.h"
#include "content/public/browser/web_contents.h"
#include "content/public/test/browser_test.h"
#include "content/public/test/browser_test_utils.h"
#include "net/test/embedded_test_server/embedded_test_server.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace {

// Global names of the built-in AI web APIs.
constexpr char kGlobals[] =
    "['LanguageModel', 'Summarizer', 'Writer', 'Rewriter', 'Proofreader']";

class BuiltInAIAbsenceBrowserTest : public PlatformBrowserTest {
 protected:
  void SetUpOnMainThread() override {
    PlatformBrowserTest::SetUpOnMainThread();
    ASSERT_TRUE(embedded_test_server()->Start());
    ASSERT_TRUE(content::NavigateToURL(
        web_contents(), embedded_test_server()->GetURL("/empty.html")));
  }

  content::WebContents* web_contents() {
    return chrome_test_utils::GetActiveWebContents(this);
  }
};

IN_PROC_BROWSER_TEST_F(BuiltInAIAbsenceBrowserTest, NoGlobalsInWindow) {
  const std::string script =
      base::StrCat({kGlobals, ".filter(n => n in self).join()"});
  EXPECT_EQ("", content::EvalJs(web_contents(), script));
}

IN_PROC_BROWSER_TEST_F(BuiltInAIAbsenceBrowserTest,
                       NoGlobalsInDedicatedWorker) {
  const std::string script = base::StrCat(
      {"new Promise(resolve => {"
       "  const source = 'postMessage(' + JSON.stringify(",
       kGlobals,
       ") + '.filter(n => n in self).join())';"
       "  const worker = new Worker(URL.createObjectURL("
       "      new Blob([source], {type: 'text/javascript'})));"
       "  worker.onmessage = e => resolve(e.data);"
       "})"});
  EXPECT_EQ("", content::EvalJs(web_contents(), script));
}

}  // namespace
