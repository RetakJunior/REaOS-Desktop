# REaOS Desktop

**v0.0.1 geliştirme sürümü** · Rust, x86_64, VirtualBox

REaOS kendi BIOS ve UEFI yükleyicileriyle açılan deneysel bir işletim sistemidir. Çekirdek, pencere yöneticisi, uygulama çalışanları ve kurucu bu depoda geliştirilir.

![REaOS deneme ve kurulum menüsü](docs/results/menu.png)

## Linux üzerinde başlatma

Yalnızca VirtualBox kullanın. ISO’yu fiziksel diske veya USB’ye yazmayın. Ana bilgisayar klasörlerini, fiziksel diskleri ve USB cihazlarını makineye bağlamayın. Derleme ve denemeler yalnızca ayrılmış sanal makinelerde yapılır.

Hazır paketi yeni bir klasöre açın. Kaynak depodan başlıyorsanız önce [derleme yönergesini](docs/BUILD.md) izleyin. Çalışan bir VirtualBox kurulumu, Bash ve Python 3 gerekir.

| Amaç | Komut |
|---|---|
| BIOS oturumunu aç | `bash REaOS.sh bios` |
| Ayrı UEFI oturumunu aç | `bash REaOS.sh efi` |
| Kurulumdan sonra DVD’yi çıkar ve diskten aç | `bash REaOS.sh bios installed` |
| ISO’yu tekrar tak | `bash REaOS.sh bios live` |

UEFI için son iki komutta da bios yerine efi yazın. Başlatıcıyı yalnızca ilgili makine kapalıyken çalıştırın. Başlatıcı yeni Desktop profilleri oluşturur. Geliştirme sırasında kullanılan Lab ve Check makinelerini kullanmaz. Sanal disklerin konumları sabit olduğundan ilk çalıştırmadan sonra klasörü taşımayın.

**Dene** için 1 veya Enter, **Kur** için 2 kullanın. Kurulum ekranında K işlemi başlatır. Kurulum tamamlandığında VirtualBox penceresinden makineyi kapatıp installed seçeneğiyle başlatın. Aynı profilin deneme ve kurulum oturumları notları ve ayarları paylaşır. BIOS ve UEFI profillerinin diskleri ayrıdır.

## Masaüstü

| Tuş | Uygulama | Kullanım |
|---|---|---|
| F1 | Terminal | help, pwd, ls, cd belgeler, cd /, cat not.txt, clear |
| F2 | Hesap Makinesi | İki tam sayı ve bir işlem girin. Enter hesaplar, C temizler. |
| F3 | Not Defteri | Ctrl+S kaydeder. En fazla 512 bayt, tek not. |
| F4 | Dosyalar | Enter notu açar, Y klasör oluşturur, R notun adını değiştirir. |
| F5 | Ayarlar | 1, 2 veya 3 ile masaüstü rengini kaydedin. |
| F6 | Görev Yöneticisi | 1–6 ile ilgili uygulamayı kapatın. |

Esc etkin pencereyi kapatır. Klavye Türkçe Q düzenindedir. İlk sürümde uzun notların görünen kısmı pencere boyutuyla sınırlıdır.

[Doğrulama sonuçları ve eksikler](docs/VALIDATION.md) · [Teknik ayrıntılar](docs/BUILD.md)
