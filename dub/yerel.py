#!/usr/bin/env python3
# Tum sesleri bilgisayarda olcer: sure/karakter, bas-son sessizlik, seviye, kirpilma. Sonuc cache/yerel.json
import json, os, re, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import tts
def one(j):
    p = tts.path(j['ids'][0])
    r = subprocess.run(['ffmpeg', '-v', 'error', '-i', p, '-ac', '1', '-ar', '16000', '-f', 's16le', '-'], capture_output=True)
    x = np.frombuffer(r.stdout, np.int16).astype(np.float32) / 32768
    if r.returncode or len(x) < 800: return dict(id=j['ids'][0], text=j['text'], hata='acilmiyor')
    f = np.sqrt((x[:len(x) // 320 * 320].reshape(-1, 320) ** 2).mean(1) + 1e-12); db = 20 * np.log10(f)
    v = np.where(db > max(-50, db.max() - 35))[0]; seg = db[v]
    gap = int(np.diff(v).max()) * .02 if len(v) > 1 else 0
    n = len(re.sub(r'[^\w]', '', j['text']))
    return dict(id=j['ids'][0], sp=j['speaker'], text=j['text'], n=n, sure=round(len(x) / 16000, 2), konusma=round((v[-1] - v[0] + 1) * .02, 2), son=round(len(x) / 16000 - v[-1] * .02, 2),
                bosluk=round(gap, 2), rms=round(float(10 * np.log10((10 ** (seg / 10)).mean())), 1), tepe=round(float(20 * np.log10(abs(x).max() + 1e-9)), 1))
if __name__ == '__main__':
    os.makedirs(tts.D + '/cache', exist_ok=True)
    WHO = os.environ.get('DUB_WHO', 'Sarah')
    J = [j for j in tts.jobs(WHO) if tts.exists(j['ids'][0])]; t = time.time()
    with ThreadPoolExecutor(6) as ex: R = list(ex.map(one, J))
    bad = [r for r in R if 'hata' in r]; R = [r for r in R if 'hata' not in r]
    fit = np.polyfit([r['n'] for r in R], [r['konusma'] for r in R], 1); S = []
    med = {s: float(np.median([r['rms'] for r in R if r['sp'] == s])) for s in {r['sp'] for r in R}}
    for r in R:
        e = float(np.polyval(fit, r['n'])); w = []
        if r['konusma'] > e * 1.6 + .5: w.append('uzun')
        if r['konusma'] < e * .55 - .1: w.append('kisa')
        if r['bosluk'] > 1.2: w.append('bosluk')
        if r['son'] > 1.2: w.append('sonu bos')
        if abs(r['rms'] - med[r['sp']]) > 8: w.append('seviye')
        if w: S.append(dict(r, neden=w))
    json.dump(dict(med=med, supheli=S, acilmayan=bad, hepsi=R), open(tts.D + '/cache/yerel.json', 'w', encoding='utf8'), ensure_ascii=False)
    q = lambda k: np.round(np.percentile([r[k] for r in R], [0, 5, 50, 95, 100]), 1).tolist()
    print(len(R), 'ses, acilmayan', len(bad), '| supheli', len(S), '| sure modeli', fit.round(3).tolist(), '| rms', q('rms'), 'tepe', q('tepe'), '|', round(time.time() - t), 'sn')
    for r in S[:int(sys.argv[1]) if len(sys.argv) > 1 else 40]: print(r['sp'], r['neden'], r['id'], r['konusma'], r['bosluk'], r['son'], r['rms'], '|', r['text'])
