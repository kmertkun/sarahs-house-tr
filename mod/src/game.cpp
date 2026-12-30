// Oyun mantigi: ceviri tablosu, konusma takibi, sahne atlama. Hepsi ana thread'de.
#include "common.h"
#include <stdio.h>
#include <math.h>
#include <functional>
#include <set>
#include <map>
#include <unordered_map>
#include <unordered_set>
using O = Il2CppObject *;
Settings g_set;
static std::wstring g_status;
static bool g_debug;
static void FcOff(const wchar_t *);
const SceneItem kScenes[] = {{"MainMenu", L"Ana menü"}, {"home", L"Ev"}, {"SampleScene", L"Ana oyun (yeni oyun açar)"},
    {"cafe", L"Kafe"}, {"restaurant", L"Restoran"}, {"bar", L"Bar"}, {"bus", L"Otobüs"}, {"taxi", L"Taksi"},
    {"car", L"Araba"}, {"store", L"Mağaza"}, {"flowershop", L"Çiçekçi"}, {"gym", L"Spor salonu"}, {"park", L"Park"},
    {"quietspot", L"Sessiz köşe"}, {"beach", L"Plaj"}, {"hotel", L"Otel"}, {"club_entrance", L"Kulüp girişi"},
    {"club", L"Kulüp"}, {"partyhouse", L"Parti evi"}, {"loveroom", L"Aşk odası"}, {"dnd_pre", L"Masa oyunu (giriş)"},
    {"dnd", L"Masa oyunu"}, {"srdream", L"Rüya"}, {"srdreamblack", L"Rüya (karanlık)"}, {"Disclamer", L"Uyarı ekranı"}};
const int kSceneCount = (int)_countof(kScenes);

// ---------- il2cpp yardimcilari ----------
static Il2CppClass *Cls(const char *ns, const char *name) {
  static std::unordered_map<std::string, Il2CppClass *> cache;
  std::string k = std::string(ns) + "." + name;
  auto f = cache.find(k);
  if (f != cache.end())
    return f->second;
  size_t n = 0;
  auto as = il::domain_get_assemblies(il::domain_get(), &n);
  Il2CppClass *c = nullptr;
  for (size_t i = 0; i < n && !c; i++)
    c = il::class_from_name(il::assembly_get_image(as[i]), ns, name);
  if (!c)
    Log("sinif yok: %s", k.c_str());
  else
    il::runtime_class_init(c);
  return cache[k] = c;
}

static const MethodInfo *Mth(Il2CppClass *c, const char *n, int argc) {
  if (!c)
    return nullptr;
  const MethodInfo *m = nullptr;
  for (Il2CppClass *k = c; k && !m; k = il::class_get_parent(k))
    m = il::class_get_method_from_name(k, n, argc);
  if (!m)
    Log("metot yok: %s.%s/%d", il::class_get_name(c), n, argc);
  return m;
}

// Asiri yuklenmis metotlar icin: ilk parametre tipinin adiyla sec
static const MethodInfo *MthT(Il2CppClass *c, const char *n, int argc, const char *p0) {
  if (!c)
    return nullptr;
  void *it = nullptr;
  while (const MethodInfo *m = il::class_get_methods(c, &it))
    if (!strcmp(il::method_get_name(m), n) && (int)il::method_get_param_count(m) == argc) {
      char *t = il::type_get_name(il::method_get_param(m, 0));
      bool ok = !strcmp(t, p0);
      il::free(t);
      if (ok)
        return m;
    }
  Log("metot yok: %s.%s(%s)", il::class_get_name(c), n, p0);
  return nullptr;
}

static bool g_ok;

static O Inv(const MethodInfo *m, void *self, std::initializer_list<void *> a = {}) {
  g_ok = false;
  if (!m)
    return nullptr;
  O ex = nullptr;
  void *args[8] = {};
  int i = 0;
  for (void *x : a)
    args[i++] = x;
  O r = il::runtime_invoke(m, self, args, &ex);
  if (ex) {
    char b[600];
    il::format_exception(ex, b, sizeof b);
    Log("istisna %s: %s", il::method_get_name(m), b);
    return nullptr;
  }
  g_ok = true;
  return r;
}

template <class T> static T Unbox(O o, T d) {
  return o ? *(T *)il::object_unbox(o) : d;
}

static int Off(Il2CppClass *c, const char *f) {
  FieldInfo *x = nullptr;
  for (Il2CppClass *k = c; k && !x; k = il::class_get_parent(k))
    x = il::class_get_field_from_name(k, f);
  if (!x) {
    Log("alan yok: %s.%s", c ? il::class_get_name(c) : "?", f);
    return -1;
  }
  return (int)il::field_get_offset(x);
}

template <class T> static T At(void *o, int off) {
  return o && off >= 0 ? *(T *)((char *)o + off) : T{};
}

static O Static(Il2CppClass *c, const char *f) {
  if (!c)
    return nullptr;
  FieldInfo *x = il::class_get_field_from_name(c, f);
  O v = nullptr;
  if (x)
    il::field_static_get_value(x, &v);
  return v;
}

static bool Alive(O o) {
  return o && At<void *>(o, 0x10);
} // UnityEngine.Object.m_CachedPtr

static std::wstring S(void *s) {
  auto x = (Il2CppString *)s;
  return x ? std::wstring(x->c, x->len) : L"";
}

static O Str(const std::wstring &w) {
  return (O)il::string_new_utf16(w.data(), (int32_t)w.size());
}

static Il2CppArray *FindAll(Il2CppClass *c) {
  if (!c)
    return nullptr;
  static const MethodInfo *m = MthT(Cls("UnityEngine", "Resources"), "FindObjectsOfTypeAll", 1, "System.Type");
  return (Il2CppArray *)Inv(m, nullptr, {il::type_get_object(il::class_get_type(c))});
}

struct DictEntry {
  int hash, next;
  void *key;
  void *val;
}; // Dictionary<8 bayt, 8 bayt>.Entry

template <class F> static void EachDict(O d, F f) {
  if (!d)
    return;
  auto es = At<Il2CppArray *>(d, 0x18);
  int n = At<int>(d, 0x20);
  if (!es)
    return;
  auto e = (DictEntry *)es->data;
  for (int i = 0; i < n && i < (int)es->len; i++)
    if (e[i].hash >= 0)
      f(e[i].key, e[i].val);
}

// ---------- ceviri ----------
struct Row {
  std::wstring en, tr, key;
};

static std::unordered_map<int64_t, Row> g_rows;
static std::unordered_map<std::wstring, int64_t> g_byKey, g_byText;
static FILETIME g_tsvTime;
static std::wstring g_tsv, g_audio;
static std::map<std::pair<std::wstring, int64_t>, std::wstring> g_orig; // (tablo|dil, id) -> asil metin

static std::wstring Unesc(const std::wstring &s) {
  std::wstring r;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == L'\\' && i + 1 < s.size()) {
      wchar_t c = s[i + 1];
      if (c == L'n' || c == L'r' || c == L't') {
        r += c == L'n' ? L'\n' : c == L'r' ? L'\r' : L'\t';
        i++;
        continue;
      }
    }
    r += s[i];
  }
  return r;
}

static std::wstring Norm(const std::wstring &s) {
  std::wstring r;
  int d = 0;
  for (wchar_t c : s) {
    if (c == L'<')
      d++;
    else if (c == L'>' && d)
      d--;
    else if (!d && !iswspace(c))
      r += c;
  }
  return r;
}

static bool LoadTsv(bool force) {
  WIN32_FILE_ATTRIBUTE_DATA a;
  if (!GetFileAttributesExW(g_tsv.c_str(), GetFileExInfoStandard, &a))
    return false;
  if (!force && !CompareFileTime(&a.ftLastWriteTime, &g_tsvTime))
    return false;
  FILE *f = _wfsopen(g_tsv.c_str(), L"rb", _SH_DENYNO);
  if (!f)
    return false;
  g_tsvTime = a.ftLastWriteTime;
  std::string b;
  char t[65536];
  size_t n;
  while ((n = fread(t, 1, sizeof t, f)))
    b.append(t, n);
  fclose(f);
  g_rows.clear();
  g_byKey.clear();
  g_byText.clear();
  size_t p = b.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
  int tr = 0, bad = 0;
  bool first = true;
  while (p < b.size()) {
    size_t e = b.find('\n', p);
    if (e == std::string::npos)
      e = b.size();
    std::string l = b.substr(p, e - p);
    p = e + 1;
    if (!l.empty() && l.back() == '\r')
      l.pop_back();
    if (first) {
      first = false;
      continue;
    }
    if (l.empty())
      continue;
    std::vector<std::string> c;
    size_t q = 0;
    for (;;) {
      size_t x = l.find('\t', q);
      c.push_back(l.substr(q, x == std::string::npos ? x : x - q));
      if (x == std::string::npos)
        break;
      q = x + 1;
    }
    int64_t id = c.size() >= 4 ? _strtoi64(c[0].c_str(), nullptr, 10) : 0;
    if (!id) {
      bad++;
      continue;
    }
    Row r;
    r.key = W(c[1]);
    r.en = Unesc(W(c[3]));
    if (c.size() > 4)
      r.tr = Unesc(W(c[4]));
    if (!r.tr.empty()) {
      tr++;
      g_byText.emplace(Norm(r.tr), id);
    }
    g_byText.emplace(Norm(r.en), id);
    g_byKey[r.key] = id;
    g_rows[id] = std::move(r);
  }
  Log("tsv yuklendi: %zu satir, %d ceviri, %d bozuk", g_rows.size(), tr, bad);
  return true;
}

static int g_oEntries = -1;

static void EachEntry(const std::function<void(const std::wstring &, int64_t, O, const std::wstring &)> &f) {
  Il2CppClass *st = Cls("UnityEngine.Localization.Tables", "StringTable");
  Il2CppArray *a = FindAll(st);
  if (!a)
    return;
  static int oE = Off(st, "m_TableEntries"),
             oL = Off(Cls("UnityEngine.Localization.Tables", "LocalizationTable"), "m_LocaleId"),
             oD = Off(Cls("UnityEngine.Localization.Tables", "TableEntry"), "<Data>k__BackingField"),
             oT = Off(Cls("UnityEngine.Localization.Tables", "TableEntryData"), "m_Localized");
  static const MethodInfo *nm = Mth(st, "get_TableCollectionName", 0);
  for (uintptr_t i = 0; i < a->len; i++) {
    O t = (O)a->data[i];
    if (!Alive(t))
      continue;
    std::wstring name = S(Inv(nm, t)) + L"|" + S(At<void *>(t, oL));
    EachDict(At<O>(t, oE), [&](void *k, void *v) {
      O d = At<O>(v, oD);
      if (d)
        f(name, (int64_t)k, (O)v, S(At<void *>(d, oT)));
    });
  }
}

static void RefreshUi() {
  Il2CppClass *c = Cls("UnityEngine.Localization.Components", "LocalizeStringEvent");
  Il2CppArray *a = FindAll(c);
  static const MethodInfo *m = Mth(c, "RefreshString", 0),
                          *en = Mth(Cls("UnityEngine", "Behaviour"), "get_isActiveAndEnabled", 0);
  int n = 0;
  if (a)
    for (uintptr_t i = 0; i < a->len; i++) {
      O o = (O)a->data[i];
      if (Alive(o) && Unbox<bool>(Inv(en, o), false)) {
        Inv(m, o);
        n++;
      }
    }
  Log("arayuz metni yenilendi: %d", n);
}

static uintptr_t TablesStamp() {
  Il2CppArray *a = FindAll(Cls("UnityEngine.Localization.Tables", "StringTable"));
  uintptr_t h = 0;
  if (a)
    for (uintptr_t i = 0; i < a->len; i++)
      h = h * 31 + (uintptr_t)At<void *>(a->data[i], 0x10) + (uintptr_t)At<void *>(a->data[i], g_oEntries);
  return h;
}

static void ApplyTables(bool force) {
  static uintptr_t stamp;
  if (g_oEntries < 0)
    g_oEntries = Off(Cls("UnityEngine.Localization.Tables", "StringTable"), "m_TableEntries");
  uintptr_t now = TablesStamp();
  if (!force && now == stamp)
    return;
  stamp = now; // tablo kumesi degismediyse tarama yok
  static const MethodInfo *set = Mth(Cls("UnityEngine.Localization.Tables", "StringTableEntry"), "set_Value", 1);
  std::map<std::wstring, std::pair<int, int>> stat;
  int changed = 0;
  LARGE_INTEGER q0, q1, fr;
  QueryPerformanceCounter(&q0);
  EachEntry([&](const std::wstring &t, int64_t id, O e, const std::wstring &cur) {
    auto &s = stat[t];
    s.first++;
    auto key = std::make_pair(t, id);
    auto o = g_orig.find(key);
    const std::wstring *want = nullptr;
    auto r = g_rows.find(id);
    if (g_set.sub && r != g_rows.end() && !r->second.tr.empty())
      want = &r->second.tr;
    else if (o != g_orig.end())
      want = &o->second;
    if (want && *want != cur) {
      if (o == g_orig.end())
        g_orig[key] = cur;
      Inv(set, e, {Str(*want)});
      s.second++;
      changed++;
    }
  });
  QueryPerformanceCounter(&q1);
  QueryPerformanceFrequency(&fr);
  if (changed) {
    for (auto &s : stat)
      Log("tablo %s: %d girdi, %d degisti", U8(s.first).c_str(), s.second.first, s.second.second);
    Log("ceviri uygulandi: %d, %.1f ms", changed, (q1.QuadPart - q0.QuadPart) * 1000.0 / fr.QuadPart);
    RefreshUi();
  }
}

// ---------- font ----------
// Oyun fontlarinda Turkce harf eksikse Segoe UI'yi genel yedek font olarak ekler.
static bool AddFallbackFont(Il2CppClass *fa) {
  typedef void (*Fn)(O, O);
  Fn mk = (Fn)il::resolve_icall("UnityEngine.Font::Internal_CreateFontFromPath(UnityEngine.Font,System.String)");
  if (!mk)
    mk = (Fn)il::resolve_icall("UnityEngine.Font::Internal_CreateFontFromPath");
  Log("CreateFontFromPath icall %p", mk);
  if (!mk)
    return false;
  O list = Inv(Mth(Cls("TMPro", "TMP_Settings"), "get_fallbackFontAssets", 0), nullptr);
  if (!list) {
    Log("fallback listesi yok");
    return false;
  }
  wchar_t win[MAX_PATH];
  GetWindowsDirectoryW(win, MAX_PATH);
  O font = il::object_new(Cls("UnityEngine", "Font"));
  mk(font, Str(std::wstring(win) + L"\\Fonts\\segoeui.ttf"));
  if (!Alive(font)) {
    Log("font olusmadi");
    return false;
  }
  O asset = Inv(MthT(fa, "CreateFontAsset", 1, "UnityEngine.Font"), nullptr, {font});
  if (!Alive(asset)) {
    Log("TMP font olusmadi");
    return false;
  }
  il::gchandle_new(asset, false);
  il::gchandle_new(font, false);
  const MethodInfo *hide = Mth(Cls("UnityEngine", "Object"), "set_hideFlags", 1);
  int flags = 52; // DontSave | DontUnloadUnusedAsset
  Inv(hide, asset, {&flags});
  Inv(hide, font, {&flags});
  Inv(Mth(il::object_get_class(list), "Add", 1), list, {asset});
  wchar_t g = L'ğ';
  bool f = false, t = true;
  const MethodInfo *has = MthT(fa, "HasCharacter", 3, "System.Char");
  Log("fallback font eklendi, sag-g var mi: %d", Unbox<bool>(Inv(has, asset, {&g, &f, &t}), false));
  return true;
}

// Fontlar sahneyle birlikte sonradan da yuklenebilir: her font bir kez denetlenir, ilk eksikte yedek eklenir.
// Yedek font genel listeye girdigi icin sonraki butun fontlari da kapsar, ondan sonra denetim biter.
static void FontFallback() {
  static bool done;
  static std::set<int> checked; // GetInstanceID
  static int tries;
  if (done)
    return;
  Il2CppClass *fa = Cls("TMPro", "TMP_FontAsset"), *ob = Cls("UnityEngine", "Object");
  Il2CppArray *a = FindAll(fa);
  if (!a)
    return;
  static const MethodInfo *has = MthT(fa, "HasCharacter", 3, "System.Char"), *nm = Mth(ob, "get_name", 0),
                          *gid = Mth(ob, "GetInstanceID", 0);
  static bool need;
  for (uintptr_t i = 0; i < a->len; i++) {
    O font = (O)a->data[i];
    if (!Alive(font) || !checked.insert(Unbox<int>(Inv(gid, font), 0)).second)
      continue;
    std::wstring miss;
    for (const wchar_t *c = L"ğĞşŞıİçÇöÖüÜ"; *c; c++) {
      wchar_t ch = *c;
      bool fallbacks = true, add = false;
      if (!Unbox<bool>(Inv(has, font, {&ch, &fallbacks, &add}), false))
        miss += ch;
    }
    if (!miss.empty())
      need = true;
    Log("font %s eksik: [%s]", U8(S(Inv(nm, font))).c_str(), U8(miss).c_str());
  }
  if (need)
    done = AddFallbackFont(fa) || ++tries >= 5; // gecici hatada 3 sn sonra yeniden dener
}

// ---------- konusma ----------
static O Dm() {
  O o = Static(Cls("", "DialogManager"), "INSTANCE");
  return Alive(o) ? o : nullptr;
}

static O CurDialog(O dm) {
  static int o = Off(Cls("", "DialogManager"), "<currentDialog>k__BackingField");
  O d = At<O>(dm, o);
  return Alive(d) ? d : nullptr;
}

static int64_t LocId(O ls) {
  if (!ls)
    return 0;
  Il2CppClass *r = Cls("UnityEngine.Localization", "LocalizedReference"),
              *e = Cls("UnityEngine.Localization.Tables", "TableEntryReference");
  static int b = Off(r, "m_TableEntryReference") - 0x10, k = Off(e, "m_KeyId"), n = Off(e, "m_Key");
  int64_t id = At<int64_t>(ls, b + k);
  if (id)
    return id;
  auto f = g_byKey.find(S(At<void *>(ls, b + n)));
  return f == g_byKey.end() ? 0 : f->second;
}

static void PlayIds(const std::vector<int64_t> &ids) {
  std::vector<std::wstring> v;
  if (g_set.dub)
    for (int64_t id : ids) {
      std::wstring p = g_audio + std::to_wstring(id) + L".mp3";
      if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES)
        v.push_back(p);
    }
  if (v.empty())
    AudioStop();
  else
    AudioPlay(v);
}

static void DialogTick() {
  static O last;
  static int lastIdx = -1, lastSer = -1;
  O dm = Dm();
  O d = dm ? CurDialog(dm) : nullptr;
  if (!d) {
    if (last)
      Log("konusma bitti");
    last = nullptr;
    lastIdx = lastSer = -1;
    return;
  }
  Il2CppClass *dc = Cls("", "DialogManager"), *c = Cls("", "Dialog");
  static int oS = Off(dc, "lineSerial"), oI = Off(c, "currIndex"), oU = Off(c, "uid"),
             oIt = Off(Cls("", "DialogItem"), "characters"), oL = Off(Cls("", "DialogEntry"), "localizedText"),
             oX = Off(Cls("", "DialogEntry"), "text"), oB = Off(Cls("", "DialogEntry"), "bubble");
  int ser = At<int>(dm, oS), idx = At<int>(d, oI);
  if (d == last && idx == lastIdx && ser == lastSer)
    return;
  bool line = d != last || idx != lastIdx;
  last = d;
  lastIdx = idx;
  lastSer = ser;
  static const MethodInfo *cur = Mth(c, "GetCurrentItem", 0);
  O it = Inv(cur, d);
  std::vector<int64_t> ids;
  std::string info;
  int bub = 0;
  auto es = At<Il2CppArray *>(it, oIt);
  if (es)
    for (uintptr_t i = 0; i < es->len; i++) {
      int64_t id = LocId(At<O>(es->data[i], oL));
      bub += At<bool>(es->data[i], oB);
      if (!id) {
        auto f = g_byText.find(Norm(S(At<void *>(es->data[i], oX))));
        if (f != g_byText.end())
          id = f->second;
      }
      if (id) {
        ids.push_back(id);
        info += std::to_string(id) + " ";
      }
    }
  float left;
  bool cut = AudioBusy(&left);
  static DWORD input;
  for (int k : {VK_LBUTTON, VK_SPACE, VK_RETURN, (int)'E'})
    if (GetAsyncKeyState(k))
      input = GetTickCount();
  if (g_debug)
    Log("SATIR %s idx=%d serial=%d yeni=%d balon=%d id=[%s] ses suruyordu=%d oyuncu tusu=%d",
        U8(S(At<void *>(d, oU))).c_str(), idx, ser, line, bub, info.c_str(), cut,
        input && GetTickCount() - input < 300);
  if (line)
    PlayIds(ids);
}

// Ses bitmeden oyun satiri kendiliginden ilerletmesin; balon da ses kadar ekranda kalsin
static void HoldForVoice() {
  static float known;
  static DWORD t0, last;
  static std::map<void *, float> orig;
  float dur;
  O dm = Dm();
  if (!AudioBusy(&dur)) {
    known = 0;
    orig.clear();
    return;
  }
  if (!dm || !CurDialog(dm))
    return;
  static int oP = Off(Cls("", "DialogManager"), "timePassed");
  if (oP > 0)
    *(float *)((char *)dm + oP) = 0; // balonsuz satirlarin sayaci
  if (dur <= 0)
    return;
  DWORD n = GetTickCount();
  if (dur != known) {
    known = dur;
    t0 = n;
    orig.clear();
    last = 0;
  }
  if (n - last < 60)
    return;
  last = n;
  // Balon, yazma bitince Invoke(StartDisappear, readDelay) cagirir: readDelay = kalan ses suresi
  Il2CppClass *b = Cls("", "DialogBubble");
  static int oR = Off(b, "readDelay"), oD = Off(b, "isDisappearing"), oC = Off(b, "currentDialog");
  Il2CppArray *a = FindAll(b);
  O cur = CurDialog(dm);
  if (!a || oR < 0)
    return;
  float left = (dur - (n - t0) / 1000.f) * g_set.speed;
  for (uintptr_t i = 0; i < a->len; i++) {
    O o = (O)a->data[i];
    if (!Alive(o) || At<bool>(o, oD) || At<O>(o, oC) != cur)
      continue;
    float *r = (float *)((char *)o + oR);
    auto f = orig.find(o);
    if (f == orig.end()) {
      f = orig.emplace(o, *r).first;
      Log("balon ses icin tutuluyor: okuma %.2f sn, ses %.2f sn", *r, dur);
    }
    *r = left > f->second ? left : f->second;
  }
}

// Karakter ustunde beliren tek seferlik mesajlar: id tasimadigi icin metinle eslenir
static void OneShotTick() {
  O dm = Dm();
  if (!dm)
    return;
  Il2CppClass *c = Cls("", "OneShotMessage");
  static int oD = Off(Cls("", "DialogManager"), "oneShotSequences"), oT = Off(c, "textObject"),
             oM = Off(Cls("TMPro", "TMP_Text"), "m_text");
  static std::map<void *, std::wstring> seen;
  std::map<void *, std::wstring> now;
  EachDict(At<O>(dm, oD), [&](void *, void *st) {
    O m = At<O>(st, 0x18);
    if (!Alive(m))
      return;
    O t = At<O>(m, oT);
    if (!Alive(t))
      return;
    std::wstring s = Norm(S(At<void *>(t, oM)));
    if (s.empty())
      return;
    now[m] = s;
    auto o = seen.find(m);
    if (o != seen.end() && o->second == s)
      return;
    auto f = g_byText.find(s);
    Log("TEK SEFERLIK id=%lld", f == g_byText.end() ? 0ll : f->second);
    if (f != g_byText.end() && !CurDialog(dm))
      PlayIds({f->second});
  });
  seen.swap(now);
}

// ---------- menu islemleri ----------
void GSay(const std::wstring &s) {
  g_status = s;
  Log("durum: %s", U8(s).c_str());
}

static std::wstring ActiveScene() {
  static const MethodInfo *cnt = Mth(Cls("UnityEngine.SceneManagement", "SceneManager"), "get_sceneCount", 0),
                          *at = Mth(Cls("UnityEngine.SceneManagement", "SceneManager"), "GetSceneAt", 1),
                          *nm = Mth(Cls("UnityEngine.SceneManagement", "Scene"), "get_name", 0);
  int n = Unbox<int>(Inv(cnt, nullptr), 0);
  std::wstring r;
  for (int i = 0; i < n; i++) {
    O s = Inv(at, nullptr, {&i});
    if (s)
      r += (i ? L"+" : L"") + S(Inv(nm, il::object_unbox(s)));
  }
  return r;
}

std::wstring GStatus() {
  return g_status.empty() ? L"Ok tuşları / fare ile gez, Enter ile seç." : g_status;
}

static O Mgr(const char *c, const char *f) {
  O o = Static(Cls("", c), f);
  return Alive(o) ? o : nullptr;
}

// ---------- durum okuma ----------
static O C(const char *cls, const char *m, O self, std::initializer_list<void *> a = {}) {
  return Inv(Mth(Cls("", cls), m, (int)a.size()), self, a);
}

static bool CB(const char *cls, const char *m, O self) {
  return self && Unbox<bool>(C(cls, m, self), false);
}

static bool FlagGet(const char *cls, O o, const char *f) {
  return At<bool>(o, Off(Cls("", cls), f));
}

static void FlagSet(const char *cls, O o, const char *f, bool v) {
  int x = Off(Cls("", cls), f);
  if (o && x > 0)
    *((char *)o + x) = v;
}

static O FieldO(const char *cls, O o, const char *f) {
  return At<O>(o, Off(Cls("", cls), f));
}

static O Love() {
  O m = Mgr("LoveSceneManager", "INSTANCE");
  return m && (CB("LoveSceneManager", "IsLoveSceneRunning", m)) ? m : nullptr;
}

static O Cut() {
  O m = Mgr("CutsceneManager", "instance");
  return CB("CutsceneManager", "IsCutscenePlaying", m) ? m : nullptr;
}

static O Dlg() {
  O d = Dm();
  return d && CurDialog(d) ? d : nullptr;
}

static bool Story() {
  return Love() || Cut() || Dlg();
}

static std::string Clip(O an, int layer) {
  if (!Alive(an))
    return "-";
  static const MethodInfo *g = MthT(Cls("UnityEngine", "Animator"), "GetCurrentAnimatorClipInfo", 1, "System.Int32"),
                          *k = Mth(Cls("UnityEngine", "AnimatorClipInfo"), "get_clip", 0),
                          *nm = Mth(Cls("UnityEngine", "Object"), "get_name", 0);
  auto a = (Il2CppArray *)Inv(g, an, {&layer});
  if (!a || !a->len)
    return "-";
  O c = Inv(k, a->data);
  return Alive(c) ? U8(S(Inv(nm, c))) : "-";
} // AnimatorClipInfo 8 baytlik struct

static O Npcs() {
  return FieldO("GameManager", Mgr("GameManager", "INSTANCE"), "characterList");
}

static bool Locked(O p) {
  return FlagGet("PlayerManager", p, "inDialog") || FlagGet("PlayerManager", p, "doll") ||
         !FlagGet("PlayerManager", p, "inputAllowed") || !FlagGet("PlayerManager", p, "movementAllowed") ||
         FlagGet("PlayerManager", p, "cameraRotationBlocked");
}

static void LogState(const char *tag) {
  O p = Mgr("PlayerManager", "instance");
  if (!p) {
    Log("DURUM[%s] oyuncu yok", tag);
    return;
  }
  O an = FieldO("PlayerManager", p, "animator");
  static const MethodInfo *lc = Mth(Cls("UnityEngine", "Animator"), "get_layerCount", 0),
                          *nm = Mth(Cls("UnityEngine", "Object"), "get_name", 0),
                          *cam = Mth(Cls("UnityEngine", "Camera"), "get_main", 0),
                          *en = Mth(Cls("UnityEngine", "Behaviour"), "get_isActiveAndEnabled", 0);
  std::string l;
  int n = Alive(an) ? Unbox<int>(Inv(lc, an), 0) : 0;
  for (int i = 0; i < n && i < 8; i++)
    l += (i ? "," : "") + Clip(an, i);
  O cm = Inv(cam, nullptr);
  auto f = [&](const char *x) {
    return (int)FlagGet("PlayerManager", p, x);
  };
  Log("DURUM[%s] oyuncu klip=[%s] kilitli=%d | input=%d hareket=%d diyalogda=%d gui=%d etkilesim=%d guiAcma=%d "
      "kameraKilit=%d doll=%d oturuyor=%d | ask=%d arasahne=%d konusma=%d | kamera=%s",
      tag, l.c_str(), Locked(p), f("inputAllowed"), f("movementAllowed"), f("inDialog"), f("inGui"), f("canInteract"),
      f("canOpenGui"), f("cameraRotationBlocked"), f("doll"), f("<isSitting>k__BackingField"), !!Love(), !!Cut(),
      !!Dlg(), Alive(cm) ? U8(S(Inv(nm, cm))).c_str() : "-");
  if (O m = Mgr("PlayerMovement", "INSTANCE")) {
    float *v = (float *)((char *)m + Off(Cls("", "PlayerMovement"), "smoothedMoveInput"));
    Log("DURUM[%s] hareket girdisi=(%.2f, %.2f) odak=%d tus W%d A%d S%d D%d", tag, v[0], v[1],
        GetForegroundWindow() == g_gameWnd, GetAsyncKeyState('W') < 0, GetAsyncKeyState('A') < 0,
        GetAsyncKeyState('S') < 0, GetAsyncKeyState('D') < 0);
  }
  auto a = (Il2CppArray *)Npcs();
  std::string s;
  if (a)
    for (uintptr_t i = 0; i < a->len; i++) {
      O c = (O)a->data[i];
      if (!Alive(c) || !Unbox<bool>(Inv(en, c), false))
        continue;
      s += U8(S(Inv(nm, c))) + ":" + Clip(FieldO("Character", c, "animator"), 0) +
           (FlagGet("Character", c, "isInDialog") ? "(diyalogda)" : "") +
           (FlagGet("Character", c, "inLoveScene") ? "(ask)" : "") + (FlagGet("Character", c, "doll") ? "(doll)" : "") +
           " ";
    }
  Log("DURUM[%s] karakterler: %s", tag, s.c_str());
}

// ---------- hikayeyi durdurma ve temizlik ----------
// Her cagrida en fazla bir katmani kapatir; ask sahnesi bitince ara sahne, o da konusma baslatabilir.
static void CleanCharacters();

static bool StopStep() {
  if (O l = Love()) {
    bool forced = true;
    Inv(Mth(Cls("", "LoveSceneManager"), "StopLoveScene", 1), l, {&forced});
    Log("ask sahnesi durduruldu ok=%d", g_ok);
    return true;
  }
  if (O c = Cut()) {
    FlagSet("CutsceneManager", c, "waitingForDialogEnd", false);
    C("CutsceneManager", "stopCutscene", c);
    Log("ara sahne durduruldu ok=%d", g_ok);
    return true;
  }
  if (O d = Dlg()) {
    CleanCharacters();
    if (O q = FieldO("DialogManager", d, "queuedDialogs"))
      Inv(Mth(il::object_get_class(q), "Clear", 0), q);
    C("DialogManager", "StopDialogImidiatly", d);
    Log("konusma durduruldu ok=%d", g_ok);
    return true;
  }
  return false;
}

static void CleanCharacters() { /* ResetCharacter etkin konusmayi okur: konusma kapanmadan cagrilmali */
  O d = Dm();
  auto a = (Il2CppArray *)Npcs();
  if (!d || !a)
    return;
  for (uintptr_t i = 0; i < a->len; i++) {
    O c = (O)a->data[i];
    if (Alive(c) && FlagGet("Character", c, "isInDialog")) {
      if (CurDialog(d))
        C("DialogManager", "ResetCharacter", d, {c});
      if (FlagGet("Character", c, "isInDialog")) {
        bool f = false;
        C("Character", "SetInDialog", c, {&f});
      }
    }
  }
}

// GameManager.ResetGame'in oyuncu kismi (ResetPlayer) + yarida kesilen klip/konusmanin biraktigi kilitler. Ilerlemeye
// dokunmaz.
static void CleanPlayer() {
  O p = Mgr("PlayerManager", "instance");
  if (!p)
    return;
  const char *P = "PlayerManager";
  bool t = true, f = false;
  if (FlagGet(P, p, "<isSitting>k__BackingField"))
    C(P, "SetPlayerNotSitting", p);
  if (Alive(FieldO(P, p, "currentHandHoldingChar")))
    C(P, "StopHoldingHands", p);
  if (Alive(FieldO(P, p, "objectToFollow")))
    C(P, "StopFollowing", p);
  C(P, "ResetPlayer", p);
  C(P, "CloseEyesScreen", p, {&f});
  FlagSet(P, p, "doll", false);
  FlagSet(P, p, "inDialog", false);
  for (const char *x : {"inputAllowed", "movementAllowed", "canInteract", "canOpenGui"})
    FlagSet(P, p, x, true);
  C(P, "SetCameraRotationBlocked", p, {&f});
  C(P, "ResetForceLookAt", p);
  C(P, "ResetMouseFull", p);
  C(P, "SetControllerEnabled", p, {&t});
  if (O m = Mgr("PlayerMovement", "INSTANCE")) {
    C("PlayerMovement", "ResetGuiAllowed", m);
    FlagSet("PlayerMovement", m, "gravityOn", true);
  }
}

static struct {
  int phase = 0;
  std::string to;
  DWORD t0 = 0, next = 0;
  int tries = 0;
  bool started = false;
} g_j; // 0 bos, 1 durduruluyor, 2 yukleniyor, 3 kontrol

static bool LocDone() {
  O lm = Mgr("LocationManager", "instance");
  return lm && CB("LocationManager", "get_LocationLoadDone", lm);
}

static void Finish(const std::wstring &m) {
  g_j.phase = 0;
  GSay(m);
}

static void JumpTick() {
  if (!g_j.phase)
    return;
  DWORD n = GetTickCount();
  if ((int)(n - g_j.next) < 0)
    return;
  g_j.next = n + 100;
  std::wstring w = W(g_j.to);
  O lm = Mgr("LocationManager", "instance"), gm = Mgr("GameManager", "INSTANCE");
  if (g_j.phase == 1) {
    if (n - g_j.t0 < 4000 && StopStep()) {
      g_j.next = n + 250;
      return;
    }
    CleanCharacters();
    LogState("durdurma sonrasi");
    if (g_j.to == "MainMenu") {
      if (gm)
        C("GameManager", "ReturnToMainMenuConfirmed", gm);
      Finish(g_ok ? L"Ana menüye dönülüyor." : L"Ana menüye dönülemedi.");
      return;
    }
    if (!lm) {
      Finish(L"Konum yöneticisi bulunamadı.");
      return;
    }
    CleanPlayer();
    bool upd = true;
    Inv(MthT(Cls("", "LocationManager"), "LoadLocation", 2, "System.String"), lm, {Str(w), &upd});
    if (!g_ok) {
      Finish(w + L" sahnesi yüklenemedi.");
      return;
    }
    g_j.phase = 2;
    g_j.t0 = n;
    g_j.started = false;
    g_j.next = n + 300;
    return;
  }
  if (g_j.phase == 2) {
    if (!LocDone())
      g_j.started = true;
    bool there = (L"+" + ActiveScene() + L"+").find(L"+" + w + L"+") != std::wstring::npos;
    if (n - g_j.t0 > 40000) {
      Finish(w + L" sahnesi zamanında yüklenmedi.");
      return;
    }
    if (!there || !LocDone() || (!g_j.started && n - g_j.t0 < 2500))
      return;
    if (!Story())
      CleanPlayer();
    LogState("yukleme bitti");
    g_j.phase = 3;
    g_j.next = n + 1200;
    g_j.tries = 0;
    return;
  }
  // Oyun yeni konumda kendi hikayesini baslattiysa karisma; yoksa kilit kalmadigini dogrula
  O p = Mgr("PlayerManager", "instance");
  bool gui = FlagGet("PlayerManager", p, "inGui");
  if (p && !Story() && !gui && Locked(p) && g_j.tries++ < 3) {
    Log("kilit kalmis, tekrar temizleniyor");
    CleanPlayer();
    g_j.next = n + 500;
    return;
  }
  LogState("atlama sonu");
  Finish(w + L" sahnesine geçildi.");
}

void GScene(const char *name) {
  std::wstring w = W(name);
  O lm = Mgr("LocationManager", "instance"), gm = Mgr("GameManager", "INSTANCE");
  Log("ATLA istek=%s simdiki=%s lm=%d", name, U8(ActiveScene()).c_str(), !!lm);
  if (g_j.phase || (lm && gm && !LocDone())) {
    GSay(L"Sahne yükleniyor, bitmesini bekle.");
    return;
  }
  AudioStop();
  FcOff(L"Serbest kamera kapandı.");
  if (gm && strcmp(name, "Disclamer") && strcmp(name, "SampleScene")) {
    LogState("atlama oncesi");
    g_j.phase = 1;
    g_j.to = name;
    g_j.t0 = g_j.next = GetTickCount();
    GSay(w + L" sahnesine geçiliyor.");
    return;
  }
  if (!strcmp(name, "MainMenu") || !strcmp(name, "Disclamer") || !strcmp(name, "SampleScene")) {
    Inv(MthT(Cls("UnityEngine.SceneManagement", "SceneManager"), "LoadScene", 1, "System.String"), nullptr, {Str(w)});
    GSay(w + (g_ok ? L" yükleniyor." : L" yüklenemedi."));
    return;
  }
  GSay(L"Önce oyunu başlat veya bir kayıt yükle, sonra sahne atla.");
}

static DWORD g_skipAt, g_idle;

void GSkip() {
  if (g_j.phase) {
    GSay(L"Sahne yükleniyor, bitmesini bekle.");
    return;
  }
  AudioStop();
  O c = Cut(), d = Dlg();
  if (!c && !d) {
    GSay(L"Atlanacak konuşma veya ara sahne yok.");
    return;
  }
  LogState("gecis oncesi");
  if (c) {
    C("CutsceneManager", "SkipScene", c);
    GSay(g_ok ? L"Ara sahne atlandı." : L"Ara sahne atlanamadı.");
  } else {
    C("DialogManager", "DEBUG_SkipDialog", d);
    GSay(g_ok ? L"Konuşma atlandı." : L"Konuşma atlanamadı.");
  }
  g_skipAt = GetTickCount();
  g_idle = 0;
}

// Atlanan konusma/ara sahnenin devami varsa oyuna birak. Hikaye 1.5 sn bos kalir ve oyuncu hala kilitliyse temizle.
static void SkipTick() {
  if (!g_skipAt)
    return;
  DWORD n = GetTickCount();
  static DWORD last;
  if (n - last < 100)
    return;
  last = n;
  O p = Mgr("PlayerManager", "instance");
  if (!p || g_j.phase || n - g_skipAt > 60000) {
    g_skipAt = 0;
    return;
  }
  if (Story() || !LocDone()) {
    g_idle = 0;
    return;
  }
  if (!g_idle) {
    g_idle = n;
    return;
  }
  if (n - g_idle < 1500)
    return;
  g_skipAt = 0;
  LogState("gecis sonrasi");
  O mg = FieldO("PlayerManager", p, "CurrentMinigame");
  if (Locked(p) && !FlagGet("PlayerManager", p, "inGui") &&
      !FlagGet("PlayerManager", p, "<isInMinigame>k__BackingField") && !mg) {
    CleanCharacters();
    CleanPlayer();
    LogState("gecis temizligi");
  }
}

static float g_applied = 1;

static void SpeedTick() {
  Il2CppClass *t = Cls("UnityEngine", "Time");
  static const MethodInfo *g = Mth(t, "get_timeScale", 0), *s = Mth(t, "set_timeScale", 1);
  float c = Unbox<float>(Inv(g, nullptr), 1); // 0 = oyun duraklatilmis, dokunma
  if ((c == 1 || c == g_applied) && c != g_set.speed && c > 0) {
    float v = g_set.speed;
    Inv(s, nullptr, {&v});
    g_applied = v;
    Log("timeScale %.2f -> %.2f", c, v);
  }
}

void GSpeed(float v) {
  if (v < 0.5f)
    v = 0.5f;
  if (v > 5)
    v = 5;
  g_set.speed = v;
  SpeedTick();
}

void GDub(bool b) {
  g_set.dub = b;
  if (!b)
    AudioStop();
  IniSet(L"dublaj", b ? L"1" : L"0");
}

void GVol(int v) {
  g_set.vol = v < 0 ? 0 : v > 100 ? 100 : v;
  AudioVolume(g_set.vol / 100.f);
  IniSet(L"ses", std::to_wstring(g_set.vol));
}

void GSub(bool b) {
  g_set.sub = b;
  IniSet(L"altyazi", b ? L"1" : L"0");
  ApplyTables(true);
}

void GReload() {
  if (LoadTsv(true)) {
    ApplyTables(true);
    GSay(L"Çeviri yüklendi: " + std::to_wstring(g_rows.size()) + L" satır.");
  } else
    GSay(L"TRMod\\tr.tsv bulunamadı.");
}

void GTime(bool day) {
  O gm = Mgr("GameManager", "INSTANCE");
  if (!gm) {
    GSay(L"Önce oyunu başlat.");
    return;
  }
  Il2CppClass *c = Cls("", "GameManager");
  if (!Unbox<bool>(Inv(Mth(c, "canSkipTime", 0), gm), false)) {
    GSay(L"Oyun şu an zamanı ilerletmeye izin vermiyor.");
    return;
  }
  Inv(Mth(c, day ? "SkipDay" : "skipTime", 0), gm);
  GSay(g_ok ? (day ? L"Sonraki güne geçildi." : L"Zaman ilerletildi.") : L"Zaman ilerletilemedi.");
}

void GMoney(int n) {
  O p = Mgr("PlayerManager", "instance");
  if (!p) {
    GSay(L"Önce oyunu başlat.");
    return;
  }
  Il2CppClass *c = Cls("", "PlayerManager");
  Inv(Mth(c, "giveMoney", 1), p, {&n});
  GSay(L"Para: " + std::to_wstring(Unbox<int>(Inv(Mth(c, "getMoney", 0), p), 0)));
}

// ---------- serbest kamera ----------
#include "freecam.inl"

// ---------- gelistirici komutlari (ini: debug=1, TRMod\cmd.txt) ----------
static void Command(const std::string &l) {
  size_t s = l.find(' ');
  std::string c = l.substr(0, s), a = s == std::string::npos ? "" : l.substr(s + 1);
  Log("KOMUT %s", l.c_str());
  if (c == "scene")
    GScene(a.c_str());
  else if (c == "skip")
    GSkip();
  else if (c == "speed")
    GSpeed((float)atof(a.c_str()));
  else if (c == "money")
    GMoney(atoi(a.c_str()));
  else if (c == "time")
    GTime(false);
  else if (c == "sub")
    GSub(a == "1");
  else if (c == "menu")
    MenuToggle();
  else if (c == "freecam")
    GFreecam();
  else if (c == "where") {
    Log("SAHNELER %s", U8(ActiveScene()).c_str());
    O lm = Mgr("LocationManager", "instance");
    std::string n;
    if (lm)
      EachDict(
          At<O>(lm, Off(Cls("", "LocationManager"), "locationMap")), [&](void *k, void *) { n += U8(S(k)) + " "; });
    Log("konumlar: %s", n.c_str());
  } else if (c == "newgame") {
    Il2CppArray *m = FindAll(Cls("", "MainMenu"));
    if (m && m->len)
      Inv(Mth(Cls("", "MainMenu"), "StartGame", 0), m->data[0]);
  } else if (c == "shot")
    Inv(MthT(Cls("UnityEngine", "ScreenCapture"), "CaptureScreenshot", 1, "System.String"), nullptr, {Str(W(a))});
  else if (c == "dialogs" || c == "dlg") {
    Il2CppClass *k = Cls("", "Dialog");
    Il2CppArray *d = FindAll(k);
    int oU = Off(k, "uid"), oI = Off(k, "dialogItems");
    int n = 0;
    const MethodInfo *nm = Mth(Cls("UnityEngine", "Object"), "get_name", 0);
    if (d)
      for (uintptr_t i = 0; i < d->len; i++) {
        std::string name = U8(S(Inv(nm, d->data[i])));
        auto it = At<Il2CppArray *>(d->data[i], oI);
        if (c == "dialogs") {
          if (a.empty() || name.find(a) != std::string::npos)
            if (n++ < 60) {
              auto i0 =
                  it && it->len ? At<Il2CppArray *>(it->data[0], Off(Cls("", "DialogItem"), "characters")) : nullptr;
              Log("dialog '%s' balon=%d id=%lld uid=%s satir=%d", name.c_str(),
                  i0 && i0->len ? (int)At<bool>(i0->data[0], Off(Cls("", "DialogEntry"), "bubble")) : -1,
                  i0 && i0->len ? LocId(At<O>(i0->data[0], Off(Cls("", "DialogEntry"), "localizedText"))) : 0,
                  U8(S(At<void *>(d->data[i], oU))).c_str(), it ? (int)it->len : 0);
            }
        } else if (name == a) {
          Inv(MthT(Cls("", "DialogManager"), "StartDialog", 1, "Dialog"), Dm(), {d->data[i]});
          break;
        }
      }
    Log("toplam %d", d ? (int)d->len : 0);
  } else if (c == "state")
    LogState("komut");
  else if (c == "cuts" || c == "cut") {
    O m = Mgr("CutsceneManager", "instance");
    std::string l2;
    EachDict(FieldO("CutsceneManager", m, "cutscenesDictionary"), [&](void *k, void *) { l2 += U8(S(k)) + "; "; });
    if (c == "cuts")
      Log("ara sahneler: %s", l2.c_str());
    else
      Inv(MthT(Cls("", "CutsceneManager"), "playCutscene", 1, "System.String"), m, {Str(W(a))});
  } else if (c == "name") {
    Il2CppClass *k = Cls("", "NamePanel");
    Il2CppArray *a2 = FindAll(k);
    const MethodInfo *en = Mth(Cls("UnityEngine", "Behaviour"), "get_isActiveAndEnabled", 0);
    if (a2)
      for (uintptr_t i = 0; i < a2->len; i++)
        if (Alive((O)a2->data[i]) && Unbox<bool>(Inv(en, a2->data[i]), false)) {
          Inv(Mth(k, "confirmName", 0), a2->data[i]);
          Log("isim onaylandi %d", g_ok);
        }
  } else if (c == "next") {
    O dm = Dm();
    if (dm && CurDialog(dm))
      Inv(Mth(Cls("", "DialogManager"), "ForcedSkipLine", 0), dm);
  } else if (c == "text") {
    Il2CppClass *k = Cls("TMPro", "TextMeshProUGUI");
    Il2CppArray *t = FindAll(k);
    int o = Off(k, "m_text");
    const MethodInfo *en = Mth(Cls("UnityEngine", "Behaviour"), "get_isActiveAndEnabled", 0);
    int n = 0;
    if (t)
      for (uintptr_t i = 0; i < t->len && n < 40; i++) {
        std::wstring x = S(At<void *>(t->data[i], o));
        if (!x.empty() && Alive((O)t->data[i]) && Unbox<bool>(Inv(en, t->data[i]), false)) {
          n++;
          Log("TMP '%s'", U8(x).substr(0, 120).c_str());
        }
      }
  } else if (c == "tables") {
    FILE *f = _wfopen(W(a).c_str(), L"wb");
    if (f) {
      EachEntry([&](const std::wstring &t, int64_t id, O, const std::wstring &v) {
        std::string x = U8(v);
        for (char &ch : x)
          if (ch == '\n' || ch == '\r' || ch == '\t')
            ch = ' ';
        fprintf(f, "%s\t%lld\t%s\n", U8(t).c_str(), id, x.c_str());
      });
      fclose(f);
    }
  }
}

static void PollCommands() {
  std::wstring p = g_modDir + L"cmd.txt";
  FILE *f = _wfopen(p.c_str(), L"rb");
  if (!f)
    return;
  char b[2048];
  size_t n = fread(b, 1, sizeof b - 1, f);
  fclose(f);
  DeleteFileW(p.c_str());
  b[n] = 0;
  for (char *l = strtok(b, "\r\n"); l; l = strtok(nullptr, "\r\n"))
    Command(l);
}

static void Init() {
  std::wstring d = IniStr(L"dump_dir", L"");
  if (!d.empty())
    DumpAll(d);
  g_debug = IniInt(L"debug", 0) != 0;
  g_set.dub = IniInt(L"dublaj", 1) != 0;
  g_set.sub = IniInt(L"altyazi", 1) != 0;
  GVol(IniInt(L"ses", 100));
  g_tsv = IniStr(L"tsv", (g_modDir + L"tr.tsv").c_str());
  g_audio = IniStr(L"audio_dir", (g_modDir + L"audio").c_str()) + L"\\";
  if (!LoadTsv(true))
    Log("tr.tsv yok: %s", U8(g_tsv).c_str());
  if (g_debug) {
    bool t = true;
    Inv(Mth(Cls("UnityEngine", "Application"), "set_runInBackground", 1), nullptr, {&t});
  }
  Log("mod hazir");
}

// Menu acikken imlec serbest; oyunun istedigi durum saklanip kapaninca geri verilir
static void CursorTick() {
  static bool held, wantV;
  static int wantL;
  if (!MenuOpen() && !held)
    return;
  Il2CppClass *c = Cls("UnityEngine", "Cursor");
  static const MethodInfo *gv = Mth(c, "get_visible", 0), *gl = Mth(c, "get_lockState", 0),
                          *sv = Mth(c, "set_visible", 1), *sl = Mth(c, "set_lockState", 1);
  bool v = Unbox<bool>(Inv(gv, nullptr), true), t = true;
  int l = Unbox<int>(Inv(gl, nullptr), 0), z = 0;
  if (!held) {
    wantV = v;
    wantL = l;
  } else {
    if (!v)
      wantV = false;
    if (l)
      wantL = l;
  }
  if (MenuOpen()) {
    held = true;
    if (!v)
      Inv(sv, nullptr, {&t});
    if (l)
      Inv(sl, nullptr, {&z});
  } else {
    held = false;
    Inv(sl, nullptr, {&wantL});
    Inv(sv, nullptr, {&wantV});
  }
}

void GameTick() {
  static bool init;
  static DWORD tT, tC;
  static std::wstring sc;
  if (!init) {
    init = true;
    Init();
  }
  DWORD n = GetTickCount();
  DialogTick();
  OneShotTick();
  HoldForVoice();
  if (g_set.speed != 1 || g_applied != 1)
    SpeedTick();
  JumpTick();
  SkipTick();
  CursorTick();
  FcTick();
  if (n - tC > 250) {
    tC = n;
    if (g_debug)
      PollCommands();
    std::wstring s = ActiveScene();
    if (s != sc) {
      Log("SAHNE %s -> %s", U8(sc).c_str(), U8(s).c_str());
      sc = s;
      tT = 0;
      FcOff(L"Sahne değişti, serbest kamera kapandı.");
    }
  }
  if (n - tT > 3000) {
    tT = n;
    ApplyTables(LoadTsv(false));
    FontFallback();
  }
}
