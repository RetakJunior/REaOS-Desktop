# REaOS Desktop 0.0.4 doğrulaması

[Kaynak tabanı](https://github.com/RasifoX/ranix/tree/b0e0d1de55d52700e36ef1e9cfa2336eb9b373cc) üzerinde geliştirilen [f2b70c86](https://github.com/RetakJunior/REaOS-Desktop/commit/f2b70c86) sürümü derlendi. [Otomatik test](../tests/desktop_boot.py) her açılış biçimi için ayrı bir sanal disk kopyası kullanır. Birinci QEMU süreci tamamen kapandıktan sonra ikinci süreç aynı kopyayla başlar. RAM veya VM anlık görüntüsü aktarılmaz.

İlk toplu test süreci BIOS denemelerini tamamladıktan sonra UEFI aşamasında sonlandı. Çıktıların SHA-256 değerleri kontrol edildi ve aynı ISO ile UEFI denemeleri baştan çalıştırıldı. Disksiz oturum ve iki reddetme testi bu ikinci gruba dahildir.

## Ortam

QEMU 10.2.1 TCG, x86_64, iki sanal işlemci, 1 GiB RAM, standart VGA, IDE DVD, SeaBIOS ve OVMF 4M. Yazılabilir imaj 128 MiB, ham biçim, ext3 ve VirtIO PCI. Ana makinenin fiziksel diskleri, ağ, USB ve paylaşımlı klasörler konuğa bağlanmadı. Derlemede mevcut çekirdekten 28 uyarı çıktı.

| Deneme | BIOS | UEFI |
|---|---|---|
| GRUB, C çekirdeği, init, masaüstü, 1280 × 800 × 32 | Geçti | Geçti |
| Piksel Atölyesi, glibc 2.43, UID 1000, Wayland üzerinde 656 × 445 kare | Geçti | Geçti |
| Fareyle temizleme ve sürükleyerek çizme, klavyeyle geri alma, piksel renklerinin ölçümü | Geçti | Geçti |
| 1276 × 703 piksele büyütme, eski boyuta dönme ve farklı süreçle yeniden açma | Geçti | Geçti |
| Çift tıklama, taşıma, boyutlandırma, büyütme, küçültme ve görev çubuğu | Geçti | Geçti |
| Klasör oluşturma, F2 ile yeniden adlandırma, Ctrl+C ve Ctrl+V ile metin kopyalama | Geçti | Geçti |
| Notu tekrar kaydetme ve iki ayrı notu konsoldan okuma | Geçti | Geçti |
| Pencereli terminal, uname, arama, hesap makinesi, sistem ve süreçler | Geçti | Geçti |
| Arka plan, simgeler, klavye, takvim ve depolama ekranı | Geçti | Geçti |
| test_mmapshared ve test_compatfs /tmp | Geçti | Geçti |
| Menüden onaylı kapanış ve aynı diskle ikinci açılış | Geçti | Geçti |
| İki not, alt klasördeki kopya, arka plan, gizli simgeler ve Türkçe Q düzenini yeniden okuma | Geçti | Geçti |
| İkinci kapanışta salt okunur e2fsck -fn, beş denetim aşaması | Geçti | Geçti |

BIOS'ta üç ek senaryo çalıştırıldı. Disksiz, farklı seri numaralı ve geçersiz imaj işaretli açılışlar RAM oturumuna düştü. Her birinde bir not kaydedildi. Reddedilen iki imajın ve boş şablonun SHA-256 değerleri deneme öncesi ve sonrasında aynı kaldı.

Standart başlatıcı, `--check` ile geçici bir Ev diski kopyası ve görünmez SDL ekranında sınandı.

## Hazır Linux uygulamaları, ayrı BIOS oturumu

[554eb709](https://github.com/RetakJunior/REaOS-Desktop/commit/554eb709) sürümünün REaOS çekirdeği ile [2d3d25bb](https://github.com/RetakJunior/REaOS-Desktop/commit/2d3d25bb) kullanıcı alanı birlikte sınandı. İki revizyon arasında yalnızca Linux uygulama paketleyicisi ve X.Org oturumunun başlatılması değişti. Tam derleme kesilince önceki çekirdek ve Brave imajının sağlama toplamları yeniden kontrol edilerek masaüstü paketlendi. XTerm'deki çekirdek kimliği bu nedenle `554eb709` gösterir.

İlk oturum Xfe çift tıklama testini geçti ve Brave penceresi açıldıktan sonra kesildi. Tarayıcı kontrolü aynı ISO ve diskle ayrı bir QEMU açılışında tamamlandı. Son açılışta `init: poweroff` ardından `init: reboot` ve X sunucusu bağlantısının kapandığı kaydedildi. QEMU `-no-reboot` ile sıfır koduyla kapandı. Bu sonuç fiziksel güç kesmeyi doğrulamaz.

Sanal makinede 3 GiB RAM, standart VGA, iki sanal işlemci ve salt okunur 640 MiB VirtIO imajı kullanıldı. Brave ve 80 kitaplık bu imajdan okundu. Ağ kartı ve kişisel Ev diski bağlanmadı.

| Uygulama | Deneme |
|---|---|
| [XTerm ve Bash](results/xterm.png) | `uname -a` çıktısında REaOS 0.0.4, `id` çıktısında UID ve GID 1000, `ls /usr/bin` ile programlar görüldü. |
| [LXTask](results/lxtask.png) | Görev yöneticisi açıldı. CPU ve bellek göstergeleri göründü. Süreç listesinin doğruluğu sınanmadı. |
| [GPicView](results/gpicview.png) | `786143.jpg` yüklendi. |
| [XCalc](results/xcalc.png) ve [XEdit](results/xedit.png) | Panelden ayrı pencereler açıldı. XEdit'e klavyeyle metin gönderildi. |
| [Xfe](results/xfe.png) ve [L3afpad](results/l3afpad.png) | [Uygulamalar](results/shortcuts.png) klasöründeki `l3afpad` kısayoluna çift tıklandı. Editör açıldı ve Alt+F4 ile kapatılınca odak Xfe’ye döndü. |
| [Brave](results/brave.png) | X11 penceresinde sekme çubuğu ve yerel JPEG görüldü. |
| [Brave sürümü](results/brave-version.png) | Ctrl+L ile `brave://version` açıldı. Brave 1.101.68 ve Chromium 159.0.8154.113 okundu. |

[Test](../tests/desktop_boot.py) X11 pencere sınıflarını, QEMU ekranında terminal metninin rengini, fotoğraftaki mavi alanı ve adres çubuğu ile sürüm satırının piksel desenlerini kontrol eder. Font veya paket sürümü değişirse bu desenlerin yeni ekran görüntüsüyle karşılaştırılması gerekir. [Paket testleri](../tests/linux_packages.py) `python3 tests/linux_packages.py` ile çalışır. Katalog biçimini, basit başlatıcıları, yinelenen programları ve geçersiz girdilerin reddini sınar.

- ISO SHA-256 `6eda326ca0bcb08f35cf22b8ad8b394d85a2d717b95cf8e58f8d313f403db78c`
- REaOS ELF SHA-256 `6005be10153bd54d09b5a7bcb1c726a5e47d585defca65702ad100eb05fc8464`
- Brave diski SHA-256 `cc75dcc5a18c3c6d29c696c43e463d135654ac29892fed7c2e8a3eef70a2f4d0`

Günlükte bazı tema simgeleri, eksik D-Bus ve UPower hizmetleri hakkında uyarılar görülebilir. Bu deneme uygulamaların açılışını ve belirtilen işlemleri kapsar. Ağ, GPU, ses, medya oynatma, profili yeniden kullanma ve uzun süreli kararlılık bu kapsamın dışındadır.

## Görüntüler ve kayıtlar

[Brave](results/brave.png) · [Piksel Atölyesi](results/pixels.png) · [Masaüstü](results/desktop.png) · [Menü](results/launcher.png) · [Depolama](results/volume.png) · [Dosyalar](results/files.png) · [Not Defteri](results/welcome.png) · [Terminal](results/terminal.png) · [Sistem](results/system.png) · [Süreçler](results/processes.png) · [Konsol](results/console.png) · [Kapatma](results/power.png) · [İkinci açılışta okunan notlar](results/readback.png)

Normal derlemenin ISO SHA-256 değeri `318ddfd66f2387b8c9f36a7d9a054f5db8794feb5646c34ed008aa746076cae2`. Zaman damgaları ve dosya sistemi kimlikleri her derlemede değişebilir. `bash scripts/live-check.sh` her çalıştırmada yeni bir dizinde SHA256SUMS dosyası, PPM ekran görüntüleri ve seri günlükler üretir.

Bu doğrulama normal kapanışı kapsar. Ani güç kesintisi, gerçek donanım, VirtualBox, ağ ve Brave'in Windows, macOS ve Android sürümleri sınanmadı.
