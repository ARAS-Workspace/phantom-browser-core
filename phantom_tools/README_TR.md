# phantom_tools: geliştirme hattı

Bu ağaç **geliştirme** içindir: IDE, hata ayıklayıcı, test çalıştırma ve hızlı artımlı
döngü burada yaşar. Üretim paketi `phantom-browser` deposunda alınır, üretim
bayrakları da oradaki `config/flags.gn` dosyasında durur. O bayraklar buraya
kopyalanmaz ve iki ağaç aynı build dizinini paylaşmaz.

|              | burası (core)                                                    | phantom-browser (hat)                 |
|--------------|------------------------------------------------------------------|---------------------------------------|
| amaç         | geliştirme, test, hata ayıklama                                  | üretim, CI, paketleme                 |
| bayraklar    | `flags-dev.gn`: DCHECK açık, LTO ve PGO kapalı, `symbol_level=2` | `config/flags.gn`: official, LTO, PGO |
| build dizini | `out/dev`                                                        | `out/arm64`, `out/x64`                |

## Betikler

    phantom_tools/core-sync.sh [verify deps configure compdb]
    phantom_tools/core-build-mac.sh [-j N] [hedef...]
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

    phantom_tools/core-sync-linux.sh [verify deps configure]
    phantom_tools/core-build-linux.sh [-j N] [hedef...]
    phantom_tools/core-test.sh [-j N] [-b N] [-r N] [-R N] [-C N] [--base DIZIN] FILTRE_JSON SONUC_DIZINI
    phantom_tools/core-ci-test.sh KOSU_ADI

- `core-sync-linux.sh`, `core-sync.sh`'ın `out/dev` için yaptığını `out/ci` için
  yapar; bayrakları `flags-ci-linux.gn` taşır, gclient yalnız linux x64 getirir.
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
