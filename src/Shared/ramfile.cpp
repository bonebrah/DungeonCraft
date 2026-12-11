// Modified 2026-12-09: adapt the GPDL compiler and interpreter to a portable byte stream.
#include "stdafx.h"
#include "ramfile.h"

void RAM_FILE::Initialize(const CString& str) {
  buffer_.assign(static_cast<LPCSTR>(str),str.GetLength());
}
CString RAM_FILE::ConvertToCString() const {
  const auto& data = buffer_.bytes();
  return data.empty() ? CString() : CString(reinterpret_cast<const char*>(data.data()),static_cast<int>(data.size()));
}
RAM_FILE& RAM_FILE::Write(unsigned char* src,int count) {
  buffer_.write(src,static_cast<size_t>(count));
  return *this;
}
RAM_FILE& RAM_FILE::operator<<(unsigned int value) {
  buffer_.writeWord(value);
  return *this;
}
RAM_FILE& RAM_FILE::operator<<(const CString& str) {
  buffer_.writeString(static_cast<LPCSTR>(str),str.GetLength());
  return *this;
}
RAM_FILE& RAM_FILE::Read(unsigned char* dest,int count) {
  buffer_.read(dest,static_cast<size_t>(count));
  return *this;
}
RAM_FILE& RAM_FILE::operator>>(unsigned int& value) {
  value=buffer_.readWord();
  return *this;
}
RAM_FILE& RAM_FILE::operator>>(CString& str) {
  auto value=buffer_.readString();
  str=CString(value.data(),static_cast<int>(value.size()));
  return *this;
}
