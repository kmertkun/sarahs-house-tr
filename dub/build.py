# tables.json (oyundan cikarilan en/shared tablolar) -> lines.tsv + speakers.json
# tables.json depoda yok; yoksa satirlar lines.tsv'den okunur.
import collections, csv, json, os, re
D = os.path.dirname(os.path.abspath(__file__))
TABLES, LINES = D + '/tables.json', D + '/lines.tsv'

def esc(s): return s.replace('\r', '\\r').replace('\n', '\\n').replace('\t', '\\t')

CHAT = {'Chat','Chats','ChatConv','ChatConvo','ChatChat','ChatCOnverssation','ChatWithSarah',
        'ChatStepmom','SrTextChat','ChatHistory','1AreYouHomeChat','ChatConversations'}
# acik cinsel sahne adlari (anahtar parcasi)
NAME_X = re.compile(r'HScene|BJ(?![a-z])|Bj(?![a-z])|HJ(?![a-z])|Hj(?![a-z])|Blowjob|Handjob|Titjob|Boobjob|Footjob|Sex(?!y)|SEX|'
                    r'Fuck(?!It|You|Off|ed)|Mast(?!Room|er)|Cum|Cunni|Doggy|Missionary|Cowgirl|Orgasm|Finger(?!print)|SrSuck|Lick|Creampie|Anal(?![a-z])')
# acik cinsel sozcukler (satir metni)
WORD_X = re.compile(r"\b(cocks?|dicks?|pussy|cunt|cum(ming|s)?|blow ?job|hand ?job|tits?|titties|boobs?|nipples?|orgasm|"
                    r"clit|semen|sperm|horny|masturbat\w*|jerk(ing)? (me |you |it )?off|suck(ing)? (on )?(it|me|my|your)|fuck(ing)? (me|you|her)\b|"
                    r"inside me|inside of me|so wet|your shaft|my shaft|erection|boner|hard[- ]on)\b", re.I)

# elle isaretlenen sahneler (koordinator listesi): onek / anahtar parcasi
MANUAL_X = re.compile(r'^Dialogs_Story_Intro_0_|^Dialogs_Story_Intro_26(?!\d)|^Dialogs_Story_Intro01_4_LucyRoom_10(?!\d)|'
                      r'^Dialogs_Story_Story4_Lucy_Party_SpinTheBottle_LucyKiss_2_Moan|^Dialogs_Story_Story6_Sarah_Corruption_12(?!\d)|'
                      r'^Dialogs_Story_Story5_Sarah_SadSofa_7_Suck|^Dialogs_Story_Story6_Sarah_5_Dream|^Dialogs_Story_Story6_Sarah_Love_3_KissingMastRoom_3_Moan|'
                      r'Stretch2TouchBoobs|Gym_Toilet')

def nat(tok):
    m = re.match(r'(\d*)(.*)', tok)
    return (int(m[1]) if m[1] else 10**9,
            tuple((0, int(x), '') if x.isdigit() else (1, 0, x.lower()) for x in re.split(r'(\d+)', m[2]) if x))

def chapter(p):
    if len(p) > 2 and p[1] == 'Story':
        c = p[2]
        if c == 'Intro': return (0, 0)
        if c == 'Intro01': return (0, 1)
        m = re.match(r'Story(\d+)', c)
        if m: return (0, int(m[1]))
    g = p[1] if len(p) > 1 else p[0]
    order = ['GroceryStory','Sarah','Lucy','Mia','Lisa','Benjamin','Generic','Actions','Cutscene','HScene']
    return (1, order.index(g) if g in order else len(order))

def parse(coll, key):
    """Anahtardan (kind, speaker, order, scene, siralama) cikarir."""
    p = key.split('_')
    order, speaker, scene = 0, '', p[:]
    if coll != 'Dialogs' or len(p) < 3:
        kind = 'ui'
    elif p[-1].isdigit() and p[-2] == 'Option':
        kind, speaker, order, scene = 'option', 'Player', int(p[-1]), p[:-2]
    elif p[-1] == 'OptionText':
        kind, speaker, scene = 'option', 'Player', p[:-1]
    elif 'dialogItems' in p:
        j = p.index('dialogItems')
        kind, speaker, scene = 'dialog', p[j-2], p[:j-2]
    elif p[-1].isdigit():
        kind, speaker, order, scene = 'dialog', 'Narrator', int(p[-1]), p[:-1]
    elif p[-1] == 'FewWeeksLater':
        kind = 'ui'
    else:
        speaker = p[-1]
        if p[-2].isdigit(): order, scene = int(p[-2]), p[:-2]
        else: scene = p[:-1]
        kind = 'chat' if CHAT & set(p) else 'dialog'
    if coll == 'Dialogs': sk = (0, chapter(p), tuple(nat(x) for x in scene[1:]), order, key)
    else: sk = (1, (['MainMenuUI','UI','GenericLines','QuestNames','QuestDescriptions'].index(coll), 0), tuple(nat(x) for x in p), 0, key)
    return dict(sk=sk, key=key, speaker=speaker, kind=kind, order=order, scene='_'.join(scene), coll=coll)

def unesc(s): return re.sub(r'\\([rnt])', lambda m: {'r': '\r', 'n': '\n', 't': '\t'}[m[1]], s)

TEST = ('ChatConversations_', 'Assets_Resources_', 'Dialogs_Test')
why = {}

def from_tables():
    """Oyundan cikarilan tables.json (depoda yok) -> satirlar; acik sahneleri isaretler."""
    with open(TABLES, encoding='utf8') as f: t = json.load(f)
    rows = [dict(parse(coll, t['shared'][coll][i]), id=i, en=en, skip=0)
            for coll in ('Dialogs', 'QuestNames', 'QuestDescriptions', 'UI', 'GenericLines', 'MainMenuUI')
            for i, en in t['en'][coll].items()]
    rows.sort(key=lambda r: r['sk'])
    hits = collections.Counter(r['scene'] for r in rows if r['coll'] == 'Dialogs' and WORD_X.search(r['en']))
    size = collections.Counter(r['scene'] for r in rows)
    for r in rows:
        if r['key'].startswith(TEST): r['skip'] = 1; continue
        if r['coll'] != 'Dialogs': continue
        s = r['scene']
        if MANUAL_X.search(r['key']): r['skip'] = 1
        elif NAME_X.search(s.replace("MorningAfterHJ", "")): r['skip'] = 1; why[s] = 'name'
        elif hits[s] >= 3 or (hits[s] == 2 and size[s] <= 12): r['skip'] = 1; why[s] = 'words %d/%d' % (hits[s], size[s])
        elif WORD_X.search(r['en']): r['skip'] = 1
    return rows

def from_lines():
    """Temiz klon: lines.tsv zaten sirali ve isaretli."""
    with open(LINES, encoding='utf8', newline='') as f:
        return [dict(parse(r['coll'], r['key']), id=r['id'], en=unesc(r['en']), skip=int(r['skip']))
                for r in csv.DictReader(f, delimiter='\t', quoting=csv.QUOTE_NONE)]

rows = from_tables() if os.path.exists(TABLES) else from_lines()

def write():
    with open(LINES, 'w', encoding='utf8', newline='\n') as f:
        f.write('id\tkey\tspeaker\tkind\torder\ten\tskip\tcoll\n')
        for r in rows:
            f.write('\t'.join([r['id'], r['key'], r['speaker'], r['kind'], str(r['order']), esc(r['en']), str(r['skip']), r['coll']]) + '\n')
    sp = collections.defaultdict(list)
    for r in rows:
        if r['kind'] != 'ui' and not r['key'].startswith(TEST): sp[r['speaker']].append(r)
    out = {}
    for name, l in sorted(sp.items(), key=lambda x: -sum(r['kind'] == 'dialog' for r in x[1])):
        d = [r for r in l if r['kind'] == 'dialog']
        v = [r for r in d if not r['skip']]
        s = [r['en'] for r in v if 30 <= len(r['en']) <= 140] or [r['en'] for r in l if not r['skip']]
        out[name] = dict(lines=len(l), chars=sum(len(r['en']) for r in l), dialog_lines=len(d), dialog_chars=sum(len(r['en']) for r in d),
                         voiced_lines=len(v), voiced_chars=sum(len(r['en']) for r in v),
                         samples=s[::max(1, len(s) // 5)][:5])
    json.dump(out, open(D + '/speakers.json', 'w', encoding='utf8', newline='\n'), ensure_ascii=False, indent=1)
    print('rows', len(rows), 'skip', sum(r['skip'] for r in rows), collections.Counter(r['kind'] for r in rows))
    print(' '.join(f"{k}:{v['voiced_lines']}/{v['voiced_chars']}" for k, v in out.items()))
    print('name-skipped scenes', sum(v == 'name' for v in why.values()))
    print([s.replace('Dialogs_', '') for s, v in why.items() if v == 'name' and 'HScene' not in s])
    print('word-skipped', [(s.replace('Dialogs_', ''), v) for s, v in why.items() if v != 'name'])

if __name__ == '__main__': write()
