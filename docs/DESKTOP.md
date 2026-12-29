# REaOS masaüstü

**v0.0.2** canlı oturumunda pencere başlığını sürükleyerek pencereyi taşıyın. Sağ alt köşeden boyutlandırın. Başlığa çift tıklamak büyütür veya eski boyuta döndürür. Görev çubuğunda etkin uygulamanın simgesine tıklamak pencereyi küçültür. Sağ uçtaki ince düğme pencereleri gizler veya geri getirir. Saat, sanal makinenin UTC saatidir. Tıklayarak takvimi açabilirsiniz.

## Kısayollar

| Tuş | İşlem |
|---|---|
| Super veya F1 | Menüyü aç veya kapat. Uygulamanın adının ilk harflerini yazıp Enter'a bas. |
| 1–6 | Görünür pencere yokken masaüstündeki ilgili uygulamayı aç. |
| Ctrl+E, Ctrl+T, Ctrl+N | Dosyalar, Terminal veya Not Defteri'ni aç. |
| Tab | Görünür pencereler arasında geçiş yap. |
| Alt+F4 veya Ctrl+W | Öndeki pencereyi kapat. |
| Ctrl+D | Masaüstünü göster veya pencereleri geri getir. |
| F12 veya Ctrl+Q | Grafik oturumundan konsola geç. Dönmek için `desktop` yaz. |

## Dosyalar ve notlar

- Dosyalar'da **Ev** konumu `/root`, **Geçici** konumu `/tmp` dizinidir. Bu dizinler ve altlarında **+ Klasör** numaralı bir klasör oluşturur. **Üst** bir seviye geri gider. Listeyi yön tuşları, Page Up ve Page Down ile gezebilirsiniz.
- **+ Yeni** ile dosyanın adını yazıp Enter'a basın. `.txt` uzantısı eklenir. Dosyalar'da açık olan Ev veya Geçici klasörü kullanılır. Diğer durumlarda kayıt yeri `/root` olur. Aynı adla mevcut dosyanın üzerine yazılmaz.
- Ctrl+S kaydeder. Pencereyi kapatırken ve dosya değiştirirken de düzenlemeler kaydedilir. Notlar 16 KiB ile sınırlıdır. Başlangıç kılavuzu ve sistem metinleri salt okunur açılır. F12 ile konsola dönmek dosyaları korur. Sanal makineyi kapatmak dosyaları siler.
- Programlar'da `uname` çift tıklanınca terminalde `uname -a` çalışır. `sh` terminali açar. Diğer programlar için terminal kullanılır. Komut tekrarı için yukarı oka basın. Önceki çıktıyı Page Up ve Page Down ile okuyabilirsiniz.

## Teknik kapsam

[Canlı masaüstü](../userspace/desktop.c) çekirdeğin `/dev/fb0` ekranını, `/dev/input/mice` fare paketlerini ve konsolun klavye düzenini kullanır. [Pencere yöneticisi](../userspace/desktop/windows.c) her yerleşik araç için tek pencere tutar. Bu araçlar aynı süreçte çizilir. Terminal ayrı bir [kabuk](../userspace/sh.c) sürecine borular üzerinden bağlanır ve satır tabanlı komut çalıştırır. Tam ekran terminal uygulamaları için konsola geçin.

Sistem penceresinde **Süreçler** gerçek `/proc` verilerini gösterir. Son durumu görmek için **Yenile**'ye basın. Listeler en fazla 128 süreç ve klasör başına 512 öğe gösterir. Kalıcı depolama, harici grafik uygulama protokolü ve yabancı uygulamaların genel amaçlı çalıştırılması bu sürümün kapsamı dışındadır.
