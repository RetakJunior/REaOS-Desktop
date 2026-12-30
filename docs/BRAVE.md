# REaOS 0.0.4 üzerinde Brave Linux

**Bu deneyde gerçek Brave çalışıyor.** x86_64 Linux paketi, sanal makinedeki REaOS çekirdeğinde açılıyor. Tarayıcı yerel bir HTML sayfasını işliyor. **Hesapla** düğmesine basınca sayfadaki JavaScript 6 × 7 işlemini yapıyor. Sonuç 42 olduğunda **Sıfırla** düğmesi yeniden denemenizi sağlıyor.

![REaOS penceresinde Brave ile işlenen sayfa](results/brave.png)

## Denemeyi açma

Daha önce doğrulanmış bir deneme imajı varsa proje kökünden çalıştırın.

```bash
python3 scripts/run-desktop.py --brave
```

**Brave Linux** simgesine çift tıklayın veya masaüstünde **7** tuşuna basın. Yazılım öykünmesinde ilk açılış zaman alabilir. Bu sanal makine 3 GiB RAM, iki sanal işlemci ve 640 MiB salt okunur bir uygulama imajı kullanır. Sanal ağ kartı ve kişisel Ev diski yoktur. Profil RAM'de tutulur. Masaüstünü kapatınca silinir. Normal masaüstüne dönmek için sanal makineyi kapatın ve `python3 scripts/run-desktop.py` çalıştırın.

## İmajı oluşturma

1. [Canlı sürümün derleme araçlarını](BUILDING.md) hazırlayın. Bu deneme ayrıca dpkg-deb, GNU readelf, libpng-dev, derlenmiş GLib şemaları, Fontconfig ile Brave'in x86_64 kitaplıklarını gerektirir. `REAOS_TOOLCHAIN` altında `usr/include/libpng16` varsa bu başlıklar kullanılabilir.
2. [Brave'in amd64 paket dizinindeki](https://brave-browser-apt-release.s3.brave.com/dists/stable/main/binary-amd64/Packages) [1.101.68 .deb dosyasını](https://brave-browser-apt-release.s3.brave.com/pool/main/b/brave-browser/brave-browser_1.101.68_amd64.deb) indirin. Paketi ana makineye kurmayın. Aşağıdaki komutta yerel dosyanın yolunu kullanın.
3. Proje kökünden normal kullanıcı olarak çalıştırın.

```bash
bash scripts/live-check.sh --brave /path/to/brave-browser_1.101.68_amd64.deb
```

[İmaj hazırlayıcı](../scripts/brave-image.py) yalnızca SHA-256 değeri `b42cd44a50005c4bae9779ce6376051336722da3de0672fb5260d9c472a0cb25` olan paketi kabul eder. Bu değer HTTPS üzerinden alınan paket diziniyle karşılaştırıldı. Ayrı bir dağıtıcı imzası denetlenmedi. Betik dosyayı ağsız bir Bubblewrap ortamında açar, ELF bağımlılıklarını çalıştırmadan okur ve yeni bir ext2 dosyası oluşturur. Kurulum betikleri çalıştırılmaz. Brave ve çalışma zamanı kitaplıkları Git deposuna eklenmez.

## Görüntü ve girdi yolu

- Masaüstü [Wayland sunucusunu](../userspace/desktop/wayland.c) açar. Yalnız bu deneme imajında yedinci uygulama [Brave istemcisidir](../userspace/linux/brave-check.c). Kullanıcı kimliği 1000'dir. Yetki artışı kapalıdır.
- İstemci gerçek Brave ELF dosyasını önce `--version`, ardından `--headless` ile başlatır. Tarayıcının korumalı alanını kapatan bir seçenek kullanılmaz. Bu test korumalı alanın güvenlik denetimi değildir.
- Chrome DevTools Protocol (CDP) yalnızca sanal makine içindeki iki özel borudan çalışır. Ağda hata ayıklama portu açılmaz. Brave [yerel sayfayı](../userspace/linux/brave.html) 656 × 445 pikselde oluşturur. İstemci PNG karelerini çözer, Wayland paylaşımlı bellek tamponuna yazar ve tıklamaları sayfaya iletir.
- [QEMU testi](../tests/desktop_boot.py) tarayıcının sürümünü, sayfanın ürettiği metni, tıklama sonrasında düğme renginin değişmesini, sıfırlamayı ve sıfır çıkış kodunu kontrol eder. `out/live-*/bios-brave-*/` dizininde seri günlük ve ham PPM ekran görüntüleri bulunur.

## Açık işler

Bu istemci tek bir yerel sayfayı açar. Kareler açılışta ve tıklamadan sonra yenilenir. Tarayıcının kendi Wayland arayüzü, sekmeler, adres çubuğu, sürekli kare akışı, tam klavye, ses, GPU ve HTTPS gezintisi henüz doğrulanmadı. D-Bus bulunmadığı için günlükte masaüstü hizmetlerine bağlantı hataları görülebilir. Sonraki hedefler doğrudan Wayland bağlantısı, birden çok pencere, klavye düzeni, odak ve pano desteğidir.

## Önceki paket incelemesi

Aşağıdaki tablo [v1.101.68](https://github.com/brave/brave-browser/releases/tag/v1.101.68) için önceki ZIP ve APK başlık incelemesine aittir. Linux'taki çalışma testi yukarıdaki .deb dosyasıyla yapıldı. Diğer üç platform henüz çalıştırılmadı.

| Platform | Paket | Gözlem | İlk çalışma testi |
|---|---|---|---|
| Linux | brave-browser-1.101.68-linux-amd64.zip | brave ELF64 x86_64, chrome-sandbox ve chrome_crashpad_handler | Mevcut ELF yükleyicisiyle dinamik bağlantıyı, süreç ayrımını ve görüntü sunucusunu ayrı sına. |
| Windows | brave-v1.101.68-win32-x64.zip | brave.exe PE32+ AMD64, ayrıca chrome.dll | PE yükleme, içe aktarılan işlevleri çözme ve pencere olayları için küçük bir uygulama çalıştır. |
| macOS | brave-v1.101.68-darwin-x64.zip | Brave Browser.app içinde x86_64 Mach-O, Framework ve yardımcı süreçler | Mach-O yükleme ve dinamik kütüphane çağrılarını ayrı sına. |
| Android | BraveMonox64.apk | classes.dex 039 ve lib/x86_64/libchrome.so ELF64 | DEX ve yerel kütüphane arasında çağrı yapan bir APK ile başla. |

x86_64 dosyalarının bulunması işletim sistemi hizmetlerinin sağlandığı anlamına gelmez. Mevcut testler paylaşılan bellek ve sınırlı Linux uyumluluğunu kapsar. v1.0 için dört sürümün de güvenlik açıkken çift tıklamayla başlaması, HTTPS, indirme, yer imi, yeniden başlatma, sesli video ve bir saat çok sekmeli kullanım testlerini geçmesi gerekir.
