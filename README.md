# REaOS Desktop

**v0.0.2 · x86_64 · Deneysel canlı sistem**

REaOS, sağlanan [Ranix C çekirdeğinin](https://github.com/RasifoX/ranix/tree/b0e0d1de55d52700e36ef1e9cfa2336eb9b373cc) geliştirilmiş bir türevidir. Ana sistem doğrudan bu ağacın çekirdeğini, sürücülerini, ELF yükleyicisini, init sürecini ve kabuğunu kullanır. Eski [Rust prototipi](archive/rust-desktop/) yalnızca arşivde tutulur.

![REaOS 0.0.2 masaüstü, QEMU ekran görüntüsü](docs/results/desktop.png)

## İlk açılış

Canlı ISO'yu x86_64 sanal makinede DVD olarak açın. İki sanal işlemci, 1 GiB RAM ve standart VGA yeterli. Fiziksel disk, USB, ağ veya paylaşımlı klasör bağlamayın. Sistem RAM'de çalışır. **Sanal makineyi kapattığınızda dosyalar ve ayarlar silinir.**

Uygulama açmak için soldaki simgeye çift tıklayın veya görev çubuğundaki simgeye bir kez tıklayın. Sol alttaki Harıbülbül düğmesi uygulama menüsünü açar. Masaüstüne sağ tıklayıp **Kişiselleştir** ile duvar kâğıdını ve klavye düzenini değiştirebilirsiniz.

| Uygulama | Deneyin |
|---|---|
| Dosyalar | Ev klasöründe `Baslangic.txt` dosyasını veya Programlar altında `uname` programını çift tıklayın. |
| Terminal | `uname -a`, `ls /bin`, `cat /etc/os-release` ve `help` komutlarını çalıştırın. |
| Not Defteri | Bir not yazın ve Ctrl+S ile kaydedin. Terminalde `cat /root/Not.txt` ile okuyun. |
| Hesap Makinesi | Dört işlemi tuşlarla veya fareyle yapın. |
| Ayarlar | Fotoğrafı, arka plan rengini, kısayolları ve Türkçe Q veya ABD düzenini seçin. |
| Sistem | Çekirdek sürümünü, ekranı, bellek durumunu ve çalışan süreçleri inceleyin. |

[Kullanım ve kısayollar](docs/DESKTOP.md) · [Gerçek VM ekranları ve test kapsamı](docs/VALIDATION.md)

## Derleme ve test

Linux üzerinde `bash scripts/live-check.sh` çevrimdışı derlemeyi ve iki açılış testini ayrı Bubblewrap ortamlarında çalıştırır. ISO, ELF, SHA-256 listesi, ekran görüntüleri ve seri günlükler yeni bir `out/live-*` dizinine yazılır. [Gereksinimler ve komutlar](docs/BUILDING.md)

[Çekirdek](kernel/main.c), [açılış](kernel/tty/splash.c), [init](userspace/init.c), [masaüstü](userspace/desktop.c), [pencere yöneticisi](userspace/desktop/windows.c) ve [kabuk](userspace/sh.c) aynı kaynak ağacında bulunur. Harıbülbül ve ilk duvar kâğıdı için [görsel kaynaklarına](branding/BRAND.md) bakın.

Windows, Linux, macOS ve Android uygulamalarını kendi uyumluluk katmanlarımız üzerinden açmayı hedefliyoruz. Bu sürümde yerleşik araçlar, canlı imajdaki ELF programları ve sınırlı dosya ilişkilendirmeleri çalışır. Dört platformun Brave sürümleri henüz çalışmıyor. [Brave incelemesi](docs/BRAVE.md)

## Kaynak ve lisans

Copyright (c) 2026 RasifoX. EUPL-1.2. Aralık 2026'da REaOS için sistem kimliği, dosya ve komut adları, açılış amblemi, kabuk, masaüstü ve canlı imaj derlemesi değiştirildi. Bu sürüm bağımsız bir türevdir. [Lisans](LICENSE) · [Atıflar](NOTICE) · [Özgün kaynak lisans notları](LICENSING.md)
