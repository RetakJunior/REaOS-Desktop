# REaOS Ev diski

REaOS 0.0.4 normal masaüstü, sistemi ISO'dan açar. Belgeler ve kişisel ayarlar için bağımsız bir 128 MiB sanal disk kullanır. İlk açılışta dosya sistemi ve günlüğü için ayrılan alan sonrasında yaklaşık 103 MiB boş yer kalır. Sistem dizinleri ve `/tmp` yeniden başlatıldığında sıfırlanır.

## Başlatma

Linux x86_64 üzerinde [derleme gereksinimlerini](BUILDING.md) hazırlayın. Depo kökünde bir kez `bash scripts/live-check.sh` çalıştırın. Ardından masaüstünü şu komutla açın.

```bash
python3 scripts/run-desktop.py
```

[Başlatıcı](../scripts/run-desktop.py) başarılı testten geçmiş son derlemeyi seçer. İlk açılışta boş şablondan `out/REaOS-home.img` oluşturur. Sonraki açılışlar ve yeni sürümler aynı kişisel dosyayı kullanır. Bu dosya Git kapsamı dışındadır. Bir oturum açıkken ikincisini başlatmayın. Başlatıcı aynı dosyada eşzamanlı kullanımı kilitle önler.

Görev çubuğunda **Kalıcı disk** yazısını kontrol edin. Üzerine tıklayınca güncel toplam ve boş alanı görürsünüz. **Diske yaz** düğmesi açık notu kaydeder ve bekleyen yazmaları tamamlar. Normal çıkış için çiçek menüsünden **Kapat** seçeneğini onaylayın. QEMU penceresini doğrudan kapatmak güç kesintisi gibi davranır.

![REaOS Ev diskinde boş alan](results/volume.png)

| Konum | Saklanan içerik |
|---|---|
| `out/REaOS-home.img` | Ana makinedeki kişisel Ev diski. Bunu yedekleyin. |
| `out/live-*/REaOS-home.img` | Derlemenin başlangıç şablonu. Kişisel dosyalarınız burada tutulmaz. |
| `/root` | REaOS içindeki Ev klasörü. İlk not `Not.txt` olarak kaydedilir. |
| `/root/.reaos-desktop` | Arka plan tercihi, simge görünürlüğü ve klavye düzeni. |
| `/tmp` | Yalnızca açık oturum sırasında kullanılacak dosyalar. |

## Verileri koruma

REaOS kapalıyken kişisel imajı proje dışındaki yedek konumunuza kopyalayın. Özellikle `out` dizinini temizlemeden veya depoyu yeniden klonlamadan önce bu adımı uygulayın. Geri dönerken mevcut dosyayı ayrı bir adla koruyun ve yedeği normal bir dosya olarak `out/REaOS-home.img` konumuna kopyalayın. İmaj şifreli değildir. Önemli verilerin tek kopyasını deneysel bir işletim sisteminde saklamayın.

**Geçici oturum** yazıyorsa o oturumda kayıtlar kapanıştan sonra korunmaz. ISO tek başına kullanıldığında bu beklenen davranıştır. Disk tanınmazsa başlatıcı işlemi durdurabilir. Konuk tanımadığı diski biçimlendirmez. Depolama yolunu kişisel imajı kullanmadan sınamak için `python3 scripts/run-desktop.py --check` çalıştırın. Bu kontrol SDL'nin sanal görüntü sürücüsüyle ayrı bir imaj kopyası açar.

## Uygulama ayrıntıları

- [İmaj üretimi](../scripts/create-home.py) ayrı bir çalışma dizininde yeni bir normal dosya oluşturur. Herhangi bir fiziksel aygıt veya mevcut profil biçimlendirme hedefi olarak verilmez.
- QEMU, TCG ile çalışır. Konuğa salt okunur DVD ve tek bir VirtIO diski sunulur. Yerel grafik oturumunun görüntü soketi yalnızca pencereyi açan QEMU sürecine sağlanır. Ağ kartı, paylaşılan klasör, fiziksel blok aygıtı ve USB aktarımı yoktur.
- [VirtIO sürücüsü](../drivers/block/virtio_blk.c) sürücü kimliğini okur ve desteklenen ortamlarda önbellek boşaltma komutu gönderir. Canlı açılışta `reaos.safe` ve `reaos.disk.rw=serial:REAOS-HOME-V1` kullanılır. [Init](../userspace/live_home.h), `/dev/vda` kimliğini, kapasiteyi, yazma iznini, imaj işaretini, ext3 günlüğünü ve `REAOS_HOME_V1` etiketini kontrol eder. Bunlar yanlış disk seçimini önlemeye yöneliktir. Yalnızca kendi ürettiğiniz imajları kullanın.
- Ev diski `nosuid,nodev,noexec,noatime` seçenekleriyle bağlanır. [Masaüstü](../userspace/desktop/storage.c) not ve ayar değişikliklerini önce aynı dizindeki geçici dosyaya yazar. Kalıcı kayıt sırasında dosyayı eşitler, ardından hedefi yeniden adlandırma işlemiyle değiştirip dosya sisteminin yazma sonucunu kontrol eder.
