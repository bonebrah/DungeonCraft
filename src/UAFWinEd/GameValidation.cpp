// SPDX-License-Identifier: GPL-2.0-or-later
#include "..\Shared\stdafx.h"
#include "resource.h"
#include "UAFWinEd.h"
#include "class.h"
#include "Char.h"
#include "Level.h"
#include "Monster.h"
#include "GlobalData.h"
#include "specab.h"
#include "CrossReference.h"
#include "WallTexture.h"
#include "GameValidation.h"
#include <map>
#include <memory>
#include <set>
#include <cmath>
#include <shlwapi.h>

extern double LoadingVersion;
extern const double PRODUCT_VER;

namespace GameValidation
{
namespace
{
CString Format(const char *format, ...)
{
  va_list args;
  va_start(args, format);
  CString result;
  result.FormatV(format, args);
  va_end(args);
  return result;
}

struct RestoreDiagnostics
{
  BOOL logging = UseErrorLog;
  double version = LoadingVersion;
  int severity = debugSeverity;
  WRITE_DEBUG_DIALOG dialog = writeDebugDialog;
  RestoreDiagnostics() { UseErrorLog = FALSE; }
  ~RestoreDiagnostics() { UseErrorLog = logging; LoadingVersion = version; debugSeverity = severity; writeDebugDialog = dialog; }
};

bool Inside(int x, int y, int width, int height)
{
  return x >= 0 && y >= 0 && x < width && y < height;
}

CString InspectFile(const CString &path, bool media)
{
  CFile file;
  if (!file.Open(path, CFile::modeRead | CFile::shareDenyNone))
    return "is missing or unreadable";
  BYTE header[16] = {};
  UINT size = file.Read(header, sizeof(header));
  if (!size) return "is empty";
  if (!media) return "";
  CString ext = PathFindExtension(path);
  ext.MakeLower();
  if (ext == ".png")
  {
    file.Close();
    WallTexture::Image pixels;
    CString why;
    if (!WallTexture::LoadPng(path, pixels, why)) return "cannot be decoded as PNG (" + why + ")";
  }
  else if ((ext == ".wav" && (size < 12 || memcmp(header, "RIFF", 4) || memcmp(header+8, "WAVE", 4))) ||
           (ext == ".bmp" && (size < 2 || memcmp(header, "BM", 2))) ||
           ((ext == ".jpg" || ext == ".jpeg") && (size < 3 || header[0] != 255 || header[1] != 216 || header[2] != 255)) ||
           (ext == ".gif" && (size < 6 || (memcmp(header, "GIF87a", 6) && memcmp(header, "GIF89a", 6)))) ||
           ((ext == ".mid" || ext == ".midi") && (size < 4 || memcmp(header, "MThd", 4))) ||
           (ext == ".ogg" && (size < 4 || memcmp(header, "OggS", 4))))
    return "has an invalid file header";
  return "";
}

struct Validator
{
  Findings &out;
  std::map<CString,CString> files;
  std::set<CString> emitted;
  int level = -1;
  CString where = "Game";
  bool orphan = false;
  int maps = 0, events = 0;
  explicit Validator(Findings &findings) : out(findings) {}

  void Add(Severity severity, const CString &what, const CString &fix)
  {
    if (orphan && severity == Severity::Error) severity = Severity::Warning;
    CString key = Format("%d|%d|%s|%s", level, (int)severity, (LPCSTR)where, (LPCSTR)what);
    if (emitted.insert(key).second) out.push_back({severity, where, what, fix, level});
  }
  void Missing(bool valid, const CString &target)
  {
    if (!valid) Add(Severity::Error, "Missing or invalid " + target,
                    "Choose an existing entry in the referenced database or remove this reference.");
  }
  void Media(const CString &name, bool sound=false, Severity severity=Severity::Error)
  {
    if (name.IsEmpty() || name.CompareNoCase("DEFAULT") == 0) return;
    CString path = (sound ? rte.SoundDir() : rte.PicArtDir()) + name;
    if (!PathIsRelative(name) || name.Find('\\') >= 0 || name.Find('/') >= 0 || name.Find(':') >= 0)
    {
      Add(severity, "Resource uses a path outside the flat game resource namespace: " + name,
          "Import the file into the design Resources folder and select it by filename.");
      return;
    }
    CString key = path;
    key.MakeLower();
    auto result = files.find(key);
    if (result == files.end()) result = files.emplace(key, InspectFile(path, true)).first;
    if (!result->second.IsEmpty())
      Add(severity, name + " " + result->second, "Restore a readable copy in Resources or select a replacement.");
  }
  void Music(BACKGROUND_SOUND_DATA &sounds, Severity severity)
  {
    for (POSITION p = sounds.backgroundSounds.sounds.GetHeadPosition(); p;)
      Media(sounds.backgroundSounds.sounds.GetNext(p), true, severity);
    for (POSITION p = sounds.nightSounds.sounds.GetHeadPosition(); p;)
      Media(sounds.nightSounds.sounds.GetNext(p), true, sounds.UseNightMusic ? severity : Severity::Warning);
  }
  void Items(const ITEM_LIST &items)
  {
    for (POSITION p = items.GetHeadPosition(); p;)
    {
      const ITEM_ID &id = items.PeekNext(p)->itemID;
      Missing(id.IsValidItem(), "item '" + id + "'");
    }
  }
  void Object(int type, int id)
  {
    bool valid = type == QUEST_FLAG ? !!globalData.questData.HaveQuest(id) :
                 type == KEY_FLAG ? !!globalData.keyData.HaveItem(id) :
                 type == ITEM_FLAG && !!globalData.specialItemData.HaveItem(id);
    Missing(valid, Format("%s #%d", type == QUEST_FLAG ? "quest" :
            type == KEY_FLAG ? "special key" : type == ITEM_FLAG ? "special item" : "quest target", id));
  }
  void Link(GameEventList &list, DWORD id, const char *kind)
  {
    if (id && !list.IsValidEvent(id))
      Add(Severity::Error, Format("%s points to missing event #%lu.", kind, id),
          "Open the event or map settings and reconnect or clear this link.");
  }
  void Trigger(EVENT_CONTROL &c)
  {
    switch (c.eventTrigger)
    {
    case PartyHaveItem: case PartyNotHaveItem:
      Missing(c.itemID.IsValidItem(), "trigger item '" + c.itemID + "'"); break;
    case ClassInParty: case ClassNotInParty:
      Missing(classData.LocateClass(c.classBaseclassID.classID)>=0, "trigger class '" + c.classBaseclassID.classID + "'"); break;
    case BaseclassInParty: case BaseclassNotInParty:
      Missing(baseclassData.LocateBaseclass(c.classBaseclassID.baseclassID)>=0, "trigger base class '" + c.classBaseclassID.baseclassID + "'"); break;
    case RaceInParty: case RaceNotInParty:
      Missing(raceData.LocateRace(c.raceID)>=0, "trigger race '" + c.raceID + "'"); break;
    case NPCInParty: case NPCNotInParty:
      Missing(c.characterID.IsValidNPC(), "trigger NPC '" + c.characterID + "'"); break;
    case SpellMemorized:
      Missing(c.memorizedSpellID.IsValidSpell(), "trigger spell '" + c.memorizedSpellID + "'"); break;
    case QuestComplete: case QuestFailed: case QuestInProgress: case QuestPresent: case QuestNotPresent:
    case QuestStageEqual: case QuestStageNotEqual: Object(QUEST_FLAG, c.quest); break;
    case PartyHaveSpecialItem: case PartyNotHaveSpecialItem: Object(ITEM_FLAG, c.specialItem); break;
    case PartyHaveSpecialKey: case PartyNotHaveSpecialKey: Object(KEY_FLAG, c.specialKey); break;
    case ExecuteGPDL:
      if (c.gpdlData.IsEmpty()) Add(Severity::Warning, "Script trigger is empty.", "Supply the intended trigger script or choose another condition.");
      else Add(Severity::Info, "Script trigger can select objects or media at runtime.", "Playtest each branch and keep generated filenames in Resources.");
      break;
    default:
      if (c.eventTrigger < 0 || c.eventTrigger >= LAST_EVENT_TRIGGER)
        Add(Severity::Error, "Unrecognized event trigger.", "Select a supported trigger.");
    }
  }
  void Transfer(const TRANSFER_DATA &t, int x, int y)
  {
    if (t.destEP == -3)
    {
      Add(Severity::Info, "Transfer uses a runtime destination.", "Playtest the script that supplies the destination.");
      return;
    }
    if (t.destLevel < 0 || t.destLevel >= MAX_LEVELS || !globalData.levelInfo.stats[t.destLevel].used)
    {
      Add(Severity::Error, Format("Transfer destination map %d does not exist.", t.destLevel+1), "Select an existing destination level.");
      return;
    }
    const LEVEL_STATS &s = globalData.levelInfo.stats[t.destLevel];
    if (t.destEP < -2 || t.destEP >= MAX_ENTRY_POINTS)
    {
      Add(Severity::Error, Format("Invalid destination entry point %d.", t.destEP), "Select an entry point listed for the destination map.");
      return;
    }
    if (t.destEP >= 0) { x = s.entryPoints[t.destEP].x; y = s.entryPoints[t.destEP].y; }
    else if (t.destEP == -1) { x = t.destX; y = t.destY; }
    else if (x < 0 || y < 0)
    {
      Add(Severity::Info, "Transfer reuses the party's runtime coordinates.", "Test each approach against the destination dimensions.");
      return;
    }
    if (!Inside(x,y,s.area_width,s.area_height))
      Add(Severity::Error, Format("Transfer to map %d lands outside the map at (%d,%d).",t.destLevel+1,x,y),
          "Choose coordinates or an entry point inside the destination map.");
  }
  template<class T> void ConditionalTransfer(T &e)
  {
    if (e.successAction == Teleport) Transfer(e.successTransferData,e.x,e.y);
    if (e.failAction == Teleport) Transfer(e.failTransferData,e.x,e.y);
  }
  void Events(GameEventList &list, const CString &map, int width, int height);
  void Map(LEVEL &data, LEVEL_STATS &s, const CString &map, bool live);
  void Databases();
  void Configuration();
  void Scan();
};

void Validator::Events(GameEventList &list, const CString &map, int width, int height)
{
  for (POSITION p = list.GetHeadPosition(); p;)
  {
    GameEvent &e = *list.GetNext(p);
    ++events;
    where = map + Format(" / event #%lu", e.id);
    if (e.x >= 0 || e.y >= 0)
    {
      where += Format(" at (%d,%d)", e.x, e.y);
      if (level >= 0 && !Inside(e.x,e.y,width,height))
        Add(Severity::Error,"Event anchor is outside this map.","Place the event on an existing square or attach it as a chain.");
    }
    Trigger(e.control);
    Media(e.pic.filename);
    Media(e.pic2.filename);
    Link(list,e.chainEventHappen,"Event chain");
    Link(list,e.chainEventNotHappen,"Event chain");
    // The derived GetEVChain functions return true for every supported numbered
    // branch, including an empty link. Slot zero is the common chain above.
    int linked=0, branches=0;
    e.GetChainCount(linked,branches);
    for (int slot=1; slot<=branches; ++slot)
    {
      DWORD next = 0;
      if (!e.GetEVChain(slot,next)) break;
      Link(list,next,"Event branch");
    }
    switch (e.event)
    {
    case Teleporter: case TransferModule: case Stairs:
      Transfer(static_cast<TRANSFER_EVENT_DATA&>(e).transferData,e.x,e.y); break;
    case EnterPassword: ConditionalTransfer(static_cast<PASSWORD_DATA&>(e)); break;
    case WhoPays: ConditionalTransfer(static_cast<WHO_PAYS_EVENT_DATA&>(e)); break;
    case WhoTries: ConditionalTransfer(static_cast<WHO_TRIES_EVENT_DATA&>(e)); break;
    case QuestStage:
    {
      auto &q = static_cast<QUEST_EVENT_DATA&>(e);
      Object(q.QuestType(),q.QuestID()); break;
    }
    case SpecialItem: case Utilities:
    {
      auto &objects = e.event == SpecialItem ? static_cast<SPECIAL_ITEM_KEY_EVENT_DATA&>(e).items :
                                               static_cast<UTILITIES_EVENT_DATA&>(e).items;
      bool checkObjects = true;
      if (e.event == Utilities)
      {
        const auto &u = static_cast<UTILITIES_EVENT_DATA&>(e);
        checkObjects = u.itemCheck != MIC_None;
        if (u.operation != MO_NoOperation && u.mathItemIndex >= 0)
          Object(u.mathItemType,u.mathItemIndex);
        if (checkObjects && u.resultItemType != NO_FLAG && u.resultItemIndex >= 0)
          Object(u.resultItemType,u.resultItemIndex);
      }
      if (checkObjects)
        for (int i=0; i<objects.list.GetSize(); ++i)
          if (objects.list[i].index >= 0) Object(objects.list[i].ItemType,objects.list[i].index);
      break;
    }
    case Combat:
    {
      auto &c = static_cast<COMBAT_EVENT_DATA&>(e);
      Media(c.DeathSound,true); Media(c.MoveSound,true); Media(c.TurnUndeadSound,true);
      Music(c.bgSounds,Severity::Error);
      for (int i=0; i<c.monsters.monsters.GetSize(); ++i)
      {
        auto &m = c.monsters.monsters[i];
        if (m.m_type == MONSTER_TYPE) Missing(monsterData.LocateMonster(m.monsterID)>=0,"encounter monster '" + m.monsterID + "'");
        else Missing(m.m_type == NPC_TYPE && m.characterID.IsValidNPC(),"encounter NPC '" + m.characterID + "'");
        Items(m.items);
      }
      break;
    }
    case AddNpc:
    {
      auto &id = static_cast<ADD_NPC_DATA&>(e).characterID;
      Missing(id.IsValidNPC(),"NPC '" + id + "'"); break;
    }
    case RemoveNPCEvent:
    {
      auto &id = static_cast<REMOVE_NPC_DATA&>(e).characterID;
      Missing(id.IsValidNPC(),"NPC '" + id + "'"); break;
    }
    case NPCSays:
    {
      auto &s = static_cast<NPC_SAYS_DATA&>(e);
      Missing(s.characterID.IsValidNPC(),"speaking NPC '" + s.characterID + "'");
      Media(s.sound,true); break;
    }
    case GiveTreasure: Items(static_cast<GIVE_TREASURE_DATA&>(e).items); break;
    case CombatTreasure: Items(static_cast<COMBAT_TREASURE&>(e).items); break;
    case TakePartyItems: Items(static_cast<TAKE_PARTY_ITEMS_DATA&>(e).items); break;
    case ShopEvent: Items(static_cast<SHOP&>(e).itemsAvail); break;
    case Sounds:
    {
      auto &s = static_cast<SOUND_EVENT&>(e).sounds;
      for (POSITION pos = s.GetHeadPosition(); pos;) Media(s.GetNext(pos),true);
      break;
    }
    case PlayMovieEvent: Media(static_cast<PLAY_MOVIE_DATA&>(e).m_filename); break;
    case JournalEvent:
    {
      JOURNAL_ENTRY entry;
      int key = static_cast<JOURNAL_EVENT&>(e).journal_entry;
      Missing(globalData.journalData.Get(key,entry),Format("journal entry #%d",key)); break;
    }
    case RandomEvent:
    {
      // The historical tree viewer omits the final Random Event branch.
      const auto &r = static_cast<RANDOM_EVENT_DATA&>(e);
      for (DWORD id : r.EventChains) Link(list,id,"Random event branch");
      break;
    }
    case TextStatement: Media(static_cast<TEXT_EVENT_DATA&>(e).sound,true); break;
    case GPDLEvent: case LogicBlock:
      Add(Severity::Info,"Expressions can construct object names, destinations or filenames at runtime.",
          "Playtest each outcome and keep dynamically selected assets in Resources."); break;
    default: break;
    }
  }
}

void Validator::Map(LEVEL &data, LEVEL_STATS &s, const CString &map, bool live)
{
  ++maps;
  where = map;
  int w = data.area_width, h = data.area_height;
  if (!w || !h || w > MAX_AREA_WIDTH || h > MAX_AREA_HEIGHT)
  {
    Add(Severity::Error,"Map dimensions exceed the supported range or are zero.","Restore a readable level or resize it in the editor.");
    return;
  }
  if (!orphan)
  {
    if (w != s.area_width || h != s.area_height)
      Add(Severity::Error,"Map dimensions disagree with the game level list.","Open this level, verify its size and save the design.");
    for (int i=0; i<MAX_ENTRY_POINTS; ++i)
    {
      const auto &ep = s.entryPoints[i];
      if (!Inside(ep.x,ep.y,w,h) || ep.facing > 3)
        Add(Severity::Error, Format("Entry point %d has invalid position (%d,%d) or facing %d.",i+1,ep.x,ep.y,ep.facing),
            "Edit the level entry points and select a valid square and facing.");
    }
    Media(s.StepSound,true); Media(s.BumpSound,true);
    Music(s.bgSounds,Severity::Error);
  }
  bool walls[MAX_WALLSETS]={}, backs[MAX_BACKGROUNDS]={}, zones[MAX_ZONES]={};
  std::set<std::pair<int,int>> anchors;
  for (POSITION p = data.eventData.GetHeadPosition(); p;)
  {
    GameEvent *event = data.eventData.GetNext(p);
    if (event->x >= 0) anchors.insert({event->x,event->y});
  }
  for (int y=0;y<h;++y) for (int x=0;x<w;++x)
  {
    AREA_MAP_DATA &cell = data.area[y][x];
    if (!!cell.eventExists != (anchors.count({x,y}) != 0))
      Add(Severity::Error,Format("Event flag and event anchor disagree at (%d,%d).",x,y),"Open the square in the Event Editor and reconnect its event.");
    if (cell.zone >= MAX_ZONES)
      Add(Severity::Error,Format("Invalid zone %d at (%d,%d).",cell.zone,x,y),"Assign an existing zone to this square.");
    else zones[cell.zone] = true;
    for (int f=0;f<4;++f)
    {
      int wall = cell.walls(f), bg = cell.backgrounds(f);
      if (wall >= MAX_WALLSETS || bg >= MAX_BACKGROUNDS)
        Add(Severity::Error,Format("Invalid wall or backdrop slot at (%d,%d), facing %d.",x,y,f),"Paint the face with a valid slot.");
      if (wall < MAX_WALLSETS) walls[wall] = true;
      if (bg < MAX_BACKGROUNDS) backs[bg] = true;
    }
  }
  for (int i=0;i<MAX_WALLSETS;++i)
  {
    where = map + Format(" / wall slot %d",i);
    auto &slot = live ? WallSets[i] : data.m_WallSets[i];
    auto severity = walls[i] ? Severity::Error : Severity::Warning;
    if (i && walls[i] && !s.overland && slot.wallFile.IsEmpty() && slot.doorFile.IsEmpty() && slot.overlayFile.IsEmpty())
      Add(Severity::Warning,"Painted slot has no wall, door or overlay art.","Assign art or confirm that an invisible wall is intentional.");
    Media(slot.wallFile,false,severity); Media(slot.doorFile,false,severity); Media(slot.overlayFile,false,severity);
    Media(slot.AVArtFile,false,slot.drawAV ? severity : Severity::Warning); Media(slot.soundFile,true,severity);
  }
  for (int i=0;i<MAX_BACKGROUNDS;++i)
  {
    where = map + Format(" / backdrop slot %d",i);
    auto &slot = live ? BackgroundSets[i] : data.m_BackgroundSets[i];
    auto severity = backs[i] ? Severity::Error : Severity::Warning;
    Media(slot.backgroundFile,false,severity);
    Media(slot.backgroundFileAlt,false,slot.useAltBackground ? severity : Severity::Warning);
    Media(slot.soundFile,true,severity);
  }
  where = map + " / area-view art";
  Media(data.zoneData.AVArt,false,globalData.UseAVZones ? Severity::Error : Severity::Warning);
  for (int i=0;i<MAX_ZONES;++i)
  {
    auto &z = data.zoneData.zones[i];
    auto severity = zones[i] ? Severity::Error : Severity::Warning;
    where = map + Format(" / zone %d",i+1);
    Link(data.eventData,z.restEvent.restEvent,"Rest event");
    Media(z.indoorCombatArt,false,severity); Media(z.outdoorCombatArt,false,severity);
    Media(z.campArt.filename,false,severity); Media(z.treasurePicture.filename,false,severity);
    Music(z.bgSounds,severity);
    if (!z.summonedMonster.IsEmpty())
      Missing(monsterData.LocateMonster(z.summonedMonster)>=0,"summoned monster '" + z.summonedMonster + "'");
  }
  for (int i=0;i<MAX_STEP_EVENTS;++i)
  {
    where = map + Format(" / step event %d",i+1);
    Link(data.eventData,data.stepEvents[i].stepEvent,"Step event");
  }
  Events(data.eventData,map,w,h);
}

void Validator::Databases()
{
  for (int i=0; i<raceData.GetRaceCount(); ++i)
  {
    const auto &race = *raceData.PeekRace(i);
    where = "Race / " + race.RaceID();
    for (int j=0;j<race.GetAbilityReqCount();++j)
    {
      const auto &id = race.PeekAbilityReq(j)->m_abilityID;
      Missing(abilityData.LocateAbilityData(id)>=0,"required ability '" + id + "'");
    }
  }
  for (int i=0; i<classData.GetClassCount(); ++i)
  {
    const auto &c = *classData.PeekClass(i);
    where = "Class / " + c.ClassID();
    for (int j=0;j<c.GetCount();++j)
    {
      const auto &id = *c.PeekBaseclassID(j);
      Missing(baseclassData.LocateBaseclass(id)>=0,"base class '" + id + "'");
    }
  }
  for (int i=0; i<baseclassData.GetBaseclassCount(); ++i)
  {
    const auto &b = *baseclassData.PeekBaseclass(i);
    where = "Base class / " + b.BaseclassID();
    for (int j=0;j<b.GetRaceIDCount();++j)
    {
      const auto &id = *b.PeekRaceID(j);
      Missing(raceData.LocateRace(id)>=0,"permitted race '" + id + "'");
    }
    for (int j=0;j<b.GetAbilityReqCount();++j)
    {
      const auto &id = b.PeekAbilityReq(j)->m_abilityID;
      Missing(abilityData.LocateAbilityData(id)>=0,"required ability '" + id + "'");
    }
  }
  for (int i=0;i<globalData.charData.GetCount();++i)
  {
    const CHARACTER &c = *globalData.charData.PeekCharacter(i);
    where = "NPC / " + c.GetName();
    Missing(classData.LocateClass(c.GetClass())>=0,"class '" + c.GetClass() + "'");
    Missing(raceData.LocateRace(c.RaceID())>=0,"race '" + c.RaceID() + "'");
    Link(globalData.eventData,c.TalkEvent,"Talk action"); Link(globalData.eventData,c.ExamineEvent,"Examine action");
    Items(c.myItems);
    for (int j=0;j<c.GetSpellCount();++j)
    {
      const auto &id = c.PeekCharacterSpell(j)->spellID;
      Missing(id.IsValidSpell(),"NPC spell '" + id + "'");
    }
  }
  for (int i=0;i<itemData.GetCount();++i)
  {
    const auto &item = *itemData.PeekItem(i);
    where = "Item / " + item.UniqueName();
    const auto id = item.SpellID();
    if (!id.IsEmpty()) Missing(id.IsValidSpell(),"associated spell '" + id + "'");
    // Legacy item databases also encode an unassigned action as signed -1.
    if (item.ExamineEvent != DWORD(-1)) Link(globalData.eventData,item.ExamineEvent,"Examine action");
    if (item.m_useEvent != DWORD(-1)) Link(globalData.eventData,item.m_useEvent,"Use action");
    for (int j=0;j<item.GetBaseclassCount();++j)
    {
      const auto &bc = *item.PeekBaseclass(j);
      Missing(baseclassData.LocateBaseclass(bc)>=0,"usable base class '" + bc + "'");
    }
  }
  for (int i=0;i<monsterData.GetCount();++i)
  {
    const auto &m = *monsterData.PeekMonster(i);
    where = "Monster / " + m.Name;
    Items(m.myItems);
  }
  CR_LIST refs;
  globalData.CrossReference(&refs,false);
  monsterData.CrossReference(&refs);
  itemData.CrossReference(&refs);
  specialAbilitiesData.CrossReference(&refs);
  for (CR_ENTRY *r=refs.CR_FirstEntry(); r; r=refs.CR_NextEntry(r))
  {
    if (r->m_resourceType != CR_TYPE_picFile && r->m_resourceType != CR_TYPE_sound) continue;
    for (auto p=r->CR_FirstReference(); p; p=r->CR_NextReference(p))
    {
      where = p->m_referenceName;
      auto severity = p->m_referenceType == CR_TYPE_global ? Severity::Error : Severity::Warning;
      Media(r->m_resourceName,r->m_resourceType == CR_TYPE_sound,severity);
    }
  }
}

void Validator::Configuration()
{
  where = "Design / Data";
  for (const char *name : {"game.dat","ability.dat","baseclass.dat","classes.dat","items.dat",
                           "monsters.dat","races.dat","specialAbilities.dat","spells.dat","config.txt","AI_Script.BLK"})
  {
    CString issue = InspectFile(rte.DataDir()+name,false);
    if (!issue.IsEmpty()) Add(Severity::Error,CString(name)+" "+issue,
        "Save the complete design or restore the matching database and configuration files.");
  }
  CStdioFile file;
  if (!file.Open(rte.DataDir()+"config.txt",CFile::modeRead|CFile::typeText|CFile::shareDenyNone)) return;
  CString line;
  while (file.ReadString(line))
  {
    int comment=line.Find("//");
    if (comment>=0) line.Truncate(comment);
    int eq=line.Find('=');
    if (eq<1) continue;
    CString key=line.Left(eq).Trim(), value=line.Mid(eq+1).Trim();
    key.MakeUpper();
    where = "Data/config.txt / " + key;
    if (key=="SCREEN_WIDTH" || key=="SCREEN_HEIGHT")
    {
      char *end=NULL;
      long pixels = strtol(value,&end,10);
      if (!end || *end || pixels<=0 || pixels>16384)
        Add(Severity::Error,"Invalid configured screen dimension '"+value+"'.","Select the engine resolution used to author this design.");
    }
    if (key.Left(4) != "DEF_" || value.IsEmpty()) continue;
    CString ext=PathFindExtension(value);
    ext.MakeLower();
    if (ext==".wav" || ext==".mp3" || ext==".mid" || ext==".ogg") Media(value,true);
    else if (ext==".png" || ext==".bmp" || ext==".jpg" || ext==".gif" || ext==".jpeg") Media(value);
  }
}

void Validator::Scan()
{
  Configuration();
  Databases();
  where = "Game / starting location";
  const int start=globalData.startLevel;
  if (start<0 || start>=MAX_LEVELS || !globalData.levelInfo.stats[start].used)
    Add(Severity::Error,"Starting level is absent from the game.","Set the party start on an existing level.");
  else if (!Inside(globalData.startX,globalData.startY,globalData.levelInfo.stats[start].area_width,globalData.levelInfo.stats[start].area_height) ||
           globalData.startFacing<0 || globalData.startFacing>3)
    Add(Severity::Error,Format("Invalid start at map %d (%d,%d), facing %d.",start+1,globalData.startX,globalData.startY,globalData.startFacing),
        "Choose a square and facing inside the starting level.");
  Events(globalData.eventData,"Global events",0,0);
  for (int i=0;i<MAX_LEVELS;++i)
  {
    LEVEL_STATS &s = globalData.levelInfo.stats[i];
    CString path = rte.DataDir()+Format("Level%03d.lvl",i+1);
    const bool live = i == globalData.currLevel;
    if (!s.used && !live && GetFileAttributes(path)==INVALID_FILE_ATTRIBUTES) continue;
    level=i; orphan=!s.used && !live;
    CString map=Format("Map %d",i+1);
    if (!s.level_name.IsEmpty()) map += " / " + s.level_name;
    where=map;
    if (orphan) Add(Severity::Warning,"A level file exists outside the game's used-level list.",
                    "Review the detached level before registering or removing it from the design.");
    try
    {
      CFile file;
      if (!file.Open(path,CFile::modeRead|CFile::shareDenyNone))
      {
        Add(Severity::Error,"Level file is missing or unreadable.","Restore the matching Data/LevelNNN.lvl file or remove the level from the game.");
        if (live) Map(levelData,s,map,true);
        continue;
      }
      ULONGLONG marker = 0;
      double version = 0;
      if (file.Read(&marker,sizeof(marker)) != sizeof(marker) || marker != 0xFABCDEFABCDEFABFULL ||
          file.Read(&version,sizeof(version)) != sizeof(version) || !std::isfinite(version) ||
          version<_VERSION_0573_ || version>PRODUCT_VER)
      {
        Add(Severity::Error,"Unsupported or malformed level archive header.","Restore the original level or convert it in a disposable copy.");
        if (live) Map(levelData,s,map,true);
        continue;
      }
      if (live) { Map(levelData,s,map,true); continue; }
      std::unique_ptr<LEVEL> snapshot(new LEVEL);
      snapshot->version=version;
      CAR archive(&file,CArchive::load);
      snapshot->Serialize(archive,version,false,i);
      archive.Close();
      Map(*snapshot,s,map,false);
    }
    catch (CException *ex)
    {
      ex->Delete();
      Add(Severity::Error,"Could not read the complete level archive.","Restore a known working copy of this level.");
    }
    catch (const std::exception &)
    {
      Add(Severity::Error,"Could not inspect the level archive.","Restore a working copy and validate again.");
    }
  }
  level=-1; orphan=false; where="Game";
  Add(Severity::Info,Format("Inspected %d maps and %d events, including global events.",maps,events),
      "Open a listed map to inspect its findings.");
  Add(Severity::Info,"GPDL and special abilities can construct filenames, object names and destinations at runtime.",
      "Playtest conditional branches and include dynamically selected files in Resources.");
}
}

void Run(Findings &findings)
{
  findings.clear();
  RestoreDiagnostics diagnostics;
  Validator validator(findings);
  try { validator.Scan(); }
  catch (CException *ex)
  {
    ex->Delete();
    findings.push_back({Severity::Error,validator.where,"Could not finish reading this design.","Restore a readable copy and run Validate Game again.",validator.level});
  }
  catch (const std::exception &)
  {
    findings.push_back({Severity::Error,validator.where,"Validation could not finish.","Reopen the design and run Validate Game again.",validator.level});
  }
}
}
