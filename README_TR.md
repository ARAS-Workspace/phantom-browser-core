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

Chromium ve Phantom Browser'ın ona yaptığı değişiklikler [LICENSE](LICENSE)
dosyasındaki BSD tarzı lisans altındadır. Üçüncü taraf kodu kendi lisansı
altındadır; lisans, kodun yanında, `third_party/` altında ve lisans taşıyan
diğer dizinlerde bulunur.

LICENSE, The Chromium Authors'ın telif hakkını taşır. Phantom Browser
değişikliklerinin telif hakkı 2026 R. Emre ARAS'a aittir ve aynı lisans
altındadır.

Chromium, Google LLC'nin ticari markasıdır. Phantom Browser bağımsız bir
projedir; Google ile bağlantılı değildir ve Google tarafından desteklenmez.
