// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>
#include <future>
#include <memory>
#include <string>
#include <vector>

// All filter graphs belong to a single COM worker. The game thread may wait
// for a playlist without pumping its window messages.
class WinAudio
{
public:
  enum Playlist { Events = -2, Background = -3 };
  WinAudio();
  ~WinAudio();
  WinAudio(const WinAudio&) = delete;
  WinAudio& operator=(const WinAudio&) = delete;

  HRESULT Effect(long key, const std::wstring& file, bool loop);
  HRESULT Start(Playlist lane, const std::vector<std::wstring>& files, bool repeat,
                std::shared_future<void>* finished = nullptr);
  void Stop(long key);
  void Clear();
  int Active(long key);
  void Volume(int percent);
#ifdef DC_AUDIO_TEST
  // Deliver the Windows renderer's device-failure event to the real graph.
  void SimulateDeviceLoss(long key);
#endif

private:
  struct Worker;
  std::unique_ptr<Worker> worker;
};
