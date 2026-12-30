# REaOS 0.0.4 üzerinde Brave ve Linux uygulamaları

[Brave'in Linux amd64 paketi](https://brave-browser-apt-release.s3.brave.com/pool/main/b/brave-browser/brave-browser_1.101.68_amd64.deb) REaOS çekirdeğinde, X.Org üzerinde kendi sekmeleri ve adres çubuğuyla çalışır. Aynı oturumda XTerm, Bash, Xfe ve diğer masaüstü uygulamalarını kullanabilirsiniz.

![QEMU'da Brave ile açılan 786143.jpg](results/brave.png)

## İlk açılış

[Derleme gereksinimlerini](BUILDING.md) hazırlayın. Proje ana dizininde normal kullanıcı olarak çalıştırın.

```bash
python3 scripts/linux-apps.py --download
bash scripts/live-check.sh --linux
python3 scripts/run-desktop.py --linux
```

- Yerel araç zinciriniz `out/toolchain` içindeyse ikinci satırı `REAOS_TOOLCHAIN="$PWD/out/toolchain" bash scripts/live-check.sh --linux` olarak çalıştırın. Doğrulanmış imaj mevcutsa yalnızca son satır gerekir. `--brave` eski komutlarla uyumluluk için `--linux` ile aynı oturumu açar.
- XTerm kendiliğinden açılır. Bash içinde `id` ve `ls /usr/bin` komutlarını deneyin. F1 ile menüyü açın. **Dosyalar → Uygulamalar** içinde çalıştırılabilir dosyalara bağlantılar bulunur. `l3afpad` kısayoluna çift tıklamak metin düzenleyicisini açar. Xfe betiklerde ek onay isteyebilir.
- Görev çubuğundaki **Brave** düğmesine tıklayın. Yazılım öykünmesinde ilk açılış bir dakika veya daha uzun sürebilir. Tarayıcı `786143.jpg` dosyasını açar. Ctrl+L ile `brave://version` yazıp Enter'a basın. [Sürüm ekranına bakın](results/brave-version.png).
- **REaOS → Kapat** veya F12 sanal makineyi kapatır. Bu kipte `/home/reaos` ve `/tmp/browser/profile` geçicidir. Standart masaüstü ve kalıcı Ev diski için `python3 scripts/run-desktop.py` kullanın.

## Paketler ve çalışma ortamı

[Hazırlama betiği](../scripts/linux-apps.py) Ubuntu arşivinden [sabitlenmiş paketleri](../scripts/linux-packages.json) ve Brave'in kendi deposundan 1.101.68 sürümünü indirir. Önceden var olan dosyanın özeti tutmazsa dosyayı korur ve durur. Brave'in SHA-256 değeri `b42cd44a50005c4bae9779ce6376051336722da3de0672fb5260d9c472a0cb25` olarak [paket diziniyle](https://brave-browser-apt-release.s3.brave.com/dists/stable/main/binary-amd64/Packages) karşılaştırıldı. Betik ayrıca dağıtıcı imzası doğrulamaz.

Derleme ağsız Bubblewrap ortamında paketleri tekrar denetler ve `dpkg-deb -x` ile açar. Paketin kurulum betikleri çalışmaz. [ELF bağımlılıkları](../scripts/linux_elf.py) `readelf` ile özyinelemeli bulunur. Kitaplıkların bir bölümü derleme ortamının `/usr` dizininden alınır. GTK için Ubuntu LTS GdkPixbuf, SVG yükleyicisi, simgeler ve MIME verileri eklenir. [Brave imajı](../scripts/brave-image.py) tarayıcıyı ve bağımlılıklarını 640 MiB salt okunur bir ext2 dosyasında tutar. İndirilen paketler, uygulama ikilileri ve sanal diskler Git deposuna girmez. Üçüncü taraf paketler kendi lisanslarına tabidir.

[REaOS masaüstü](../userspace/desktop.c) konuk içinde [X.Org oturumunu](../userspace/linux/xsession.c) başlatır. Xvfb ekranı paylaşımlı XWD dosyasından okunur. REaOS görüntüyü kendi framebuffer'ına aktarır, fare ve klavye olaylarını XTEST üzerinden iletir. [JWM](../userspace/linux/jwm.xml) pencereleri yönetir. Uygulamaların ELF yükleyicisi ve sistem çağrıları aynı REaOS çekirdeğini kullanır. Linux kimliği [ilgili süreç ağacıyla](../userspace/linux/launch.h) sınırlıdır. UID ve GID 1000'dir, yeni yetki kazanımı kapalıdır. Brave'in korumalı alanını kapatan bir seçenek verilmez. Bu çalışmada korumalı alanın güvenlik denetimi yapılmadı.

## Yeni bir uygulama ekleme

1. [Paket listesine](../scripts/linux-packages.json) güvenilir Ubuntu amd64 arşivindeki göreli paket yolunu, doğrulanmış `sha256` özetini ve paketin `usr/share/applications` altındaki `desktop` dosya adını ekleyin. L3afpad, LXTask ve GPicView bu yolu kullanır.
2. Hazırlama ve derleme komutlarını yeniden çalıştırın. Basit `Type=Application` girdilerinde `Exec` alanı tek bir program adı veya `/usr/bin` altında tam yol olabilir. İsteğe bağlı `%f`, `%F`, `%u` ve `%U` alanları dosyasız başlatmada atılır. Komut kabuğu ifadeleri ve ek seçenekler kabul edilmez.
3. Derleyici ELF64 x86_64 ikilisini, aynı adla eşleşen paylaşım dizinini ve kitaplıklarını ekler. JWM menüsü ve Xfe kısayolu otomatik oluşur. Yeni programı sanal makinede ayrıca açın ve temel işlemlerini sınayın. Yalnızca paketin eklenmesi çalıştığını kanıtlamaz.

Çok parçalı paketler, ek hizmetler, eklentiler, başka dizinlerdeki kaynaklar ve kurulum betiklerine bağımlı programlar ek uyarlama gerektirebilir. Genel amaçlı bir APT kurulumu yapılmaz.

## Sınırlar

Testte QEMU TCG, iki sanal işlemci, 3 GiB RAM ve standart VGA kullanılır. Ağ kartı, fiziksel disk, kişisel Ev imajı, ortak klasör ve ses aygıtı bağlanmaz. GPU hızlandırması kapalıdır. D-Bus ve UPower bulunmadığından günlükte bağlantı hataları görülebilir. Klavye aktarımı temel ASCII, gezinme tuşları ve bazı kısayolları kapsar. Tam uluslararası klavye, pano, HTTPS, akış medyası, günlük kullanım ve uzun süreli kararlılık henüz doğrulanmadı.

## Önceki paket incelemesi

Aşağıdaki tablo [v1.101.68](https://github.com/brave/brave-browser/releases/tag/v1.101.68) için önceki ZIP ve APK başlık incelemesine aittir. Linux'taki çalışma testi yukarıdaki .deb dosyasıyla yapıldı. Diğer üç platform henüz çalıştırılmadı.

| Platform | Paket | Gözlem | İlk çalışma testi |
|---|---|---|---|
| Linux | brave-browser-1.101.68-linux-amd64.zip | brave ELF64 x86_64, chrome-sandbox ve chrome_crashpad_handler | Mevcut ELF yükleyicisiyle dinamik bağlantıyı, süreç ayrımını ve görüntü sunucusunu ayrı sına. |
| Windows | brave-v1.101.68-win32-x64.zip | brave.exe PE32+ AMD64, ayrıca chrome.dll | PE yükleme, içe aktarılan işlevleri çözme ve pencere olayları için küçük bir uygulama çalıştır. |
| macOS | brave-v1.101.68-darwin-x64.zip | Brave Browser.app içinde x86_64 Mach-O, Framework ve yardımcı süreçler | Mach-O yükleme ve dinamik kütüphane çağrılarını ayrı sına. |
| Android | BraveMonox64.apk | classes.dex 039 ve lib/x86_64/libchrome.so ELF64 | DEX ve yerel kütüphane arasında çağrı yapan bir APK ile başla. |

x86_64 dosyalarının bulunması işletim sistemi hizmetlerinin sağlandığı anlamına gelmez. Mevcut testler paylaşılan bellek ve sınırlı Linux uyumluluğunu kapsar. v1.0 için dört sürümün de güvenlik açıkken çift tıklamayla başlaması, HTTPS, indirme, yer imi, yeniden başlatma, sesli video ve bir saat çok sekmeli kullanım testlerini geçmesi gerekir.
