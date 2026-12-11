// Modified 2026-12-09 for the independent LLVM-MinGW player migration.
/******************************************************************************
* Filename: SoundMgr.h
* Copyright (c) 2000, UAF Development Team (email CocoaSpud@hotmail.com)
* Modified 2026-11-25: Replace proprietary playback with Windows audio graphs.
* Modified 2026-11-25: Allow the editor to restore the original sound source after a failed save.
*
* This program is free software; you can redistribute it and/or
* modify it under the terms of the GNU General Public License
* as published by the Free Software Foundation; either version 2
* of the License, or (at your option) any later version.
*
* This program is distributed in the hope that it will be useful,
* but WITHOUT ANY WARRANTY; without even the implied warranty of
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
* GNU General Public License for more details.
*
* You should have received a copy of the GNU General Public License
* along with this program; if not, write to the Free Software
* Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
******************************************************************************/
#ifndef __SOUNDMGR_H_
#define __SOUNDMGR_H_

//#include "externs.h"



class CAR;

// adventure sounds
extern CString DEF_STEP_SOUND;
extern CString DEF_BUMP_SOUND;

// game intro, looped
extern CString DEF_INTRO_SOUND;
// played when party dies, game over
extern CString DEF_DEATH_SOUND;

// combat sounds
extern CString DEF_HIT_SOUND;
extern CString DEF_MISS_SOUND;
extern CString DEF_LAUNCH_SOUND;
extern CString DEF_CAST_SOUND;
extern CString DEF_CHAR_DEATH_SOUND;
extern CString DEF_CHAR_MOVE_SOUND;
extern DWORD SoundPlaybackRate;

enum SoundType { ST_NONE=0, ST_SAMPLE=0x01 };
#define ALL_SOUND_TYPES (ST_SAMPLE)

const char szAllSndFilter[] =
  "Supported audio|*.wav;*.mp3;*.mid;*.midi;*.rmi;*.mp2;*.mp1|"
  "WAVE audio|*.wav|MPEG audio|*.mp3;*.mp2;*.mp1|MIDI|*.mid;*.midi;*.rmi||";

class CR_LIST;
class CR_REFERENCE;


class BACKGROUND_SOUNDS //: public CObject
{
public:
//  DECLARE_SERIAL( BACKGROUND_SOUNDS )
  BACKGROUND_SOUNDS() { Clear(); }
  ~BACKGROUND_SOUNDS() { Clear(); }
  void Clear() { sounds.RemoveAll(); }
  void SaveSounds(int level); 
  void Serialize(CArchive &ar);
  void Serialize(CAR &ar);
  void CrossReference(CR_LIST *pCRList, CR_REFERENCE *pCRReference);
#ifdef UAFEDITOR
  void Export(JWriter& jw, const char *name);
  bool Import(JReader& jr, const char *name);
#endif

  BACKGROUND_SOUNDS& operator =(const BACKGROUND_SOUNDS& src);
  BOOL operator ==(const BACKGROUND_SOUNDS& src) const;

  CList<CString, CString&> sounds;
};

class CR_LIST;
class CR_REFERENCE;

class BACKGROUND_SOUND_DATA //: public CObject
{
public:
//  DECLARE_SERIAL( BACKGROUND_SOUND_DATA )
  BACKGROUND_SOUND_DATA() { Clear(); }

  void Clear();
  BACKGROUND_SOUND_DATA& operator =(const BACKGROUND_SOUND_DATA& src);
#ifdef UAFEDITOR
  BOOL operator ==(const BACKGROUND_SOUND_DATA& src) const;
#endif

  void Serialize(CArchive &ar);
  void Serialize(CAR &ar);
  void Export(JWriter& jw);
  bool Import(JReader& jr);
  void CrossReference(CR_LIST *pCRList, CR_REFERENCE *pCRReference);

  BACKGROUND_SOUNDS backgroundSounds;
  BACKGROUND_SOUNDS nightSounds;

  int EndTime;  // defines night-time hours
  int StartTime;
  BOOL UseNightMusic; // use nightSounds queue?
};

class SoundMgr
{
public:
  explicit SoundMgr(HWND owner);
  ~SoundMgr();
  void Clear();
  long AddSound(const char* filename);
  BOOL RemoveSound(long* key);
  BOOL Play(long key, BOOL loop=FALSE);
  void StopAll();
  void StopSample(long key);
  BOOL ValidHandle(long key);
  void QueueSound(CString filename);
  void PlayQueue();
  void PlayQueueAndWait(DWORD timeout=INFINITE);
  void StopQueue();
  void QueueBgndSound(CString filename, BOOL isLevel);
  void PlayBgndQueue();
  void StopBgndQueue();
  BOOL IsBgndQueueActive() const;
  BOOL IsBgndQueueLevelMusic() const;
  void EnableSound(WORD types, BOOL enable);
  void SetMasterVolume(int percent);
  int GetMasterVolume();
  void SetMusicEnable(BOOL enable);
  BOOL GetMusicEnable();
  void MuteVolume();
  void UnMuteVolume();
private:
  SoundMgr(const SoundMgr&) = delete;
  SoundMgr& operator=(const SoundMgr&) = delete;
  struct State;
  State* state;
};

extern SoundMgr *pSndMgr;

const int GLOBAL_SOUND = MAX_LEVELS;


BOOL IsWaveFile(const char *file);
BOOL IsMIDIFile(const char *file);
BOOL IsMP3File(const char *file);
BOOL IsSampleFile(const char *file);

void StopAllSounds();
void ReleaseAllSounds();
BOOL PlaySound(long sound, BOOL loop=FALSE);
long PlaySound(const char *filename, BOOL loop=FALSE);
BOOL ValidSound(long sound);
void ClearSound(long &sound);
void ClearSound(int *sound );
void StopSound(long sound);
long LoadSound(const char *file);

void SaveSound(CString &filename, int level, const CString& dir);
void deleteAllLevelSound(int level);
BOOL writeSoundToFile(CString &filename);
#ifdef REQSNDS
BOOL WriteRequiredSoundList();
#endif

#endif // __SOUNDMGR_H_

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
