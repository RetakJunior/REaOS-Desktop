# REaOS masaüstü

## Linux uygulamaları

`python3 scripts/run-desktop.py --linux` ile [X.Org oturumunu](BRAVE.md) açın. XTerm içinde `uname -a`, `id` ve `ls /usr/bin` komutlarını deneyin. **REaOS** menüsü veya F1 ile uygulamaları seçin. Alt çubukta çalışan pencerelere geçebilir, başlıktan sürükleyip yeniden boyutlandırabilirsiniz. **Dosyalar** Xfe’yi açar. **Uygulamalar** klasöründe programlar, Ev klasöründe `786143.jpg` kısayolu bulunur.

Xfe içinde **Uygulamalar** klasörüne ve ardından **l3afpad** kısayoluna çift tıklayarak metin düzenleyicisini açın. Brave’i görev çubuğundan açabilirsiniz. Brave’de Ctrl+L adres çubuğunu seçer. Alt+F4 etkin pencereyi kapatır. **REaOS → Kapat** veya F12 ile sanal makineden çıkın. Bu kipte çalışma alanı geçicidir. Aşağıdaki kısayollar ve kalıcı Ev diski standart masaüstüne aittir.

## Standart masaüstü

**v0.0.4** masaüstünde pencere başlığını sürükleyerek pencereyi taşıyın. Sağ alt köşeden boyutlandırın. Başlığa çift tıklamak büyütür veya eski boyuta döndürür. Görev çubuğunda etkin uygulamanın simgesine tıklamak pencereyi küçültür. Sağ uçtaki ince düğme pencereleri gizler veya geri getirir. Saat, sanal makinenin UTC saatidir. Tıklayarak takvimi açabilirsiniz.

Saatin yanındaki **Kalıcı disk** veya **Geçici oturum** düğmesi depolama durumunu gösterir. Buradan Ev klasörünü açabilirsiniz. Kalıcı oturumda **Diske yaz** açık notu kaydeder ve yazma işlemlerinin tamamlanmasını bekler. Çıkmak için Harıbülbül menüsünden **Kapat** düğmesine tıklayıp onaylayın.

![Depolama paneli](results/volume.png)

## Kısayollar

| Tuş | İşlem |
|---|---|
| Super veya F1 | Menüyü aç veya kapat. Uygulamanın adının ilk harflerini yazıp Enter'a bas. |
| 1–7 | Görünür pencere yokken masaüstündeki ilgili uygulamayı aç. |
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

## Piksel Atölyesi

Normal masaüstünde yedinci simgeyi çift tıklayın veya açık pencere yokken **7** tuşuna basın. Bir renk seçip 32 × 18 hücre üzerinde sürükleyin. **1–9** ve **0** paletten renk seçer. **G** ızgarayı açar veya kapatır, **C** tuvali temizler, **Z** son çizgiyi ya da temizleme işlemini geri alır. Çizim bellekte saklanır ve pencere kapanınca silinir.

![Piksel Atölyesi, REaOS üzerinde ayrı bir Linux süreci](results/pixels.png)

Alt şeritte çalışan programın kendi `uname` sonucu, glibc sürümü ve süreç kimliği görünür. Sistem penceresi REaOS kimliğini korur.

## Teknik kapsam

[Canlı masaüstü](../userspace/desktop.c) çekirdeğin `/dev/fb0` ekranını, `/dev/input/mice` fare paketlerini ve konsolun klavye düzenini kullanır. [Pencere yöneticisi](../userspace/desktop/windows.c) her yerleşik araç için tek pencere tutar. Bu araçlar aynı süreçte çizilir. Terminal ayrı bir [kabuk](../userspace/sh.c) sürecine borular üzerinden bağlanır ve satır tabanlı komut çalıştırır. Tam ekran terminal uygulamaları için konsola geçin.

Sistem penceresinde **Süreçler** gerçek `/proc` verilerini gösterir. Son durumu görmek için **Yenile**'ye basın. Listeler en fazla 128 süreç ve klasör başına 512 öğe gösterir. [Wayland sunucusu](../userspace/desktop/wayland.c) ayrı bir Linux ELF istemcisine özel Unix soketi verir. Sunucu tek pencere, xdg-shell, wl_shm, fare ve sınırlı kısayol desteği sunar. Bellek tamponları memfd üzerinden paylaşılır. Sunucu her kareyi boyut ve satır uzunluğu denetiminden sonra kopyalar ve tamponu serbest bırakır. En büyük istemci karesi 1920 × 1080 pikseldir. Daha geniş ekranda görüntü ölçeklenir.

[Linux istemcisi](../userspace/linux/window.c) UID 1000 ile çalışır. Yalnızca bu süreç ağacı Linux kimliği görür. Yükleyici ve sistem çağrıları REaOS çekirdeğindedir. glibc ve libwayland kullanıcı alanı kitaplıklarıdır. Bu Wayland oturumunda genel program başlatma, çoklu harici pencereler, tam klavye düzeni, pano, GPU yüzeyleri ve bütün Wayland protokolleri henüz uygulanmadı.
