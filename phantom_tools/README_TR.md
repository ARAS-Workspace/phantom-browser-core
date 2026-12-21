# phantom_tools: geliştirme ve sürüm hattı

Buradaki betikler bu ağacı iki biçimde derler. Geliştirme derlemesi IDE'ye, hata
ayıklayıcıya, testlere ve hızlı artımlı döngüye hizmet eder. Sürüm derlemesini ise
sürüm iş akışı paketler. Her birinin kendi bayrakları ve build dizini vardır.

|              | geliştirme                                                       | sürüm (`--release`)                                          |
|--------------|------------------------------------------------------------------|--------------------------------------------------------------|
| bayraklar    | `flags-dev.gn`: DCHECK açık, LTO ve PGO kapalı, `symbol_level=2` | `flags-release-mac.gn`, `flags-release-linux.gn`: official, LTO, PGO, tescilli codec yok |
| build dizini | `out/dev`                                                        | `out/release`; diğer mimari için `out/release-x64` (mac) ve `out/release-arm64` (linux) |

## Betikler

    phantom_tools/core-sync.sh [--release [--cpu arm64|x64]] [verify deps configure compdb]
    phantom_tools/core-build-mac.sh [--release [--cpu arm64|x64]] [-j N] [hedef...]
    phantom_tools/core-gate-linux.sh [gen check]
    phantom_tools/bump.sh [patch|minor|major]

`core-sync.sh` aşamaları:

- **verify** ana makineyi doğrular (Xcode, metal).
- **deps** önce `DEPS` dosyasının sabitlediği depot_tools sürümünü çeker, ardından
  `gclient sync` çalıştırır. İşaretçi (`phantom_tools/.deps/staging/deps-synced-at`) HEAD
  ile eşleşiyorsa ve bağımlılık ağaçları yerindeyse hiçbir şey yapmaz.
- **configure** `out/dev` için `gn gen` çalıştırır; `--fail-on-unused-args` ve
  `--export-compile-commands="$COMPDB_TARGETS"` ile, her çağrıda. Bir gn dosyası
  değiştiğinde `build.ninja`'yı ninja kendisi yeniler, ama kullandığı kural bu iki
  bayrağı taşımaz; `compile_commands.json`'u ve kullanılmayan argüman denetimini
  güncel tutan şey buradan koşan gn gen'dir. Argüman dosyası yalnızca farklıysa
  yeniden yazılır.

  `COMPDB_TARGETS` derleme veritabanının hangi hedefleri kapsayacağını belirler ve
  varsayılan değeri `chrome`'dur. Bu sınır olmadan `gn` bildiği her hedef için bir
  komut yazar; hiç çalışmamış testler ve fuzzer'lar da buna dahildir ve IDE o
  hedeflerin üreteceği her dosyayı eksik diye raporlar. Liste `args.gn` dosyasına
  bir yorum satırı olarak yazılır, böylece değiştiğinde `gn gen` yeniden çalışır.
  Bir test ikilisi döngüye katıldığında listeyi genişletin, örneğin
  `"chrome unit_tests"`.
- **compdb** `compile_commands.json` dosyasını ağacın köküne bağlar. IDE'nin kodu
  gerçekten anlaması bu dosyayla gelir.

Derleme betikleri ninja'dan önce `prune-builtin-extensions` çalıştırır. ninja,
ağaçtan çıkarılan bir dosyayı derleme dizininde bırakır; betik bu dosyaları oradaki
uBlock Origin ve NoScript klasörlerinden siler.

`IDE_TR.md` dosyası CLion nasıl-yapılır kılavuzudur: projeyi açmadan önce nelerin
ayarlanacağı, projenin nasıl açılacağı ve IDE üzerinden nasıl derleyip hata
ayıklanacağı.

## Sürüm

`phantom/VERSION`, Phantom Browser sürümünü `MAJOR=`, `MINOR=` ve `PATCH=`
satırları olarak tutar; bu `build/util/version.py`'nin okuduğu biçimdir, boş
satır ya da yorum satırı derlemeyi bozar. Ayarların Hakkında sayfası ve
`chrome://version` onu Chromium sürümünün yanında gösterir. `chrome/VERSION`
Chromium sürümünü tutar; kullanıcı aracısı, uygulama paketi ve framework
yolu o sürümü taşır.

    phantom_tools/bump.sh [patch|minor|major]

`bump.sh` değişiklik olan bir ağaçta çalışmaz; `phantom/VERSION` dosyasını
yeniden yazar ve yalnız o dosyayla `Bump: vX.Y.Z` commit'ini atar. Push ve
imzalı etiket komutlarını yazdırır, ikisini de çalıştırmaz. patch bir
Phantom değişikliği ya da yayını, minor yeni bir Chromium tabanı ya da
upstream güvenlik güncellemesi, major profil ya da kullanıcı verisi uyumunu
bozan bir değişikliktir.

## `.deps/src` neden bir symlink

Chromium'un `DEPS` dosyası yollarını `src/` önekiyle yazar ve `use_relative_paths`
kullanmaz. Bu yüzden gclient'in çözüm adı **`src` olmak zorundadır**. Bu depo farklı
bir dizin adı altında durduğundan `phantom_tools/.deps/src`, ağacın köküne bakan bir
symlink olarak kurulur ve gclient bu bağlantı üzerinden çalışır. `core-sync.sh`
bağlantının gerçekten köke çözüldüğünü doğrular.

`.deps/` yereldir ve depoya işlenmez (`phantom_tools/.gitignore`). gclient'in ağaca
bıraktığı bağımlılık dizinleri, `out/` dizini ve üretilen `compile_commands.json`
dosyası ise bu deponun kendi `.gitignore` dosyasında, onları adlandıran bir blok
altında listelenir. Burası bir fork: upstream bu ağaca birleştirmeyle değil, bizim
yönettiğimiz bir döngüyle giriyor, dolayısıyla o dosya bizim düzenleyebileceğimiz
bir dosya.

## Linux kapısı

Bu ağaç mac için derlenir. Linux derlenmez, **doğrulanır**: mac üzerinde bir
linux link'i chromium'un desteklediği bir yapılandırma değil, ve istediğimiz
değer zaten ona ihtiyaç duymuyor.

    phantom_tools/core-gate-linux.sh gen    # gn gen out/dev-linux, target_os=linux
    phantom_tools/core-gate-linux.sh check  # aynı dizinde gn check

Bayrakları `flags-dev-linux.gn` taşır; `flags-dev.gn`'e dokunulmaz, çünkü o
dosyada `use_system_xcode=false` var ve bu yalnız mac'te anlamlı.
`out/dev-linux` yalnız ninja dosyaları tutar, bir gigabaytın çok altında.

Her silme paketinden önce koşar. `gn gen`, target_os="linux" ile her BUILD.gn'i
okur ve her etiketi çözer; mac kapılarının sessiz kaldığı iki defekt tam burada
göründü: artık arkasında BUILD.gn olmayan bir `//media/gpu/chromeos` etiketi ve
`ui/aura` içindeki koşulsuz bir sources satırı — o dosyayı mac yapılandırması
`use_aura` false olduğu için hiç yüklemiyor.

## Linux CI

`ci/build` dalına yapılan bir push, bu ağacı kendi barındırdığımız linux x64
runner'ında derler ve test eder (`.github/workflows/phantom-linux-build.yml`).
Makine ağacı `/srv/phantom/core`'da, test koşularını `/srv/phantom/ci` altında tutar.

    phantom_tools/core-sync-linux.sh [--release [--cpu x64|arm64]] [verify deps configure]
    phantom_tools/core-build-linux.sh [--release [--cpu x64|arm64]] [-j N] [hedef...]
    phantom_tools/core-test.sh [-j N] [-b N] [-r N] [-R N] [-C N] [--base DIZIN] FILTRE_JSON SONUC_DIZINI
    phantom_tools/core-ci-test.sh KOSU_ADI

- `core-sync-linux.sh`, `core-sync.sh`'ın `out/dev` için yaptığını `out/ci` için
  yapar; bayrakları `flags-ci-linux.gn` taşır, gclient yalnız linux x64 ve arm64
  getirir.
- `core-test.sh` bir filtre dosyasındaki ikilileri `testing/xvfb.py` altında koşar
  ve test başlatıcının özetlerini saklar. Bir test son koşusuna göre sayılır.
  `--base` verilirse koşu yalnız şimdi kırmızı olup önceki koşuda kırmızı
  olmayan testlerde kırmızı yanar. `-R` başarısız testleri N işçiyle bir kez daha,
  `-C` yeni kırmızı testleri karardan önce her biri kendi sürecinde, tek tek bir
  kez daha koşar.
- `core-ci-test.sh` iki CI grubunu, `ci-filter-unit.json` (`-b 10`) ve
  `ci-filter-browser.json` (`-R 8`), her birini kendi son yeşil koşusuna
  (`/srv/phantom/ci/taban-<grup>`) göre koşar; yeşil grubun tabanını yeni koşuya
  taşır.

browser_tests 32 tarayıcıyı tek sanal ekranda koşar ve bazı testler yalnız
orada kırmızı yanar. Diğerlerinin yanında kırmızı yanıp tek başına geçen test
kararsız (flaky) diye listelenir, koşuyu kırmızıya çevirmez.

Makinedeki AppArmor profili ad alanı sandbox'ına yalnız `out/ci` içindeki
ikililer için izin verir, başka çıktı dizinine vermez.

## Sürümler

`phantom/VERSION` ile eşleşen bir `vX.Y.Z` etiketi
`.github/workflows/phantom-release.yml` akışını başlatır. `ci/release` dalına
yapılan push aynı işleri deneme olarak koşar ve GitHub sürümü oluşturmaz.

| iş            | makine                                                    | sonuç                                       |
|---------------|-----------------------------------------------------------|---------------------------------------------|
| `mac-build`   | kendi barındırdığımız mac, ağaç `~/phantom/core`          | önce arm64, sonra x64 için imzasız uygulama ve paketleme betikleri |
| `mac-sign`    | GitHub'ın `xcode-27` makinesi                             | her biri için imzalı ve notarize `.dmg`     |
| `mac-check`   | GitHub'ın `xcode-27` ve `macos-15-intel` makineleri       | her `.dmg` açılır, tarayıcı bir kez çalışır |
| `linux-build` | kendi barındırdığımız linux x64, ağaç `/srv/phantom/core` | önce x64, sonra arm64 için `.deb` ve `.tar.xz` |
| `linux-check` | GitHub'ın `ubuntu-26.04` ve `ubuntu-24.04-arm` makineleri | her `.deb` kurulur, her `.tar.xz` açılır, tarayıcı ikisinden de bir kez çalışır |
| `release`     | GitHub'ın makinesi                                        | `SHA256SUMS` ile taslak sürüm, yalnız etikette |

Kendi barındırdığımız makineler hiçbir secret almaz. Developer ID sertifikası ve
notary hesabı `mac-sign` işinde, iş bitince atılan bir makinede okunur.

    phantom_tools/release-pack.sh [--cpu x64|arm64]
    phantom_tools/release-sign-mac.sh IMZASIZ_TAR SURUM CIKTI_DIZINI

Chromium linux araç zincirini yalnız x64 makineler için getirir; bu yüzden arm64
paketi x64 makinede, `out/release-arm64` içinde çapraz derlenir. Apple silicon mac
de Intel uygulamasını `out/release-x64` içinde çapraz derler.

`release-pack.sh` çıktıyı derleme dizininin `dist` klasöründe toplar.
`release-sign-mac.sh` `.dmg` adını uygulamanın mimarisinden alır,
`IDENTITY` ile imzalar, `NOTARY_PROFILE` bir notarytool anahtarlık profilini
gösteriyorsa notarize eder. `DEVELOPMENT=1 IDENTITY=-` yerel denetim için geçici
imzalı bir disk görüntüsü verir.

`.deb`, ad alanı sandbox'ına izin veren bir AppArmor profili kurar. `.tar.xz` bunu
içermez; bu yüzden kullanıcı ad alanlarını kısıtlamayan bir dağıtım ister.
