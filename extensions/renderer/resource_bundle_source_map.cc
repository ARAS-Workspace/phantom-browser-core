// Copyright 2014 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "extensions/renderer/resource_bundle_source_map.h"

#include <optional>
#include <ostream>
#include <string>
#include <string_view>

#include "base/check.h"
#include "base/notreached.h"
#include "extensions/renderer/v8_helpers.h"
#include "ui/base/resource/resource_bundle.h"
#include "v8/include/v8-primitive.h"

namespace extensions {

ResourceBundleSourceMap::ResourceBundleSourceMap(
    const ui::ResourceBundle* resource_bundle)
    : resource_bundle_(resource_bundle) {}

ResourceBundleSourceMap::~ResourceBundleSourceMap() = default;

void ResourceBundleSourceMap::RegisterSource(std::string_view name,
                                             int resource_id) {
  base::AutoLock lock(lock_);
  resource_map_.emplace(name, resource_id);
}

v8::Local<v8::String> ResourceBundleSourceMap::GetSource(
    v8::Isolate* isolate,
    const std::string& name) const {
  std::optional<int> resource_id;
  {
    base::AutoLock lock(lock_);
    auto resource_iter = resource_map_.find(name);
    if (resource_iter != resource_map_.end()) {
      resource_id = resource_iter->second;
    }
  }
  if (!resource_id) {
    DUMP_WILL_BE_NOTREACHED()
        << "No module is registered with name \"" << name << "\"";
    return v8::Local<v8::String>();
  }

  std::string resource = resource_bundle_->LoadDataResourceString(*resource_id);
  if (resource.empty()) {
    DUMP_WILL_BE_NOTREACHED()
        << "Module resource registered as \"" << name << "\" not found";
    return v8::Local<v8::String>();
  }

  v8::Local<v8::String> result;
  CHECK(v8_helpers::ToV8String(isolate, resource, &result));
  return result;
}

bool ResourceBundleSourceMap::Contains(const std::string& name) const {
  base::AutoLock lock(lock_);
  return resource_map_.contains(name);
}

}  // namespace extensions
