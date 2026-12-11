// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "CompatString.h"
#include <vector>
#include <cstdint>
#include <limits>
#ifndef AFXAPI
#define AFXAPI
#endif
class CArchive;
template<class T> void AFXAPI SerializeElements(CArchive&,T*,int);
using POSITION=void*;

namespace dc_compat {
template<class T> void copyValue(T& dest,const T& source) {
  if constexpr(std::is_assignable_v<T&,const T&>) dest=source;
  else {
    // Several legacy records expose a read-only copy operation as operator=(T&).
    dest=const_cast<T&>(source);
  }
}
inline uint32_t numericBucketHash(uint32_t value) {
  // Public HashKey results match the 16807 multiplicative congruential generator
  // with signed x86 input, including pointer-valued keys with the high bit set.
  constexpr int64_t modulus=2147483647;
  int64_t h=(int64_t(static_cast<int32_t>(value))*16807)%modulus;
  return static_cast<uint32_t>(h<0 ? h+modulus : h);
}
}

template<class T,class Arg=const T&>
class CArray {
  std::allocator<T> allocator_;
  T* data_ = nullptr;
  int size_ = 0;
  int capacity_ = 0;

  // Many original records only implement copy assignment for owned data.
  // Default-construct, then assign, as the engine does at its call sites.
  void reserve(int capacity) {
    if(capacity<0) throw std::length_error("negative array capacity");
    if(capacity==capacity_) return;
    T* next=capacity ? allocator_.allocate(capacity) : nullptr;
    int initialized=0;
    try {
      for(int i=0;i<size_;++i) {
        std::allocator_traits<decltype(allocator_)>::construct(allocator_,next+i);
        ++initialized;
        next[i]=data_[i];
      }
    } catch(...) {
      std::destroy_n(next,initialized);
      if(next) allocator_.deallocate(next,capacity);
      throw;
    }
    std::destroy_n(data_,size_);
    if(data_) allocator_.deallocate(data_,capacity_);
    data_=next; capacity_=capacity;
  }
public:
  CArray() = default;
  CArray(const CArray& other) { Copy(other); }
  CArray& operator=(const CArray& other) { Copy(other); return *this; }
  CArray(CArray&& other) noexcept : data_(std::exchange(other.data_,nullptr)),
      size_(std::exchange(other.size_,0)),capacity_(std::exchange(other.capacity_,0)) {}
  ~CArray() { RemoveAll(); }
  int GetSize() const { return size_; }
  int GetCount() const { return size_; }
  int GetUpperBound() const { return size_-1; }
  bool IsEmpty() const { return size_==0; }
  T* GetData() { return data_; }
  const T* GetData() const { return data_; }
  T& GetAt(int index) { return ElementAt(index); }
  const T& GetAt(int index) const { return ElementAt(index); }
  T& ElementAt(int index) {
    if(index<0 || index>=size_) throw std::out_of_range("array index"); return data_[index];
  }
  const T& ElementAt(int index) const {
    if(index<0 || index>=size_) throw std::out_of_range("array index"); return data_[index];
  }
  T& operator[](int index) { return ElementAt(index); }
  const T& operator[](int index) const { return ElementAt(index); }
  void SetAt(int index,const T& value) { dc_compat::copyValue(ElementAt(index),value); }
  void SetSize(int count,int =-1) {
    if(count<0) throw std::length_error("negative array size");
    if(count==0) { RemoveAll(); return; }
    if(count>capacity_) {
      const auto growth=static_cast<long long>(capacity_)+std::max(4,capacity_/2);
      reserve(std::max(count,static_cast<int>(std::min<long long>(INT_MAX,growth))));
    }
    if(count<size_) { std::destroy(data_+count,data_+size_); size_=count; }
    while(size_<count) { std::allocator_traits<decltype(allocator_)>::construct(allocator_,data_+size_); ++size_; }
  }
  void RemoveAll() {
    std::destroy_n(data_,size_);
    if(data_) allocator_.deallocate(data_,capacity_);
    data_=nullptr; size_=capacity_=0;
  }
  void FreeExtra() { reserve(size_); }
  void SetAtGrow(int i,const T& value) {
    if(i<0 || i==INT_MAX) throw std::out_of_range("array index");
    if(i<size_) { SetAt(i,value); return; }
    if(data_ && i>=capacity_ && std::less<const T*>()(&value,data_+size_) && !std::less<const T*>()(&value,data_)) {
      T copy{}; dc_compat::copyValue(copy,value); SetSize(i+1); data_[i]=copy;
    } else { SetSize(i+1); dc_compat::copyValue(data_[i],value); }
  }
  int Add(const T& value) { const int i=size_; SetAtGrow(i,value); return i; }
  void Copy(const CArray& other) {
    if(this==&other) return;
    SetSize(other.size_);
    for(int i=0;i<size_;++i) data_[i]=other.data_[i];
  }
  int Append(const CArray& other) {
    if(this==&other) { CArray copy(other); return Append(copy); }
    if(other.size_>INT_MAX-size_) throw std::length_error("array append");
    const int base=size_; SetSize(size_+other.size_);
    for(int i=0;i<other.size_;++i) data_[base+i]=other.data_[i]; return base;
  }
  void RemoveAt(int i,int count=1) {
    if(i<0 || count<0 || i>size_ || count>size_-i) throw std::out_of_range("array removal");
    if(!count) return;
    for(int j=i+count;j<size_;++j) data_[j-count]=data_[j];
    SetSize(size_-count);
  }
  void InsertAt(int i,const T& value,int count=1) {
    if(i<0 || count<0 || count>INT_MAX-std::max(i,size_)) throw std::out_of_range("array insertion");
    if(!count) return;
    T copy{}; dc_compat::copyValue(copy,value);
    const auto old=size_; SetSize(std::max(size_,i)+count);
    for(int j=old-1;j>=i;--j) data_[j+count]=data_[j];
    for(int j=0;j<count;++j) data_[i+j]=copy;
  }
  template<class Archive> void Serialize(Archive& ar) {
    if(ar.IsStoring()) ar.WriteCount(size_); else {
      auto n=ar.ReadCount(); if(n>INT_MAX) throw std::length_error("archive array count"); SetSize(static_cast<int>(n));
    }
    if(size_) SerializeElements(ar,data_,size_);
  }
};

template<class T,class Arg=const T&>
class CList {
  struct Node { Node* prev=nullptr; Node* next=nullptr; T value{}; };
  Node* head_=nullptr; Node* tail_=nullptr;
  int count_=0;
  static Node* node(POSITION pos) {
    if(!pos) throw std::out_of_range("null list position"); return static_cast<Node*>(pos);
  }
  POSITION insert(Node* left,Node* right,const T& value) {
    auto entry=std::make_unique<Node>(); dc_compat::copyValue(entry->value,value);
    entry->prev=left; entry->next=right;
    if(left) left->next=entry.get(); else head_=entry.get();
    if(right) right->prev=entry.get(); else tail_=entry.get();
    ++count_; return entry.release();
  }
public:
  explicit CList(int =10) {}
  CList(const CList& list) { AddTail(&list); }
  CList& operator=(const CList& list) {
    if(this!=&list) { RemoveAll(); AddTail(&list); } return *this;
  }
  ~CList() { RemoveAll(); }
  int GetCount() const { return count_; }
  int GetSize() const { return count_; }
  bool IsEmpty() const { return count_==0; }
  POSITION GetHeadPosition() const { return head_; }
  POSITION GetTailPosition() const { return tail_; }
  T& GetHead() { return node(head_)->value; }
  T& GetTail() { return node(tail_)->value; }
  const T& GetHead() const { return node(head_)->value; }
  const T& GetTail() const { return node(tail_)->value; }
  T& GetAt(POSITION pos) { return node(pos)->value; }
  const T& GetAt(POSITION pos) const { return node(pos)->value; }
  void SetAt(POSITION pos,const T& v) { GetAt(pos)=v; }
  T& GetNext(POSITION& pos) { auto* n=node(pos);pos=n->next;return n->value; }
  T& GetPrev(POSITION& pos) { auto* n=node(pos);pos=n->prev;return n->value; }
  const T& GetNext(POSITION& pos) const { auto* n=node(pos);pos=n->next;return n->value; }
  const T& GetPrev(POSITION& pos) const { auto* n=node(pos);pos=n->prev;return n->value; }
  POSITION AddTail(const T& v) { return insert(tail_,nullptr,v); }
  POSITION AddHead(const T& v) { return insert(nullptr,head_,v); }
  void AddTail(const CList* other) {
    if(this==other) { CList copy(*other); AddTail(&copy); return; }
    for(auto p=other->GetHeadPosition();p;) AddTail(other->GetNext(p));
  }
  POSITION InsertAfter(POSITION pos,const T& v) {
    if(!pos) return AddTail(v); auto* n=node(pos); return insert(n,n->next,v);
  }
  POSITION InsertBefore(POSITION pos,const T& v) {
    if(!pos) return AddHead(v); auto* n=node(pos); return insert(n->prev,n,v);
  }
  POSITION FindIndex(int index) const {
    if(index<0 || index>=count_) return nullptr;
    auto* n=head_; while(index-->0) n=n->next; return n;
  }
  POSITION Find(const T& v,POSITION after=nullptr) const {
    for(auto* n=after ? node(after)->next : head_;n;n=n->next) if(n->value==v) return n;
    return nullptr;
  }
  void RemoveAt(POSITION pos) {
    auto* n=node(pos);
    if(n->prev) n->prev->next=n->next; else head_=n->next;
    if(n->next) n->next->prev=n->prev; else tail_=n->prev;
    delete n; --count_;
  }
  T RemoveHead() { T v{}; v=GetHead(); RemoveAt(head_); return v; }
  T RemoveTail() { T v{}; v=GetTail(); RemoveAt(tail_); return v; }
  void RemoveAll() { while(head_) RemoveAt(head_); }
  template<class Archive> void Serialize(Archive& ar) {
    if(ar.IsStoring()) {
      ar.WriteCount(count_);
      for(auto* n=head_;n;n=n->next) SerializeElements(ar,&n->value,1);
    } else {
      auto count=ar.ReadCount(); if(count>INT_MAX) throw std::length_error("archive list count");
      while(count--) { T value{}; SerializeElements(ar,&value,1); AddTail(value); }
    }
  }
};

template<class K,class ArgK,class V,class ArgV>
class CMap {
  struct Node { K key; V value{}; size_t bucket; Node* next; };
  std::vector<Node*> buckets_;
  int count_=0;
  size_t bucketCount_=17;
  size_t bucket(const K& key) const {
    if constexpr(std::is_same_v<K,CString>) {
      uint32_t h=2166136261u;
      const char* bytes=key.GetString();
      const size_t length=std::strlen(bytes), stride=1+length/10;
      // Observed public API iteration samples long ANSI keys at regular intervals.
      for(size_t i=0;i<length;i+=stride)
        h=(h*16777619u)^static_cast<unsigned>(static_cast<signed char>(bytes[i]));
      return h%bucketCount_;
    } else if constexpr(std::is_pointer_v<K>)
      return dc_compat::numericBucketHash(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(key)))%bucketCount_;
    else return dc_compat::numericBucketHash(static_cast<uint32_t>(key))%bucketCount_;
  }
  Node* entry(const K& k) const {
    if(!buckets_.empty()) for(auto* n=buckets_[bucket(k)];n;n=n->next) if(n->key==k) return n;
    return nullptr;
  }
  Node* first(size_t start) const {
    for(auto i=start;i<buckets_.size();++i) if(buckets_[i]) return buckets_[i];
    return nullptr;
  }
public:
  explicit CMap(int =10) {}
  ~CMap() { RemoveAll(); }
  CMap(const CMap&)=delete;
  CMap& operator=(const CMap&)=delete;
  void InitHashTable(UINT size,BOOL =TRUE) {
    if(!size || count_) throw std::invalid_argument("map bucket count");
    bucketCount_=size; buckets_.clear();
  }
  int GetCount() const { return count_; }
  int GetSize() const { return count_; }
  bool IsEmpty() const { return count_==0; }
  BOOL Lookup(ArgK key,V& value) const {
    if(auto* n=entry(key)) { value=n->value; return TRUE; } return FALSE;
  }
  V& operator[](ArgK key) {
    if(auto* n=entry(key)) return n->value;
    const K owned(key); const size_t i=bucket(owned);
    if(buckets_.empty()) buckets_.resize(bucketCount_);
    auto* n=new Node{owned,V{},i,buckets_[i]}; buckets_[i]=n; ++count_; return n->value;
  }
  void SetAt(ArgK key,const V& value) { (*this)[key]=value; }
  BOOL RemoveKey(ArgK key) {
    if(buckets_.empty()) return FALSE;
    auto** link=&buckets_[bucket(key)];
    while(*link) {
      auto* n=*link;
      if(n->key==key) { *link=n->next; delete n; --count_; return TRUE; }
      link=&n->next;
    }
    return FALSE;
  }
  void RemoveAll() {
    for(auto* n:buckets_) {
      while(n) { auto* next=n->next; delete n; n=next; }
    }
    buckets_.clear(); count_=0;
  }
  POSITION GetStartPosition() const { return first(0); }
  void GetNextAssoc(POSITION& pos,K& key,V& value) const {
    if(!pos) throw std::out_of_range("null map position");
    auto* n=static_cast<Node*>(pos);
    key=n->key; value=n->value; pos=n->next ? n->next : first(n->bucket+1);
  }
};
using CStringList=CList<CString,const char*>;
using CStringArray=CArray<CString,const char*>;
using CMapStringToPtr=CMap<CString,const char*,void*,void*>;
using CByteArray=CArray<BYTE,BYTE>;
