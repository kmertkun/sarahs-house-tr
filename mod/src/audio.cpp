// mp3 -> Media Foundation ile PCM -> XAudio2. Hepsi ayri is parcaciginda.
#include "common.h"
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <xaudio2.h>
#include <atomic>
#include <mutex>
static std::mutex g_m;
static std::vector<std::wstring> g_q;
static std::atomic<int> g_gen{0};
static std::atomic<float> g_vol{1.f};
static HANDLE g_ev;
static std::atomic<bool> g_busy{false}, g_dead{false};
static std::atomic<float> g_dur{0.f};

static bool Decode(const wchar_t *path, std::vector<BYTE> &pcm, WAVEFORMATEX &wf) {
  IMFSourceReader *r = nullptr;
  IMFMediaType *t = nullptr, *o = nullptr;
  bool ok = false;
  HRESULT hr = MFCreateSourceReaderFromURL(path, nullptr, &r);
  if (SUCCEEDED(hr))
    hr = MFCreateMediaType(&t);
  if (SUCCEEDED(hr)) {
    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    t->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    hr = r->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, t);
  }
  if (SUCCEEDED(hr))
    hr = r->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, &o);
  if (SUCCEEDED(hr)) {
    UINT32 ch = 0, sr = 0;
    o->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch);
    o->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &sr);
    wf = {};
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = (WORD)ch;
    wf.nSamplesPerSec = sr;
    wf.wBitsPerSample = 16;
    wf.nBlockAlign = (WORD)(ch * 2);
    wf.nAvgBytesPerSec = sr * ch * 2;
    for (;;) {
      DWORD fl = 0;
      IMFSample *s = nullptr;
      hr = r->ReadSample((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, nullptr, &fl, nullptr, &s);
      if (FAILED(hr))
        break;
      if (s) {
        IMFMediaBuffer *b;
        if (SUCCEEDED(s->ConvertToContiguousBuffer(&b))) {
          BYTE *p;
          DWORD n;
          if (SUCCEEDED(b->Lock(&p, nullptr, &n))) {
            pcm.insert(pcm.end(), p, p + n);
            b->Unlock();
          }
          b->Release();
        }
        s->Release();
      }
      if (fl & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR))
        break;
    }
    ok = !pcm.empty() && ch && sr;
  }
  if (!ok)
    Log("ses cozulemedi hr=%08lX %s", hr, U8(path).c_str());
  if (o)
    o->Release();
  if (t)
    t->Release();
  if (r)
    r->Release();
  return ok;
}

static void Run() {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  HRESULT hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
  IXAudio2 *xa = nullptr;
  IXAudio2MasteringVoice *mv = nullptr;
  if (SUCCEEDED(hr))
    hr = XAudio2Create(&xa);
  if (SUCCEEDED(hr))
    hr = xa->CreateMasteringVoice(&mv);
  if (FAILED(hr)) {
    Log("ses sistemi acilamadi hr=%08lX, dublaj kapali", hr);
    g_dead = true;
    g_busy = false;
    return;
  }
  Log("ses sistemi hazir");
  int seen = 0, done = 0;
  for (;;) {
    WaitForSingleObject(g_ev, INFINITE);
  again:
    std::vector<std::wstring> q;
    {
      std::lock_guard<std::mutex> l(g_m);
      seen = g_gen;
      q = g_q;
    }
    if (seen == done)
      continue; // kesilen satirdan kalan eski uyanma: ayni kuyrugu tekrar calma
    for (auto &f : q) {
      std::vector<BYTE> pcm;
      WAVEFORMATEX wf;
      if (!Decode(f.c_str(), pcm, wf))
        continue;
      if (g_gen != seen)
        goto again;
      IXAudio2SourceVoice *v = nullptr;
      hr = xa->CreateSourceVoice(&v, &wf);
      if (FAILED(hr)) {
        Log("ses kanali hr=%08lX", hr);
        continue;
      }
      XAUDIO2_BUFFER b = {};
      b.AudioBytes = (UINT32)pcm.size();
      b.pAudioData = pcm.data();
      b.Flags = XAUDIO2_END_OF_STREAM;
      v->SetVolume(g_vol);
      v->SubmitSourceBuffer(&b);
      v->Start();
      Log("SES basladi %s (%.2f sn, %lu Hz)", U8(f.substr(f.rfind(L'\\') + 1)).c_str(),
          pcm.size() / (double)wf.nAvgBytesPerSec, wf.nSamplesPerSec);
      g_dur = pcm.size() / (float)wf.nAvgBytesPerSec;
      UINT64 played = 0;
      XAUDIO2_VOICE_STATE st;
      do {
        Sleep(15);
        v->SetVolume(g_vol);
        v->GetState(&st);
        if (st.SamplesPlayed > played)
          played = st.SamplesPlayed;
      } while (st.BuffersQueued && g_gen == seen);
      Log("SES %s %s (%llu ornek calindi)", g_gen == seen ? "bitti" : "kesildi",
          U8(f.substr(f.rfind(L'\\') + 1)).c_str(), (unsigned long long)played);
      v->Stop();
      v->DestroyVoice();
      if (g_gen != seen)
        goto again;
    }
    {
      std::lock_guard<std::mutex> l(g_m);
      if (g_gen == seen) {
        g_busy = false;
        g_dur = 0;
        done = seen;
      }
    }
  }
}

static DWORD WINAPI Th(void *) {
  __try {
    Run();
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    Log("ses parcacigi hatasi %08lX", GetExceptionCode());
    g_dead = true;
    g_busy = false;
  }
  return 0;
}

void AudioPlay(const std::vector<std::wstring> &f) {
  if (!g_ev) {
    if (f.empty())
      return;
    g_ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    CloseHandle(CreateThread(nullptr, 0, Th, nullptr, 0, nullptr));
  }
  {
    std::lock_guard<std::mutex> l(g_m);
    g_q = f;
    g_gen++;
    g_busy = !f.empty() && !g_dead;
    g_dur = 0;
  }
  SetEvent(g_ev);
}

void AudioStop() {
  AudioPlay({});
}

void AudioVolume(float v) {
  g_vol = v;
}

bool AudioBusy(float *dur) {
  *dur = g_dur;
  return g_busy;
}
