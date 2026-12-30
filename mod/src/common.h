#pragma once
#include "il2cpp_api.h"
#include <string>
#include <vector>
extern std::wstring g_gameDir, g_modDir;      // ...\sarahs-house-win\ , ...\TRMod\ 
extern HMODULE g_self;
extern HWND g_gameWnd;
void Log(const char* fmt, ...);
std::string  U8(const std::wstring&);
std::wstring W(const std::string&);
std::wstring IniStr(const wchar_t* key, const wchar_t* def);
int  IniInt(const wchar_t* key, int def);
void IniSet(const wchar_t* key, const std::wstring& v);
void DumpAll(const std::wstring& dir);
void GameTick();              // ana thread, il2cpp hazir
// --- audio.cpp ---
void AudioPlay(const std::vector<std::wstring>& files);  // sirayla calar, oncekini keser
void AudioStop();
void AudioVolume(float v);
bool AudioBusy(float* dur);           // caliyor mu; dur = su anki dosyanin suresi (0: henuz bilinmiyor)
// --- menu.cpp ---
void MenuTick();
bool MenuKey(UINT vk);            // true: tus menude tuketildi
void MenuToggle();
bool MenuOpen();
bool MenuHit(POINT screen);       // imlec menunun ustunde mi
// --- game.cpp, menuden cagrilir ---
struct SceneItem { const char* scene; const wchar_t* label; };
extern const SceneItem kScenes[]; extern const int kSceneCount;
struct Settings { float speed = 1; bool dub = true, sub = true; int vol = 100; };
extern Settings g_set;
std::wstring GStatus();
void GSay(const std::wstring&);
void GScene(const char* name);
void GSkip();
void GSpeed(float);
void GDub(bool); void GVol(int); void GSub(bool); void GReload();
void GFreecam(); bool GFreecamOn();
void GTime(bool wholeDay); void GMoney(int);
