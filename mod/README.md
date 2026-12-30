# Sarah's House TR Mod

Tek oyunculu oyun için menü, sahne atlama, Türkçe altyazı ve dublaj. Oyun dosyalarını değiştirmez.

- **Kur:** `build.bat`, sonra `install.bat`. **Kaldır:** `uninstall.bat`. İkisinde de oyun kapalı olsun.
- **Menü:** F1. Ok tuşları ve Enter ya da fare; Backspace geri gider. Fareyle değer satırının sağ ucuna tıklamak artırır, gerisi azaltır.
- **Serbest kamera:** F2 (ya da menü). WASD gez, fareyle bak, Space yukarı, Ctrl aşağı, Shift hızlı, tekerlek hızı ayarlar. Bu sırada karakter yürümez; tıklama, E ve Esc oyuna gider. İmleç serbestken sağ tuşu basılı tutarak bak. Sahne değişince kapanır. Fare hızı: `trmod.ini` içinde `freecam_hassasiyet=100`.
- **Sahne atla:** Önce oyunu başlat veya kayıt yükle. Süren konuşma, ara sahne ya da aşk sahnesi kapatılır, sahne yüklenir, oyuncu serbest bırakılır.
- Sahne atlamak hikâye sırasını bozabilir. Atlamadan önce kaydet, atladıktan sonra asıl kaydının üzerine yazma.
- **Ana oyun (yeni oyun açar)** kaydedilmemiş ilerlemeyi siler.

## Dosyalar (oyun klasöründe `TRMod\`)

| Dosya | İş |
|---|---|
| `tr.tsv` | `id, key, speaker, en, tr` (sekme ayraçlı, UTF-8). `tr` boşsa İngilizce kalır. Değişince oyun açıkken de yüklenir. |
| `audio\<id>.mp3` | O satırın dublajı. Dosya yoksa ses çalmaz. Ses bitmeden satır kendiliğinden ilerlemez. |
| `trmod.ini` | `dublaj`, `altyazi`, `ses`. Geliştirme için: `debug=1` (`TRMod\cmd.txt` komutları), `dump_dir`, `tsv`, `audio_dir`. |
| `trmod.log` | Sorun olursa buna bak. Önceki oturum: `trmod.onceki.log`. |

Altyazı kapatılıp açılınca ekrandaki metin değil, sonraki metinler değişir.
