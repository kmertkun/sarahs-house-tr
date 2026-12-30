# Kaldığım yer

30.12.2026 itibarıyla 9465 dublajlanabilir satırın 5489 tanesi sesli (%58). +18 sahneler sayılmadı, onlar yalnızca Türkçe yazı.

| Karakter | Ses | Sesli / toplam | Kalan kredi (yaklaşık) | Not |
|---|---|---|---|---|
| Player | Alp | 0 / 3263 | 19185 | bilerek sessiz, 176 replik üretildi ama oyuna konmadı (dub/ham_player) |
| Sarah | Bade | 2771 / 2820 | 0 | bitti |
| Lucy | Gözde | 953 / 961 | 0 | bitti |
| Mia | Miren | 777 / 797 | 0 | bitti |
| Benjamin | Orhan | 0 / 594 | 3067 | bilerek sessiz |
| Lisa | Aylin | 436 / 441 | 0 | bitti |
| Olivia | Ece | 196 / 199 | 0 | bitti |
| Sophie | Duygu C | 134 / 135 | 0 | bitti |
| Emma | Kardelen | 50 / 50 | 0 | bitti |
| GM | Nihat | 42 / 42 | 0 | bitti |
| Granny | Ayla | 31 / 31 | 0 | bitti |
| Max | Efe | 26 / 26 | 0 | bitti |
| Bully | Hakan | 20 / 20 | 0 | bitti |
| LastSpoken | Gamze Baykan | 0 / 20 | 89 | konuşan belirsiz ya da geliştirici notu |
| Narrator | Nihat | 17 / 17 | 0 | bitti |
| dnd | Nihat | 12 / 13 | 0 | bitti |
| CaveVoice | Hakan | 10 / 10 | 0 | bitti |
| Unknown | Hakan | 0 / 9 | 33 | konuşan belirsiz ya da geliştirici notu |
| Guy | Hakan | 7 / 7 | 0 | bitti |
| Receptionist | Gamze Baykan | 4 / 4 | 0 | bitti |
| PoopingGuy | Hakan | 2 / 2 | 0 | bitti |
| SYSTEM | Hakan | 0 / 2 | 15 | konuşan belirsiz ya da geliştirici notu |
| Boss | Hakan | 1 / 1 | 0 | bitti |
| DEV | Hakan | 0 / 1 | 13 | konuşan belirsiz ya da geliştirici notu |

## Devam etmek için

`ELEVENLABS_API_KEY` ortam değişkeni ve ffmpeg gerekir. Aynı komut kaldığı yerden sürer, var olan sesi yeniden üretmez.

```bash
cd dub
export DUB_AUDIO="$PWD/ham_diger" DUB_WHO=Benjamin   # Player için ham_player ve Player
python tts.py --dry-run --speaker=$DUB_WHO             # maliyet
python tts.py --speaker=$DUB_WHO --max-credits 3200    # üret
python yerel.py                                        # süre ve seviye ölç
python denetle.py --speaker=$DUB_WHO --gemini 60       # Gemini'ye dinlet
python kur.py --koy                                    # seviyeyi eşitle, oyuna koy
python durum.py                                        # bu dosyayı yenile
```

Model `eleven_v4_turbo` (karakter başına yaklaşık 0,2 kredi), sesler `dub/voices.json` içinde. Benjamin'in modeli orada hâlâ eski, üretmeden önce `"model": "eleven_v4_turbo"` ve `"settings": {"stability": 0.5}` yap.
