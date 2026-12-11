// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

// GPDL actor arguments can outlive the temporary ActorType from which they
// were made. Their data must own every ID, including embedded NUL bytes.
namespace dc { namespace gpdl {
inline void appendActorWord(std::string& out,uint32_t word) {
  for(unsigned shift=0;shift<32;shift+=8) out.push_back(static_cast<char>(word>>shift));
}
inline bool takeActorWord(std::string_view& in,uint32_t& word) {
  if(in.size()<4) return false;
  word=0;
  for(unsigned i=0;i<4;++i) word |= uint32_t(static_cast<unsigned char>(in[i]))<<(8*i);
  in.remove_prefix(4);
  return true;
}
inline bool actorSource(uint32_t source) {
  return source==EA_NULL || source==EA_ALLY || source==EA_ENEMY || source==EA_LOCATION || source==FLAG_ITEM;
}

inline CString encodeActor(const ActorType& actor) {
  std::string out;
  // Keep the scalar prefix used by existing scripts. The version mark
  // distinguishes owned values from historical x86 process-memory snapshots.
  appendActorWord(out,actor.EnemyAlly); appendActorWord(out,actor.Flags);
  appendActorWord(out,actor.Instance); appendActorWord(out,actor.Level);
  appendActorWord(out,static_cast<uint32_t>(actor.instanceType));
  // New tokens are at least 57 bytes. The historical x86 interpreter accepts
  // only 56 bytes and would otherwise inspect those bytes as process pointers.
  out.append("DCA1GPDL",8);
  out.push_back(actor.m_canFinishCasting ? 1 : 0);
  const CString* ids[] = {&actor.m_classID,&actor.m_itemID,&actor.m_monsterID,
                          &actor.m_characterID,&actor.m_raceID,&actor.m_spellID,&actor.m_schoolID};
  for(const CString* id:ids) {
    appendActorWord(out,static_cast<uint32_t>(id->GetLength()));
    out.append(id->GetString(),id->GetLength());
  }
  if(out.size()>INT_MAX) throw std::length_error("actor value too large");
  return CString(out.data(),static_cast<int>(out.size()));
}

inline bool decodeActor(const CString& value,ActorType& result) {
  std::string_view input(value.GetString(),value.GetLength());
  uint32_t source,flags,instance,level,type;
  if(!takeActorWord(input,source) || !takeActorWord(input,flags) || !takeActorWord(input,instance)
      || !takeActorWord(input,level) || !takeActorWord(input,type)) return false;
  if(!actorSource(source) || type>7 || (flags&~uint32_t(0xfff))) return false;
  ActorType actor;
  actor.EnemyAlly=source; actor.Flags=flags; actor.Instance=instance; actor.Level=level;
  actor.instanceType=static_cast<ActorInstanceType>(type);
  if(input.substr(0,8)=="DCA1GPDL") {
    input.remove_prefix(8);
    if(input.empty() || (input.front()!=0 && input.front()!=1)) return false;
    actor.m_canFinishCasting=input.front()!=0;
    input.remove_prefix(1);
    CString* ids[] = {&actor.m_classID,&actor.m_itemID,&actor.m_monsterID,
                      &actor.m_characterID,&actor.m_raceID,&actor.m_spellID,&actor.m_schoolID};
    for(CString* id:ids) {
      uint32_t size;
      if(!takeActorWord(input,size) || size>input.size()) return false;
      id->SetString(input.data(),static_cast<int>(size));
      input.remove_prefix(size);
    }
    if(!input.empty()) return false;
  } else {
    // Some scripts store their actor variable in a persistent attribute. An
    // old x86 token consisted of 20 scalar bytes, 32 bytes of ID pointers and
    // cache data, and a bool with padding. Only the scalar identity survives
    // a process restart. Accept kinds whose location is fully numerical.
    bool slot = flags==(FLAG_NONCOMBAT|FLAG_PARTY_MEMBER) ||
                ((flags&FLAG_COMBAT) && !(flags&FLAG_NONCOMBAT) &&
                 (flags&(FLAG_PARTY_MEMBER|FLAG_NPC|FLAG_MONSTER|FLAG_FAKE_COMBATANT|FLAG_COMBATANT)));
    if(value.GetLength()!=56 || !((source==EA_NULL && !flags) ||
        (source==EA_LOCATION && flags==FLAG_XY) || ((source==EA_ALLY || source==EA_ENEMY) && slot))) return false;
    unsigned char canFinish=static_cast<unsigned char>(input[32]);
    if(canFinish>1) return false;
    actor.m_canFinishCasting=(canFinish==1);
  }
  result=actor;
  return true;
}
} }
