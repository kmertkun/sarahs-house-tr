// version.dll proxy + ana thread tick
#include "common.h"
#include "proxy_names.h"
#include <stdio.h>
#include <stdarg.h>
extern "C" {
FARPROC g_real[32];
}
std::wstring g_gameDir, g_modDir;
HMODULE g_self;
HWND g_gameWnd;
static WNDPROC g_oldProc;
static FILE *g_log;
static CRITICAL_SECTION g_logCs;
static const UINT_PTR kTimer = 0x54524D44;
static UINT g_msgStart;

namespace il {
#define X(r, n, a) r(*n) a;
IL2CPP_API(X)
#undef X

bool Load(HMODULE ga) {
  bool ok = true;
#define X(r, n, a)                                                                                                     \
  *(FARPROC *)&n = GetProcAddress(ga, "il2cpp_" #n);                                                                   \
  if (!n) {                                                                                                            \
    Log("eksik export: il2cpp_%s", #n);                                                                                \
    ok = false;                                                                                                        \
  }
  IL2CPP_API(X)
#undef X
  return ok;
}
} // namespace il

void Log(const char *f, ...) {
  if (!g_log)
    return;
  EnterCriticalSection(&g_logCs);
  SYSTEMTIME t;
  GetLocalTime(&t);
  fprintf(g_log, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
  va_list a;
  va_start(a, f);
  vfprintf(g_log, f, a);
  va_end(a);
  fputc('\n', g_log);
  fflush(g_log);
  LeaveCriticalSection(&g_logCs);
}

std::string U8(const std::wstring &w) {
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), 0, 0, 0, 0);
  std::string s(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, 0, 0);
  return s;
}

std::wstring W(const std::string &s) {
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0);
  std::wstring w(n, 0);
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
  return w;
}

static std::wstring Ini() {
  return g_modDir + L"trmod.ini";
}

std::wstring IniStr(const wchar_t *k, const wchar_t *d) {
  wchar_t b[1024];
  GetPrivateProfileStringW(L"trmod", k, d, b, 1024, Ini().c_str());
  return b;
}

int IniInt(const wchar_t *k, int d) {
  return GetPrivateProfileIntW(L"trmod", k, d, Ini().c_str());
}

void IniSet(const wchar_t *k, const std::wstring &v) {
  WritePrivateProfileStringW(L"trmod", k, v.c_str(), Ini().c_str());
}

static void ToggleF1();

static void SafeTick() {
  __try {
    GameTick();
  } __except (Log("TICK istisnasi: kod=%08X", GetExceptionCode()), EXCEPTION_EXECUTE_HANDLER) {}
}

static bool g_f2;

static void SafeFreecam() {
  __try {
    GFreecam();
  } __except (Log("FREECAM istisnasi: kod=%08X", GetExceptionCode()), EXCEPTION_EXECUTE_HANDLER) {}
}

static void Tick() {
  static bool busy, loaded, bad;
  if (busy || bad)
    return;
  busy = true;
  if (!loaded) {
    HMODULE ga = GetModuleHandleW(L"GameAssembly.dll");
    if (ga) {
      if (il::Load(ga)) {
        loaded = true;
        Log("il2cpp export'lari cozuldu");
      } else
        bad = true;
    }
  }
  if ((GetAsyncKeyState(VK_F1) & 0x8000) && GetForegroundWindow() == g_gameWnd) {
    static DWORD last;
    DWORD n = GetTickCount();
    if (n - last > 400)
      ToggleF1();
    last = n;
  }
  if ((GetAsyncKeyState(VK_F2) & 0x8000) && GetForegroundWindow() == g_gameWnd) {
    static DWORD last;
    DWORD n = GetTickCount();
    if (n - last > 400)
      g_f2 = true;
    last = n;
  }
  MenuTick();
  if (loaded && il::thread_current()) {
    if (g_f2) {
      g_f2 = false;
      SafeFreecam();
    }
    SafeTick();
  }
  busy = false;
}

static void ToggleF1() {
  static DWORD t;
  DWORD n = GetTickCount();
  if (n - t > 250) {
    t = n;
    MenuToggle();
  }
}

// Menu acikken gezinme tuslari ve menu ustundeki tiklamalar oyuna gitmesin
static bool Eat(HRAWINPUT h) {
  RAWINPUT r;
  UINT n = sizeof r;
  if (GetRawInputData(h, RID_INPUT, &r, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1)
    return false;
  if (r.header.dwType == RIM_TYPEKEYBOARD) {
    USHORT v = r.data.keyboard.VKey;
    return !(r.data.keyboard.Flags & RI_KEY_BREAK) &&
           (v == VK_UP || v == VK_DOWN || v == VK_LEFT || v == VK_RIGHT || v == VK_RETURN || v == VK_BACK);
  }
  if (r.header.dwType == RIM_TYPEMOUSE) {
    POINT p;
    GetCursorPos(&p);
    return (r.data.mouse.usButtonFlags & (RI_MOUSE_LEFT_BUTTON_DOWN | RI_MOUSE_WHEEL)) && MenuHit(p);
  }
  return false;
}

static LRESULT CALLBACK Proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_CLOSE || m == WM_DESTROY || m == WM_QUERYENDSESSION || (m == WM_SYSCOMMAND && (w & 0xFFF0) == SC_CLOSE)) {
    POINT c;
    GetCursorPos(&c);
    Log("pencere mesaji %04X w=%llX on planda=%d alt=%d imlec=%ld,%ld", m, (unsigned long long)w,
        GetForegroundWindow() == h, GetAsyncKeyState(VK_MENU) < 0, c.x, c.y);
  }
  if (m == g_msgStart) {
    SetTimer(h, kTimer, 15, nullptr);
    Log("ana thread tick basladi (tid %lu)", GetCurrentThreadId());
    return 0;
  }
  if (m == WM_TIMER && w == kTimer) {
    Tick();
    return 0;
  }
  if ((m == WM_KEYDOWN || m == WM_SYSKEYDOWN) && w == VK_F1) {
    if (!(l & (1 << 30)))
      ToggleF1();
    return 0;
  }
  if (m == WM_KEYDOWN && MenuKey((UINT)w))
    return 0;
  if (m == WM_INPUT && MenuOpen() && Eat((HRAWINPUT)l))
    return DefWindowProcW(h, m, w, l);
  return CallWindowProcW(g_oldProc, h, m, w, l);
}

static BOOL CALLBACK Enum(HWND h, LPARAM p) {
  DWORD pid;
  GetWindowThreadProcessId(h, &pid);
  wchar_t c[64];
  if (pid == GetCurrentProcessId() && GetClassNameW(h, c, 64) && !wcscmp(c, L"UnityWndClass")) {
    *(HWND *)p = h;
    return FALSE;
  }
  return TRUE;
}

static DWORD WINAPI Boot(void *) {
  wchar_t p[MAX_PATH];
  GetModuleFileNameW(nullptr, p, MAX_PATH);
  std::wstring exe = p;
  g_gameDir = exe.substr(0, exe.rfind(L'\\') + 1);
  if (_wcsicmp(exe.c_str() + g_gameDir.size(), L"SarahsHouse.exe"))
    return 0; // baska surecte sadece proxy
  g_modDir = g_gameDir + L"TRMod\\";
  CreateDirectoryW(g_modDir.c_str(), nullptr);
  MoveFileExW((g_modDir + L"trmod.log").c_str(), (g_modDir + L"trmod.onceki.log").c_str(), MOVEFILE_REPLACE_EXISTING);
  g_log = _wfsopen((g_modDir + L"trmod.log").c_str(), L"w", _SH_DENYNO);
  Log("TRMod yuklendi, pid %lu", GetCurrentProcessId());
  g_msgStart = RegisterWindowMessageW(L"TRMod.Start");
  HWND h = nullptr;
  while (!h) {
    EnumWindows(Enum, (LPARAM)&h);
    Sleep(100);
  }
  g_gameWnd = h;
  g_oldProc = (WNDPROC)GetWindowLongPtrW(h, GWLP_WNDPROC);
  SetWindowLongPtrW(h, GWLP_WNDPROC, (LONG_PTR)Proc);
  PostMessageW(h, g_msgStart, 0, 0);
  return 0;
}

BOOL WINAPI DllMain(HINSTANCE i, DWORD r, void *) {
  if (r == DLL_PROCESS_ATTACH) {
    g_self = i;
    DisableThreadLibraryCalls(i);
    InitializeCriticalSection(&g_logCs);
    wchar_t p[MAX_PATH];
    GetSystemDirectoryW(p, MAX_PATH);
    wcscat_s(p, L"\\version.dll");
    HMODULE m = LoadLibraryW(p);
    if (!m)
      return FALSE;
    for (int k = 0; k < (int)_countof(kProxyNames); k++)
      g_real[k] = GetProcAddress(m, kProxyNames[k]);
    HANDLE t = CreateThread(nullptr, 0, Boot, nullptr, 0, nullptr);
    if (t)
      CloseHandle(t);
  }
  return TRUE;
}
