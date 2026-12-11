// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

// Adventure and save identifiers are length-prefixed ANSI bytes. Conversion to
// UTF-16 is explicit and only used at Windows API boundaries. The indirection
// keeps the string relocatable by the engine's historical realloc-backed tables.
class CString {
  struct Storage {
    std::string bytes;
    size_t used = 0;
  };
  Storage* storage_ = nullptr;

  Storage& storage() {
    if (!storage_) storage_ = new Storage;
    return *storage_;
  }
  void assign(std::string value) {
    if (value.size() > INT_MAX) throw std::length_error("string length");
    if (value.empty()) { Empty(); return; }
    auto& dest = storage();
    dest.bytes = std::move(value);
    dest.used = dest.bytes.size();
  }
  std::string bytes() const { return std::string(GetString(), GetLength()); }
  static int index(size_t i) { return i == std::string::npos ? -1 : static_cast<int>(i); }
  template<class T> static decltype(auto) printfArg(const T& v) {
    if constexpr (std::is_base_of_v<CString,std::decay_t<T>>) return v.GetString();
    else return (v);
  }
public:
  CString() = default;
  CString(const char* s) { if (s && *s) assign(s); }
  CString(const char* s, int length) { if(s && length>0) assign(std::string(s,length)); }
  CString(const unsigned char* s) : CString(reinterpret_cast<const char*>(s)) {}
  CString(char c, int repeat=1) { if (repeat>0) assign(std::string(repeat,c)); }
  CString(const wchar_t* s) {
    if (!s || !*s) return;
    const int n = WideCharToMultiByte(CP_ACP,0,s,-1,nullptr,0,nullptr,nullptr);
    if (!n) throw std::runtime_error("ANSI conversion failed");
    std::string out(n,'\0');
    if (!WideCharToMultiByte(CP_ACP,0,s,-1,out.data(),n,nullptr,nullptr))
      throw std::runtime_error("ANSI conversion failed");
    out.resize(n-1); assign(std::move(out));
  }
  CString(const CString& other) { if (!other.IsEmpty()) assign(other.bytes()); }
  CString(CString&& other) noexcept : storage_(std::exchange(other.storage_,nullptr)) {}
  ~CString() { delete storage_; }
  CString& operator=(const CString& s) { if (this!=&s) assign(s.bytes()); return *this; }
  CString& operator=(CString&& s) noexcept {
    if(this!=&s) { delete storage_; storage_=std::exchange(s.storage_,nullptr); } return *this;
  }
  CString& operator=(const char* s) { assign(s ? std::string(s) : std::string()); return *this; }
  CString& operator=(char c) { assign(std::string(1,c)); return *this; }
  const char* GetString() const { return storage_ ? storage_->bytes.c_str() : ""; }
  operator const char*() const { return GetString(); }
  int GetLength() const { return storage_ ? static_cast<int>(storage_->used) : 0; }
  bool IsEmpty() const { return GetLength()==0; }
  void Empty() { delete storage_; storage_=nullptr; }
  char GetAt(int at) const { return GetString()[at]; }
  char operator[](int at) const { return GetAt(at); }
  void SetAt(int at,char value) { storage().bytes.at(at)=value; }
  void SetString(const char* s,int length) { assign(std::string(s,length)); }
  char* GetBuffer(int minimum=0) {
    auto& data=storage();
    if(minimum>0 && static_cast<size_t>(minimum)>data.bytes.size()) data.bytes.resize(minimum);
    return data.bytes.data();
  }
  void ReleaseBuffer(int length=-1) {
    auto& data=storage();
    const size_t used=length<0 ? std::strlen(data.bytes.c_str()) : static_cast<size_t>(length);
    if(used>data.bytes.size()) throw std::out_of_range("string buffer length");
    data.bytes.resize(used); data.used=used;
  }
  int Compare(const char* rhs) const { return std::strcmp(GetString(),rhs ? rhs : ""); }
  int CompareNoCase(const char* rhs) const { return _stricmp(GetString(),rhs ? rhs : ""); }
  CString Left(int count) const { return CString(GetString(),std::clamp(count,0,GetLength())); }
  CString Right(int count) const {
    count=std::clamp(count,0,GetLength()); return CString(GetString()+GetLength()-count,count);
  }
  CString Mid(int start,int count=INT_MAX) const {
    start=std::clamp(start,0,GetLength());
    return CString(GetString()+start,std::clamp(count,0,GetLength()-start));
  }
  int Find(char c,int start=0) const {
    if(start<0 || start>GetLength()) return -1;
    auto at=std::strchr(GetString()+start,c); return at ? static_cast<int>(at-GetString()) : -1;
  }
  int Find(const char* s,int start=0) const {
    if(!s || start<0 || start>GetLength()) return -1;
    auto at=std::strstr(GetString()+start,s); return at ? static_cast<int>(at-GetString()) : -1;
  }
  int ReverseFind(char c) const {
    auto at=std::strrchr(GetString(),c); return at ? static_cast<int>(at-GetString()) : -1;
  }
  int FindOneOf(const char* chars) const { return index(bytes().find_first_of(chars)); }
  CString SpanIncluding(const char* chars) const { return Left(static_cast<int>(std::strspn(GetString(),chars))); }
  CString SpanExcluding(const char* chars) const { return Left(static_cast<int>(std::strcspn(GetString(),chars))); }
  CString& TrimLeft(const char* targets=" \t\r\n\v\f") {
    auto s=bytes(); auto i=s.find_first_not_of(targets); assign(i==s.npos ? "" : s.substr(i)); return *this;
  }
  CString& TrimRight(const char* targets=" \t\r\n\v\f") {
    auto s=bytes(); auto i=s.find_last_not_of(targets); s.erase(i==s.npos ? 0 : i+1); assign(std::move(s)); return *this;
  }
  CString& TrimLeft(char target) { char chars[]={target,0};return TrimLeft(chars); }
  CString& TrimRight(char target) { char chars[]={target,0};return TrimRight(chars); }
  CString& MakeLower() { if(!IsEmpty()) CharLowerBuffA(storage_->bytes.data(),GetLength()); return *this; }
  CString& MakeUpper() { if(!IsEmpty()) CharUpperBuffA(storage_->bytes.data(),GetLength()); return *this; }
  int Replace(const char* oldValue,const char* newValue) {
    if(!oldValue || !*oldValue) return 0;
    const std::string old(oldValue), replacement(newValue ? newValue : "");
    auto s=bytes(); size_t pos=0; int count=0;
    while((pos=s.find(old,pos))!=s.npos) { s.replace(pos,old.size(),replacement); pos+=replacement.size(); ++count; }
    assign(std::move(s)); return count;
  }
  int Replace(char before,char after) {
    auto s=bytes(); const auto count=std::count(s.begin(),s.end(),before);
    std::replace(s.begin(),s.end(),before,after); assign(std::move(s)); return static_cast<int>(count);
  }
  int Remove(char c) {
    auto s=bytes(); const int before=GetLength();
    s.erase(std::remove(s.begin(),s.end(),c),s.end()); assign(std::move(s)); return before-GetLength();
  }
  int Insert(int pos,const char* value) {
    auto s=bytes(); s.insert(std::clamp(pos,0,GetLength()),value); assign(std::move(s)); return GetLength();
  }
  int Insert(int pos,char value) {
    auto s=bytes(); s.insert(std::clamp(pos,0,GetLength()),1,value); assign(std::move(s)); return GetLength();
  }
  int Delete(int pos,int count=1) {
    auto s=bytes(); s.erase(std::clamp(pos,0,GetLength()),std::max(0,count)); assign(std::move(s)); return GetLength();
  }
  CString& operator+=(const CString& s) { return append(s.GetString(),s.GetLength()); }
  CString& operator+=(const char* s) { return append(s,s ? std::strlen(s) : 0); }
  CString& operator+=(char c) { return append(&c,1); }
  CString& append(const char* p,size_t n) {
    if(!n) return *this;
    auto& d=storage();
    if(n>INT_MAX-d.used) throw std::length_error("string length");
    d.bytes.resize(d.used); d.bytes.append(p,n); d.used=d.bytes.size(); return *this;
  }
  CString& Trim() { return TrimLeft().TrimRight(); }
  void Truncate(int length) { if (length>=0 && length<GetLength()) assign(bytes().substr(0,length)); }
  BOOL LoadString(UINT id) {
    const wchar_t* ptr=nullptr;
    const int count=::LoadStringW(::GetModuleHandleW(nullptr),id,reinterpret_cast<wchar_t*>(&ptr),0);
    if (!count) { Empty(); return FALSE; }
    const int size=::WideCharToMultiByte(CP_ACP,0,ptr,count,nullptr,0,nullptr,nullptr);
    if (!size) { Empty(); return FALSE; }
    std::string value(size,'\0');
    if (!::WideCharToMultiByte(CP_ACP,0,ptr,count,value.data(),size,nullptr,nullptr)) { Empty();return FALSE; }
    assign(std::move(value));
    return TRUE;
  }
  void FormatV(const char* fmt,va_list arguments) {
    va_list countArgs;
    va_copy(countArgs, arguments);
    int n=std::vsnprintf(nullptr,0,fmt,countArgs);
    va_end(countArgs);
    if (n<0) throw std::runtime_error("string formatting failed");
    std::string value(static_cast<size_t>(n)+1,'\0');
    va_list writeArgs;
    va_copy(writeArgs, arguments);
    int written=std::vsnprintf(value.data(),value.size(),fmt,writeArgs);
    va_end(writeArgs);
    if (written!=n) throw std::runtime_error("string formatting changed length");
    value.resize(n);
    assign(std::move(value));
  }
  template<class... Args> void Format(const char* fmt,const Args&... args) {
    const int n=std::snprintf(nullptr,0,fmt,printfArg(args)...);
    if(n<0) throw std::runtime_error("string formatting failed");
    std::string result(static_cast<size_t>(n)+1,'\0');
    std::snprintf(result.data(),result.size(),fmt,printfArg(args)...);
    result.resize(n); assign(std::move(result));
  }
};
using CStringA=CString;
#define DC_STRING_RELATION(op) \
  inline bool operator op(const CString& a,const CString& b) { return a.Compare(b.GetString()) op 0; } \
  inline bool operator op(const CString& a,const char* b) { return a.Compare(b) op 0; } \
  inline bool operator op(const char* a,const CString& b) { return 0 op b.Compare(a); }
DC_STRING_RELATION(==)
DC_STRING_RELATION(!=)
DC_STRING_RELATION(<)
DC_STRING_RELATION(>)
DC_STRING_RELATION(<=)
DC_STRING_RELATION(>=)
#undef DC_STRING_RELATION
inline CString operator+(CString a,const CString& b) { return a+=b; }
inline CString operator+(CString a,const char* b) { return a+=b; }
inline CString operator+(const char* a,const CString& b) { CString s(a); return s+=b; }
inline CString operator+(CString a,char b) { return a+=b; }
inline CString operator+(char a,const CString& b) { CString s(a); return s+=b; }

class CStringW {
  std::wstring value_;
public:
  CStringW(const char* s) {
    if (!s || !*s) return;
    const int n=MultiByteToWideChar(CP_ACP,0,s,-1,nullptr,0);
    if(!n) throw std::runtime_error("UTF-16 conversion failed");
    value_.resize(n);
    if(!MultiByteToWideChar(CP_ACP,0,s,-1,value_.data(),n)) throw std::runtime_error("UTF-16 conversion failed");
    value_.resize(n-1);
  }
  const wchar_t* GetString() const { return value_.c_str(); }
  operator const wchar_t*() const { return GetString(); }
  int GetLength() const { return static_cast<int>(value_.size()); }
};
