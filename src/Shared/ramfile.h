// Modified 2026-12-09: keep the native CString interface over bounded standard C++ storage.
#pragma once
#include "../foss/gpdl/BytecodeBuffer.h"

class RAM_FILE {
public:
  void Clear() { buffer_.clear(); }
  void Initialize(const CString& str);
  CString ConvertToCString() const;
  size_t Remaining() const { return buffer_.remaining(); }
  RAM_FILE& Write(unsigned char* c, int n);
  RAM_FILE& operator<<(unsigned int value);
  RAM_FILE& operator<<(const CString& str);
  RAM_FILE& Read(unsigned char* c, int n);
  RAM_FILE& operator>>(unsigned int& value);
  RAM_FILE& operator>>(CString& str);
private:
  dc::gpdl::BytecodeBuffer buffer_;
};
