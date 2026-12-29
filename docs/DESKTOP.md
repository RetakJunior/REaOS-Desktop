# REaOS masaüstü

**v0.0.3** masaüstünde pencere başlığını sürükleyerek pencereyi taşıyın. Sağ alt köşeden boyutlandırın. Başlığa çift tıklamak büyütür veya eski boyuta döndürür. Görev çubuğunda etkin uygulamanın simgesine tıklamak pencereyi küçültür. Sağ uçtaki ince düğme pencereleri gizler veya geri getirir. Saat, sanal makinenin UTC saatidir. Tıklayarak takvimi açabilirsiniz.

Saatin yanındaki **Kalıcı disk** veya **Geçici oturum** düğmesi depolama durumunu gösterir. Buradan Ev klasörünü açabilirsiniz. Kalıcı oturumda **Diske yaz** açık notu kaydeder ve yazma işlemlerinin tamamlanmasını bekler. Çıkmak için Harıbülbül menüsünden **Kapat** düğmesine tıklayıp onaylayın.

![Depolama paneli](results/volume.png)

## Kısayollar

| Tuş | İşlem |
|---|---|
| Super veya F1 | Menüyü aç veya kapat. Uygulamanın adının ilk harflerini yazıp Enter'a bas. |
| 1–6 | Görünür pencere yokken masaüstündeki ilgili uygulamayı aç. |
| Ctrl+E, Ctrl+T, Ctrl+N | Dosyalar, Terminal veya Not Defteri'ni aç. |
| F2 | Dosyalar’da seçili metni veya klasörü yeniden adlandır. Enter ile uygula, Esc ile iptal et. |
| Ctrl+C ve Ctrl+V | Seçili metin dosyasının bir kopyasını başka bir klasöre yapıştır. |
| Tab | Görünür pencereler arasında geçiş yap. |
| Alt+F4 veya Ctrl+W | Öndeki pencereyi kapat. |
| Ctrl+D | Masaüstünü göster veya pencereleri geri getir. |
| F12 veya Ctrl+Q | Grafik oturumundan konsola geç. Dönmek için `desktop` yaz. |

## Dosyalar ve notlar

- Dosyalar'da **Ev** konumu `/root`, **Geçici** konumu `/tmp` dizinidir. Bu dizinler ve altlarında **+ Klasör** numaralı bir klasör oluşturur. **Üst** bir seviye geri gider. Listeyi yön tuşları, Page Up ve Page Down ile gezebilirsiniz.
- **+ Yeni** ile dosyanın adını yazıp Enter'a basın. `.txt` uzantısı eklenir. Dosyalar'da açık olan Ev veya Geçici klasörü kullanılır. Diğer durumlarda kayıt yeri `/root` olur. Aynı adla mevcut dosyanın üzerine yazılmaz.
- Ctrl+S kaydeder. Pencereyi kapatırken ve dosya değiştirirken de düzenlemeler kaydedilir. Notlar 16 KiB ile sınırlıdır. Başlangıç kılavuzu ve sistem metinleri salt okunur açılır. F12 ile konsola dönmek dosyaları korur. Kalıcı oturumda `/root` altındaki dosyalar yeniden açılışta korunur. Geçici oturumda kapanışta dosyalar silinir. [Ev diski](STORAGE.md)
- Yeniden adlandırma ve kopyalama Ev ve Geçici klasörlerinde çalışır. Adı değiştirmeden önce ilgili notu kapatın. Aynı ad varsa yapıştırılan kopyaya otomatik numara eklenir. Klasörler için yeniden adlandırma desteklenir. Kopyalama 16 KiB'a kadar `.txt` dosyalarını kapsar.
- Programlar'da `uname` çift tıklanınca terminalde `uname -a` çalışır. `sh` terminali açar. Diğer programlar için terminal kullanılır. Komut tekrarı için yukarı oka basın. Önceki çıktıyı Page Up ve Page Down ile okuyabilirsiniz.

## Teknik kapsam

[Canlı masaüstü](../userspace/desktop.c) çekirdeğin `/dev/fb0` ekranını, `/dev/input/mice` fare paketlerini ve konsolun klavye düzenini kullanır. [Pencere yöneticisi](../userspace/desktop/windows.c) her yerleşik araç için tek pencere tutar. Bu araçlar aynı süreçte çizilir. Terminal ayrı bir [kabuk](../userspace/sh.c) sürecine borular üzerinden bağlanır ve satır tabanlı komut çalıştırır. Tam ekran terminal uygulamaları için konsola geçin.

Sistem penceresinde **Süreçler** gerçek `/proc` verilerini gösterir. Son durumu görmek için **Yenile**'ye basın. Listeler en fazla 128 süreç ve klasör başına 512 öğe gösterir. Harici grafik uygulama protokolü ve yabancı uygulamaların genel amaçlı çalıştırılması bu sürümün kapsamı dışındadır.
