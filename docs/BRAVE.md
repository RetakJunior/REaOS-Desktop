# Brave için ilk uyumluluk incelemesi

[Brave v1.101.68](https://github.com/brave/brave-browser/releases/tag/v1.101.68) paketlerinin ZIP dizinleri ve seçilen dosyaların ilk 4096 baytı aralık istekleriyle okundu. Tarayıcılar çalıştırılmadı. Tam paketler indirilmediği için bütünlük ve imza doğrulaması yapılmadı. Paketler ISO’ya dahil değildir.

| Platform | Paket | Gözlem | İlk çalışma testi |
|---|---|---|---|
| Linux | brave-browser-1.101.68-linux-amd64.zip | brave ELF64 x86_64, chrome-sandbox ve chrome_crashpad_handler | Mevcut ELF yükleyicisiyle dinamik bağlantıyı, süreç ayrımını ve görüntü sunucusunu ayrı sına. |
| Windows | brave-v1.101.68-win32-x64.zip | brave.exe PE32+ AMD64, ayrıca chrome.dll | PE yükleme, içe aktarılan işlevleri çözme ve pencere olayları için küçük bir uygulama çalıştır. |
| macOS | brave-v1.101.68-darwin-x64.zip | Brave Browser.app içinde x86_64 Mach-O, Framework ve yardımcı süreçler | Mach-O yükleme ve dinamik kütüphane çağrılarını ayrı sına. |
| Android | BraveMonox64.apk | classes.dex 039 ve lib/x86_64/libchrome.so ELF64 | DEX ve yerel kütüphane arasında çağrı yapan bir APK ile başla. |

x86_64 dosyalarının bulunması işletim sistemi hizmetlerinin sağlandığı anlamına gelmez. Mevcut testler paylaşılan bellek ve sınırlı Linux uyumluluğunu kapsar. v1.0 için dört sürümün de güvenlik açıkken çift tıklamayla başlaması, HTTPS, indirme, yer imi, yeniden başlatma, sesli video ve bir saat çok sekmeli kullanım testlerini geçmesi gerekir.
