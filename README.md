# REaOS Desktop

**v0.0.1 · x86_64 · Deneysel canlı sistem**

REaOS, sağlanan [Ranix C çekirdeğinin](https://github.com/RasifoX/ranix/tree/b0e0d1de55d52700e36ef1e9cfa2336eb9b373cc) geliştirilmiş bir türevidir. Ana sistem doğrudan bu ağacın çekirdeğini, sürücülerini, ELF yükleyicisini, init sürecini ve kabuğunu kullanır. Eski [Rust prototipi](archive/rust-desktop/) yalnızca arşivde tutulur.

![REaOS canlı oturumunda Harıbülbül](docs/results/desktop.png)

## Sanal makinede deneme

ISO’yu yalnızca sanal DVD olarak kullanın. Fiziksel disk, USB, ana makine paylaşımı veya ağ bağlamayın. 1 GiB RAM ve iki sanal işlemci yeterli. Bu sürüm RAM üzerinde çalışır. Oturum kapandığında değişiklikler kaybolur. Kurulum gerekmez.

- **1 veya Enter** ile terminali açın. `uname -a`, `ls /bin`, `cat /etc/os-release` ve `help` komutlarını deneyin.
- **2** çekirdek bilgilerini, **3** ise `/bin` altındaki gerçek programları gösterir. **0** ana ekrana döner.
- Terminalden `desktop` ile grafik menüyü tekrar açabilirsiniz.

## Derleme ve test

Linux üzerinde `bash scripts/live-check.sh` çevrimdışı derlemeyi ve iki açılış testini ayrı Bubblewrap ortamlarında çalıştırır. Yeni ISO, ELF, SHA-256 listesi ve test kayıtları her seferinde yeni bir `out/live-*` klasörüne yazılır. [Gereksinimler ve komutlar](docs/BUILDING.md) · [Test sonuçları](docs/VALIDATION.md)

Ana bileşenler [çekirdek](kernel/main.c), [önyükleme ekranı](kernel/tty/splash.c), [grafik menü](userspace/desktop.c), [init](userspace/init.c) ve [kabuktur](userspace/sh.c). Harıbülbül amblemi [ortak görselden](branding/xaribulbul.png) üretilir.

Hedef Windows, Linux, macOS ve Android uygulamalarını çift tıklamayla açmak. Mevcut canlı sistemde klavye menüsü ve temel ELF programları var. Pencere yöneticisi, çift tıklama, dört platformda Brave ve tam uygulama uyumluluğu henüz hazır değil. [Brave incelemesi](docs/BRAVE.md)

## Kaynak ve lisans

Copyright (c) 2026 RasifoX. EUPL-1.2. 29 Aralık 2026 tarihinde REaOS için sistem kimliği, dosya ve komut adları, açılış amblemi, kabuk, grafik menü ve canlı imaj derlemesi değiştirildi. Bu sürüm bağımsız bir türevdir. [Lisans](LICENSE) · [Atıflar](NOTICE) · [Özgün kaynak lisans notları](LICENSING.md)
