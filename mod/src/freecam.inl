// Serbest kamera. game.cpp icine dahil edilir (il2cpp yardimcilarini kullanir), hepsi ana thread'de.
// Oyunun kamerasina dokunmaz: ustune cizen ayri bir kamera acar, kapaninca siler.
struct V3 {
  float x, y, z;
};

struct V2 {
  float x, y;
};

struct Quat {
  float x, y, z, w;
};

static const char *kUrp = "UnityEngine.Rendering.Universal";

static struct {
  bool on = false;
  uint32_t go = 0, tr = 0; // gchandle: GC bizim statiklerimizi gormez
  V3 pos{}, vel{};
  float yaw = 0, pitch = 0, speed = 3, sens = 0.1f;
  LARGE_INTEGER last{};
  DWORD frameAt = 0, blockAt = 0;

  struct Held {
    uint32_t h;
  };

  std::vector<Held> held;
  uint32_t ref = 0; // kapatilan girdiler; ref: ayni haritadan dokunmadigimiz bir girdi
} g_fc;

static O Target(uint32_t h) {
  return h ? il::gchandle_get_target(h) : nullptr;
}

static void Release(uint32_t &h) {
  if (h)
    il::gchandle_free(h);
  h = 0;
}

static O TypeOf(Il2CppClass *c) {
  return c ? il::type_get_object(il::class_get_type(c)) : nullptr;
}

static bool ActEnabled(O a) {
  return a && Unbox<bool>(Inv(Mth(Cls("UnityEngine.InputSystem", "InputAction"), "get_enabled", 0), a), false);
}

static void ActSet(O a, bool on) {
  Inv(Mth(Cls("UnityEngine.InputSystem", "InputAction"), on ? "Enable" : "Disable", 0), a);
}

// Oyuncunun yurume ve bakis girdilerini kapatir. Tiklama, E ve Esc acik kalir: konusmalar ilerletilebilir.
static void FcBlockInput() {
  O pm = Mgr("PlayerMovement", "INSTANCE"), mr = Mgr("MouseRotation", "INSTANCE");
  std::vector<O> as;
  if (pm)
    for (const char *f : {"moveAction", "sprintAction", "crouchAction", "spaceAction"})
      as.push_back(FieldO("PlayerMovement", pm, f));
  if (mr)
    as.push_back(FieldO("MouseRotation", mr, "lookAction"));
  if (pm && !g_fc.ref)
    if (O r = FieldO("PlayerMovement", pm, "primaryClickAction"))
      if (ActEnabled(r))
        g_fc.ref = il::gchandle_new(r, false);
  for (O a : as) {
    if (!ActEnabled(a))
      continue;
    ActSet(a, false);
    bool known = false;
    for (auto &h : g_fc.held)
      known |= Target(h.h) == a;
    if (!known)
      g_fc.held.push_back({il::gchandle_new(a, false)});
  }
}

static void FcRestoreInput() {
  // Oyun bu arada tum girdi haritasini kapattiysa (menu vb.) tek tek acma; harita acilinca hepsi geri gelir
  O r = Target(g_fc.ref);
  bool map = !r || ActEnabled(r);
  int n = 0;
  for (auto &h : g_fc.held) {
    O a = Target(h.h);
    if (a && map && !ActEnabled(a)) {
      ActSet(a, true);
      n++;
    }
    Release(h.h);
  }
  Log("freecam: %d girdi geri acildi (harita acik=%d)", n, map);
  g_fc.held.clear();
  Release(g_fc.ref);
}

static O UrpData(O comp) {
  static const MethodInfo *m = MthT(Cls("UnityEngine", "Component"), "GetComponent", 1, "System.Type");
  O t = TypeOf(Cls(kUrp, "UniversalAdditionalCameraData"));
  O d = t ? Inv(m, comp, {t}) : nullptr;
  return Alive(d) ? d : nullptr;
}

// Su an ekrani cizen kamera: etkin, dokuya cizmeyen, bindirme olmayan kameralarin en ustteki
static O FcSource() {
  Il2CppClass *c = Cls("UnityEngine", "Camera"), *u = Cls(kUrp, "UniversalAdditionalCameraData");
  auto a = (Il2CppArray *)Inv(Mth(c, "get_allCameras", 0), nullptr);
  O main = Inv(Mth(c, "get_main", 0), nullptr), best = nullptr;
  float bd = 0;
  if (!a)
    return Alive(main) ? main : nullptr;
  for (uintptr_t i = 0; i < a->len; i++) {
    O k = (O)a->data[i];
    if (!Alive(k) || Alive(Inv(Mth(c, "get_targetTexture", 0), k)))
      continue;
    O d = UrpData(k);
    if (d && At<int>(d, Off(u, "m_CameraType")) != 0)
      continue;
    float dp = Unbox<float>(Inv(Mth(c, "get_depth", 0), k), 0);
    if (!best || dp > bd || (dp == bd && k == main)) {
      best = k;
      bd = dp;
    }
  }
  return best ? best : Alive(main) ? main : nullptr;
}

// Goruntu ayarlarini (renk, golge, kenar yumusatma) ve yalnizca arayuz cizen bindirme kameralarini kaynaktan al
static void FcCopyUrp(O src, O go) {
  Il2CppClass *u = Cls(kUrp, "UniversalAdditionalCameraData");
  O s = UrpData(src);
  if (!u || !s)
    return;
  O d = Inv(MthT(Cls("UnityEngine", "GameObject"), "AddComponent", 1, "System.Type"), go, {TypeOf(u)});
  if (!Alive(d)) {
    Log("freecam: URP verisi eklenemedi");
    return;
  }
  auto cp = [&](const char *f, size_t n) {
    int o = Off(u, f);
    if (o > 0)
      memcpy((char *)d + o, (char *)s + o, n);
  };
  for (const char *f : {"m_RequiresDepthTextureOption", "m_RequiresOpaqueTextureOption", "m_RendererIndex",
           "m_VolumeLayerMask", "m_Antialiasing", "m_AntialiasingQuality"})
    cp(f, 4);
  for (const char *f : {"m_RenderShadows", "m_RenderPostProcessing", "m_StopNaN", "m_Dithering"})
    cp(f, 1);
  O from = At<O>(s, Off(u, "m_Cameras")), to = At<O>(d, Off(u, "m_Cameras"));
  if (!from || !to)
    return;
  Il2CppClass *l = il::object_get_class(from);
  int n = Unbox<int>(Inv(Mth(l, "get_Count", 0), from), 0);
  for (int i = 0; i < n; i++) {
    O k = Inv(Mth(l, "get_Item", 1), from, {&i});
    if (!Alive(k))
      continue;
    int mask = Unbox<int>(Inv(Mth(Cls("UnityEngine", "Camera"), "get_cullingMask", 0), k), 0);
    bool ui = !(mask & ~(1 << 5));
    Log("freecam: bindirme kamera maske=%08X %s", mask, ui ? "eklendi" : "atlandi");
    if (ui)
      Inv(Mth(l, "Add", 1), to, {k});
  }
}

static bool FcKey(int vk) {
  return GetAsyncKeyState(vk) < 0;
}

static void FcFrame() {
  if (!g_fc.on)
    return;
  O tr = Target(g_fc.tr);
  if (!Alive(tr))
    return;
  g_fc.frameAt = GetTickCount();
  LARGE_INTEGER q, f;
  QueryPerformanceCounter(&q);
  QueryPerformanceFrequency(&f);
  float dt = (float)((q.QuadPart - g_fc.last.QuadPart) / (double)f.QuadPart);
  g_fc.last = q;
  if (dt > 0.1f)
    dt = 0.1f;
  if (dt <= 0)
    return; // oyun hizindan ve duraklatmadan bagimsiz
  V3 want{};
  bool focus = GetForegroundWindow() == g_gameWnd;
  const float R = 0.01745329252f;
  if (focus) {
    static const MethodInfo *cur = Mth(Cls("UnityEngine.InputSystem", "Mouse"), "get_current", 0),
                            *dl = Mth(Cls("UnityEngine.InputSystem", "Mouse"), "get_delta", 0),
                            *sc = Mth(Cls("UnityEngine.InputSystem", "Mouse"), "get_scroll", 0),
                            *lk = Mth(Cls("UnityEngine", "Cursor"), "get_lockState", 0);
    if (O m = Inv(cur, nullptr)) {
      O d = Inv(dl, m), s = Inv(sc, m);
      static const MethodInfo *rd = d ? Mth(il::object_get_class(d), "ReadValue", 0) : nullptr;
      // Imlec serbestken (secenek, menu) yalnizca sag tus basiliyken bak
      if (!MenuOpen() && (Unbox<int>(Inv(lk, nullptr), 0) != 0 || FcKey(VK_RBUTTON))) {
        V2 v = Unbox<V2>(Inv(rd, d), V2{});
        g_fc.yaw = fmodf(g_fc.yaw + v.x * g_fc.sens, 360.f);
        g_fc.pitch -= v.y * g_fc.sens;
        if (g_fc.pitch > 89)
          g_fc.pitch = 89;
        if (g_fc.pitch < -89)
          g_fc.pitch = -89;
      }
      if (!MenuOpen()) {
        V2 w = Unbox<V2>(Inv(rd, s), V2{});
        if (w.y) {
          g_fc.speed *= w.y > 0 ? 1.25f : 0.8f;
          if (g_fc.speed < 0.2f)
            g_fc.speed = 0.2f;
          if (g_fc.speed > 50)
            g_fc.speed = 50;
        }
      }
    }
    float fw = (float)FcKey('W') - FcKey('S'), rt = (float)FcKey('D') - FcKey('A'),
          up = (float)FcKey(VK_SPACE) - FcKey(VK_CONTROL), y = g_fc.yaw * R, p = g_fc.pitch * R;
    want = {sinf(y) * cosf(p) * fw + cosf(y) * rt, -sinf(p) * fw + up, cosf(y) * cosf(p) * fw - sinf(y) * rt};
    float len = sqrtf(want.x * want.x + want.y * want.y + want.z * want.z),
          k = len > 0.001f ? g_fc.speed * (FcKey(VK_SHIFT) ? 4.f : 1.f) / len : 0;
    want = {want.x * k, want.y * k, want.z * k};
  }
  float a = 1 - expf(-12 * dt);
  V3 &v = g_fc.vel;
  v = {v.x + (want.x - v.x) * a, v.y + (want.y - v.y) * a, v.z + (want.z - v.z) * a};
  g_fc.pos = {g_fc.pos.x + v.x * dt, g_fc.pos.y + v.y * dt, g_fc.pos.z + v.z * dt};
  float hy = g_fc.yaw * R / 2, hp = g_fc.pitch * R / 2;
  Quat r = {cosf(hy) * sinf(hp), sinf(hy) * cosf(hp), -sinf(hy) * sinf(hp), cosf(hy) * cosf(hp)};
  static const MethodInfo *set = Mth(Cls("UnityEngine", "Transform"), "SetPositionAndRotation", 2);
  Inv(set, tr, {&g_fc.pos, &r});
}

// Her karede calismak icin oyunda duran ornek bir bilesenin (Cinemachine PlayerLookAt) Update'i bizim fonksiyona
// baglanir. il2cpp_runtime_invoke, MethodInfo'nun ilk alanindaki adresi cagirir; baska nesneler asil koda gider.
typedef void (*UpdateFn)(O, const MethodInfo *);
static UpdateFn g_fcOrig;
static uint32_t g_fcComp;

static void FcFrameSafe() {
  __try {
    FcFrame();
  } __except (Log("freecam istisnasi: kod=%08X", GetExceptionCode()), EXCEPTION_EXECUTE_HANDLER) {
    g_fc.on = false;
  }
}

static void FcUpdate(O self, const MethodInfo *m) {
  if (g_fcComp && self == Target(g_fcComp))
    FcFrameSafe();
  else if (g_fcOrig)
    g_fcOrig(self, m);
}

static void FcHook(O go) {
  Il2CppClass *c = Cls("Cinemachine.Examples", "PlayerLookAt");
  auto m = (MethodInfo *)Mth(c, "Update", 0);
  if (!m)
    return;
  if (!g_fcOrig) {
    g_fcOrig = (UpdateFn)m->methodPointer;
    m->methodPointer = (void *)FcUpdate;
  }
  O k = Inv(MthT(Cls("UnityEngine", "GameObject"), "AddComponent", 1, "System.Type"), go, {TypeOf(c)});
  if (Alive(k))
    g_fcComp = il::gchandle_new(k, false);
  else
    Log("freecam: kare baglantisi kurulamadi, zamanlayici kullanilacak");
}

bool GFreecamOn() {
  return g_fc.on;
}

static void FcOff(const wchar_t *why) {
  O go = Target(g_fc.go);
  if (!g_fc.go)
    return;
  g_fc.on = false;
  FcRestoreInput();
  Release(g_fcComp);
  if (Alive(go)) {
    bool f = false;
    Inv(Mth(Cls("UnityEngine", "GameObject"), "SetActive", 1), go, {&f});
    Inv(MthT(Cls("UnityEngine", "Object"), "Destroy", 1, "UnityEngine.Object"), nullptr, {go});
  }
  Release(g_fc.go);
  Release(g_fc.tr);
  GSay(why);
}

void GFreecam() {
  if (g_fc.go) {
    FcOff(L"Serbest kamera kapandı.");
    return;
  }
  if (g_j.phase) {
    GSay(L"Sahne yükleniyor, bitmesini bekle.");
    return;
  }
  Il2CppClass *cc = Cls("UnityEngine", "Camera"), *gc = Cls("UnityEngine", "GameObject"),
              *tc = Cls("UnityEngine", "Transform");
  O src = FcSource();
  if (!src) {
    GSay(L"Kamera bulunamadı.");
    return;
  }
  const MethodInfo *gt = Mth(Cls("UnityEngine", "Component"), "get_transform", 0);
  O st = Inv(gt, src);
  if (!Alive(st)) {
    GSay(L"Kamera bulunamadı.");
    return;
  }
  g_fc.pos = Unbox<V3>(Inv(Mth(tc, "get_position", 0), st), V3{});
  V3 e = Unbox<V3>(Inv(Mth(tc, "get_eulerAngles", 0), st), V3{});
  g_fc.yaw = e.y;
  g_fc.pitch = e.x > 180 ? e.x - 360 : e.x;
  g_fc.vel = {};
  O go = il::object_new(gc);
  g_fc.go = il::gchandle_new(go, false);
  Inv(MthT(gc, ".ctor", 1, "System.String"), go, {Str(L"TRModFreecam")});
  O cam = g_ok && Alive(go) ? Inv(MthT(gc, "AddComponent", 1, "System.Type"), go, {TypeOf(cc)}) : nullptr;
  if (!Alive(cam)) {
    FcOff(L"Serbest kamera açılamadı.");
    return;
  }
  Inv(MthT(Cls("UnityEngine", "Object"), "DontDestroyOnLoad", 1, "UnityEngine.Object"), nullptr, {go});
  O tr = Inv(gt, cam);
  g_fc.tr = il::gchandle_new(tr, false);
  Inv(Mth(cc, "CopyFrom", 1), cam, {src});
  float depth = 1000, nearClip = 0.03f;
  bool occ = false;
  Inv(Mth(cc, "set_depth", 1), cam, {&depth});
  Inv(Mth(cc, "set_nearClipPlane", 1), cam, {&nearClip});
  Inv(Mth(cc, "set_useOcclusionCulling", 1), cam, {&occ});
  FcCopyUrp(src, go);
  QueryPerformanceCounter(&g_fc.last);
  g_fc.frameAt = g_fc.blockAt = GetTickCount();
  g_fc.sens = 0.1f * IniInt(L"freecam_hassasiyet", 100) / 100;
  g_fc.on = true;
  FcHook(go);
  FcBlockInput();
  FcFrame();
  static const MethodInfo *nm = Mth(Cls("UnityEngine", "Object"), "get_name", 0);
  Log("freecam acildi: kaynak=%s konum=%.2f,%.2f,%.2f kapatilan girdi=%zu", U8(S(Inv(nm, src))).c_str(), g_fc.pos.x,
      g_fc.pos.y, g_fc.pos.z, g_fc.held.size());
  GSay(L"Serbest kamera: WASD, Space/Ctrl yukarı-aşağı, Shift hızlı, tekerlek hız. Kapat: F2");
}

static void FcTick() {
  if (!g_fc.go)
    return;
  if (!g_fc.on || !Alive(Target(g_fc.go)) || !Alive(Target(g_fc.tr))) {
    FcOff(L"Serbest kamera kapandı.");
    return;
  }
  DWORD n = GetTickCount();
  if (n - g_fc.frameAt > 250)
    FcFrame(); // kare baglantisi calismiyorsa yedek
  if (n - g_fc.blockAt > 250) {
    g_fc.blockAt = n;
    FcBlockInput();
  } // oyun girdileri yeniden actiysa
}
