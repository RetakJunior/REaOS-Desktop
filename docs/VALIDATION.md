# REaOS Desktop v0.0.1 · 29 Aralık 2026

Kaynak tabanı b0e0d1de. Önceki Rust sürümünün testleri ayrı arşivdedir.

Test ortamı QEMU 10.2.1 TCG, x86_64, iki sanal işlemci, 1 GiB RAM, standart VGA, IDE DVD, SeaBIOS ve OVMF 4M. Ağ, USB, konuk diskleri ve paylaşılan klasörler yok. Clang ve LLD 21.1.8, musl 1.2.5 ve GRUB 2.14 kullanıldı.

| Deneme | BIOS | UEFI |
|---|---|---|
| Multiboot2, C çekirdeği, init ve grafik ekran | Geçti | Geçti |
| 2 → sistem, 3 → programlar, 1 → kabuk | Geçti | Geçti |
| uname -a ve /etc/os-release | Geçti | Geçti |
| test_mmapshared | Geçti | Geçti |
| test_compatfs /tmp | Geçti | Geçti |

[Otomatik test](../tests/desktop_boot.py) · [Sistem](results/page2.png) · [Programlar](results/page3.png) · [Terminal](results/console.png)

Kayıtlar her çalıştırmada ISO ile aynı dizinde, firmware adına göre ayrılır. Derleme uyarıları mevcut. VirtualBox bu oturumda yetki kısıtlaması nedeniyle başlatılamadı. Gerçek donanım, kalıcı disk, ağ, tüm kaynak testleri ve Brave doğrulanmadı.
