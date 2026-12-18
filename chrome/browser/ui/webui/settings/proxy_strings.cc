// Copyright 2026 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <string>
#include <string_view>

#include "base/i18n/rtl.h"
#include "chrome/browser/ui/webui/settings/proxy_handler.h"
#include "content/public/browser/web_ui_data_source.h"

namespace settings {

namespace {

struct Text {
  const char* name;
  const char16_t* english;
  const char16_t* turkish;
};

// The text of the proxy dialog. It is here and not in a .grd file: those and
// their translations are upstream's. Languages other than Turkish get English.
constexpr Text kTexts[] = {
    {"proxyStatusSystem", u"Using your computer's proxy settings",
     u"Bilgisayar\u0131n\u0131z\u0131n proxy ayarlar\u0131 "
     u"kullan\u0131l\u0131yor"},
    {"proxyStatusDirect", u"Off", u"Kapal\u0131"},
    {"proxyStatusAutoDetect", u"Detected automatically on this network",
     u"Bu a\u011fda otomatik alg\u0131lan\u0131yor"},
    {"proxyStatusManual", u"Manual", u"Elle ayarland\u0131"},
    {"proxyStatusPac", u"Automatic configuration address",
     u"Otomatik yap\u0131land\u0131rma adresi"},
    {"proxyTitle", u"Proxy", u"Proxy"},
    {"proxyDialogTitle", u"Proxy settings", u"Proxy ayarlar\u0131"},
    {"proxyModeDirect", u"No proxy", u"Proxy kullanma"},
    {"proxyModeAutoDetect", u"Auto-detect proxy settings for this network",
     u"Bu a\u011f\u0131n proxy ayarlar\u0131n\u0131 otomatik alg\u0131la"},
    {"proxyModeSystem", u"Use your computer's proxy settings",
     u"Bilgisayar\u0131n proxy ayarlar\u0131n\u0131 kullan"},
    {"proxyModeManual", u"Manual proxy configuration", u"Proxy'yi elle ayarla"},
    {"proxyModePac", u"Automatic proxy configuration address",
     u"Otomatik proxy yap\u0131land\u0131rma adresi"},
    {"proxyOpenSystem", u"Open your computer's settings",
     u"Bilgisayar\u0131n ayarlar\u0131n\u0131 a\u00e7"},
    {"proxyHttpHost", u"HTTP proxy", u"HTTP proxy"},
    {"proxyHttpsHost", u"HTTPS proxy", u"HTTPS proxy"},
    {"proxySocksHost", u"SOCKS server", u"SOCKS sunucusu"},
    {"proxyPort", u"Port", u"Port"},
    {"proxyShareHttp", u"Also use this proxy for HTTPS",
     u"HTTPS i\u00e7in de bu proxy'yi kullan"},
    {"proxySocksV4", u"SOCKS v4", u"SOCKS v4"},
    {"proxySocksV5", u"SOCKS v5", u"SOCKS v5"},
    {"proxyUsername", u"Username (optional)",
     u"Kullan\u0131c\u0131 ad\u0131 (iste\u011fe ba\u011fl\u0131)"},
    {"proxyPassword", u"Password", u"Parola"},
    {"proxyPasswordStored", u"Saved", u"Kay\u0131tl\u0131"},
    {"proxyBypassList", u"No proxy for",
     u"Proxy kullan\u0131lmayacak adresler"},
    {"proxyBypassHint",
     u"Example: .example.org, intranet, 192.168.1.0/24. This computer "
     u"(localhost, 127.0.0.1, ::1) is always reached without the proxy.",
     u"\u00d6rnek: .example.org, intranet, 192.168.1.0/24. Bu bilgisayara "
     u"(localhost, 127.0.0.1, ::1) her zaman proxy'siz "
     u"ula\u015f\u0131l\u0131r."},
    {"proxySocksV4Note",
     u"SOCKS v4 looks up site names on this computer. Your network can see "
     u"which sites you open.",
     u"SOCKS v4, site adlar\u0131n\u0131 bu bilgisayarda \u00e7\u00f6zer. "
     u"Ba\u011fl\u0131 oldu\u011funuz a\u011f hangi siteleri "
     u"a\u00e7t\u0131\u011f\u0131n\u0131z\u0131 g\u00f6rebilir."},
    {"proxySocksV5Note",
     u"SOCKS v5 sends the password to the server without encryption.",
     u"SOCKS v5, parolay\u0131 sunucuya \u015fifrelemeden g\u00f6nderir."},
    {"proxyPasswordSessionNote",
     u"This system has no keyring, so the password is kept only until you "
     u"close the browser.",
     u"Bu sistemde anahtarl\u0131k yok; parola yaln\u0131z "
     u"taray\u0131c\u0131y\u0131 kapatana kadar saklan\u0131r."},
    {"proxyProtectWebRtc", u"Keep WebRTC behind the proxy",
     u"WebRTC'yi proxy'nin arkas\u0131nda tut"},
    {"proxyProtectWebRtcNote",
     u"Hides your IP address from sites with audio and video calls. Some calls "
     u"may not connect.",
     u"Sesli ve g\u00f6r\u00fcnt\u00fcl\u00fc g\u00f6r\u00fc\u015fme "
     u"sitelerinden IP adresinizi gizler. Baz\u0131 g\u00f6r\u00fc\u015fmeler "
     u"ba\u011flanmayabilir."},
    {"proxyErrorHost", u"Enter a host name or an IP address",
     u"Bir sunucu ad\u0131 ya da IP adresi girin"},
    {"proxyErrorPort", u"1 to 65535", u"1 - 65535 aras\u0131"},
    {"proxyErrorNoServer", u"Enter at least one proxy",
     u"En az bir proxy girin"},
    {"proxyErrorHttpUncovered",
     u"http:// sites would open without a proxy. Enter an HTTP proxy or a "
     u"SOCKS server.",
     u"http:// siteleri proxy'siz a\u00e7\u0131l\u0131r. Bir HTTP proxy ya da "
     u"SOCKS sunucusu girin."},
    {"proxyErrorHttpsUncovered",
     u"https:// sites would open without a proxy. Enter an HTTPS proxy or a "
     u"SOCKS server.",
     u"https:// siteleri proxy'siz a\u00e7\u0131l\u0131r. Bir HTTPS proxy ya "
     u"da SOCKS sunucusu girin."},
    {"proxyErrorCredentials", u"SOCKS v5 allows at most 255 characters each",
     u"SOCKS v5'te ikisi de en \u00e7ok 255 karakter olabilir"},
    {"proxyErrorPac", u"Enter an address that starts with http:// or https://",
     u"http:// ya da https:// ile ba\u015flayan bir adres girin"},
    {"proxyErrorBypass", u"Not a valid address: $1",
     u"Ge\u00e7erli bir adres de\u011fil: $1"},
};

}  // namespace

// static
void ProxyHandler::AddStrings(content::WebUIDataSource* data_source) {
  const std::string locale = base::i18n::GetConfiguredLocale();
  const bool turkish = locale == "tr" || locale.starts_with("tr-");
  for (const Text& text : kTexts) {
    data_source->AddString(
        text.name, std::u16string(turkish ? text.turkish : text.english));
  }
}

}  // namespace settings
