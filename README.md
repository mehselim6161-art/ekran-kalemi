# Ekran Kalemi

Ekran Kalemi, Windows 10 (1703+) ve Windows 11 için C++ ile yazılmış bir masaüstü çizim uygulaması. Sunum, PDF veya tarayıcı açıkken farenle ekranın üzerinde işaretleme yapabilirsin. Proje, FATİH Kalem'in ekran üzerinde çizim fikrinden esinlenerek geliştirildi.

## Kullanım

1. `EkranKalemi.exe` dosyasını çalıştır. Uygulama **Fare** modunda açılır.
2. **Kalem**, **Fosforlu** veya **Silgi** düğmesini seç. Kalem için renk ve kalınlık seçebilirsin. Fosforlu kalem aynı rengi daha geniş ve yarı saydam çizer.
3. **Fare** düğmesiyle ekrandaki uygulamaları yeniden kullanırken çizimleri görünür tutabilirsin. `Ctrl+Alt+K`, kullanılabiliyorsa fare modu ile son kullanılan çizim aracı arasında geçiş yapar.
4. **Beyaz tahta** ya da **Siyah tahta** düğmesiyle tam ekran bir yazı tahtası aç. İlk kalem rengi beyaz tahtada siyah, siyah tahtada beyazdır. Açık uygulamalara dönmek için **Ekran** düğmesini, `Esc` veya kullanılabiliyorsa `Ctrl+Alt+K` kısayolunu kullan.
5. **Geri al**, **Yinele** ve **Temizle** o anda açık olan yüzeyde çalışır. Ekran ve iki tahta, oturum boyunca kendi çizimlerini saklar. Paneli başlığından sürükleyebilir, sağ üstteki **×** ile kapatabilirsin.

Çizimler ekrandaki konumlarında kalır, altında açık olan dosyanın parçası hâline gelmez. Uygulamayı kapattığında çizim oturumu sona erer.

## Visual Studio ile geliştirme

1. Visual Studio Installer'dan **C++ ile masaüstü geliştirme** iş yükünü seç. MSVC, Windows SDK ve **Windows için C++ CMake araçları** bileşenlerini dahil et.
2. Visual Studio'da **Dosya → Aç → Klasör** ile `CMakeLists.txt` dosyasının bulunduğu proje klasörünü aç.
3. **Windows x64** yapılandırmasını ve **EkranKalemi.exe** hedefini seç. Başlat düğmesiyle derle ve çalıştır.

Komut satırından, **x64 Native Tools Command Prompt for Visual Studio** içinde aynı işlemi yapabilirsin.

```bat
cmake --preset windows-x64
cmake --build --preset windows-x64
out\build\windows-x64\EkranKalemi.exe
```

## Kodun yapısı

- `src/main.cpp` araç panelini, kısayolu ve fare olaylarını yönetir.
- `src/canvas.cpp` çizimleri GDI+ ile piksel tamponuna işler ve Win32 ile üstteki saydam pencereye aktarır. Geri alma geçmişi çizim darbelerini sırayla tutar.
- `CMakeLists.txt` ve `CMakePresets.json` derlemeyi tanımlar.
