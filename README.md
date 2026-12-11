# Ekran Kalemi

Ekran Kalemi, Windows 10 (1809+) ve Windows 11 için C++ ve Qt 6 Widgets ile geliştirilmiş bir masaüstü çizim uygulaması. Sunum, PDF veya tarayıcı üzerinde çizim yapabilir ya da tam ekran boş bir tahta açabilirsin. Proje FATİH Kalem'in ekran üzerinde çizim fikrinden esinleniyor.

## Qt Creator ile açma

1. Qt Online Installer'dan **Qt 6.8 veya daha yeni bir masaüstü sürümü**, o Qt sürümüne uygun **MinGW 64-bit** ve **Qt Creator** bileşenlerini seç. **CMake** ve **Ninja** da derleme için gerekli.
2. Qt Creator'da **File → Open File or Project** ile bu klasördeki `CMakeLists.txt` dosyasını aç.
3. **Desktop Qt … MinGW 64-bit** kitini seçip **Configure Project** düğmesine bas.
4. Kodu soldaki **Projects** panelinde, `src` klasöründe görebilirsin. Yeşil çalıştır düğmesi veya **Ctrl+R** uygulamayı derleyip açar.

Aynı MinGW derleyicisi ve Qt kitiyle komut satırından da derleyebilirsin. Qt SDK, MinGW, CMake ve Ninja yollarını terminalin PATH değişkenine ekledikten sonra proje klasöründe aşağıdaki komutları çalıştır.

```bat
cmake --preset windows-x64 -DCMAKE\_PREFIX\_PATH=C:/Qt/6.8.3/mingw\_64
cmake --build --preset windows-x64
cmake --install out/build/windows-x64 --prefix "%CD%/out/qt-release"
```

`CMAKE\_PREFIX\_PATH` değerini kendi Qt kit klasörünle değiştir. Dağıtım klasöründeki `bin/EkranKalemi.exe` dosyası, yanında duran Qt DLL'leri ve eklentilerle birlikte çalışır.

## Üyeler

* Mehmet Salih OFLUOĞLU 135
* Fatih Güven BÜYÜKDOĞAN 163
* Deniz BAYRAKTAR 99
* Can ARSLAN 85

## Kullanım

1. **Ekran** açıkken **Kalem**, **Fosforlu** veya **Silgi** aracını seç. Renk ve kalınlığı panelden ayarla.
2. Çizimleri görünür tutarken alttaki programı kullanmak için **Fare** düğmesine bas. Panel odaktayken `Esc` ile de Fare moduna dönebilirsin. Kullanılabiliyorsa `Ctrl+Alt+K`, fare modu ile son ekran çizim aracı arasında geçiş yapar.
3. **Beyaz tahta** siyah kalemle, **Siyah tahta** beyaz kalemle açılır. **Ekran**, `Esc` ya da kullanılabiliyorsa `Ctrl+Alt+K` ile tahtadan çık.
4. **Geri al**, **Yinele** ve **Temizle** açık olan yüzeyde çalışır. Üç yüzey oturum boyunca kendi çizimlerini saklar. Paneli başlığından sürükleyebilir, sağ üstteki **×** ile kapatabilirsin.

## Kodun yapısı

* `src/main.cpp` Qt Widgets araç panelini ve Windows genel kısayolunu yönetir.
* `src/canvas.h` ve `src/canvas.cpp` çizim geçmişini, ekran katmanlarını ve QPainter çizimlerini yönetir.
* `CMakeLists.txt` Qt bağımlılığını, derlemeyi ve çalıştırılabilir klasörün paketlenmesini tanımlar.

