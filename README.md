# Sarah's House: Türkçe yama, dublaj ve hile menüsü

Tek oyunculu Windows sürümü için gayriresmî hayran yaması. Oyunun kendisi burada yok, sende kurulu olmalı. **Oyun 18 yaş üstü içindir.**

- **Türkçe metin:** Oyunun tamamı.
- **Türkçe dublaj (%58):** 9.465 konuşma satırının 5.489 tanesi sesli, yapay sesle (ElevenLabs). Player ve Benjamin sessizdir, diğer karakterler tamam. +18 sahneler yalnızca yazıdır ve bu sayıya dahil değildir. Ayrıntı: [KALDIGIM_YER.md](KALDIGIM_YER.md)
- **Hile menüsü (F1):** Sahne atlama, konuşma geçme ve ayarlar.
- **Serbest kamera (F2).**

| Hile menüsü | Sahne atlama |
|---|---|
| ![F1 menüsü](gorsel/menu.jpg) | ![Sahne listesi](gorsel/sahne-atla.jpg) |

![Oyun içinde Türkçe altyazı](gorsel/altyazi.jpg)

## Kurulum

1. **Releases** sayfasından `SarahsHouse-TR.zip` dosyasını indir.
2. Oyun kapalıyken içindekileri `SarahsHouse.exe` dosyasının yanına çıkar.
3. Oyunu aç, menü için F1'e bas.

Kaldırmak için `version.dll` dosyasını ve `TRMod` klasörünü sil. Oyunun kendi dosyaları değişmez.

Sahne atlamak hikâye sırasını bozabilir. Atlamadan önce kaydet.

## Klasörler

| Klasör | İçinde |
|---|---|
| `mod/` | Modun C++ kaynağı, derleme ve kurulum. Bkz. [mod/README.md](mod/README.md) |
| `sarahs-house-win/TRMod/tr.tsv` | Çeviri tablosu |
| `dub/` | Çeviri ve dublaj betikleri, ses listesi |

Ses dosyaları depoda değil, Releases'taki zip'in içindedir.

## Katkı

- **Çeviri:** `sarahs-house-win/TRMod/tr.tsv` içindeki `tr` sütununu düzelt. Cümle sonu noktalaması İngilizcesini izler. `cd dub && python translate.py --write-only` noktalama ve yazım kurallarını uygular, senin düzeltmelerini korur.
- **Kod:** Göndermeden önce `mod/src` içinde `clang-format -i *.cpp *.h *.inl` çalıştır, ayarlar `mod/.clang-format` içinde.
- **Betikler:** Python 3.10+, `pip install -r dub/requirements.txt`, ses işleri için ffmpeg.

## Lisans

Bu depodaki kod [MIT](LICENSE) lisanslıdır. Oyunun kendisi, özgün metinleri ve karakterleri bu lisansa dahil değildir, hakları geliştiricisine aittir. Ses dosyaları ElevenLabs ile üretildi, onlar da MIT kapsamında değildir.
