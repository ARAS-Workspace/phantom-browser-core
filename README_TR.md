# ![Phantom Browser](chrome/app/theme/chromium/product_logo_64.png) Phantom Browser

Phantom Browser, Chromium üzerine kurulu hafif bir masaüstü tarayıcısıdır.
Google servislerini ve ihtiyaç duymadığı tarayıcı tarafı yüzeyleri dışarıda
bırakır; Chromium'un sunduğu web platformunu korur.

Bu depo Phantom Browser çekirdeğidir: 153.0.8010.12 sürümünde içe aktarılan
Chromium kaynak ağacı ve `phantom` dalındaki Phantom Browser değişiklikleri.
Üretim paketi `phantom-browser` deposunda derlenir.

## Geliştirme

[phantom_tools/README_TR.md](phantom_tools/README_TR.md) geliştirme hattını
anlatır: bağımlılıkların eşitlenmesi, derleme, gn kapıları, testler ve Linux
CI. [phantom_tools/IDE_TR.md](phantom_tools/IDE_TR.md) IDE kurulumunu anlatır.
İngilizce sürümleri yanlarındadır; bu dosyanın İngilizcesi
[README.md](README.md).

## Sürümler

`phantom/VERSION` Phantom Browser sürümünü, `chrome/VERSION` ağacın dayandığı
Chromium sürümünü tutar. Ayarların Hakkında sayfası ve `chrome://version`
ikisini de gösterir. [Sürüm](phantom_tools/README_TR.md#sürüm) bölümü
`phantom_tools/bump.sh` betiğini anlatır.

## Lisans

Phantom Browser ve üzerine kurulduğu Chromium kodu, [LICENSE](LICENSE)
dosyasındaki BSD 3-Clause lisansı altındadır. LICENSE, The Chromium Authors'ın
telif hakkını taşır. Phantom Browser değişikliklerinin telif hakkı 2026
R. Emre ARAS'a aittir ve aynı lisans altındadır.

Paketler ayrıca GNU Genel Kamu Lisansı (GPL) sürüm 3 ya da sonrası altında iki
ayrı program içerir: açık gelen uBlock Origin ve kullanıcı açana kadar kapalı
duran NoScript. Kaynakları, lisansları ve üzerlerinde yapılan değişiklikler
[third_party/ublock_origin](third_party/ublock_origin) ve
[third_party/noscript](third_party/noscript) içindedir.

Diğer üçüncü taraf kodu kendi lisansı altındadır; lisans, kodun yanında,
`third_party/` altında ve lisans taşıyan diğer dizinlerde bulunur.
`chrome://credits` bunları listeler.

Chromium, Google LLC'nin ticari markasıdır. Phantom Browser bağımsız bir
projedir; Google, uBlock Origin ya da NoScript projesiyle bağlantılı değildir ve
onlar tarafından desteklenmez.
