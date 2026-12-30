# REaOS Desktop

**v0.0.4 · x86_64 · Deneysel canlı sistem**

REaOS, sağlanan [Ranix C çekirdeğinin](https://github.com/RasifoX/ranix/tree/b0e0d1de55d52700e36ef1e9cfa2336eb9b373cc) geliştirilmiş bir türevidir. Ana sistem doğrudan bu ağacın çekirdeğini, sürücülerini, ELF yükleyicisini, init sürecini ve kabuğunu kullanır. Eski [Rust prototipi](archive/rust-desktop/) yalnızca arşivde tutulur.

[v0.0.4 sürümünü indir](https://github.com/RetakJunior/REaOS-Desktop/releases/tag/v0.0.4) · QEMU için ISO ve `brave.img.zst` birlikte gereklidir. İlk açılış komutu sürüm sayfasındadır.

## Linux uygulamalarını açma

**Brave, XTerm, Xfe, L3afpad, GPicView, LXTask, XEdit ve XCalc** aynı REaOS oturumunda kendi pencerelerinde açılır. X.Org ve JWM konukta çalışır. Uygulamaların dağıtım paketleri yerel olarak hazırlanır.

![Brave Linux penceresinde REaOS duvar kâğıdı, QEMU](docs/results/brave.png)

Doğrulanmış Linux imajı varsa proje kökünde çalıştırın.

```bash
python3 scripts/run-desktop.py --linux
```

XTerm ve Bash kendiliğinden açılır. Alt çubuktan **Brave** seçin. İlk açılış yazılım öykünmesinde zaman alabilir. Ctrl+L ile `brave://version` adresine gidin. **Dosyalar → Uygulamalar** klasöründe `l3afpad` kısayoluna çift tıklayarak metin düzenleyicisini açın. F1 uygulama menüsünü açar. F12 sanal makineyi kapatır.

Bu kip 3 GiB RAM kullanır. Ağ kartı ve kişisel Ev diski bağlı değildir. Dosyalar ve tarayıcı profili kapanışta silinir. İlk derleme için [paketleri hazırlama ve test](docs/BRAVE.md) adımlarını izleyin.

[Brave sürümü](docs/results/brave-version.png) · [XTerm](docs/results/xterm.png) · [Xfe](docs/results/xfe.png) · [Test sonuçları](docs/VALIDATION.md)

## Kalıcı masaüstünü açma

![REaOS 0.0.4 masaüstü, QEMU ekran görüntüsü](docs/results/desktop.png)

Daha önce doğrulanmış bir v0.0.4 derlemesi varsa proje kökünde şu komutu çalıştırın.

```bash
python3 scripts/run-desktop.py
```

İlk derleme için [gereksinimleri](docs/BUILDING.md) hazırlayıp `bash scripts/live-check.sh` çalıştırın. Başlatıcı, doğrulanan son ISO'yu ve ayrı bir **128 MiB sanal Ev diski** kullanır. İlk açılışta kişisel diski `out/REaOS-home.img` olarak oluşturur. Yeni derlemelerde aynı dosyayı kullanır. Yedek alırken REaOS'u önce Harıbülbül menüsünden **Kapat** ile kapatın.

- Görev çubuğunda **Kalıcı disk** görünüyorsa Ev klasöründeki notlar ve klasörler, arka plan, simge görünürlüğü ve klavye düzeni korunur. Göstergeye tıklayarak boş alanı görebilirsiniz.
- Yalnızca ISO'yu açarsanız **Geçici oturum** başlar. Bu durumda kapanışta tüm değişiklikler kaybolur. `/tmp` her iki durumda da geçicidir.

Başlatıcı iki sanal işlemci, 1 GiB RAM ve standart VGA ile QEMU kullanır. Konuğa fiziksel disk, USB, ağ veya ana makine klasörü bağlamayın. [Depolama ve yedekleme](docs/STORAGE.md)

Uygulama açmak için soldaki simgeye çift tıklayın veya görev çubuğundaki simgeye bir kez tıklayın. Sol alttaki Harıbülbül düğmesi uygulama menüsünü açar. Masaüstüne sağ tıklayıp **Kişiselleştir** ile duvar kâğıdını ve klavye düzenini değiştirebilirsiniz.

| Uygulama | Deneyin |
|---|---|
| Dosyalar | F2 ile ad değiştirin. Bir metni Ctrl+C ve Ctrl+V ile başka bir klasöre kopyalayın. |
| Terminal | `uname -a`, `ls /bin`, `cat /etc/os-release` ve `help` komutlarını çalıştırın. |
| Not Defteri | Bir not yazın ve Ctrl+S ile kaydedin. Terminalde `cat /root/Not.txt` ile okuyun. |
| Hesap Makinesi | Dört işlemi tuşlarla veya fareyle yapın. |
| Ayarlar | Fotoğrafı, arka plan rengini, kısayolları ve Türkçe Q veya ABD düzenini seçin. |
| Sistem | Çekirdek sürümünü, ekranı, bellek durumunu ve çalışan süreçleri inceleyin. |
| Piksel Atölyesi | Ayrı bir Linux uygulamasında renk seçin, sürükleyerek çizin ve Z ile geri alın. Çizim geçicidir. |

[Kullanım ve kısayollar](docs/DESKTOP.md) · [Gerçek VM ekranları ve test kapsamı](docs/VALIDATION.md)

## Derleme ve test

Linux üzerinde `bash scripts/live-check.sh` çevrimdışı derlemeyi ve BIOS ile UEFI açılış testlerini ayrı Bubblewrap ortamlarında çalıştırır. ISO, boş Ev imajı, ELF, SHA-256 listesi, ekran görüntüleri ve seri günlükler yeni bir `out/live-*` dizinine yazılır. [Gereksinimler ve komutlar](docs/BUILDING.md)

[Çekirdek](kernel/main.c), [açılış](kernel/tty/splash.c), [init](userspace/init.c), [masaüstü](userspace/desktop.c), [pencere yöneticisi](userspace/desktop/windows.c) ve [kabuk](userspace/sh.c) aynı kaynak ağacında bulunur. Harıbülbül ve ilk duvar kâğıdı için [görsel kaynaklarına](branding/BRAND.md) bakın.

Windows, Linux, macOS ve Android uygulamalarını kendi uyumluluk katmanlarımız üzerinden açmayı hedefliyoruz. Bu sürümde yerleşik araçlar, canlı imajdaki ELF programları ve sınırlı dosya ilişkilendirmeleri çalışır. Linux kipinde belirli x86_64 paketlerini doğruladık. Diğer uygulamaların sistem hizmetleri ve kitaplık ihtiyaçları değişebilir. Windows, macOS ve Android sürümleri henüz çalıştırılmadı. [Brave incelemesi](docs/BRAVE.md)

## Kaynak ve lisans

Copyright (c) 2026 RasifoX. EUPL-1.2. Aralık 2026'da REaOS için sistem kimliği, dosya ve komut adları, açılış amblemi, kabuk, masaüstü ve canlı imaj derlemesi değiştirildi. Bu sürüm bağımsız bir türevdir. [Lisans](LICENSE) · [Atıflar](NOTICE) · [Özgün kaynak lisans notları](LICENSING.md)
