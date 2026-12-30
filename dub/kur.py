#!/usr/bin/env python3
# Ham sesleri (DUB_AUDIO, DUB_WHO) ayni seviyeye getirip oyuna ekler.
import json, os, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import tts
SRC = tts.AUDIO; NEW = tts.MOD + '/audio_yeni'; DST = tts.MOD + '/audio'; OLD = tts.MOD + '/audio_eski'; HEDEF = -13.5
def conv(a):
    src, dst, g = a
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', src, '-af', f'volume={g:.1f}dB,alimiter=limit=0.89:attack=2:release=60:level=0', '-ar', '44100', '-ac', '1', '-b:a', '96k', dst], check=True)
if __name__ == '__main__':
    assert os.path.abspath(SRC) != os.path.abspath(DST), 'DUB_AUDIO ham klasoru gostermeli'
    med = json.load(open(tts.D + '/cache/yerel.json', encoding='utf8'))['med']      # her sesin kendi seviyesi
    J = [j for j in tts.jobs(os.environ.get('DUB_WHO', 'Sarah')) if tts.exists(j['ids'][0])]
    shutil.rmtree(NEW, ignore_errors=True); os.makedirs(NEW)
    with ThreadPoolExecutor(6) as ex: list(ex.map(conv, [(tts.path(j['ids'][0]), f"{NEW}/{j['ids'][0]}.mp3", HEDEF - med[j['speaker']]) for j in J]))
    for j in J:
        for i in j['ids'][1:]: shutil.copyfile(f"{NEW}/{j['ids'][0]}.mp3", f'{NEW}/{i}.mp3')
    print({k: round(HEDEF - v, 1) for k, v in med.items()}, len(J), 'ses,', len(os.listdir(NEW)), 'dosya')
    if '--koy' in sys.argv:       # mevcut klasore ekler, ayni adli dosyayi degistirir
        os.makedirs(DST, exist_ok=True)
        for f in os.listdir(NEW): os.replace(f'{NEW}/{f}', f'{DST}/{f}')
        os.rmdir(NEW); print('oyuna kondu:', len(os.listdir(DST)), 'dosya')
