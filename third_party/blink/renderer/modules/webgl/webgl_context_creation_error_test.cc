// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <memory>

#include "testing/gtest/include/gtest/gtest.h"
#include "third_party/blink/public/platform/web_graphics_context_3d_provider.h"
#include "third_party/blink/public/web/web_site_info.h"
#include "third_party/blink/renderer/bindings/core/v8/script_evaluation_result.h"
#include "third_party/blink/renderer/bindings/core/v8/v8_binding_for_core.h"
#include "third_party/blink/renderer/core/frame/local_dom_window.h"
#include "third_party/blink/renderer/core/frame/local_frame.h"
#include "third_party/blink/renderer/core/frame/settings.h"
#include "third_party/blink/renderer/core/script/classic_script.h"
#include "third_party/blink/renderer/core/testing/dummy_page_holder.h"
#include "third_party/blink/renderer/platform/bindings/v8_binding.h"
#include "third_party/blink/renderer/platform/testing/task_environment.h"
#include "third_party/blink/renderer/platform/testing/testing_platform_support.h"

namespace blink {

namespace {

// A computer with a GPU that gives no context.
class PlatformWithoutWebGL : public TestingPlatformSupport {
 public:
  std::unique_ptr<WebGraphicsContext3DProvider>
  CreateWebGLGraphicsContextProvider(bool,
                                     bool,
                                     WebGLContextType,
                                     const WebURL&,
                                     WebGLContextInfo* info) override {
    info->vendor_id = 0x106b;
    info->device_id = 0x1234;
    info->vendor_info = "Real Vendor";
    info->renderer_info = "Real Renderer";
    info->driver_version = "Metal - Version 27.2.1";
    return nullptr;
  }
};

class WebGLContextCreationErrorTest : public testing::Test {
 protected:
  void TearDown() override { WebSiteInfo::Set(WebSiteInfo()); }

  // The text that a script gets about a context that it did not get.
  std::string GetError() {
    auto page_holder = std::make_unique<DummyPageHolder>();
    page_holder->GetFrame().GetSettings()->SetScriptEnabled(true);
    ScriptState* script_state =
        ToScriptStateForMainWorld(&page_holder->GetFrame());
    ScriptState::Scope scope(script_state);
    v8::Local<v8::Value> value =
        ClassicScript::CreateUnspecifiedScript(R"(
            let error = 'none';
            const canvas = document.createElement('canvas');
            canvas.addEventListener('webglcontextcreationerror',
                                    e => error = e.statusMessage);
            canvas.getContext('webgl');
            error;)")
            ->RunScriptAndReturnValue(page_holder->GetFrame().DomWindow())
            .GetSuccessValueOrEmpty();
    return ToCoreString(
               script_state->GetIsolate(),
               value->ToString(script_state->GetContext()).ToLocalChecked())
        .Utf8();
  }

  test::TaskEnvironment task_environment_;
  ScopedTestingPlatformSupport<PlatformWithoutWebGL> platform_;
};

}  // namespace

TEST_F(WebGLContextCreationErrorTest, RealGpu) {
  const std::string error = GetError();
  for (const char* text :
       {"0x106b", "0x1234", "Real Vendor", "Real Renderer", "Version 27.2.1"}) {
    EXPECT_TRUE(error.contains(text)) << error;
  }
}

// Each of the settings that the text would give away is enough.
TEST_F(WebGLContextCreationErrorTest, ChosenValues) {
  WebSiteInfo renderer;
  renderer.webgl_vendor = "Chosen Vendor";
  renderer.webgl_renderer = "Chosen Renderer";
  WebSiteInfo version;
  version.platform_version = "15.5.0";
  WebSiteInfo webgpu;
  webgpu.webgpu_vendor = "chosen";
  for (const WebSiteInfo& info : {renderer, version, webgpu}) {
    WebSiteInfo::Set(info);
    const std::string error = GetError();
    EXPECT_TRUE(error.starts_with("Could not create a WebGL context")) << error;
    for (const char* text : {"0x106b", "0x1234", "Real", "27.2.1"}) {
      EXPECT_FALSE(error.contains(text)) << error;
    }
    EXPECT_EQ(!info.webgl_vendor.empty(),
              error.contains("GL_VENDOR = Chosen Vendor"));
    EXPECT_EQ(!info.webgl_renderer.empty(),
              error.contains("GL_RENDERER = Chosen Renderer"));
  }
}

}  // namespace blink
