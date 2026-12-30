#!/usr/bin/env python3
# ElevenLabs ile Turkce dublaj. Var olan mp3 atlanir, yani kaldigi yerden devam eder.
#   python dub\tts.py --dry-run
#   python dub\tts.py --max-credits 9000 [--workers 3]
# Anahtar yalnizca ELEVENLABS_API_KEY ortam degiskeninden okunur.
import argparse, collections, csv, json, math, os, re, shutil, sys, threading, time
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait

D = os.path.dirname(os.path.abspath(__file__))
MOD = os.path.normpath(D + '/../sarahs-house-win/TRMod')
AUDIO = os.environ.get('DUB_AUDIO') or MOD + '/audio'
API = 'https://api.elevenlabs.io/v1'
MODEL = 'eleven_flash_v2_5'
FEMALE = {'Sarah', 'Lucy', 'Mia', 'Lisa', 'Olivia', 'Sophie', 'Emma', 'Granny', 'Receptionist', 'LastSpoken'}
ALIAS = {'Narrator': 'GM', 'dnd': 'GM'}
# @{player} + ek -> zamir
SUFFIX = [(r"(?:n?[ıiuü]n)", 'senin'), (r"(?:y?[ae])", 'sana'), (r"(?:y?[ıiuü])", 'seni'),
          (r"(?:d[ae]n|t[ae]n)", 'senden'), (r"(?:d[ae]|t[ae])", 'sende'), (r"(?:y?l[ae])", 'seninle')]

def read_tsv(path):
    with open(path, encoding='utf8', newline='') as f:
        return list(csv.DictReader(f, delimiter='\t', quoting=csv.QUOTE_NONE))

def clean(s):
    s = re.sub(r'\\[nrt]', ' ', s)
    s = s.replace('<3', ' ')
    s = re.sub(r'<[^<>]*>', ' ', s)          # <shake>, <?emotion=14>
    s = re.sub(r'\*[^*]*\*', ' ', s)         # *Beep*, *oksurur*
    P = r'(?:@\{player\}|\{@player\})'
    for suf, word in SUFFIX:
        s = re.sub(P + "['’]" + suf + r'(?!\w)', word, s)
    s = re.sub(P + r"(?:['’]\w+)?(?:\s+(?:[Bb]ey|[Hh]anım))?", '\x00', s)
    s = re.sub(r'\s*,\s*\x00', '', s)        # "Hey, X!"  -> "Hey!"
    s = re.sub(r'\x00\s*[,:]\s*', '', s)     # "X, gel"   -> "gel"
    s = s.replace('\x00', '')
    s = re.sub(r'@\{item\}|\{@?\w+\}', 'bunu', s)
    s = s.replace('"', '').replace('“', '').replace('”', '')
    s = re.sub(r'\s+', ' ', s)
    s = re.sub(r'\s+([,.!?…])', r'\1', s).strip(' ,;:-~')
    if not re.search(r'[^\W\d_]|\d', s): return ''
    return s[0].replace('i', 'İ').upper() + s[1:]

def chapter(key):
    m = re.match(r'Dialogs_Story_(Intro01|Intro|Story\d+)_', key)
    return m[1] if m else 'Diger'

# yalnizca ses olan satirlar (Ahhh, Mmmh): yapay sesle kotu cikar, sessiz birakilir
SOUND = re.compile(r'(?:[aeoıiuü]*(?:h{1,}|y{2,}|ğ{2,}|gh+)|[aeıou]{2,}|[ıi]?m{2,}h*|m*h+m{3,}|n+g*h+|hıı+h?|mhm{2,}|cık)', re.I)
def only_sound(t):
    return all(SOUND.fullmatch(w) for w in re.findall(r'[^\W\d_]+', t.lower())) and bool(re.search(r'[^\W\d_]', t))

def wanted(sp, only):
    """'Lucy,Mia' = yalnizca bunlar; '-Player,Benjamin' = bunlar disindaki herkes"""
    return sp not in only[1:].split(',') if only[0] == '-' else sp in only.split(',')

def jobs(only=None):
    lines = read_tsv(D + '/lines.tsv')       # hikaye sirasi
    tr = {r['id']: r['tr'] for r in read_tsv(MOD + '/tr.tsv')}
    out, groups, prev = [], {}, ('', '', '')
    for r in lines:
        if r['kind'] != 'dialog' or r['skip'] != '0' or not tr.get(r['id']): continue
        text = clean(tr[r['id']])
        if not text: continue
        conv = r['key'].rsplit('_', 2)[0]
        before = prev[2] if prev[:2] == (r['speaker'], conv) else ''
        prev = (r['speaker'], conv, text)
        if only and (not wanted(r['speaker'], only) or only_sound(text)): continue
        whisper = '<whisper>' in tr[r['id']]
        k = (r['speaker'], text)
        if k not in groups:
            groups[k] = dict(before=before, whisper=whisper, speaker=r['speaker'], text=text, ids=[], chapter=chapter(r['key']))
            out.append(groups[k])
        groups[k]['ids'].append(r['id'])
    return out

def voice_for(voices, speaker):
    for name in (speaker, ALIAS.get(speaker), 'default_female' if speaker in FEMALE else 'default_male'):
        v = voices.get(name)
        if v and v.get('voice_id'): return v
    return None

def path(i): return f'{AUDIO}/{i}.mp3'
def exists(i): return os.path.isfile(path(i)) and os.path.getsize(path(i)) > 0

def copy_group(job):
    """Grupta bir dosya varsa digerlerine kopyala. Dosya varsa True."""
    src = next((i for i in job['ids'] if exists(i)), None)
    if not src: return False
    for i in job['ids']:
        if not exists(i):
            shutil.copyfile(path(src), path(i) + '.part')
            os.replace(path(i) + '.part', path(i))
    return True

def dry_run(all_jobs, voices, rate, limit):
    stat = collections.OrderedDict()
    for j in all_jobs:
        s = stat.setdefault(j['chapter'], [0, 0, 0, 0])
        s[0] += len(j['ids']); s[1] += 1
        if not any(exists(i) for i in j['ids']): s[2] += 1; s[3] += len(j['text'])
    print(f'{"bolum":8} {"satir":>6} {"benzersiz":>9} {"eksik":>6} {"karakter":>9} {"~kredi":>8} {"kumulatif":>9}')
    total = 0
    for c, (lines, uniq, miss, chars) in stat.items():
        total += chars
        print(f'{c:8} {lines:6} {uniq:9} {miss:6} {chars:9} {math.ceil(chars * rate):8} {math.ceil(total * rate):9}')
    first = next(iter(stat), None)
    print(f'\nTOPLAM uretilecek: {total} karakter, ~{math.ceil(total * rate)} kredi (oran {rate}/karakter)')
    if first: print(f'ILK BOLUM ({first}): {stat[first][3]} karakter, ~{math.ceil(stat[first][3] * rate)} kredi')
    missing = sorted({j['speaker'] for j in all_jobs if not voice_for(voices, j['speaker'])})
    if missing: print('Sesi tanimli olmayan konusanlar:', ', '.join(missing))
    if limit:
        spent = n = 0
        for j in all_jobs:
            if any(exists(i) for i in j['ids']): continue
            cost = len(j['text']) * rate
            if spent + cost > limit: break
            spent += cost; n += 1
        print(f'--max-credits {limit}: ilk {n} benzersiz satir uretilir (~{math.ceil(spent)} kredi)')

class Stop(Exception):
    pass

def remaining(session, state):
    """Kalan karakter kotasi; anahtarin okuma izni yoksa None."""
    if state.get('no_quota'): return None
    r = request(session, 'GET', API + '/user/subscription', soft=True)
    if r is None:
        state['no_quota'] = True
        print('Uyari: kota okunamiyor (anahtarda user_read izni yok olabilir); yalnizca --max-credits uygulanacak.')
        return None
    j = r.json()
    return j['character_limit'] - j['character_count']

def request(session, method, url, soft=False, **kw):
    import requests
    for attempt in range(8):
        try:
            r = session.request(method, url, timeout=90, **kw)
        except requests.RequestException as e:
            if attempt >= 4: raise Stop(f'baglanti hatasi: {type(e).__name__}')
            time.sleep(2 ** attempt); continue
        if r.status_code == 200: return r
        body = r.text[:300]
        if soft and r.status_code in (401, 403) and 'permission' in body: return None
        if r.status_code in (401, 402, 403) or 'quota' in body.lower():
            raise Stop(f'HTTP {r.status_code} (anahtar/odeme/kota): {body}')
        if r.status_code == 429 or r.status_code >= 500 or 'already_running' in body:
            try: wait = float(r.headers.get('retry-after'))
            except (TypeError, ValueError): wait = min(60, 2 ** attempt * 2)
            print(f'HTTP {r.status_code}, {wait:.0f} sn bekleniyor...', flush=True)
            time.sleep(wait); continue
        raise Stop(f'HTTP {r.status_code}: {body}')
    raise Stop('cok fazla deneme (429/5xx)')

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--max-credits', type=int, help='bu calistirmada harcanacak en fazla kredi (uretim icin zorunlu)')
    ap.add_argument('--dry-run', action='store_true')
    ap.add_argument('--rate', type=float, default=0.2, help='karakter basina tahmini kredi (flash v2.5 ~0.2); gercek maliyet character-cost basligindan toplanir')
    ap.add_argument('--workers', type=int, default=3, help='ayni anda istek sayisi')
    ap.add_argument('--speaker', help='yalnizca bu karakter')
    a = ap.parse_args()
    if not a.dry_run and not a.max_credits: ap.error('--max-credits zorunlu (ya da --dry-run)')
    try:
        with open(D + '/voices.json', encoding='utf-8-sig') as f: voices = json.load(f)
    except FileNotFoundError:
        voices = {}
    all_jobs = jobs(a.speaker)
    if a.dry_run:
        dry_run(all_jobs, voices, a.rate, a.max_credits)
        return
    key = os.environ.get('ELEVENLABS_API_KEY', '').strip()
    if not key: sys.exit('ELEVENLABS_API_KEY ortam degiskeni yok.')
    missing = sorted({j['speaker'] for j in all_jobs if not voice_for(voices, j['speaker'])})
    if missing: sys.exit('voices.json eksik; sesi olmayan konusanlar: ' + ', '.join(missing))

    os.makedirs(AUDIO, exist_ok=True)
    produce(all_jobs, voices, key, a.max_credits, a.rate, max(1, a.workers))

def produce(all_jobs, voices, key, limit, base_rate, workers):
    import requests
    local = threading.local()

    def session():
        if not hasattr(local, 's'):
            local.s = requests.Session()
            local.s.headers['xi-api-key'] = key
        return local.s

    def generate(job):
        v = voice_for(voices, job['speaker'])
        body = {'text': job['text'], 'model_id': v.get('model', MODEL), 'language_code': 'tr'}
        if '_v4' in body['model_id']:
            if job['whisper']: body['text'] = '[whispers] ' + body['text']
            if job['before']: body['previous_text'] = job['before']
        if v.get('settings'): body['voice_settings'] = v['settings']
        r = request(session(), 'POST', f"{API}/text-to-speech/{v['voice_id']}",
                    params={'output_format': 'mp3_44100_64'}, json=body)
        tmp = path(job['ids'][0]) + '.part'
        with open(tmp, 'wb') as f: f.write(r.content)
        os.replace(tmp, path(job['ids'][0]))
        copy_group(job)
        billed = r.headers.get('character-cost', '')
        return int(billed) if billed.isdigit() else None

    spent, made, billed_sum, billed_chars, state = 0.0, 0, 0, 0, {}
    inflight = {}                              # future -> (job, ayrilan kredi)
    queue = collections.deque(all_jobs)        # hikaye sirasi; sira atlanmaz
    stop = None
    with ThreadPoolExecutor(workers) as ex:
        try:
            while queue or inflight:
                # ilk yanit gelene kadar tek istek: gercek orani gormeden paralel harcama yapma
                slots = workers if made else 1
                while queue and not stop and len(inflight) < slots:
                    job = queue[0]
                    if copy_group(job): queue.popleft(); continue
                    rate = max(base_rate, billed_sum / billed_chars) if billed_chars else base_rate
                    cost = len(job['text']) * rate
                    reserved = sum(c for _, c in inflight.values())
                    if spent + reserved + cost > limit:
                        if not inflight: stop = f'--max-credits {limit} sinirina gelindi.'
                        break
                    try:
                        if state.get('at') is None or made - state['at'] >= 20: state['left'] = remaining(session(), state); state['at'] = made; state['spent'] = spent
                        left = None if state['left'] is None else state['left'] - (spent - state['spent'])
                    except Stop as e:
                        stop = 'Duruldu: ' + str(e); break
                    if left is not None and left < reserved + cost:
                        if not inflight: stop = f'Kota yetersiz (kalan {left}).'
                        break
                    queue.popleft()
                    inflight[ex.submit(generate, job)] = (job, cost)
                if not inflight:
                    if stop or not queue: break
                    continue
                done, _ = wait(inflight, return_when=FIRST_COMPLETED)
                for f in done:
                    job, cost = inflight.pop(f)
                    try:
                        billed = f.result()
                    except Stop as e:
                        stop = stop or 'Duruldu: ' + str(e); continue
                    if billed is None:
                        spent += cost
                    else:
                        spent += billed; billed_sum += billed; billed_chars += len(job['text'])
                    made += 1
                    if made % 25 == 0: print(f'{made} ses, {spent:.0f}/{limit} kredi', flush=True)
        except KeyboardInterrupt:
            stop = 'Kesildi.'
            ex.shutdown(cancel_futures=True)
    if stop: print(stop.replace(key, '***'))
    real = f' ({billed_sum} kredi character-cost basligindan, {billed_sum / billed_chars:.2f}/karakter)' if billed_chars else ''
    print(f'Bitti: {made} yeni ses, ~{spent:.0f} kredi harcandi{real}. Tekrar calistirinca kaldigi yerden surer.')

if __name__ == '__main__':
    main()
