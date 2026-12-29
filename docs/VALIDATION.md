# REaOS Desktop 0.0.2

Kaynak tabanı [Ranix b0e0d1de](https://github.com/RasifoX/ranix/tree/b0e0d1de55d52700e36ef1e9cfa2336eb9b373cc). [Masaüstü](../userspace/desktop.c) ve [test](../tests/desktop_boot.py) için kullanılan kaynak sürümü `9c73b710`. Derlemede görsel kaynakların açıklama dosyası üzerinde belge değişikliği olduğu için çekirdeğin sürüm satırında `+` bulunur.

## Deneme ortamı

QEMU 10.2.1 TCG, x86_64, iki sanal işlemci, 1 GiB RAM, standart VGA, IDE DVD, SeaBIOS ve OVMF 4M. Ağ kartı, USB aktarımı, konuk sabit diski ve paylaşılan klasör yok. Derleyici Clang ve LLD 21.1.8, musl 1.2.5 ve GRUB 2.14. Önceden var olan çekirdek ve sürücü uyarıları derleme günlüğünde kalır.

Aşağıdaki senaryo iki ayrı başlatmada klavye ve PS/2 fare olayları gönderir. Test pencere geçişlerini seri günlükten, bazı görüntüleri piksel verisinden, kayıtların içeriğini de konsoldan denetler.

| Deneme | BIOS | UEFI |
|---|---|---|
| GRUB, C çekirdeği, init, masaüstü ve duvar kâğıdı, 1280 × 800 × 32 | Geçti | Geçti |
| Çift tıklama, klasör oluşturma, başlangıç metnini açma | Geçti | Geçti |
| Taşıma, boyutlandırma, büyütme, küçültme, görev çubuğundan geri yükleme | Geçti | Geçti |
| İki farklı metni kaydetme ve konsoldan içeriklerini okuma | Geçti | Geçti |
| Programlar'da uname'i çift tıklama ve pencereli kabukta cat çalıştırma | Geçti | Geçti |
| Arama kutusundan hesap makinesini açma, işlem girme ve ekran yakalama | Geçti | Geçti |
| Sağ tık menüsü, arka plan ve Türkçe Q / ABD düzenleri | Geçti | Geçti |
| Sistem ve süreçler, konsola dönüş, masaüstünü yeniden açma, takvim | Geçti | Geçti |
| uname -a, os-release, test_mmapshared ve test_compatfs /tmp | Geçti | Geçti |

[Duvar kâğıdı ve görev çubuğu](results/desktop.png) · [Başlat](results/launcher.png) · [Dosyalar ve Not Defteri](results/welcome.png) · [Terminal](results/terminal.png) · [Sistem](results/system.png) · [Süreçler](results/processes.png) · [Konsol](results/console.png)

ISO'nun bu derlemedeki SHA-256 değeri `42abfb85757784d3595c91b1e57120559d4408f5115f0959b5fda7edde51286c`. İmajın zaman bilgileri derlemeler arasında değişebilir. `bash scripts/live-check.sh` her çalıştırmada yeni bir dizin ve ona ait SHA-256 listesini oluşturur. PPM ekran görüntüleri ve seri günlükler aynı dizindeki `bios-*` ve `uefi-*` alt klasörlerindedir.

Bu doğrulama yalnızca QEMU'daki canlı masaüstünü ve tabloda belirtilen denemeleri kapsar. VirtualBox, gerçek donanım, kalıcı disk, ağ, harici grafik uygulamaları ve Brave doğrulanmadı.
