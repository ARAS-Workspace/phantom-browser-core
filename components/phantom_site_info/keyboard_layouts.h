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

struct KeyboardLayout {
  // The language tag, and a name after it for another layout of the language,
  // such as "tr-TR-f".
  std::string id;
  std::string language;
  // The name of the layout where the language is not enough, such as "Dvorak".
  std::u16string label;
};

// The layouts to choose from. A layout that this system does not have is not in
// the list. The ones without Latin letters are not in it either: the browser
// gives the Latin layout of the user for them.
std::vector<KeyboardLayout> GetKeyboardLayouts();

// The map that navigator.keyboard has with the layout, from codes to
// characters. Empty for an unknown id.
base::flat_map<std::string, std::string> GetKeyboardLayout(std::string_view id);

}  // namespace phantom_site_info

#endif  // COMPONENTS_PHANTOM_SITE_INFO_KEYBOARD_LAYOUTS_H_
