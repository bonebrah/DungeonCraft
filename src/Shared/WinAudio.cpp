// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "WinAudio.h"
#include <olectl.h>
#ifdef DC_AUDIO_TEST
#include <strmif.h>  // test-only IMediaEventSink device-loss injection
#endif
#include <control.h>
#include <evcode.h>
#include <audevcod.h>
#include <vfwmsgs.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <functional>
#include <list>
#include <mutex>
#include <thread>

#ifdef _MSC_VER
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#endif

namespace {
// Windows SDK CLSID_FilterGraph. Using only the graph we instantiate avoids
// linking the SDK's combined archive member for unrelated video interfaces.
constexpr CLSID filterGraphClass = {0xe436ebb3, 0x524f, 0x11ce, {0x9f,0x53,0x00,0x20,0xaf,0x0b,0xa7,0x70}};

// These IDispatch interfaces share the control.idl GUID suffix. Some
// MinGW headers declare their interfaces without __uuidof specializations.
constexpr GUID controlInterface(unsigned long id) {
  return {id, 0x0ad4, 0x11ce, {0xb0,0x3a,0x00,0x20,0xaf,0x0b,0xa7,0x70}};
}

struct ReleaseCom
{
  void operator()(IUnknown* object) const { object->Release(); }
};

template<class T> using ComPtr = std::unique_ptr<T, ReleaseCom>;

template<class T> ComPtr<T> Query(IUnknown* object, REFIID iid)
{
  T* result = nullptr;
  object->QueryInterface(iid, reinterpret_cast<void**>(&result));
  return ComPtr<T>(result);
}

struct Graph
{
  ComPtr<IMediaControl> control;
  ComPtr<IMediaEvent> events;
  ComPtr<IBasicAudio> audio;
  ComPtr<IMediaPosition> position;
  // Some system MIDI renderers can synthesize notes but decline IBasicAudio
  // gain. Keep mute/playlist timing local without changing the device volume.
  bool fixedMidiGain = false, silent = false;
  REFTIME duration = 0; // DirectShow automation time, in seconds
  std::chrono::steady_clock::time_point silentEnd;

  ~Graph() { if (control) control->Stop(); }

  HRESULT Open(const std::wstring& file, long level)
  {
    IMediaControl* player = nullptr;
    HRESULT hr = CoCreateInstance(filterGraphClass, nullptr, CLSCTX_INPROC_SERVER,
                                  __uuidof(IMediaControl), reinterpret_cast<void**>(&player));
    if (FAILED(hr)) return hr;
    control.reset(player);
    BSTR path = SysAllocString(file.c_str());
    if (!path) return E_OUTOFMEMORY;
    hr = control->RenderFile(path);
    SysFreeString(path);
    if (hr != S_OK) return FAILED(hr) ? hr : VFW_E_CANNOT_RENDER;
    events = Query<IMediaEvent>(control.get(), controlInterface(0x56a868b6));
    audio = Query<IBasicAudio>(control.get(), controlInterface(0x56a868b3));
    position = Query<IMediaPosition>(control.get(), controlInterface(0x56a868b2));
    if (!events || !audio) return E_NOINTERFACE;
    // A successfully connected audio renderer implements IBasicAudio. A graph
    // for a non-audio file must never open a player window.
    auto video = Query<IVideoWindow>(control.get(), controlInterface(0x56a868b4));
    if (video) video->put_AutoShow(0);
    hr = audio->put_Volume(level);
    if (FAILED(hr))
    {
      size_t dot = file.rfind(L'.');
      const wchar_t* ext = dot == std::wstring::npos ? L"" : file.c_str() + dot;
      if (_wcsicmp(ext,L".mid") && _wcsicmp(ext,L".midi") && _wcsicmp(ext,L".rmi")) return hr;
      if (!position || FAILED(position->get_Duration(&duration)) || duration <= 0) return hr;
      fixedMidiGain = true;
      if (level == -10000) { Silence(0); return S_OK; }
    }
    return control->Run();
  }

  void Silence(REFTIME current)
  {
    silent = true;
    silentEnd = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<LONGLONG>((duration-current)*1000));
  }

  HRESULT Volume(long level)
  {
    if (!fixedMidiGain) return audio->put_Volume(level);
    if (!silent && level == -10000)
    {
      REFTIME current = 0;
      position->get_CurrentPosition(&current);
      HRESULT hr = control->Stop();
      if (FAILED(hr)) return hr;
      Silence(current);
    }
    else if (silent && level > -10000)
    {
      auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(silentEnd-std::chrono::steady_clock::now()).count();
      REFTIME current = (std::min)(duration,(std::max)(0.0,duration-remaining/1000.0));
      HRESULT hr = position->put_CurrentPosition(current);
      if (FAILED(hr)) return hr;
      silent = false;
      return control->Run();
    }
    return S_OK;
  }

  HRESULT Restart()
  {
    if (silent) { Silence(0); return S_OK; }
    if (!position) return E_NOINTERFACE;
    return position->put_CurrentPosition(0.0);
  }

  bool Ended(bool& success)
  {
    if (silent) { success=true; return std::chrono::steady_clock::now() >= silentEnd; }
    long code;
    LONG_PTR first, second;
    while (events->GetEvent(&code, &first, &second, 0) == S_OK)
    {
      bool complete = code == EC_COMPLETE;
      bool error = code == EC_ERRORABORT || code == EC_DEVICE_LOST || code == EC_SNDDEV_OUT_ERROR ||
                   code == EC_USERABORT;
      success = complete && SUCCEEDED(static_cast<HRESULT>(first));
      events->FreeEventParams(code, first, second);
      if (complete || error) return true;
    }
    return false;
  }
};

struct Voice
{
  long key;
  std::vector<std::wstring> files;
  bool repeat;
  size_t next = 0;
  std::unique_ptr<Graph> playing;
  std::promise<void> done;
  Voice(long k, const std::vector<std::wstring>& f, bool r) : key(k), files(f), repeat(r) {}
  ~Voice() { playing.reset(); done.set_value(); }

  HRESULT Advance(long volume)
  {
    playing.reset();
    HRESULT hr = VFW_E_NOT_FOUND;
    // Bound each search to one pass even when all files in a repeating list fail.
    for (size_t tried = 0; tried < files.size(); ++tried)
    {
      if (next == files.size())
      {
        if (!repeat) break;
        next = 0;
      }
      auto candidate = std::make_unique<Graph>();
      hr = candidate->Open(files[next++], volume);
      if (SUCCEEDED(hr)) { playing = std::move(candidate); return hr; }
    }
    return hr;
  }
};
}

struct WinAudio::Worker
{
  std::mutex mutex;
  std::condition_variable wake;
  bool closing = false;
  std::deque<std::packaged_task<void()>> requests;
  std::list<Voice> voices;
  long volume = 0;
  HRESULT com = E_FAIL;
  std::thread thread;

  Worker() : thread([this] { Run(); }) {}
  ~Worker()
  {
    { std::lock_guard<std::mutex> lock(mutex); closing = true; }
    wake.notify_one();
    thread.join();
  }

  void Call(std::function<void()> function)
  {
    std::packaged_task<void()> job(std::move(function));
    auto result = job.get_future();
    { std::lock_guard<std::mutex> lock(mutex); requests.push_back(std::move(job)); }
    wake.notify_one();
    result.get();
  }

  void Run()
  {
    com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    for (;;)
    {
      std::deque<std::packaged_task<void()>> batch;
      {
        std::unique_lock<std::mutex> lock(mutex);
        auto ready = [&] { return closing || !requests.empty(); };
        if (voices.empty()) wake.wait(lock, ready);
        else wake.wait_for(lock, std::chrono::milliseconds(12), ready);
        if (closing && requests.empty()) break;
        batch.swap(requests);
      }
      for (auto& job : batch) job();
      for (auto it = voices.begin(); it != voices.end(); )
      {
        bool success = false;
        if (!it->playing->Ended(success)) { ++it; continue; }
        if (success && it->repeat && it->files.size() == 1 && SUCCEEDED(it->playing->Restart()))
          { ++it; continue; }
        // A device loss ends the voice, including loops. A later play creates
        // a fresh graph against the default endpoint at that time.
        if (success && SUCCEEDED(it->Advance(volume))) { ++it; continue; }
        it = voices.erase(it);
      }
    }
    voices.clear();
    if (SUCCEEDED(com)) CoUninitialize();
  }

  void Stop(long key)
  {
    voices.remove_if([key](const Voice& voice) { return voice.key == key; });
  }

  HRESULT Start(long key, const std::vector<std::wstring>& files, bool repeat, std::shared_future<void>* done)
  {
    if (FAILED(com)) return com;
    if (key < 0) Stop(key);
    if (files.empty()) return E_INVALIDARG;
    if (key >= 0 && voices.size() >= 34)
    {
      // Keep both playlists independent of bursts of combat/footstep effects.
      auto oldest = std::find_if(voices.begin(), voices.end(), [](const Voice& v) { return v.key >= 0; });
      if (oldest != voices.end()) voices.erase(oldest);
    }
    voices.emplace_back(key, files, repeat);
    Voice& voice = voices.back();
    if (done) *done = voice.done.get_future().share();
    HRESULT hr = voice.Advance(volume);
    if (FAILED(hr)) voices.pop_back();
    return hr;
  }
};

WinAudio::WinAudio() : worker(std::make_unique<Worker>()) {}
WinAudio::~WinAudio() = default;

HRESULT WinAudio::Effect(long key, const std::wstring& file, bool loop)
{
  HRESULT hr = E_INVALIDARG;
  if (key >= 0) worker->Call([&] { hr = worker->Start(key, {file}, loop, nullptr); });
  return hr;
}
HRESULT WinAudio::Start(Playlist lane, const std::vector<std::wstring>& files, bool repeat, std::shared_future<void>* finished)
{
  HRESULT hr;
  worker->Call([&] { hr = worker->Start(lane, files, repeat, finished); });
  return hr;
}
void WinAudio::Stop(long key) { worker->Call([&] { worker->Stop(key); }); }
void WinAudio::Clear() { worker->Call([&] { worker->voices.clear(); }); }
int WinAudio::Active(long key)
{
  int count = 0;
  worker->Call([&] { for (const Voice& v : worker->voices) if (v.key == key) ++count; });
  return count;
}
void WinAudio::Volume(int percent)
{
  percent = (std::max)(0, (std::min)(100, percent));
  worker->Call([&] {
    worker->volume = percent ? static_cast<long>(2000.0 * std::log10(percent / 100.0)) : -10000;
    for (auto it=worker->voices.begin(); it!=worker->voices.end(); )
      if (FAILED(it->playing->Volume(worker->volume))) it=worker->voices.erase(it); else ++it;
  });
}
#ifdef DC_AUDIO_TEST
void WinAudio::SimulateDeviceLoss(long key)
{
  worker->Call([&] {
    for (auto& v : worker->voices) if (v.key == key)
    {
      auto sink = Query<IMediaEventSink>(v.playing->control.get(), __uuidof(IMediaEventSink));
      if (sink) sink->Notify(EC_ERRORABORT, E_FAIL, 0);
    }
  });
}
#endif
