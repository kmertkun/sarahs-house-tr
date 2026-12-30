#!/usr/bin/env python3
# Uretilen sesleri denetler: sure, seviye, ve (--gemini N) Gemini'ye dinletip metinle karsilastirma.
# Gemini mp3'u duyamiyor, WAV'i duyuyor. Birden cok replik tek WAV'da, araya bosluk konarak gonderilir.
import argparse, difflib, json, os, random, re, shutil, subprocess, tempfile, wave
from concurrent.futures import ThreadPoolExecutor
import tts
AGY = os.path.expandvars(r'%LOCALAPPDATA%\agy\bin\agy.exe')
P = '''Bulunduğun klasördeki parca.wav dosyasını dosya okuma aracınla aç ve DİNLE. İçinde aralarında yaklaşık 2 saniye sessizlik olan %d ayrı Türkçe replik var. Sırayla her replikte duyduğunu AYNEN yaz; düzeltme, tamamlama, tahmin etme. "bozuk" alanına yalnızca belirgin sorunu yaz (cızırtı, yutulan hece, yabancı dil/aksan, fazladan söz, garip ses), yoksa "". Duyamıyorsan metne DUYAMIYORUM yaz. Komut çalıştırma. Cevabın yalnızca %d elemanlı JSON dizi olsun: [{"no":1,"metin":"","bozuk":""}]'''
def norm(s): return re.sub(r'[^\w]+', ' ', s.lower().replace('i̇', 'i')).strip()
def pcm(p):
    return subprocess.run(['ffmpeg', '-v', 'error', '-i', p, '-ac', '1', '-ar', '24000', '-f', 's16le', '-'], capture_output=True, check=True).stdout
def listen(batch):
    d = tempfile.mkdtemp(prefix='dinle_')
    try:
        with wave.open(d + '/parca.wav', 'wb') as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(24000)
            for j in batch: w.writeframes(pcm(tts.path(j['ids'][0])) + bytes(2 * 24000 * 2))
        for _ in range(2):
            try: r = subprocess.run([AGY, '--mode', 'plan', '--effort', 'low', '-p', P % (len(batch), len(batch))], cwd=d, capture_output=True, text=True, encoding='utf8', stdin=subprocess.DEVNULL, timeout=150)
            except subprocess.TimeoutExpired: continue
            t = r.stdout
            try: a = json.loads(t[t.find('['):t.rfind(']') + 1])
            except Exception: continue
            if len(a) == len(batch):
                return [dict(id=j['ids'][0], beklenen=j['text'], duyulan=x['metin'], bozuk=x['bozuk'],
                             oran=round(difflib.SequenceMatcher(None, norm(j['text']), norm(x['metin'])).ratio(), 2)) for j, x in zip(batch, a)]
        return [dict(id=j['ids'][0], beklenen=j['text'], duyulan=None, bozuk='', oran=None) for j in batch]
    finally: shutil.rmtree(d, ignore_errors=True)
if __name__ == '__main__':
    os.makedirs(tts.D + '/cache', exist_ok=True)
    ap = argparse.ArgumentParser(); ap.add_argument('--speaker', default='Sarah'); ap.add_argument('--gemini', type=int, default=0)
    ap.add_argument('--ids', help='virgullu id listesi'); ap.add_argument('--batch', type=int, default=20); ap.add_argument('--workers', type=int, default=4); ap.add_argument('--seed', type=int, default=1)
    a = ap.parse_args(); out = tts.D + '/cache/denetim.json'
    J = [j for j in tts.jobs(a.speaker) if tts.exists(j['ids'][0])]
    if a.ids: want = set(a.ids.split(',')); pick = [j for j in J if j['ids'][0] in want]
    else: random.seed(a.seed); pick = random.sample(J, min(a.gemini, len(J)))
    old = json.load(open(out, encoding='utf8')) if os.path.exists(out) else {}
    if not a.ids: pick = [j for j in pick if j['ids'][0] not in old]
    B = [pick[i:i + a.batch] for i in range(0, len(pick), a.batch)]
    with ThreadPoolExecutor(a.workers) as ex:
        for res in ex.map(listen, B):
            for r in res:
                if r['duyulan'] is None: print('DINLENEMEDI', r['id']); continue
                old[r['id']] = r
                if r['oran'] < .8 or r['bozuk']: print(r['oran'], r['id'], '|', r['beklenen'], '|', r['duyulan'], '|', r['bozuk'])
            json.dump(old, open(out, 'w', encoding='utf8'), ensure_ascii=False, indent=0)
    print(len(pick), 'dinletildi; toplam kayit', len(old))
