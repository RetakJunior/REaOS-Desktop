# VirtualBox içinde derleme

Linux ana sistemde Bash, Python 3, Git, OpenSSH istemcisi, curl, mtools, tar, xz ve VirtualBox gerekir. VirtualBox sürücüsünün çalışıyor olması gerekir. Hiçbir adımı ana bilgisayarda yönetici olarak çalıştırmayın.

## Yeni geliştirme ortamı

1. Deponun kökünde `bash tools/builder.sh prepare` komutunu çalıştırın. Bu adım resmi Debian 13 generic amd64 imajını indirir, SHA-512 değerini doğrular, yerel bir SSH anahtarı ve yeni bir VDI oluşturur. Mevcut makinede tekrarlamayın.
2. `bash tools/builder.sh start` ile derleme makinesini açın. İlk açılışta cloud-init tamamlanana kadar bekleyin.
3. `bash tools/builder.sh setup` komutuyla paketleri Debian misafirine kurun. SSH, yalnızca 127.0.0.1 üzerindeki 22482 portunu kullanır. Ağ yalnızca derleme makinesinde gereklidir.
4. REaOS deneme makineleri kapalıyken `bash tools/builder.sh build` çalıştırın. Bu adım `out/` altındaki ISO, boş veri şablonu ve sağlama toplamlarını yeniler. Mevcut VDI dosyalarını değiştirmez.
5. `bash tools/builder.sh stop` ile Debian misafirini kapatın.

Sürüm için Rust 1.90.0, x86_64-unknown-none ve x86_64-unknown-uefi hedefleri kullanılır. Makefile önce kullanıcı uygulaması imajını, sonra çekirdeği oluşturur. NASM ile BIOS, Rust ile EFI uygulaması üretilir. xorriso iki El Torito girdisini aynı ISO’ya ekler. DejaVu yazı tipi lisansı ISO içinde FONT-LICENSE dosyasındadır.

## Depolama düzeni

VirtualBox IDE birincil ana aygıtı 32 MiB sistem VDI’sidir. İlk sektöründe laboratuvar işareti bulunur. Diğer sektörlerin tamamı kurulum öncesinde boş olmalıdır. Kurucu diskteki verileri silerek yeniden kurulum yapmaz. Yarım kalan kurulum için yeni bir laboratuvar profili gerekir.

İkinci aygıt 64 MiB FAT32 veri VDI’sidir. İlk açılışta `out/data.img` dosyasından oluşturulur. Bu şablon normal kullanımda güncellenmez. Kullanıcının gerçek notları ve ayarları ilgili makinenin `disk1.vdi` dosyasındadır. Sanal makinelerin bulunduğu `out/` dizinini temizlemeyin veya Git’e eklemeyin.

İkincil IDE ana aygıtı sanal DVD’dir. Kurucu CD’deki önyükleme kataloğunu okur, BIOS kodunu ve EFI bölümünü boş sistem diskine kopyalar, yazılan sektörleri geri okur ve başlangıç sektörünü en son yazar.

## Kapsam

Her iki yükleyici aynı BootInfo yapısını üretir. Çekirdek 16 MiB adresine yerleştirilir. İlk sürüm tek sanal işlemci, 1 GiB RAM, VBoxSVGA ve PS/2 giriş aygıtları içindir. Bellek yöneticisi uygulama başına 2 MiB çerçeve ayırır. Olay zamanlayıcısı tuşları odaktaki uygulamaya iletir. Kullanıcı modu çalışanı bir isteği `int 0x80` ile geri verir. Çizim, disk işlemleri ve pencere durumu çekirdek tarafındadır.

İlk sürümde tek bir not, bir ayar dosyası ve BELGELER klasörü desteklenir. FAT32 sürücüsü kısa adları, tek sektörlük dosyaları ve sınırlı sayıda kök dizin girdisini işler. Genel amaçlı dosya sistemi onarımı, dış uygulama yükleme, ağ, ses ve fiziksel cihaz desteği yoktur.
