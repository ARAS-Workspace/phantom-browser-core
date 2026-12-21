<p align="center">
  <img src="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/phantom/chrome/app/theme/chromium/product_logo_128.png" width="112" alt="Phantom Browser simgesi">
</p>

<h1 align="center">Phantom Browser</h1>

<p align="center">
  <a href="README.md" lang="en">English</a> · <strong>Türkçe</strong>
</p>

<p align="center">
  macOS ve Linux için Chromium tabanlı, sade bir masaüstü tarayıcısı.<br>
  Reklam engelleyiciyle birlikte gelir. Sitelerin gördüğü cihaz bilgilerini siz yönetirsiniz.
</p>

<p align="center">
  <a href="https://github.com/ARAS-Workspace/phantom-browser-core/releases">Sürümler</a> ·
  <a href="#özellikler">Özellikler</a> ·
  <a href="#gizlilik">Gizlilik</a> ·
  <a href="#güvenlik">Güvenlik</a> ·
  <a href="#bilmeniz-gerekenler">Bilmeniz Gerekenler</a> ·
  <a href="#kurulum">Kurulum</a>
</p>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-site-info-tr-dark.webp">
  <img src="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-site-info-tr-light.webp" width="100%" alt="Sitelerin gördüğü bilgiler penceresinde dosyadan alınan değerler ve değiştirilen ayar grupları">
</picture>

## Phantom Browser nedir?

Phantom Browser, Chromium'un web motorunu kullanır. Google hesabı, yerleşik yapay zekâ
araçları ve içerik önerileri olmadan çalışır. Yeni sekmede yalnızca hayalet simgesi görünür.

## Özellikler

- uBlock Origin ilk açılıştan itibaren reklamları engeller. NoScript'i isterseniz açabilirsiniz.
- Sitelerin görebildiği cihaz ve bölge bilgilerini 16 alanda düzenleyebilirsiniz.
- Proxy ayarlarını doğrudan tarayıcıdan yönetebilirsiniz.
- Üçüncü taraf çerezleri varsayılan olarak engellenir. Seçtiğiniz sitelere izin verebilirsiniz.
- Global Privacy Control (GPC), sitelere verilerinizin satılmasını veya paylaşılmasını istemediğinizi bildirir.
- Varsayılan arama motoru DuckDuckGo'dur. Ayarlardan değiştirebilirsiniz.
- Tarayıcı arayüzü 55 dilde kullanılabilir.

## Gizlilik

### Sitelerin gördüğü bilgiler

**Ayarlar → Gizlilik ve güvenlik → Sitelerin gördüğü bilgiler**

Saat dilimi, tarih ve sayı biçimi, klavye düzeni, işlemci, bellek, ekran ve
ekran kartı gibi bilgileri değiştirebilirsiniz. Ayarlarınızı bir dosyaya
aktarabilir ve aynı türde başka bir bilgisayarda kullanabilirsiniz.

Boş bıraktığınız alanlarda siteler gerçek değeri görür.
**Konum bunun tek istisnasıdır.** Bir konum girmediğiniz sürece izin verdiğiniz
siteler de tarayıcının konum API'sinden koordinat alamaz. Girdiğiniz konum
dışa aktarılan dosyaya yazılmaz.

> Bu ayarlar anonimlik sağlamaz. Birbiriyle uyuşmayan değerler tarayıcınızın
> ayırt edilmesini kolaylaştırabilir. Siteler IP adresinizden yaklaşık
> konumunuzu tahmin edebilir.

### Proxy

**Ayarlar → Sistem → Proxy**

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-proxy-tr-dark.webp">
  <img src="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-proxy-tr-light.webp" width="100%" alt="Elle proxy yapılandırmasında SOCKS5 sunucusu, kullanıcı adı ve parola alanları">
</picture>

Doğrudan bağlanabilir, sistem ayarlarını veya otomatik algılamayı kullanabilir,
bir PAC adresi girebilir ya da proxy'yi elle ayarlayabilirsiniz.

- HTTP, HTTPS, SOCKS4 ve SOCKS5 desteklenir.
- Kullanıcı adı ve parola isteyen SOCKS5 sunucularına bağlanabilirsiniz.
- Proxy dışında tutulacak adresleri belirleyebilir ve WebRTC için proxy kullanımını seçebilirsiniz.

### Arka plan bağlantıları

Phantom Browser'da telemetri kapsamı daraltıldı. Kullanım anketleri ve otomatik
çökme raporu gönderimi kaldırıldı. Adres çubuğuna yazdıklarınız, aramayı
gönderene kadar arama motoruna iletilmez.

Sertifika doğrulamasında kullanılan iki bileşen, Chromium'un kendi bileşen
güncelleyicisi üzerinden güncellenir. Yeni bir profilde hiçbir site açılmadan
alınan ağ kaydında bu işlem için iki Google adresine bağlantı gözlendi.

| Adres                   | Amaç                                     |
|-------------------------|------------------------------------------|
| `update.googleapis.com` | Bileşenlerin yeni sürümlerini denetlemek |
| `edgedl.me.gvt1.com`    | Güncel bileşenleri indirmek              |

## Uzantılar

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-extensions-tr-dark.webp">
  <img src="https://raw.githubusercontent.com/ARAS-Workspace/phantom-browser-core/press-kit/assets/phantom-browser-extensions-tr-light.webp" width="100%" alt="Uzantılar sayfasında uBlock Origin açık, NoScript kapalı">
</picture>

| Uzantı        | İlk açılışta | Nasıl yönetilir?                                                                |
|---------------|--------------|---------------------------------------------------------------------------------|
| uBlock Origin | Açık         | Filtre listelerini uzantının panelinden elle güncellersiniz.                    |
| NoScript      | Kapalı       | Güven listesi boştur. Hangi sitelerin betik çalıştırabileceğini siz seçersiniz. |

Her iki uzantıyı da **Uzantılar** sayfasından açıp kapatabilirsiniz.

## Güvenlik

Phantom Browser 0.2.0, Chromium 153.0.8010.55 tabanını kullanır. Daha yeni Chrome
sürümlerindeki güvenlik düzeltmelerini bu tabana taşıdım.

Chrome 154'ten Chrome 159'a kadar yayımlanan sürüm notlarındaki 1.881 CVE kaydını
tek tek inceledim. Bu kayıtlarda bildirilen güvenlik açıklarının 1.472'si
Phantom'un kaynak kodunda giderildi. 404'ü Phantom'u etkilemiyor. Chromium ekibi
üç kayıt için yalnızca belge yayımladı.

İki kaydı özellikle belirtmek istiyorum. [CVE-2026-102322](https://chromereleases.googleblog.com/2026/10/stable-channel-update-for-desktop_086471744.html)
ve [CVE-2026-121112](https://chromereleases.googleblog.com/2026/11/stable-channel-update-for-desktop.html)
için yapılan düzeltmeleri Chromium'un herkese açık değişiklik geçmişinde bulamadım.
Bu iki açık 0.2.0'da giderilmiş sayılmaz.

Saldırılara en açık bileşenler, Chromium 153'teki karşılıklarından daha güncel.
Phantom, JavaScript motoru V8'in 16.0.141.13 sürümünü kullanıyor. Grafik,
görüntülü görüşme ve PDF kütüphanelerini Chromium 160'ta kullanılan sürümlere
yükselttim. macOS paketleri imzalanır ve Apple'ın notarizasyon sürecinden geçer.

### Referanslar

**Güvenlik düzeltmeleri**

- Chrome 154, 155 ve 156'daki güvenlik düzeltmeleri — [fc19ae67bc](https://github.com/ARAS-Workspace/phantom-browser-core/commit/fc19ae67bc)
- 49 ek düzeltme ve önceki çalışmadan kalan uyarlamalar — [d1756ea27f](https://github.com/ARAS-Workspace/phantom-browser-core/commit/d1756ea27f)
- Chromium ana dalından 159.0.8154.59 sürümüne kadar alınan düzeltmeler — [e1bb114c77](https://github.com/ARAS-Workspace/phantom-browser-core/commit/e1bb114c77)
- WebRTC, WebGPU ve Sanitizer için yedi düzeltme — [6bfef3da9e](https://github.com/ARAS-Workspace/phantom-browser-core/commit/6bfef3da9e)
- Üçüncü taraf uzantıların dosya türlerini devralmasını önlemek için MIME işleyici API'sinin varsayılan olarak kapatılması — [768a26f44c](https://github.com/ARAS-Workspace/phantom-browser-core/commit/768a26f44c)

**Güncellenen bileşenler**

- V8'in 16.0.141.13 sürümüne yükseltilmesi — [1731d6b595](https://github.com/ARAS-Workspace/phantom-browser-core/commit/1731d6b595)
- ANGLE, Dawn, WebRTC ve PDFium'un Chromium 160'ta kullanılan sürümlere yükseltilmesi — [e360927d49](https://github.com/ARAS-Workspace/phantom-browser-core/commit/e360927d49)
- Skia'nın Chromium 160'ta kullanılan sürüme yükseltilmesi — [cba5fe3ab7](https://github.com/ARAS-Workspace/phantom-browser-core/commit/cba5fe3ab7)
- Medya, metin işleme ve depolama kütüphanelerinin güncellenmesi — [13933e178e](https://github.com/ARAS-Workspace/phantom-browser-core/commit/13933e178e)

Aşağıdaki üç bileşeni, güvenlik düzeltmelerini uyguladığım kendi çatallarımdan aldım.

- DevTools — [397e262b82](https://github.com/ARAS-Workspace/phantom-browser-core/commit/397e262b82)
- fontconfig — [11287ce9bf](https://github.com/ARAS-Workspace/phantom-browser-core/commit/11287ce9bf)
- BoringSSL — [0ad6f05894](https://github.com/ARAS-Workspace/phantom-browser-core/commit/0ad6f05894)

**Varsayılan gizlilik ayarları**

- Üçüncü taraf çerezlerinin varsayılan olarak engellenmesi — [753860a02b](https://github.com/ARAS-Workspace/phantom-browser-core/commit/753860a02b)
- Global Privacy Control'ün etkinleştirilmesi ve dört gizlilik ayarının varsayılan değerlerinin değiştirilmesi — [796c7da1a5](https://github.com/ARAS-Workspace/phantom-browser-core/commit/796c7da1a5)
- Reklam API'lerinin devre dışı bırakılması — [3c6e7f2072](https://github.com/ARAS-Workspace/phantom-browser-core/commit/3c6e7f2072)
- Adres çubuğundaki arama önerilerinin kapatılması — [a7fd23b06f](https://github.com/ARAS-Workspace/phantom-browser-core/commit/a7fd23b06f)

## Bilmeniz gerekenler

- **Tarayıcı kendiliğinden güncellenmez.** Yeni sürümleri [Sürümler](https://github.com/ARAS-Workspace/phantom-browser-core/releases) sayfasından indirip kurmanız gerekir.
- **Google Safe Browsing yoktur.** Bu hizmetin sağladığı oltalama ve zararlı yazılım uyarıları gösterilmez.
- **Parola, adres ve kart bilgileri** web formlarını otomatik doldurmak için saklanmaz. Ayrı bir parola yöneticisi kullanabilirsiniz.
- **Geçiş anahtarları (passkey)** yalnızca kablolu bağlantıyla çalışır. QR kodla veya kablosuz bağlantıyla oturum açılamaz.
- **Hesap eşitlemesi yoktur.** Yer işaretleriniz ve geçmişiniz bu bilgisayarda kalır.
- **H.264, AAC ve DRM desteklenmez.** Bu teknolojileri zorunlu tutan yayınlar oynatılamaz.
- **Chrome Web Mağazası'ndan uzantı kurulamaz.** Geliştirici modunda, paketinden çıkarılmış bir uzantıyı klasörden yükleyebilirsiniz.
- **PWA kurulumu ve anlık bildirimler (push)** desteklenmez. Siteleri uygulama olarak yükleyemezsiniz.
- **Bluetooth, USB ve HID** gibi cihaz arayüzlerine web siteleri erişemez. Kamera ve mikrofon izinleri ayrı yönetilir.

## Kurulum

[Sürümler](https://github.com/ARAS-Workspace/phantom-browser-core/releases)
sayfasından sisteminize uygun paketi ve aynı sürümün `SHA256SUMS` dosyasını
aynı klasöre indirin.

| Sistem                  | İşlemci    | Paket adının sonu     |
|-------------------------|------------|-----------------------|
| macOS 13 ve sonrası     | Apple çipi | `-mac-arm64.dmg`      |
| macOS 13 ve sonrası     | Intel      | `-mac-x64.dmg`        |
| Debian veya Ubuntu      | x86-64     | `-linux-x64.deb`      |
| Debian veya Ubuntu      | ARM64      | `-linux-arm64.deb`    |
| Diğer Linux dağıtımları | x86-64     | `-linux-x64.tar.xz`   |
| Diğer Linux dağıtımları | ARM64      | `-linux-arm64.tar.xz` |

### Dosya doğrulama

Terminalde dosyaları indirdiğiniz klasöre geçin ve sisteminize uygun komutu çalıştırın.

**macOS**

```bash
shasum -a 256 --ignore-missing -c SHA256SUMS
```

**Linux**

```bash
sha256sum --ignore-missing -c SHA256SUMS
```

İndirdiğiniz paketin tam dosya adının yanında `OK` sonucunu görmeden kuruluma geçmeyin.

### macOS

`.dmg` dosyasını açın ve Phantom Browser'ı Uygulamalar klasörüne sürükleyin.

### Debian ve Ubuntu

İndirdiğiniz dosyanın adını kullanın. Aşağıdaki örnek 0.2.0 sürümünün x86-64 paketi içindir.

```bash
sudo apt install ./PhantomBrowser-0.2.0-linux-x64.deb
```

Paket sisteminize bir APT deposu eklemez.

### Diğer Linux dağıtımları

Arşivi istediğiniz klasöre açın ve içindeki `phantom-browser` dosyasını çalıştırın.
Yönetici yetkisi gerekmez. Aşağıdaki örnek 0.2.0 sürümünün x86-64 paketi içindir.

```bash
tar -xf PhantomBrowser-0.2.0-linux-x64.tar.xz
./PhantomBrowser-0.2.0-linux-x64/phantom-browser
```

Dağıtımınızın kullanıcı ad alanlarına (user namespaces) izin vermesi gerekir.
Debian ve Ubuntu'da `.deb` paketini kullanın.

## Güncellemeler

| Ne güncellenir?                                                                                                                            | Nasıl güncellenir?                                                                     |
|--------------------------------------------------------------------------------------------------------------------------------------------|----------------------------------------------------------------------------------------|
| Phantom Browser                                                                                                                            | Yeni sürümü elle indirip kurarsınız.                                                   |
| [CRLSet](https://www.chromium.org/Home/chromium-security/crlsets/)                                                                         | Chromium, engellenmesi gereken sertifikalara ilişkin listeyi arka planda günceller.    |
| [PKI Metadata](https://chromium.googlesource.com/chromium/src/+/main/chrome/browser/component_updater/pki_metadata_component_installer.cc) | Chromium, sertifika doğrulamasında kullanılan güven bilgilerini arka planda günceller. |
| uBlock Origin filtreleri                                                                                                                   | Uzantının panelinden elle güncellersiniz.                                              |

Adres çubuğuna `phantom://components` yazarak **CRLSet** ve **PKI Metadata**
sürümlerini görebilir, her biri için güncelleme denetimi başlatabilirsiniz.
Bu iki bileşenin güncellenmesi tarayıcı sürümünü değiştirmez.

## Geliştirme

- [Derleme ve Testler](phantom_tools/README_TR.md)
- [IDE Kurulumu](phantom_tools/IDE_TR.md)
- [Sürüm Yönetimi](phantom_tools/README_TR.md#sürüm)

Sorularınız, önerileriniz ve hata bildirimleriniz için
[GitHub'da kayıt açabilirsiniz](https://github.com/ARAS-Workspace/phantom-browser-core/issues).

## Lisans

Phantom Browser ve Chromium kaynak kodu [BSD 3-Clause](LICENSE) lisansı altındadır.
Chromium'un telif hakkı The Chromium Authors'a aittir.

Phantom Browser değişiklikleri © 2026 R. Emre ARAS.

Paketle gelen [uBlock Origin](third_party/ublock_origin) ve
[NoScript](third_party/noscript), GNU Genel Kamu Lisansı'nın (GPL) 3. veya daha
sonraki sürümleri kapsamında dağıtılır. Diğer üçüncü taraf bileşenlerin
lisanslarını `phantom://credits` sayfasında görebilirsiniz.

Chromium, Google LLC'nin ticari markasıdır. Phantom Browser bağımsız bir
projedir. Google, uBlock Origin veya NoScript ile resmî bir bağlantısı yoktur.
