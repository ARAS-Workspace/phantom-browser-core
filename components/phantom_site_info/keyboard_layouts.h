// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef COMPONENTS_PHANTOM_SITE_INFO_KEYBOARD_LAYOUTS_H_
#define COMPONENTS_PHANTOM_SITE_INFO_KEYBOARD_LAYOUTS_H_

#include <string>
#include <string_view>
#include <vector>

#include "base/containers/flat_map.h"

namespace phantom_site_info {

// The layouts to choose from. An id is the tag of the language and the country
// that a layout is for.
std::vector<std::string> GetKeyboardLayoutIds();

// The map that navigator.keyboard has with the layout, from codes to
// characters. Empty for an unknown id.
base::flat_map<std::string, std::string> GetKeyboardLayout(std::string_view id);

}  // namespace phantom_site_info

#endif  // COMPONENTS_PHANTOM_SITE_INFO_KEYBOARD_LAYOUTS_H_
