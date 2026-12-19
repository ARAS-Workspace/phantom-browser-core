// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/keyboard_layouts.h"

#include <algorithm>
#include <array>
#include <iterator>

#include "base/strings/utf_string_conversions.h"
#include "build/build_config.h"

namespace phantom_site_info {

namespace {

// The codes of navigator.keyboard.getLayoutMap().
constexpr auto kCodes = std::to_array<const char*>({
    "Backquote",    "Digit1",    "Digit2", "Digit3", "Digit4", "Digit5",
    "Digit6",       "Digit7",    "Digit8", "Digit9", "Digit0", "Minus",
    "Equal",        "KeyQ",      "KeyW",   "KeyE",   "KeyR",   "KeyT",
    "KeyY",         "KeyU",      "KeyI",   "KeyO",   "KeyP",   "BracketLeft",
    "BracketRight", "Backslash", "KeyA",   "KeyS",   "KeyD",   "KeyF",
    "KeyG",         "KeyH",      "KeyJ",   "KeyK",   "KeyL",   "Semicolon",
    "Quote",        "KeyZ",      "KeyX",   "KeyC",   "KeyV",   "KeyB",
    "KeyN",         "KeyM",      "Comma",  "Period", "Slash",  "IntlBackslash",
    "IntlRo",       "IntlYen",
});

struct Layout {
  const char* id;
  // The character of each code, or a space for a code that is not in the map.
  std::u16string_view keys;
};

// What the browser itself reads on a computer with the layout.
constexpr Layout kLayouts[] = {
#if BUILDFLAG(IS_MAC)
    {"en-US",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7  "},
    {"en-GB",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7`\u00a7"},
    {"de-DE",
     u"<1234567890\u00df\u00b4"
     u"qwertzuiop\u00fc+#"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-^<^"},
    {"de-CH",
     u"<1234567890'^"
     u"qwertzuiop\u00fc\u00a8$"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-\u00a7<\u00a7"},
    {"fr-FR",
     u"<&\u00e9\"'(\u00a7\u00e8!\u00e7\u00e0)-"
     u"azertyuiop^$`"
     u"qsdfghjklm\u00f9"
     u"wxcvbn,;:=@<@"},
    {"fr-CA",
     u"#1234567890-="
     u"qwertyuiop^\u00b8<"
     u"asdfghjkl;`"
     u"zxcvbnm,.\u00e9#\u00ab#"},
    {"es-ES",
     u"<1234567890'\u00a1"
     u"qwertyuiop`+\u00e7"
     u"asdfghjkl\u00f1\u00b4"
     u"zxcvbnm,.-\u00ba<\u00ba"},
    {"it-IT",
     u"<1234567890'\u00ec"
     u"qwertyuiop\u00e8+\u00f9"
     u"asdfghjkl\u00f2\u00e0"
     u"zxcvbnm,.-\\<\\"},
    {"pt-BR",
     u"'1234567890-="
     u"qwertyuiop\u00b4[]"
     u"asdfghjkl\u00e7~"
     u"zxcvbnm,.;\\/ "},
    {"sv-SE",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-\u00a7<\u00a7"},
    {"nb-NO",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00e5\u00a8@"
     u"asdfghjkl\u00f8\u00e6"
     u"zxcvbnm,.-'<'"},
    {"da-DK",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00e6\u00f8"
     u"zxcvbnm,.-$<$"},
    {"fi-FI",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-\u00a7<\u00a7"},
    {"pl-PL",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7`\u00a7"},
    {"tr-TR",
     u"<1234567890*-"
     u"qwertyu\u0131op\u011f\u00fc,"
     u"asdfghjkl\u015fi"
     u"zxcvbnm\u00f6\u00e7.\"<\""},
#else
    // A dead key has the printable form of its accent. A cedilla has none, so
    // its key is not in the map. See ui::DomKeyboardLayout::GetMap().
    {"en-US",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./<  "},
    {"en-GB",
     u"`1234567890-="
     u"qwertyuiop[]#"
     u"asdfghjkl;'"
     u"zxcvbnm,./\\  "},
    {"de-DE",
     u"^1234567890\u00df'"
     u"qwertzuiop\u00fc+#"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-<  "},
    {"de-CH",
     u"\u00a71234567890'^"
     u"qwertzuiop\u00fc\u00a8$"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-<  "},
    {"fr-FR",
     u"\u00b2&\u00e9\"'(-\u00e8_\u00e7\u00e0)="
     u"azertyuiop^$*"
     u"qsdfghjklm\u00f9"
     u"wxcvbn,;:!<  "},
    {"fr-CA",
     u"#1234567890-="
     u"qwertyuiop^ <"
     u"asdfghjkl;`"
     u"zxcvbnm,.\u00e9\u00ab  "},
    {"es-ES",
     u"\u00ba1234567890'\u00a1"
     u"qwertyuiop`+\u00e7"
     u"asdfghjkl\u00f1'"
     u"zxcvbnm,.-<  "},
    {"it-IT",
     u"\\1234567890'\u00ec"
     u"qwertyuiop\u00e8+\u00f9"
     u"asdfghjkl\u00f2\u00e0"
     u"zxcvbnm,.-<  "},
    {"pt-BR",
     u"'1234567890-="
     u"qwertyuiop'[]"
     u"asdfghjkl\u00e7~"
     u"zxcvbnm,.;\\/ "},
    {"sv-SE",
     u"\u00a71234567890+'"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-<  "},
    {"nb-NO",
     u"|1234567890+\\"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f8\u00e6"
     u"zxcvbnm,.-<  "},
    {"da-DK",
     u"\u00bd1234567890+'"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00e6\u00f8"
     u"zxcvbnm,.-<  "},
    {"fi-FI",
     u"\u00a71234567890+'"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-<  "},
    {"pl-PL",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./<  "},
    {"tr-TR",
     u"\"1234567890*-"
     u"qwertyu\u0131op\u011f\u00fc,"
     u"asdfghjkl\u015fi"
     u"zxcvbnm\u00f6\u00e7.<  "},
#endif
};

}  // namespace

std::vector<std::string> GetKeyboardLayoutIds() {
  std::vector<std::string> ids;
  for (const Layout& layout : kLayouts) {
    ids.push_back(layout.id);
  }
  return ids;
}

base::flat_map<std::string, std::string> GetKeyboardLayout(
    std::string_view id) {
  base::flat_map<std::string, std::string> map;
  const auto layout = std::ranges::find(kLayouts, id, &Layout::id);
  if (layout != std::end(kLayouts)) {
    for (size_t i = 0; i < kCodes.size(); ++i) {
      if (layout->keys[i] != u' ') {
        map[kCodes[i]] = base::UTF16ToUTF8(layout->keys.substr(i, 1));
      }
    }
  }
  return map;
}

}  // namespace phantom_site_info
