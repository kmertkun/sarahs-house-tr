// Oyun penceresine bagli, odak calmayan katmanli GDI menu
#include "common.h"
#include <windowsx.h>
#include <functional>

struct Item {
  std::wstring label;
  std::function<std::wstring()> val;
  std::function<void()> enter;
  std::function<void(int)> adj;
};

static HWND g_w;
static bool g_open, g_scenes;
static int g_sel, g_top;
static std::vector<Item> g_items;
static int g_rowH = 30, g_wd = 480, g_ht = 400, g_hdr = 60;
static const int kVis = 13;
static HFONT g_f, g_fb;
static int g_fh;

static std::wstring OnOff(bool b) {
  return b ? L"Açık" : L"Kapalı";
}

static void Repaint() {
  if (g_w)
    InvalidateRect(g_w, nullptr, FALSE);
}

static void Build(bool scenes) {
  g_items.clear();
  g_scenes = scenes;
  g_sel = g_top = 0;
  if (scenes) {
    g_items.push_back({L"« Geri", nullptr, [] {
                         Build(false);
                       }});
    for (int i = 0; i < kSceneCount; i++) {
      const SceneItem *s = &kScenes[i];
      g_items.push_back({s->label, [s] { return W(s->scene); },
          [s] {
            GScene(s->scene);
          }});
    }
    return;
  }
  g_items.push_back({L"Sahne atla", [] { return std::wstring(L"»"); },
      [] {
        Build(true);
      }});
  g_items.push_back({L"Konuşmayı / ara sahneyi atla", nullptr, [] {
                       GSkip();
                     }});
  g_items.push_back({L"Serbest kamera (F2)", [] { return OnOff(GFreecamOn()); },
      [] {
        GFreecam();
        if (GFreecamOn())
          MenuToggle();
      }});
  g_items.push_back({L"Oyun hızı",
      [] {
        wchar_t b[16];
        swprintf_s(b, L"‹ %.1fx ›", g_set.speed);
        return std::wstring(b);
      },
      [] { GSpeed(1.f); },
      [](int d) {
        GSpeed(g_set.speed + d * 0.5f);
      }});
  g_items.push_back({L"Türkçe dublaj", [] { return OnOff(g_set.dub); }, [] { GDub(!g_set.dub); },
      [](int) {
        GDub(!g_set.dub);
      }});
  g_items.push_back({L"Dublaj ses düzeyi", [] { return L"‹ %" + std::to_wstring(g_set.vol) + L" ›"; }, nullptr,
      [](int d) {
        GVol(g_set.vol + d * 10);
      }});
  g_items.push_back({L"Türkçe altyazı", [] { return OnOff(g_set.sub); }, [] { GSub(!g_set.sub); },
      [](int) {
        GSub(!g_set.sub);
      }});
  g_items.push_back({L"Çeviriyi yeniden yükle", nullptr, [] {
                       GReload();
                     }});
  g_items.push_back({L"Zamanı ilerlet (sonraki dilim)", nullptr, [] {
                       GTime(false);
                     }});
  g_items.push_back({L"Sonraki güne geç", nullptr, [] {
                       GTime(true);
                     }});
  g_items.push_back({L"Para ekle (+1000)", nullptr, [] {
                       GMoney(1000);
                     }});
  g_items.push_back({L"Menüyü kapat", nullptr, [] {
                       MenuToggle();
                     }});
}

static void Run(int i) {
  if (i < 0 || i >= (int)g_items.size())
    return;
  g_sel = i;
  auto f = g_items[i].enter;
  if (f)
    f();
  Repaint();
} // kopya: Build listeyi degistirir

static void Paint(HDC out) {
  RECT r = {0, 0, g_wd, g_ht};
  HDC dc = CreateCompatibleDC(out);
  HBITMAP bm = CreateCompatibleBitmap(out, g_wd, g_ht);
  HGDIOBJ ob = SelectObject(dc, bm);
  auto fill = [&](RECT q, COLORREF c) {
    HBRUSH b = CreateSolidBrush(c);
    FillRect(dc, &q, b);
    DeleteObject(b);
  };
  fill(r, RGB(24, 22, 30));
  fill({0, 0, g_wd, 4}, RGB(226, 88, 120));
  SetBkMode(dc, TRANSPARENT);
  int pad = g_rowH / 2;
  SelectObject(dc, g_fb);
  SetTextColor(dc, RGB(255, 255, 255));
  RECT h = {pad, 4, g_wd - pad, g_hdr};
  DrawTextW(dc, g_scenes ? L"Sahne atla" : L"Sarah's House · TR Mod", -1, &h, DT_SINGLELINE | DT_VCENTER);
  SelectObject(dc, g_f);
  SetTextColor(dc, RGB(150, 145, 165));
  DrawTextW(dc, L"F1", -1, &h, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
  for (int k = 0; k < kVis && g_top + k < (int)g_items.size(); k++) {
    int i = g_top + k;
    RECT q = {0, g_hdr + k * g_rowH, g_wd, g_hdr + (k + 1) * g_rowH};
    if (i == g_sel) {
      fill(q, RGB(70, 44, 66));
      fill({0, q.top, 4, q.bottom}, RGB(226, 88, 120));
    }
    q.left += pad;
    q.right -= pad;
    SetTextColor(dc, i == g_sel ? RGB(255, 255, 255) : RGB(215, 212, 224));
    DrawTextW(dc, g_items[i].label.c_str(), -1, &q, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX);
    if (g_items[i].val) {
      SetTextColor(dc, RGB(240, 150, 172));
      DrawTextW(dc, g_items[i].val().c_str(), -1, &q, DT_SINGLELINE | DT_VCENTER | DT_RIGHT | DT_NOPREFIX);
    }
  }
  RECT s = {pad, g_ht - g_rowH * 2, g_wd - pad, g_ht - 6};
  SetTextColor(dc, RGB(150, 145, 165));
  DrawTextW(dc, GStatus().c_str(), -1, &s, DT_WORDBREAK | DT_NOPREFIX | DT_END_ELLIPSIS);
  BitBlt(out, 0, 0, g_wd, g_ht, dc, 0, 0, SRCCOPY);
  SelectObject(dc, ob);
  DeleteObject(bm);
  DeleteDC(dc);
}

static int RowAt(int y) {
  int i = (y - g_hdr) / g_rowH;
  return y < g_hdr || i >= kVis || g_top + i >= (int)g_items.size() ? -1 : g_top + i;
}

static void Scroll() {
  if (g_sel < g_top)
    g_top = g_sel;
  if (g_sel >= g_top + kVis)
    g_top = g_sel - kVis + 1;
}

static LRESULT CALLBACK MProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  switch (m) {
  case WM_MOUSEACTIVATE:
    return MA_NOACTIVATE;
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT: {
    PAINTSTRUCT p;
    HDC d = BeginPaint(h, &p);
    Paint(d);
    EndPaint(h, &p);
    return 0;
  }
  case WM_SETCURSOR:
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    return TRUE;
  case WM_MOUSEMOVE: {
    int i = RowAt(GET_Y_LPARAM(l));
    if (i >= 0 && i != g_sel) {
      g_sel = i;
      Repaint();
    }
    return 0;
  }
  case WM_LBUTTONDOWN:
  case WM_LBUTTONDBLCLK: {
    int i = RowAt(GET_Y_LPARAM(l));
    if (i < 0)
      return 0;
    auto a = g_items[i].adj;
    if (a) {
      a(GET_X_LPARAM(l) > g_wd * 0.87 ? 1 : -1);
      Repaint();
    } else
      Run(i);
    return 0;
  }
  case WM_MOUSEWHEEL: {
    int mx = (int)g_items.size() - kVis;
    g_top += GET_WHEEL_DELTA_WPARAM(w) > 0 ? -2 : 2;
    if (g_top > mx)
      g_top = mx;
    if (g_top < 0)
      g_top = 0;
    if (g_sel < g_top)
      g_sel = g_top;
    if (g_sel >= g_top + kVis)
      g_sel = g_top + kVis - 1;
    Repaint();
    return 0;
  }
  }
  return DefWindowProcW(h, m, w, l);
}

static void Place() {
  RECT c;
  GetClientRect(g_gameWnd, &c);
  POINT o = {0, 0};
  ClientToScreen(g_gameWnd, &o);
  int fh = c.bottom / 46;
  if (fh < 15)
    fh = 15;
  if (fh > 34)
    fh = 34;
  if (fh != g_fh) {
    g_fh = fh;
    if (g_f) {
      DeleteObject(g_f);
      DeleteObject(g_fb);
    }
    g_f = CreateFontW(-fh, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_fb = CreateFontW(
        -fh * 5 / 4, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    Repaint();
  }
  g_rowH = fh * 9 / 5;
  g_hdr = fh * 3;
  g_wd = fh * 27;
  g_ht = g_hdr + g_rowH * kVis + g_rowH * 2 + 10;
  SetWindowPos(
      g_w, nullptr, o.x + fh, o.y + fh, g_wd, g_ht, SWP_NOACTIVATE | SWP_NOZORDER | (g_open ? SWP_SHOWWINDOW : 0));
}

bool MenuOpen() {
  return g_open;
}

bool MenuHit(POINT p) {
  RECT r;
  return g_open && g_w && GetWindowRect(g_w, &r) && PtInRect(&r, p);
}

void MenuToggle() {
  if (!g_w) {
    WNDCLASSW c = {};
    c.lpfnWndProc = MProc;
    c.hInstance = g_self;
    c.lpszClassName = L"TRModMenu";
    RegisterClassW(&c);
    g_w = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"TRModMenu", L"TR Mod", WS_POPUP, 0, 0,
        10, 10, g_gameWnd, nullptr, g_self, nullptr);
    if (!g_w) {
      Log("menu penceresi acilamadi %lu", GetLastError());
      return;
    }
    SetLayeredWindowAttributes(g_w, 0, 242, LWA_ALPHA);
  }
  g_open = !g_open;
  if (g_open) {
    Build(false);
    Place();
    Repaint();
  } else
    ShowWindow(g_w, SW_HIDE);
  Log("menu %s", g_open ? "acildi" : "kapandi");
}

bool MenuKey(UINT k) {
  if (!g_open)
    return false;
  int n = (int)g_items.size();
  switch (k) {
  case VK_UP:
    g_sel = (g_sel + n - 1) % n;
    break;
  case VK_DOWN:
    g_sel = (g_sel + 1) % n;
    break;
  case VK_LEFT:
  case VK_RIGHT: {
    auto a = g_items[g_sel].adj;
    if (a)
      a(k == VK_RIGHT ? 1 : -1);
    break;
  }
  case VK_RETURN:
    Run(g_sel);
    break;
  case VK_BACK:
    if (g_scenes)
      Build(false);
    else
      MenuToggle();
    break;
  default:
    return false;
  }
  Scroll();
  Repaint();
  return true;
}

void MenuTick() {
  static DWORD t;
  DWORD n = GetTickCount();
  if (g_open && n - t > 200) {
    t = n;
    Place();
    Repaint();
  }
}
