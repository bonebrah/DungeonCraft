/******************************************************************************
* Filename: SoundMgr.cpp
* Copyright (c) 2000, UAF Development Team (email CocoaSpud@hotmail.com)
* Modified 2026-11-25: Replace proprietary playback and global callbacks with Windows audio graphs.
* Modified 2026-11-25: write sound resources to the private generation and check copy failures.
* Modified 2026-11-25: Propagate imported sound copy failures and retain their sources for retry.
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
#include "..\Shared\stdafx.h"

#ifdef UAFEDITOR
#include <shlwapi.h>
#include "..\UAFWinEd\UAFWinEd.h"
#else
#include "..\UAFWin\Dungeon.h"
#endif
#include "class.h"
#include "SoundMgr.h"
#include "WinAudio.h"
#include <map>
#include <climits>

#ifdef _DEBUG
#define new DEBUG_NEW
#undef THIS_FILE
static char THIS_FILE[] = __FILE__;
#endif

#ifdef UAFEDITOR
#include "..\UAFwinEd\resource.h"
#include "class.h"
#include "..\UAFwinEd\CrossReference.h"
#endif

#include "GlobalData.h"


//IMPLEMENT_SERIAL( BACKGROUND_SOUNDS, CObject, 1 )
//IMPLEMENT_SERIAL( BACKGROUND_SOUND_DATA, CObject, 1 )

BOOL MyDeleteFile(LPCSTR name);
BOOL MyCopyFile(LPCSTR src, LPCSTR dest, BOOL failfIfExists);


SoundMgr *pSndMgr=NULL;

// adventure sounds
CString DEF_STEP_SOUND = "Step.wav"; // non-combat move sound
CString DEF_BUMP_SOUND = "Bump.wav";

// game intro, looped
CString DEF_INTRO_SOUND = "Intro.wav";
// played when party dies, game over
CString DEF_DEATH_SOUND = "Death.wav";

// combat sounds
CString DEF_HIT_SOUND = "Hit.wav";       // attack successful - stored in item/moster data
CString DEF_MISS_SOUND = "Miss.wav";      // attack missed     - stored in item/monster data
CString DEF_LAUNCH_SOUND = "Launch.wav";  // played as attack is made, before hit or miss sounds
CString DEF_CAST_SOUND = "Cast.wav";      // spell cast        - stored in spell data
CString DEF_CHAR_DEATH_SOUND = "CharDeath.wav"; // character dies    - stored in global combat data
CString DEF_CHAR_MOVE_SOUND = "CharMove.wav";  // character moves   - stored in global combat data

void BACKGROUND_SOUNDS::SaveSounds(int level) 
{ 
  POSITION pos = sounds.GetHeadPosition();
  while (pos != NULL)
    ::SaveSound(sounds.GetNext(pos), level, rte.SoundDir());
};

void BACKGROUND_SOUNDS::Serialize(CArchive &ar)
{
  int count;
  CString temp;
//  CObject::Serialize(ar);
  if (ar.IsStoring())
  {      
    count = sounds.GetCount();      
    ar << count;
    
    POSITION pos = sounds.GetHeadPosition();
    while (pos != NULL)
    {
      temp = sounds.GetAt(pos);
      StripFilenamePath(temp);
      AS(ar,temp);
      //AddFolderToPath(temp, rte.SoundDir());
      sounds.SetAt(pos, temp);
      sounds.GetNext(pos);
    }
  }
  else
  {
    ar >> count;
    for (int i=0;i<count;i++)
    {
      DAS(ar,temp);
      //AddFolderToPath(temp, rte.SoundDir());
      StripFilenamePath(temp);
      sounds.AddTail(temp);
    }
  }
}
void BACKGROUND_SOUNDS::Serialize(CAR &ar)
{
  int count;
  CString temp;

  if (ar.IsStoring())
  {      
    count = sounds.GetCount();      
    ar << count;
    
    POSITION pos = sounds.GetHeadPosition();
    while (pos != NULL)
    {
      temp = sounds.GetAt(pos);
      StripFilenamePath(temp);
      AS(ar,temp); 
      //AddFolderToPath(temp, rte.SoundDir());
      sounds.SetAt(pos, temp);
      sounds.GetNext(pos);
    }
  }
  else
  {
    ar >> count;
    for (int i=0;i<count;i++)
    {
      DAS(ar,temp);
      //AddFolderToPath(temp, rte.SoundDir());
      if (globalData.version < 0.930285)
      {
        StripFilenamePath(temp);
      };
      sounds.AddTail(temp);
    }
  }
}

#ifdef UAFEDITOR
const char *JKEY_SOUND = "sound";

void BACKGROUND_SOUNDS::Export(JWriter& jw, const char *name)
{
  POSITION pos;
  jw.StartList(name);
  pos = sounds.GetHeadPosition();
  while (pos != NULL)
  {
    CString *pSound;
    pSound = &sounds.GetNext(pos);
    jw.NameAndValue(JKEY_SOUND, *pSound);
  };
  jw.EndList();
}
bool BACKGROUND_SOUNDS::Import(JReader& jr, const char *name)
{
  CString sound;
  if(jr.Optional(), !jr.StartList(name)) return false;
  while (jr.Optional(), jr.NameAndValue(JKEY_SOUND, sound))
  {
    sounds.AddTail(sound);
  };
  jr.EndList();
  return true;
}
#endif

#ifdef UAFEDITOR
void BACKGROUND_SOUNDS::CrossReference(CR_LIST *pCRList, CR_REFERENCE *pCRReference)
{
  POSITION pos;
  for (pos=sounds.GetHeadPosition(); pos!=NULL; sounds.GetNext(pos))
  {
    CString name;
    name = sounds.GetAt(pos);
    pCRList->CR_AddSoundReference(name, pCRReference);
  };
}
#endif

BACKGROUND_SOUNDS& BACKGROUND_SOUNDS::operator =(const BACKGROUND_SOUNDS& src)
{
  if (&src == this) return *this;

  sounds.RemoveAll();
  POSITION pos = src.sounds.GetHeadPosition();

  CString temp;
  while (pos != NULL)
  {
    temp = src.sounds.GetNext(pos);
    sounds.AddTail(temp);
  }
  return *this;
}

BOOL BACKGROUND_SOUNDS::operator ==(const BACKGROUND_SOUNDS& src) const
{
  if (sounds.GetCount()!=src.sounds.GetCount()) return FALSE;
  if (sounds.GetCount()==0) return TRUE;
  POSITION pos1,pos2;
  pos1 = src.sounds.GetHeadPosition();
  if (pos1==NULL) return FALSE;
  pos2 = sounds.GetHeadPosition();
  if (pos2==NULL) return FALSE;

  bool found=false;
  while (pos1 != NULL)
  {
    CString tmp = src.sounds.GetAt(pos1);
    pos2 = sounds.GetHeadPosition();
    while ((pos2!=NULL)&&(!found))
    {
      if (sounds.GetAt(pos2)==tmp) found=true;
      sounds.GetNext(pos2);
    }
    if (!found) return FALSE;
    src.sounds.GetNext(pos1);
  }
  return TRUE;
}

void BACKGROUND_SOUND_DATA::Clear()
{
  backgroundSounds.Clear();
  nightSounds.Clear();
  UseNightMusic=FALSE;
  EndTime=600;
  StartTime=1800;
}

BACKGROUND_SOUND_DATA& BACKGROUND_SOUND_DATA::operator =(const BACKGROUND_SOUND_DATA& src)
{
  if (&src==this) return *this;
  backgroundSounds = src.backgroundSounds;
  nightSounds=src.nightSounds;
  UseNightMusic=src.UseNightMusic;
  EndTime=src.EndTime;
  StartTime=src.StartTime;
  return *this;
}
#ifdef UAFEDITOR
BOOL BACKGROUND_SOUND_DATA::operator ==(const BACKGROUND_SOUND_DATA& src) const
{
  if (!(backgroundSounds==src.backgroundSounds)) return FALSE;
  if (!(nightSounds==src.nightSounds)) return FALSE;
  if (UseNightMusic!=src.UseNightMusic) return FALSE;
  if (EndTime!=src.EndTime) return FALSE;
  if (StartTime!=src.StartTime) return FALSE;
  return TRUE;
}
#endif
void BACKGROUND_SOUND_DATA::Serialize(CArchive &ar)
{
  if (ar.IsStoring())
  {
    backgroundSounds.Serialize(ar);
    nightSounds.Serialize(ar);
    ar << UseNightMusic;
    ar << EndTime;
    ar << StartTime;
  }
  else
  {
    backgroundSounds.Serialize(ar);
    nightSounds.Serialize(ar);
    ar >> UseNightMusic;
    ar >> EndTime;
    ar >> StartTime;
  }
}

void BACKGROUND_SOUND_DATA::Serialize(CAR &ar)
{
  if (ar.IsStoring())
  {
    backgroundSounds.Serialize(ar);
    nightSounds.Serialize(ar);
    ar << UseNightMusic;
    ar << EndTime;
    ar << StartTime;
  }
  else
  {
    backgroundSounds.Serialize(ar);
    nightSounds.Serialize(ar);
    ar >> UseNightMusic;
    ar >> EndTime;
    ar >> StartTime;
  }
}

#ifdef UAFEDITOR
const char *JKEY_BACKGROUNDSOUNDS = "backgroundSounds";
const char *JKEY_BACKGROUNDSOUND = "backgroundSound";
const char *JKEY_NIGHTSOUNDS = "nightSounds";
const char *JKEY_USENIGHTMUSIC = "useNightMusic";
const char *JKEY_STARTTIME = "startTime";
const char *JKEY_ENDTIME = "endTime";
const char *JKEY_SOUNDS = "sounds";

void BACKGROUND_SOUND_DATA::Export(JWriter& jw)
{
  jw.StartList(JKEY_SOUNDS);
  backgroundSounds.Export(jw, JKEY_BACKGROUNDSOUNDS);
  nightSounds.Export(jw, JKEY_NIGHTSOUNDS);
  jw.NameAndBool(JKEY_USENIGHTMUSIC, UseNightMusic);
  jw.NameAndValue(JKEY_STARTTIME, StartTime);
  jw.NameAndValue(JKEY_ENDTIME, EndTime);
  jw.EndList();
}
bool BACKGROUND_SOUND_DATA::Import(JReader& jr)
{
  jr.StartList(JKEY_SOUNDS);
  backgroundSounds.Import(jr, JKEY_BACKGROUNDSOUNDS);
  nightSounds.Import(jr, JKEY_NIGHTSOUNDS);
  jr.NameAndBool(JKEY_USENIGHTMUSIC, UseNightMusic);
  jr.NameAndValue(JKEY_STARTTIME, StartTime);
  jr.NameAndValue(JKEY_ENDTIME, EndTime);
  jr.EndList();
  return true;
}
#endif


#ifdef UAFEDITOR
void BACKGROUND_SOUND_DATA::CrossReference(CR_LIST *pCRList, CR_REFERENCE *pCRReference)
{
  CR_REFERENCE CRReference;
  CRReference.m_referenceType = pCRReference->m_referenceType;
  CRReference.m_referenceName = pCRReference->m_referenceName + "(background)";
  backgroundSounds.CrossReference(pCRList, &CRReference);
  CRReference.m_referenceName = pCRReference->m_referenceName + "(night)";
  nightSounds.CrossReference(pCRList, &CRReference);
}
#endif

///////////////////////////////////////////////////////////////////////////////
//
// Playback state lives apart from the existing serialized design data.
namespace {
CString ResolveAudio(const char* name)
{
  if (!name || !*name || !IsSampleFile(name)) return "";
  CString path(name);
#ifdef UAFEngine
  if (SearchForFile(path, rte.SoundDir())) return path;
#else
  if (SearchForFile(path, rte.SoundDir(), ede.TemplateSoundDir())) return path;
#endif
  return "";
}
std::wstring WidePath(const CString& path)
{
  CStringW wide(path);
  return std::wstring(wide.GetString(), wide.GetLength());
}
}
struct SoundMgr::State
{
  WinAudio player;
  std::map<long, std::wstring> sounds;
  long nextKey = 0;
  std::vector<std::wstring> events, background;
  bool levelMusic = false, music = true, enabled = true, muted = false;
  int volume = 70;
  void SaveSettings() const
  {
#ifdef UAFEngine
    FILE* f = fopen(rte.DataDir() + "sound.ini", "wt");
    if (f) { fprintf(f, "volume=%d\nmusic=%d\n", volume, int(music)); fclose(f); }
#endif
  }
};
SoundMgr::SoundMgr(HWND) : state(new State)
{
  state->enabled = PlaySoundEffects != FALSE;
  if (!state->enabled) { PlayEventSounds = FALSE; PlayEffectsDuringEvents = FALSE; }
#ifdef UAFEngine
  FILE* f = fopen(rte.DataDir() + "sound.ini", "rt");
  if (f)
  {
    char line[128], name[40];
    int value;
    while (fgets(line, sizeof(line), f)) if (sscanf(line, " %39[^ =] = %d", name, &value) == 2)
    {
      if (!_stricmp(name, "volume")) state->volume = (std::min)(100, (std::max)(0, value));
      if (!_stricmp(name, "music")) state->music = value != 0;
    }
    fclose(f);
  }
#endif
  state->player.Volume(state->volume);
}
SoundMgr::~SoundMgr() { delete state; }
long SoundMgr::AddSound(const char* filename)
{
  CString path = ResolveAudio(filename);
  if (!state->enabled || path.IsEmpty()) return -1;
  std::wstring full = WidePath(path);
  for (const auto& item : state->sounds)
    if (!_wcsicmp(item.second.c_str(), full.c_str())) return item.first;
  if (state->nextKey == LONG_MAX) return -1;
  long id = ++state->nextKey;
  state->sounds.emplace(id, full);
  return id;
}
BOOL SoundMgr::Play(long key, BOOL loop)
{
  auto found = state->sounds.find(key);
  if (!state->enabled || found == state->sounds.end()) return FALSE;
  HRESULT hr = state->player.Effect(key, found->second, loop != FALSE);
  if (FAILED(hr)) WriteDebugString("Windows audio playback failed (0x%08lx): %ls\n", hr, found->second.c_str());
  return SUCCEEDED(hr);
}
void SoundMgr::StopSample(long key) { if (key >= 0) state->player.Stop(key); }
BOOL SoundMgr::RemoveSound(long* key)
{
  if (!key || *key < 0) return FALSE;
  StopSample(*key);
  bool known = state->sounds.erase(*key) != 0;
  *key = -1;
  return known;
}
BOOL SoundMgr::ValidHandle(long key) { return state->sounds.count(key) != 0; }
void SoundMgr::Clear() { StopAll(); }
void SoundMgr::StopAll()
{
  state->player.Clear();
  state->sounds.clear();
  state->events.clear();
  state->background.clear();
}
void SoundMgr::QueueSound(CString file)
{
  CString path = ResolveAudio(file);
  if (state->enabled && !path.IsEmpty()) state->events.push_back(WidePath(path));
}
void SoundMgr::PlayQueue()
{
  if (!state->events.empty()) state->player.Start(WinAudio::Events, state->events, false);
  state->events.clear();
}
void SoundMgr::PlayQueueAndWait(DWORD timeout)
{
  std::shared_future<void> done;
  if (SUCCEEDED(state->player.Start(WinAudio::Events, state->events, false, &done)))
  {
    if (timeout == INFINITE) done.wait();
    else done.wait_for(std::chrono::milliseconds(timeout));
  }
  StopQueue();
}
void SoundMgr::StopQueue() { state->player.Stop(WinAudio::Events); state->events.clear(); }
void SoundMgr::QueueBgndSound(CString file, BOOL isLevel)
{
  CString path = ResolveAudio(file);
  if (!state->enabled || !state->music || path.IsEmpty()) return;
  state->background.push_back(WidePath(path));
  state->levelMusic = isLevel != FALSE;
}
void SoundMgr::PlayBgndQueue()
{
  if (!state->background.empty()) state->player.Start(WinAudio::Background, state->background, true);
  state->background.clear();
}
void SoundMgr::StopBgndQueue() { state->player.Stop(WinAudio::Background); state->background.clear(); }
BOOL SoundMgr::IsBgndQueueActive() const { return state->player.Active(WinAudio::Background) != 0; }
BOOL SoundMgr::IsBgndQueueLevelMusic() const { return state->levelMusic && IsBgndQueueActive(); }
void SoundMgr::EnableSound(WORD types, BOOL enable)
{
  if (types & ST_SAMPLE) { state->enabled = enable != FALSE; if (!enable) StopAll(); }
}
void SoundMgr::SetMasterVolume(int percent)
{
  state->volume = (std::min)(100, (std::max)(0, percent));
  state->player.Volume(state->muted ? 0 : state->volume);
  state->SaveSettings();
}
int SoundMgr::GetMasterVolume() { return state->volume; }
void SoundMgr::SetMusicEnable(BOOL enable)
{
  state->music = enable != FALSE;
  if (!enable) StopBgndQueue();
  state->SaveSettings();
}
BOOL SoundMgr::GetMusicEnable() { return state->music; }
void SoundMgr::MuteVolume() { state->muted = true; state->player.Volume(0); }
void SoundMgr::UnMuteVolume() { state->muted = false; state->player.Volume(state->volume); }

#ifdef UAFEDITOR
mCList<ResourceSaveType, ResourceSaveType&> LevelSoundData[MAX_LEVELS+1];
#endif

//*****************************************************************************
//    NAME: saveSound
//
// PURPOSE: 
//
//*****************************************************************************
void SaveSound(CString &filename, int level, const CString& destDir)
{
#ifdef UAFEDITOR
  if (VisitDesignResourcePath(filename)) return;
  if (filename.IsEmpty())
    return;

  CString saveName;
  int index = filename.ReverseFind('\\');

  if (index > 2)
    saveName = filename.Right(filename.GetLength()-(index+1));
  else
    saveName = filename;

//  POSITION pos = LevelSoundData[level].GetHeadPosition();
//  while (pos != NULL)
//  {
//    if (LevelSoundData[level].GetAt(pos).saveName == saveName)
//    {
//      if (alterPath)
//      {
//        // make this path point to saved pic in design folder
//        filename = LevelSoundData[level].GetAt(pos).name;
//      }
//      return;
//    }
//    LevelSoundData[level].GetNext(pos);
//  }

  CString temp = filename;
  if (writeSoundToFile(temp))
  {
//    if (alterPath)
//      filename = temp;
    ResourceSaveType data;
    data.name = temp;
    data.saveName = saveName;
    LevelSoundData[level].AddTail(data);
  }
  else
    DesignResourceCopyFailed(filename, destDir);
#endif
}

//*****************************************************************************
//    NAME: deleteAllLevelSound
//
// PURPOSE: 
//
//*****************************************************************************
void deleteAllLevelSound(int level)
{
#ifdef UAFEDITOR
  LevelSoundData[level].RemoveAll();
#endif
}

//*****************************************************************************
//    NAME: writeSoundToFile
//
// PURPOSE: 
//
//*****************************************************************************
BOOL writeSoundToFile(CString &filename)
{
#ifdef UAFEDITOR
  if (filename.IsEmpty()) return TRUE;
  int index = max(filename.ReverseFind('\\'), filename.ReverseFind('/'));
  CString base = filename.Mid(index + 1);
  if (base.IsEmpty() || base == "." || base == ".." || base.Find(':') >= 0) return FALSE;
  CString saveName = rte.SoundDir() + base;
  CString physical = DesignSaveOutputPath(saveName);
  const bool fullSource = !PathIsRelative(filename);
  if (!FileExists(filename))
  {
    // Shipped designs can retain the original author's installation path.
    CString tmp = physical;
    if (!FileExists(tmp))
    {
      tmp = base;
      if (!SearchForFile(tmp, rte.SoundDir(), ede.TemplateSoundDir())) return FALSE;
    }
    filename = tmp;
  }

  // if same file is already in design folder,
  // skip the copy
  if (filename.CompareNoCase(physical) == 0
      || (physical == saveName && !fullSource && FileExists(saveName) && FileSize(saveName) == FileSize(filename)))
  {
    filename = saveName;
    return TRUE;
  }

  SetFileAttributes(physical, FILE_ATTRIBUTE_NORMAL);
  // copy src to design folder
  if (MyCopyFile(filename, physical, FALSE))
  {
    SetFileAttributes(physical, FILE_ATTRIBUTE_NORMAL);
    filename = saveName;
    return TRUE;
  }
  else
  {
    DesignResourceCopyFailed(filename, rte.SoundDir(), true);
    WriteDebugString("CopyFile failed (%u): \'%s\' to \'%s\'\n", GetLastError(), filename, saveName);
  }
#endif
  return FALSE;
}


#ifdef REQSNDS
//*****************************************************************************
//    NAME: WriteRequiredSoundList
//
// PURPOSE: 
//
//*****************************************************************************
BOOL WriteRequiredSoundList()
{
#ifdef UAFEDITOR
  CString filename;
  filename = rte.DataDir() + "ReqSnds.txt";
  FILE *fp = fopen(DesignSaveOutputPath(filename), "w");
  CString temp;
  
  if (fp != NULL)
  {
    for (int i=0;i<=MAX_LEVELS;i++)
    {
      POSITION pos = LevelSoundData[i].GetHeadPosition();
      while (pos != NULL)
      {
        if (i < MAX_LEVELS)
        {
          temp.Format("Level %u: %s\n", i+1, LevelSoundData[i].GetNext(pos)->name);
          fprintf(fp, "%s", (LPCSTR)temp);
        }
        else
        {
          temp.Format("Global: %s\n", LevelSoundData[i].GetNext(pos)->name);
          fprintf(fp, "%s", (LPCSTR)temp);
        }
      }
    }
  }

  if (!fp) return FALSE;
  BOOL ok = !ferror(fp);
  return fclose(fp) == 0 && ok;
#else
  return TRUE;
#endif
}
#endif


BOOL IsWaveFile(const char* file) { return CString(file).Right(4).CompareNoCase(".wav") == 0; }
BOOL IsMIDIFile(const char* file)
{
  CString name(file);
  return name.Right(4).CompareNoCase(".mid") == 0 || name.Right(5).CompareNoCase(".midi") == 0 ||
         name.Right(4).CompareNoCase(".rmi") == 0;
}
BOOL IsMP3File(const char* file)
{
  CString ext = CString(file).Right(4);
  return ext.CompareNoCase(".mp1") == 0 || ext.CompareNoCase(".mp2") == 0 || ext.CompareNoCase(".mp3") == 0;
}
BOOL IsSampleFile(const char* file) { return IsWaveFile(file) || IsMIDIFile(file) || IsMP3File(file); }

BOOL PlaySound(long sound, BOOL loop)
{
  if (pSndMgr == NULL) return FALSE;
  if (pSndMgr->Play(sound, loop)) return TRUE;
  pSndMgr->RemoveSound(&sound);
  return FALSE;
  //WriteDebugString("PlaySound %u\n", sound);
}

//*****************************************************************************
//    NAME: PlaySound
//
// PURPOSE: 
//
//*****************************************************************************
long PlaySound(const char *filename, BOOL loop)
{
  // filename only....no path.
  if (pSndMgr == NULL) return -1;
  //WriteDebugString("103 Calling AddSound(%s)\n", filename);
  long key = pSndMgr->AddSound(filename);
  if (key >= 0)
  {
    if (!pSndMgr->Play(key, loop))
      pSndMgr->RemoveSound(&key);
  }
  return key;
}

//*****************************************************************************
//    NAME: ClearSound
//
// PURPOSE: 
//
//*****************************************************************************
void ClearSound(long& sound)
{
  if (pSndMgr == NULL) return;
  StopSound(sound);
  pSndMgr->RemoveSound(&sound);
  //WriteDebugString("ClearSound %u\n", sound);
}

void ClearSound(int *sound) { long snd=*sound; ClearSound(snd); *sound=(int)snd;}

//*****************************************************************************
//    NAME: StopSound
//
// PURPOSE: 
//
//*****************************************************************************
void StopSound(long sound)
{
  if (pSndMgr == NULL) return;
  pSndMgr->StopSample(sound);
  //WriteDebugString("StopSound %u\n", sound);
}

//*****************************************************************************
//    NAME: LoadSound
//
// PURPOSE: 
//
//*****************************************************************************
long LoadSound(const char *file)
{
  if (pSndMgr == NULL) return -1;
  //WriteDebugString("104 Calling AddSound(%s)\n", file);
  long key = pSndMgr->AddSound(file);  
  //WriteDebugString("LoadSound %u (%s)\n", key, file);
  return key;
}

BOOL ValidSound(long sound)
{
  if (pSndMgr == NULL) return FALSE;
  return pSndMgr->ValidHandle(sound);
}

BOOL SOUND_BYTE::Play(void) const
{
  if (hSound == -2) return FALSE; // We already tried and failed!
  if (!ValidSound(hSound))
  {
    hSound = LoadSound(*this);
    if (hSound < 0) { hSound = -2; return FALSE; }
  };
  if (PlaySound(hSound,FALSE)) return true;  // It worked
  hSound=-1; // The output device can recover between plays.
  return FALSE;
}

void SOUND_BYTE::Clear(void)
{
  ClearSound(&hSound);
}
