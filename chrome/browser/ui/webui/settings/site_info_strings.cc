// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>

#include "base/check.h"
#include "base/i18n/rtl.h"
#include "chrome/browser/ui/webui/settings/site_info_handler.h"
#include "content/public/browser/web_ui_data_source.h"

namespace settings {

namespace {

struct Text {
  std::string_view name;
  const char16_t* english;
  const char16_t* turkish;
};

// The text of the site info dialog. It is here and not in a .grd file: those
// and their translations are upstream's. Languages other than Turkish get
// English.
constexpr Text kTexts[] = {
    {"siteInfoTitle", u"What sites see about this computer",
     u"Sitelerin g\u00f6rd\u00fc\u011f\u00fc bilgiler"},
    {"siteInfoSubLabel",
     u"Time zone, date format, keyboard layout and system version",
     u"Saat dilimi, tarih bi\u00e7imi, klavye d\u00fczeni ve sistem "
     u"s\u00fcr\u00fcm\u00fc"},
    {"siteInfoIntro",
     u"Sites read these without asking you. You can choose what they see "
     u"in place of the real value.",
     u"Siteler bunlar\u0131 size sormadan okur. Ger\u00e7ek de\u011ferin "
     u"yerine ne g\u00f6receklerini buradan se\u00e7ebilirsiniz."},
    {"siteInfoTimeZone", u"Time zone", u"Saat dilimi"},
    {"siteInfoTimeZoneReal", u"The one of this computer ($1)",
     u"Bu bilgisayar\u0131nki ($1)"},
    {"siteInfoTimeZoneNote",
     u"Times on sites follow your choice, calendars and mail too.",
     u"Sitelerdeki saatler se\u00e7iminize uyar, takvim ve e-posta da buna "
     u"dahildir."},
    {"siteInfoFormatLanguage", u"Format of dates and numbers",
     u"Tarih ve say\u0131 bi\u00e7imi"},
    {"siteInfoFormatLanguageReal", u"The language of the browser: $1",
     u"Taray\u0131c\u0131n\u0131n dili: $1"},
    {"siteInfoFormatLanguageFirst", u"My first preferred language: $1",
     u"Tercih etti\u011fim ilk dil: $1"},
    {"siteInfoFormatLanguageNote",
     u"The warnings of the browser in forms stay in its own language.",
     u"Formlardaki taray\u0131c\u0131 uyar\u0131lar\u0131 "
     u"taray\u0131c\u0131n\u0131n kendi dilinde kal\u0131r."},
    {"siteInfoKeyboardLayout", u"Keyboard layout", u"Klavye d\u00fczeni"},
    {"siteInfoKeyboardLayoutReal", u"The one of this computer",
     u"Bu bilgisayar\u0131nki"},
    {"siteInfoKeyboardLayoutNote",
     u"Your typing is the same. The keys you press in a text field still "
     u"show your layout.",
     u"Yaz\u0131 yazman\u0131z de\u011fi\u015fmez. Bir metin alan\u0131nda "
     u"bast\u0131\u011f\u0131n\u0131z tu\u015flar d\u00fczeninizi yine "
     u"belli eder."},
    {"siteInfoOsVersion", u"System version", u"Sistem s\u00fcr\u00fcm\u00fc"},
    {"siteInfoOsVersionReal", u"The one of this computer ($1)",
     u"Bu bilgisayar\u0131nki ($1)"},
    {"siteInfoOsVersionMajor", u"Only its main version ($1)",
     u"Yaln\u0131z ana s\u00fcr\u00fcm\u00fc ($1)"},
    {"siteInfoOsVersionNote", u"Open pages get it when you reload them.",
     u"A\u00e7\u0131k sayfalarda, sayfay\u0131 yeniledi\u011finizde "
     u"ge\u00e7erli olur."},
    {"siteInfoLimit",
     u"Choose values that fit together: an odd mix makes you easier to "
     u"recognize. This does not make you invisible, sites still see your "
     u"graphics card and your screen size, among others.",
     u"Birbirine uyan de\u011ferler se\u00e7in: uyumsuz bir "
     u"kar\u0131\u015f\u0131m sizi daha kolay tan\u0131n\u0131r yapar. Bu "
     u"ayarlar sizi g\u00f6r\u00fcnmez yapmaz, siteler ekran "
     u"kart\u0131n\u0131z ve ekran boyutunuz gibi ba\u015fka \u015feyleri "
     u"g\u00f6rmeye devam eder."},
};

bool IsTurkish() {
  const std::string locale = base::i18n::GetConfiguredLocale();
  return locale == "tr" || locale.starts_with("tr-");
}

}  // namespace

// static
void SiteInfoHandler::AddStrings(content::WebUIDataSource* data_source) {
  for (const Text& text : kTexts) {
    data_source->AddString(text.name, GetText(text.name));
  }
}

// static
std::u16string SiteInfoHandler::GetText(std::string_view name) {
  const auto text = std::ranges::find(kTexts, name, &Text::name);
  CHECK(text != std::end(kTexts));
  return std::u16string(IsTurkish() ? text->turkish : text->english);
}

}  // namespace settings
