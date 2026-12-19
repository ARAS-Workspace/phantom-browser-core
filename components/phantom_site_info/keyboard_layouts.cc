// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/phantom_site_info/keyboard_layouts.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

#include "base/strings/string_util.h"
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
  const char16_t* label;
  // The character of each code, or a space for a code that is not in the map.
  std::u16string_view keys;
};

// What the browser itself reads on a computer with the layout.
constexpr Layout kLayouts[] = {
#if BUILDFLAG(IS_MAC)
    {"en-US", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7  "},
    {"en-GB", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7`\u00a7"},
    {"de-DE", u"",
     u"<1234567890\u00df\u00b4"
     u"qwertzuiop\u00fc+#"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-^<^"},
    {"de-CH", u"",
     u"<1234567890'^"
     u"qwertzuiop\u00fc\u00a8$"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-\u00a7<\u00a7"},
    {"fr-FR", u"",
     u"<&\u00e9\"'(\u00a7\u00e8!\u00e7\u00e0)-"
     u"azertyuiop^$`"
     u"qsdfghjklm\u00f9"
     u"wxcvbn,;:=@<@"},
    {"fr-CA", u"",
     u"\u00ab1234567890-="
     u"qwertyuiop^\u00b8<"
     u"asdfghjkl;`"
     u"zxcvbnm,.\u00e9#\u00ab#"},
    {"es-ES", u"",
     u"<1234567890'\u00a1"
     u"qwertyuiop`+\u00e7"
     u"asdfghjkl\u00f1\u00b4"
     u"zxcvbnm,.-\u00ba<\u00ba"},
    {"it-IT", u"",
     u"<1234567890'\u00ec"
     u"qwertyuiop\u00e8+\u00f9"
     u"asdfghjkl\u00f2\u00e0"
     u"zxcvbnm,.-\\<\\"},
    {"pt-BR", u"ABNT2",
     u"'1234567890-="
     u"qwertyuiop\u00b4[]"
     u"asdfghjkl\u00e7~"
     u"zxcvbnm,.;\\/ "},
    {"sv-SE", u"",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-\u00a7<\u00a7"},
    {"nb-NO", u"",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00e5\u00a8@"
     u"asdfghjkl\u00f8\u00e6"
     u"zxcvbnm,.-'<'"},
    {"da-DK", u"",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00e6\u00f8"
     u"zxcvbnm,.-$<$"},
    {"fi-FI", u"",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-\u00a7<\u00a7"},
    {"pl-PL", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7`\u00a7"},
    {"tr-TR", u"Q",
     u"<1234567890*-"
     u"qwertyu\u0131op\u011f\u00fc,"
     u"asdfghjkl\u015fi"
     u"zxcvbnm\u00f6\u00e7.\"<\""},
    {"tr-TR-f", u"F",
     u"<1234567890/-"
     u"fg\u011f\u0131odrnhpqwx"
     u"uiea\u00fctkmly\u015f"
     u"j\u00f6vc\u00e7zsb.,+<+"},
    {"en-IE", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7`\u00a7"},
    {"en-AU", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7`\u00a5"},
    {"en-CA", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7  "},
    {"en-NZ", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7  "},
    {"en-IN", u"",
     u"\u20b91234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7  "},
    {"en-US-dvorak", u"Dvorak",
     u"`1234567890[]"
     u"',.pyfgcrl/=\\"
     u"aoeuidhtns-"
     u";qjkxbmwvz\u00a7  "},
    {"en-US-colemak", u"Colemak",
     u"`1234567890-="
     u"qwfpgjluy;[]\\"
     u"arstdhneio'"
     u"zxcvbkm,./\u00a7  "},
    {"de-AT", u"",
     u"<1234567890\u00df\u00b4"
     u"qwertzuiop\u00fc+#"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-^<^"},
    {"fr-CH", u"",
     u"<1234567890'^"
     u"qwertzuiop\u00e8\u00a8$"
     u"asdfghjkl\u00e9\u00e0"
     u"yxcvbnm,.-\u00a7<\u00a7"},
    {"fr-BE", u"",
     u"<&\u00e9\"'(\u00a7\u00e8!\u00e7\u00e0)-"
     u"azertyuiop^$`"
     u"qsdfghjklm\u00f9"
     u"wxcvbn,;:=@<@"},
    {"nl-BE", u"",
     u"<&\u00e9\"'(\u00a7\u00e8!\u00e7\u00e0)-"
     u"azertyuiop^$`"
     u"qsdfghjklm\u00f9"
     u"wxcvbn,;:=@<@"},
    {"nl-NL", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7`\u00a7"},
    {"fr-CA-csa", u"CSA",
     u"\u00f91234567890-="
     u"qwertyuiop^\u00e7\u00e0"
     u"asdfghjkl;\u00e8"
     u"zxcvbnm,.\u00e9/\u00f9/"},
    {"es-419", u"",
     u"<1234567890'\u00bf"
     u"qwertyuiop\u00b4+}"
     u"asdfghjkl\u00f1{"
     u"zxcvbnm,.-|<|"},
    {"pt-PT", u"",
     u"<1234567890'+"
     u"qwertyuiop\u00ba\u00b4\\"
     u"asdfghjkl\u00e7~"
     u"zxcvbnm,.-\u00a7<\u00a7"},
    {"cs-CZ", u"",
     u"\\+\u011b\u0161\u010d\u0159\u017e\u00fd\u00e1\u00ed\u00e9='"
     u"qwertzuiop\u00fa)\u00a8"
     u"asdfghjkl\u016f\u00a7"
     u"yxcvbnm,.-<\\<"},
    {"cs-CZ-qwerty", u"QWERTY",
     u"\\+\u011b\u0161\u010d\u0159\u017e\u00fd\u00e1\u00ed\u00e9='"
     u"qwertyuiop\u00fa)\u00a8"
     u"asdfghjkl\u016f\u00a7"
     u"zxcvbnm,.-<\\<"},
    {"sk-SK", u"",
     u"\\+\u013e\u0161\u010d\u0165\u017e\u00fd\u00e1\u00ed\u00e9='"
     u"qwertzuiop\u00fa\u00e4\u0148"
     u"asdfghjkl\u00f4\u00a7"
     u"yxcvbnm,.-<\\<"},
    {"sk-SK-qwerty", u"QWERTY",
     u"\\+\u013e\u0161\u010d\u0165\u017e\u00fd\u00e1\u00ed\u00e9='"
     u"qwertyuiop\u00fa\u00e4\u0148"
     u"asdfghjkl\u00f4\u00a7"
     u"zxcvbnm,.-<\\<"},
    {"hu-HU", u"",
     u"\u00ed123456789\u00f6\u00fc\u00f3"
     u"qwertzuiop\u0151\u00fa\u0171"
     u"asdfghjkl\u00e9\u00e1"
     u"yxcvbnm,.-0\u00ed0"},
    {"hu-HU-qwerty", u"QWERTY",
     u"\u00ed123456789\u00f6\u00fc\u00f3"
     u"qwertyuiop\u0151\u00fa\u0171"
     u"asdfghjkl\u00e9\u00e1"
     u"zxcvbnm,.-0\u00ed0"},
    {"ro-RO", u"",
     u"\u00ee1234567890-="
     u"qwertyuiop\u0103\u00e2\u021b"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u0219\u00ee\u0219"},
    {"ro-RO-sr13392", u"SR 13392",
     u"\\1234567890-="
     u"qwertyuiop\u0103\u00ee\u00e2"
     u"asdfghjkl\u0219\u021b"
     u"zxcvbnm,./\u201e\\\u201e"},
    {"hr-HR", u"",
     u"<1234567890'+"
     u"qwertzuiop\u0161\u0111\u017e"
     u"asdfghjkl\u010d\u0107"
     u"yxcvbnm,.-\u201c<\u201c"},
    {"sl-SI", u"",
     u"<1234567890'+"
     u"qwertzuiop\u0161\u20ac@"
     u"asdfghjkl\u010d\u017e"
     u"yxcvbnm,.-\u201e<\u201c"},
    {"sr-Latn-RS", u"",
     u"<1234567890/+"
     u"qwertyuiop\u0161\u0111\u017e"
     u"asdfghjkl\u010d\u0107"
     u"zxcvbnm,.-\u201c<\u201c"},
    {"et-EE", u"",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00fc\u00f5'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-\u02c7<\u02c7"},
    {"lv-LV", u"",
     u"'1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7'\u00a7"},
    {"lt-LT", u"",
     u"`\u0105\u010d\u0119\u0117\u012f\u0161\u0173\u016b\u201e\u201c-\u017e"
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u00a7  "},
    {"lt-LT-lst1582", u"LST 1582",
     u"<!-/;:,.=()?x"
     u"\u0105\u017eertyuiop\u012fwq"
     u"asd\u0161ghjkl\u0173\u0117"
     u"z\u016bcvbnm\u010df\u0119`  "},
    {"is-IS", u"",
     u"<1234567890\u00f6-"
     u"qwertyuiop\u00f0'+"
     u"asdfghjkl\u00e6\u00b4"
     u"zxcvbnm,.\u00fe\u00b0<\u00b0"},
    {"fo-FO", u"",
     u"<1234567890+\u00b4"
     u"qwertyuiop\u00e5\u00f0'"
     u"asdfghjkl\u00e6\u00f8"
     u"zxcvbnm,.-$<$"},
    {"mt-MT", u"",
     u"\u017c1234567890-="
     u"qwertyuiop\u0121\u0127\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u010b\u017c "},
    {"sq-AL", u"",
     u"<1234567890-="
     u"qwertzuiop\u00e7@]"
     u"asdfghjkl\u00eb["
     u"yxcvbnm,./\\  "},
    {"az-AZ", u"",
     u"`1234567890-="
     u"q\u00fcertyuiop\u00f6\u011f\\"
     u"asdfghjkl\u0131\u0259"
     u"zxcvbnm\u00e7\u015f.\u00a7`\u00a7"},
    {"ja-JP", u"",
     u"`1234567890-^"
     u"qwertyuiop@[]"
     u"asdfghjkl;:"
     u"zxcvbnm,./\u00a7_\u00a5"},
    {"fr-FR-pc", u"PC",
     u"<&\u00e9\"'(-\u00e8_\u00e7\u00e0)="
     u"azertyuiop^$*"
     u"qsdfghjklm\u00f9"
     u"wxcvbn,;:!\u00b2<\u00b2"},
    {"en-GB-pc", u"PC",
     u"\\1234567890-="
     u"qwertyuiop[]#"
     u"asdfghjkl;'"
     u"zxcvbnm,./`\\`"},
#else
    // A dead key has the printable form of its accent. A cedilla has none, so
    // its key is not in the map. See GtkUi::GetKeyboardLayoutMap().
    {"en-US", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./<  "},
    {"en-GB", u"",
     u"`1234567890-="
     u"qwertyuiop[]#"
     u"asdfghjkl;'"
     u"zxcvbnm,./\\  "},
    {"de-DE", u"",
     u"^1234567890\u00df'"
     u"qwertzuiop\u00fc+#"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-<  "},
    {"de-CH", u"",
     u"\u00a71234567890'^"
     u"qwertzuiop\u00fc\u00a8$"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-<  "},
    {"fr-FR", u"",
     u"\u00b2&\u00e9\"'(-\u00e8_\u00e7\u00e0)="
     u"azertyuiop^$*"
     u"qsdfghjklm\u00f9"
     u"wxcvbn,;:!<  "},
    {"fr-CA", u"",
     u"#1234567890-="
     u"qwertyuiop^ <"
     u"asdfghjkl;`"
     u"zxcvbnm,.\u00e9\u00ab  "},
    {"es-ES", u"",
     u"\u00ba1234567890'\u00a1"
     u"qwertyuiop`+\u00e7"
     u"asdfghjkl\u00f1'"
     u"zxcvbnm,.-<  "},
    {"it-IT", u"",
     u"\\1234567890'\u00ec"
     u"qwertyuiop\u00e8+\u00f9"
     u"asdfghjkl\u00f2\u00e0"
     u"zxcvbnm,.-<  "},
    {"pt-BR", u"ABNT2",
     u"'1234567890-="
     u"qwertyuiop'[]"
     u"asdfghjkl\u00e7~"
     u"zxcvbnm,.;\\/ "},
    {"sv-SE", u"",
     u"\u00a71234567890+'"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-<  "},
    {"nb-NO", u"",
     u"|1234567890+\\"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f8\u00e6"
     u"zxcvbnm,.-<  "},
    {"da-DK", u"",
     u"\u00bd1234567890+'"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00e6\u00f8"
     u"zxcvbnm,.-<  "},
    {"fi-FI", u"",
     u"\u00a71234567890+'"
     u"qwertyuiop\u00e5\u00a8'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-<  "},
    {"pl-PL", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./<  "},
    {"tr-TR", u"Q",
     u"\"1234567890*-"
     u"qwertyu\u0131op\u011f\u00fc,"
     u"asdfghjkl\u015fi"
     u"zxcvbnm\u00f6\u00e7.<  "},
    {"tr-TR-f", u"F",
     u"+1234567890/-"
     u"fg\u011f\u0131odrnhpqwx"
     u"uiea\u00fctkmly\u015f"
     u"j\u00f6vc\u00e7zsb.,<  "},
    {"en-IE", u"",
     u"`1234567890-="
     u"qwertyuiop[]#"
     u"asdfghjkl;'"
     u"zxcvbnm,./\\  "},
    {"en-AU", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./<  "},
    {"en-CA", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\\  "},
    {"en-NZ", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./<  "},
    {"en-IN", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./<  "},
    {"en-US-dvorak", u"Dvorak",
     u"`1234567890[]"
     u"',.pyfgcrl/=\\"
     u"aoeuidhtns-"
     u";qjkxbmwvz<  "},
    {"en-US-colemak", u"Colemak",
     u"`1234567890-="
     u"qwfpgjluy;[]\\"
     u"arstdhneio'"
     u"zxcvbkm,./-  "},
    {"de-AT", u"",
     u"^1234567890\u00df'"
     u"qwertzuiop\u00fc+#"
     u"asdfghjkl\u00f6\u00e4"
     u"yxcvbnm,.-<  "},
    {"fr-CH", u"",
     u"\u00a71234567890'^"
     u"qwertzuiop\u00e8\u00a8$"
     u"asdfghjkl\u00e9\u00e0"
     u"yxcvbnm,.-<  "},
    {"fr-BE", u"",
     u"\u00b2&\u00e9\"'(\u00a7\u00e8!\u00e7\u00e0)-"
     u"azertyuiop^$\u00b5"
     u"qsdfghjklm\u00f9"
     u"wxcvbn,;:=<  "},
    {"nl-BE", u"",
     u"\u00b2&\u00e9\"'(\u00a7\u00e8!\u00e7\u00e0)-"
     u"azertyuiop^$\u00b5"
     u"qsdfghjklm\u00f9"
     u"wxcvbn,;:=<  "},
    {"nl-NL", u"",
     u"@1234567890/\u00b0"
     u"qwertyuiop\u00a8*<"
     u"asdfghjkl+'"
     u"zxcvbnm,.-]  "},
    {"fr-CA-csa", u"CSA",
     u"/1234567890-="
     u"qwertyuiop^\u00e7\u00e0"
     u"asdfghjkl;\u00e8"
     u"zxcvbnm,.\u00e9\u00f9  "},
    {"es-419", u"",
     u"|1234567890'\u00bf"
     u"qwertyuiop'+}"
     u"asdfghjkl\u00f1{"
     u"zxcvbnm,.-<  "},
    {"pt-PT", u"",
     u"\\1234567890'\u00ab"
     u"qwertyuiop+'~"
     u"asdfghjkl\u00e7\u00ba"
     u"zxcvbnm,.-<  "},
    {"cs-CZ", u"",
     u";+\u011b\u0161\u010d\u0159\u017e\u00fd\u00e1\u00ed\u00e9='"
     u"qwertzuiop\u00fa)\u00a8"
     u"asdfghjkl\u016f\u00a7"
     u"yxcvbnm,.-\\  "},
    {"cs-CZ-qwerty", u"QWERTY",
     u";+\u011b\u0161\u010d\u0159\u017e\u00fd\u00e1\u00ed\u00e9='"
     u"qwertyuiop\u00fa)\u00a8"
     u"asdfghjkl\u016f\u00a7"
     u"zxcvbnm,.-\\  "},
    {"sk-SK", u"",
     u";+\u013e\u0161\u010d\u0165\u017e\u00fd\u00e1\u00ed\u00e9='"
     u"qwertzuiop\u00fa\u00e4\u0148"
     u"asdfghjkl\u00f4\u00a7"
     u"yxcvbnm,.-\\  "},
    {"sk-SK-qwerty", u"QWERTY",
     u";+\u013e\u0161\u010d\u0165\u017e\u00fd\u00e1\u00ed\u00e9='"
     u"qwertyuiop\u00fa\u00e4\u0148"
     u"asdfghjkl\u00f4\u00a7"
     u"zxcvbnm,.-\\  "},
    {"hu-HU", u"",
     u"0123456789\u00f6\u00fc\u00f3"
     u"qwertzuiop\u0151\u00fa\u0171"
     u"asdfghjkl\u00e9\u00e1"
     u"yxcvbnm,.-\u00ed  "},
    {"hu-HU-qwerty", u"QWERTY",
     u"\u00ed123456789\u00f6\u00fc\u00f3"
     u"qwertyuiop\u0151\u00fa\u0171"
     u"asdfghjkl\u00e9\u00e1"
     u"zxcvbnm,.-<  "},
    {"ro-RO", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\\  "},
    {"ro-RO-sr13392", u"SR 13392",
     u"\u201e1234567890-="
     u"qwertyuiop\u0103\u00ee\u00e2"
     u"asdfghjkl\u0219\u021b"
     u"zxcvbnm,./\\  "},
    {"hr-HR", u"",
     u"`1234567890'+"
     u"qwertzuiop\u0161\u0111\u017e"
     u"asdfghjkl\u010d\u0107"
     u"yxcvbnm,.-<  "},
    {"sl-SI", u"",
     u"\u00b81234567890'+"
     u"qwertzuiop\u0161\u0111\u017e"
     u"asdfghjkl\u010d\u0107"
     u"yxcvbnm,.-<  "},
    {"sr-Latn-RS", u"",
     u"`1234567890'+"
     u"qwertzuiop\u0161\u0111\u017e"
     u"asdfghjkl\u010d\u0107"
     u"yxcvbnm,.-<  "},
    {"et-EE", u"",
     u" 1234567890+'"
     u"qwertyuiop\u00fc\u00f5'"
     u"asdfghjkl\u00f6\u00e4"
     u"zxcvbnm,.-<  "},
    {"lv-LV", u"",
     u"`1234567890-="
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./<  "},
    {"lt-LT", u"",
     u"`\u0105\u010d\u0119\u0117\u012f\u0161\u0173\u016b\u201e\u201c-\u017e"
     u"qwertyuiop[]\\"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u2013  "},
    {"lt-LT-lst1582", u"LST 1582",
     u"`!-/;:,.=()?x"
     u"\u0105\u017eertyuiop\u012fwq"
     u"asd\u0161ghjkl\u0173\u0117"
     u"z\u016bcvbnm\u010df\u0119<  "},
    {"is-IS", u"",
     u" 1234567890\u00f6-"
     u"qwertyuiop\u00f0'+"
     u"asdfghjkl\u00e6'"
     u"zxcvbnm,.\u00fe<  "},
    {"fo-FO", u"",
     u"\u00bd1234567890+'"
     u"qwertyuiop\u00e5\u00f0'"
     u"asdfghjkl\u00e6\u00f8"
     u"zxcvbnm,.-<  "},
    {"mt-MT", u"",
     u"\u010b1234567890-="
     u"qwertyuiop\u0121\u0127#"
     u"asdfghjkl;'"
     u"zxcvbnm,./\u017c  "},
    {"sq-AL", u"",
     u"\\1234567890-="
     u"qwertzuiop\u00e7@]"
     u"asdfghjkl\u00eb["
     u"yxcvbnm,./<  "},
    {"az-AZ", u"",
     u"`1234567890-="
     u"q\u00fcertyuiop\u00f6\u011f\\"
     u"asdfghjkl\u0131\u0259"
     u"zxcvbnm\u00e7\u015f.<  "},
    {"ja-JP", u"",
     u" 1234567890-^"
     u"qwertyuiop@[]"
     u"asdfghjkl;:"
     u"zxcvbnm,./<\\\\"},
    {"fr-FR-bepo", u"B\u00c9PO",
     u"$\"\u00ab\u00bb()@+-/*=%"
     u"b\u00e9po\u00e8^vdljzw\u00e7"
     u"auie,ctsrnm"
     u"\u00e0yx.k'qghf\u00ea  "},
#endif
};

}  // namespace

std::vector<KeyboardLayout> GetKeyboardLayouts() {
  std::vector<KeyboardLayout> layouts;
  for (const Layout& layout : kLayouts) {
    // The name of another layout starts with a small letter, a country does
    // not.
    std::string language = layout.id;
    const size_t end = language.rfind('-');
    if (base::IsAsciiLower(language[end + 1])) {
      language.resize(end);
    }
    layouts.push_back({layout.id, std::move(language), layout.label});
  }
  return layouts;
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
