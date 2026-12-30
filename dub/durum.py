#!/usr/bin/env python3
# Dublajda kalinan yeri sayar ve ../KALDIGIM_YER.md dosyasina yazar.
import collections, datetime, json, os, tts
HAM = ['ham_sarah', 'ham_diger', 'ham_player']
v = json.load(open(tts.D + '/voices.json', encoding='utf-8-sig')); c = collections.defaultdict(lambda: [0, 0, 0, 0])
for j in tts.jobs():
    s = c[j['speaker']]; s[0] += len(j['ids']); s[1] += sum(tts.exists(i) for i in j['ids'])
    ham = any(os.path.exists(f'{tts.D}/{h}/{i}.mp3') for h in HAM for i in j['ids'])
    s[2] += 0 if ham or tts.only_sound(j['text']) else len(j['text']); s[3] += ham and not tts.exists(j['ids'][0])
T = sum(x[0] for x in c.values()); S = sum(x[1] for x in c.values()); note = {'Benjamin': 'bilerek sessiz', 'Player': 'bilerek sessiz'}
L = ['# Kaldığım yer', '', f'{datetime.date.today():%d.%m.%Y} itibarıyla {T} dublajlanabilir satırın {S} tanesi sesli (%{100 * S / T:.0f}). +18 sahneler sayılmadı, onlar yalnızca Türkçe yazı.', '',
     '| Karakter | Ses | Sesli / toplam | Kalan kredi (yaklaşık) | Not |', '|---|---|---|---|---|']
for k, x in sorted(c.items(), key=lambda a: -a[1][0]):
    n = note.get(k, 'bitti' if x[1] and x[2] < 50 else 'konuşan belirsiz ya da geliştirici notu' if not x[1] else 'eksik var')
    if x[3] and k == 'Player': n += f', {x[3]} replik üretildi ama oyuna konmadı (dub/ham_player)'
    L.append(f"| {k} | {(tts.voice_for(v, k) or {}).get('name', '-')} | {x[1]} / {x[0]} | {round(x[2] * .2)} | {n} |")
L += ['', '## Devam etmek için', '', '`ELEVENLABS_API_KEY` ortam değişkeni ve ffmpeg gerekir. Aynı komut kaldığı yerden sürer, var olan sesi yeniden üretmez.', '',
      '```bash', 'cd dub', 'export DUB_AUDIO="$PWD/ham_diger" DUB_WHO=Benjamin   # Player için ham_player ve Player',
      'python tts.py --dry-run --speaker=$DUB_WHO             # maliyet', 'python tts.py --speaker=$DUB_WHO --max-credits 3200    # üret',
      'python yerel.py                                        # süre ve seviye ölç', 'python denetle.py --speaker=$DUB_WHO --gemini 60       # Gemini\'ye dinlet',
      'python kur.py --koy                                    # seviyeyi eşitle, oyuna koy', 'python durum.py                                        # bu dosyayı yenile', '```', '',
      'Model `eleven_v4_turbo` (karakter başına yaklaşık 0,2 kredi), sesler `dub/voices.json` içinde. Benjamin\'in modeli orada hâlâ eski, üretmeden önce `"model": "eleven_v4_turbo"` ve `"settings": {"stability": 0.5}` yap.', '']
open(tts.D + '/../KALDIGIM_YER.md', 'w', encoding='utf8', newline='\n').write('\n'.join(L)); print('\n'.join(L))
