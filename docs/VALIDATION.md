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

Her iki başlatıcı da `--check` ile görünmez SDL ekranında sınandı. Normal oturumda boş bir Ev kopyası ve Brave oturumunda salt okunur test imajı kullanıldı.

## Brave Linux, ayrı BIOS denemesi

Aynı REaOS çekirdeği 3 GiB RAM ile başlatıldı. [Brave 1.101.68](BRAVE.md) paketi ve 80 kitaplık 640 MiB salt okunur VirtIO imajından okundu. Test ISO'sunun SHA-256 değeri `4ed22d106702b4b2102a9804ab9c4b9e8953bc2e72799d5c8a8736dea156d502`. Kişisel Ev diski bağlanmadı.

| Gözlem | Sonuç |
|---|---|
| UID 1000 altında sürüm sorgusu | `Brave Browser 159.1.101.68 unknown`, çıkış 0 |
| CDP bağlantısı | Chromium 159.0.8154.113, özel boru |
| Çift tıklama, yerel HTML ve ilk kare | 656 × 445, PNG, 20.958 bayt |
| QEMU fare tıklamasıyla JavaScript ve ikinci kare | 6 × 7 = 42, düğme rengi #62eac8 |
| Sıfırlama | 6 × 7 = ?, düğme rengi #ffbd83 |
| Pencereyi kapatma ve sistemden çıkış | Brave çıkış kodu 0, QEMU kapandı |

İki tıklamanın ardından 656 × 445 pikselin tamamı başlangıç karesiyle eşleşti. Deneme imajı hazırlayıcısına farklı bir paket verildiğinde SHA-256 kontrolü dosyayı açmadan reddetti.

D-Bus hizmeti bulunamadı. Chromium sayfanın ilk çizim süreleriyle ilgili tutarsızlık bildirdi. Bu test hız ölçümü için kullanılmamalıdır. Tarayıcının yerel arayüzü, sürekli video ve çevrimiçi gezinme kapsam dışındadır.

## Görüntüler ve kayıtlar

[Brave](results/brave.png) · [Piksel Atölyesi](results/pixels.png) · [Masaüstü](results/desktop.png) · [Menü](results/launcher.png) · [Depolama](results/volume.png) · [Dosyalar](results/files.png) · [Not Defteri](results/welcome.png) · [Terminal](results/terminal.png) · [Sistem](results/system.png) · [Süreçler](results/processes.png) · [Konsol](results/console.png) · [Kapatma](results/power.png) · [İkinci açılışta okunan notlar](results/readback.png)

Normal derlemenin ISO SHA-256 değeri `318ddfd66f2387b8c9f36a7d9a054f5db8794feb5646c34ed008aa746076cae2`. Zaman damgaları ve dosya sistemi kimlikleri her derlemede değişebilir. `bash scripts/live-check.sh` her çalıştırmada yeni bir dizinde SHA256SUMS dosyası, PPM ekran görüntüleri ve seri günlükler üretir.

Bu doğrulama normal kapanışı kapsar. Ani güç kesintisi, gerçek donanım, VirtualBox, ağ ve Brave'in Windows, macOS ve Android sürümleri sınanmadı.
