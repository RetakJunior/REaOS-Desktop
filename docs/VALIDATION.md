# REaOS v0.0.1 geliştirme doğrulaması

Doğrulanan ISO SHA-256: `cb7026153eed11de6a6f70ea06dababf6fb0e0259cdaec4bbb0773939baff6c1`.

BIOS ve UEFI için ayrı, yeni VirtualBox Check makineleri kullanıldı. Her ikisi de ISO’dan açıldı; masaüstü, klavye girişi ve ayar/not kaydı kontrol edildi. Kurucu, işaretli ve geri kalan sektörleri boş olan ayrılmış sistem VDI’sine BIOS ve EFI önyükleme dosyalarını kopyaladı. ISO çıkarıldıktan sonra iki makine de kendi sanal diskinden soğuk açıldı. Not ve ayarlar korundu; nota ekleme, tekrar başlatma ve masaüstü uygulamalarını açma akışı tamamlandı.

- [BIOS son açılış günlüğü](results/bios-verified.log)
- [UEFI son açılış günlüğü](results/efi-verified.log)
- [BIOS kurulum günlüğü](results/bios-install-verified.log)
- [UEFI kurulum günlüğü](results/efi-install-verified.log)
- [UEFI masaüstü ekran görüntüsü](results/desktop.png)

Bu sürüm hâlâ deneysel. Fareyle pencere taşıma, kesilen kurulum, disk doluluğu ve bozuk uygulama girdisi ayrı ayrı doğrulanmadı. Sürücü yalnızca sınırlı FAT32 kısa adları ve küçük dosyaları destekler; ağ ve dış uygulama yükleme yoktur.

`python3 tools/verify.py` tam BIOS ve UEFI kabul akışını ayrı Check makinelerinde çalıştırır ve ekran görüntülerini `out/` altına alır. Aynı Check VM klasörleri varsa akış bunları ezmez ve çalışmayı reddeder; yeniden test için yalnızca daha önce oluşturulmuş Check VM’lerini VirtualBox’tan kapatıp kaldırın. Lab ve Desktop profillerine dokunmayın.
