# REaOS Desktop 0.0.3 doğrulaması

[Kaynak tabanı](https://github.com/RasifoX/ranix/tree/b0e0d1de55d52700e36ef1e9cfa2336eb9b373cc) üzerinde geliştirilen [d80055b3](https://github.com/RetakJunior/REaOS-Desktop/commit/d80055b3) sürümü derlendi. [Otomatik test](../tests/desktop_boot.py) her açılış biçimi için ayrı bir sanal disk kopyası kullanır. Birinci QEMU süreci tamamen kapandıktan sonra ikinci süreç aynı kopyayla başlar. RAM veya VM anlık görüntüsü aktarılmaz.

## Ortam

QEMU 10.2.1 TCG, x86_64, iki sanal işlemci, 1 GiB RAM, standart VGA, IDE DVD, SeaBIOS ve OVMF 4M. Yazılabilir imaj 128 MiB, ham biçim, ext3 ve VirtIO PCI. Ana makinenin fiziksel diskleri, ağ, USB ve paylaşımlı klasörler konuğa bağlanmadı. Derlemede mevcut çekirdekten 28 uyarı çıktı.

| Deneme | BIOS | UEFI |
|---|---|---|
| GRUB, C çekirdeği, init, masaüstü, 1280 × 800 × 32 | Geçti | Geçti |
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

Başlatıcının SDL görüntü yolu geçici kopyalarla, hem görünmez ekran hem yalıtılmış X11 ekranı (Xvfb) kullanılarak sınandı. Profil oluşturma, aynı dosyayı tekrar kullanma, ikinci oturumu kilitleme ve simgesel bağlantıyı reddetme davranışları ayrıca geçici dosyalarla kontrol edildi. Kullanıcının gerçek grafik oturumu ve kişisel diski testlere dahil edilmedi.

## Görüntüler ve kayıtlar

[Masaüstü](results/desktop.png) · [Menü](results/launcher.png) · [Depolama](results/volume.png) · [Dosyalar](results/files.png) · [Not Defteri](results/welcome.png) · [Terminal](results/terminal.png) · [Sistem](results/system.png) · [Süreçler](results/processes.png) · [Konsol](results/console.png) · [Kapatma](results/power.png) · [İkinci açılışta okunan notlar](results/readback.png)

Bu derlemenin ISO SHA-256 değeri `e20cb86df7f7c055f3fb4e8926caeaec98ccc65cc886ebd6b214f8bc2804a09f`. Zaman damgaları ve dosya sistemi kimlikleri her derlemede değişebilir. `bash scripts/live-check.sh` her çalıştırmada yeni bir dizinde SHA256SUMS dosyası, PPM ekran görüntüleri ve seri günlükler üretir.

Bu doğrulama normal kapanışı kapsar. Ani güç kesintisi, gerçek donanım, Wayland, VirtualBox, ağ ve dört Brave sürümü sınanmadı.
