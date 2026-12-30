# Sarah icin ses adaylari: ayni replik, farkli ses + model. Var olan dosya atlanir.
import json, os, sys, requests
from concurrent.futures import ThreadPoolExecutor
D = os.path.dirname(os.path.abspath(__file__)); OUT = D + '/samples/sarah'
H = {'xi-api-key': os.environ['ELEVENLABS_API_KEY'].strip()}
T = 'Oh, seni çok özledim! Konuşacak çok şeyimiz var ama... hâlâ yemek yapmayı bitirmem lazım. {}Merak etme, sorun yok. Ama yüzünü görmeliydin!'
V = {'Aylin': 'XhrBZYWm5eJXPpF6Jd9o', 'Deniz': 'DOeQSfH26xEHKDVw9sJ9', 'Kardelen': 'LvFxTamtOiqhqMaPwk9Z',
     'Bade': 'yLicw52DLpAN2Snhr13z', 'Sindirella': '4HclTlBfboI5cdK18dRI'}
M = {'turbo': 'eleven_v4_turbo', 'v4': 'eleven_v4'}
def one(a):
    name, m = a; p = f'{OUT}/{name}_{m}.mp3'
    if os.path.exists(p): return name, m, 'var'
    if m == 'eski':
        b = dict(text=T.format(''), model_id='eleven_flash_v2_5', language_code='tr',
                 voice_settings=dict(stability=.42, similarity_boost=.8, style=0, speed=1.0))
    else:
        b = dict(text=T.format('[laughs softly] '), model_id=M[m], language_code='tr', voice_settings=dict(stability=.5))
    r = requests.post(f'https://api.elevenlabs.io/v1/text-to-speech/{V[name]}', params={'output_format': 'mp3_44100_128'}, headers=H, json=b, timeout=120)
    if r.status_code != 200: return name, m, r.status_code, r.text[:300]
    open(p, 'wb').write(r.content)
    return name, m, len(r.content), 'kredi', r.headers.get('character-cost'), 'karakter', len(b['text'])
jobs = [tuple(x.split(':')) for x in sys.argv[1:]] or [(n, m) for n in V for m in M] + [('Sindirella', 'eski')]
with ThreadPoolExecutor(3) as ex:
    for r in ex.map(one, jobs): print(*r)
