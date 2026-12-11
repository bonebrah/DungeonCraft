// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#include "CompatArchive.h"
#include <algorithm>
#include <cstring>
#include <limits>

namespace {
int fileCause(DWORD code) {
    switch (code) {
    case ERROR_FILE_NOT_FOUND: return CFileException::fileNotFound;
    case ERROR_PATH_NOT_FOUND: case ERROR_BAD_PATHNAME: return CFileException::badPath;
    case ERROR_ACCESS_DENIED: return CFileException::accessDenied;
    case ERROR_INVALID_HANDLE: return CFileException::invalidFile;
    case ERROR_SHARING_VIOLATION: return CFileException::sharingViolation;
    case ERROR_LOCK_VIOLATION: return CFileException::lockViolation;
    case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL: return CFileException::diskFull;
    case ERROR_TOO_MANY_OPEN_FILES: return CFileException::tooManyOpenFiles;
    default: return CFileException::hardIO;
    }
}
[[noreturn]] void ioFailure(const std::string& path) {
    const DWORD code = GetLastError();
    AfxThrowFileException(fileCause(code), code, path.c_str());
}
std::string fullName(const char* name) {
    const DWORD size = GetFullPathNameA(name, 0, nullptr, nullptr);
    if (!size) return name;
    std::string absolute(size, '\0');
    const DWORD count = GetFullPathNameA(name, size, absolute.data(), nullptr);
    if (!count || count >= size) return name;
    absolute.resize(count);
    return absolute;
}
}

BOOL CException::GetErrorMessage(char* dest, UINT size, UINT* context) const {
    if (context) *context = 0;
    if (!dest || !size) return FALSE;
    const size_t n = (std::min)(message_.size(),size_t(size-1));
    std::memcpy(dest, message_.data(), n);
    dest[n] = 0;
    return TRUE;
}
CFileException::CFileException(int cause, LONG error, const char* name)
    : m_cause(cause), m_lOsError(error), m_strFileName(name ? name : "") {
    message_ = std::string("File operation failed (Windows error ") + std::to_string(error) + ")";
    if (name && *name) message_ += std::string(" ") + name;
}
CArchiveException::CArchiveException(int cause, const char* name) : m_cause(cause) {
    message_ = cause == endOfFile ? "Truncated archive record." : "Invalid archive operation or record.";
    if (name && *name) message_ += std::string(" ") + name;
}
void AfxThrowArchiveException(int cause, const char* path) { throw new CArchiveException(cause,path); }
void AfxThrowFileException(int cause, LONG error, const char* path) { throw new CFileException(cause,error,path); }

CFile::CFile(const char* path, UINT flags) {
    CFileException failure;
    if (!Open(path,flags,&failure)) AfxThrowFileException(failure.m_cause,failure.m_lOsError,path);
}
BOOL CFile::Open(const char* path, UINT flags, CFileException* failure) {
    Abort();
    const UINT access = flags & 3u;
    DWORD sharing = 0;
    switch (flags & 0x70) {
    case shareDenyWrite: sharing = FILE_SHARE_READ; break;
    case shareDenyRead: sharing = FILE_SHARE_WRITE; break;
    case shareDenyNone: sharing = FILE_SHARE_READ | FILE_SHARE_WRITE; break;
    }
    const DWORD desired = access == modeRead ? GENERIC_READ : access == modeWrite ?
                          GENERIC_WRITE : GENERIC_READ | GENERIC_WRITE;
    const DWORD creation = !(flags & modeCreate) ? OPEN_EXISTING :
                           flags & modeNoTruncate ? OPEN_ALWAYS : CREATE_ALWAYS;
    path_ = fullName(path);
    m_hFile = CreateFileA(path,desired,sharing,nullptr,creation,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (m_hFile != INVALID_HANDLE_VALUE) return TRUE;
    const DWORD code = GetLastError();
    if (failure) *failure = CFileException(fileCause(code),code,path);
    return FALSE;
}
void CFile::Close() {
    const HANDLE old = m_hFile; m_hFile = INVALID_HANDLE_VALUE;
    if (old != INVALID_HANDLE_VALUE && !CloseHandle(old)) ioFailure(path_);
}
void CFile::Abort() noexcept {
    if (m_hFile != INVALID_HANDLE_VALUE) CloseHandle(m_hFile);
    m_hFile = INVALID_HANDLE_VALUE;
}
void CFile::Flush() { if (!FlushFileBuffers(m_hFile)) ioFailure(path_); }
UINT CFile::Read(void* dest, UINT count) {
    DWORD got = 0;
    if (count && !ReadFile(m_hFile,dest,count,&got,nullptr)) ioFailure(path_);
    return got;
}
void CFile::Write(const void* src, UINT count) {
    DWORD wrote = 0;
    if (count && !WriteFile(m_hFile,src,count,&wrote,nullptr)) ioFailure(path_);
    if (wrote != count) AfxThrowFileException(CFileException::diskFull,ERROR_DISK_FULL,path_.c_str());
}
ULONGLONG CFile::Seek(LONGLONG offset, UINT origin) {
    LARGE_INTEGER where{}, result; where.QuadPart = offset;
    if (!SetFilePointerEx(m_hFile,where,&result,origin)) ioFailure(path_);
    return result.QuadPart;
}
ULONGLONG CFile::GetPosition() const {
    LARGE_INTEGER offset{}, result;
    if (!SetFilePointerEx(m_hFile,offset,&result,FILE_CURRENT)) ioFailure(path_);
    return result.QuadPart;
}
ULONGLONG CFile::GetLength() const {
    LARGE_INTEGER size;
    if (!GetFileSizeEx(m_hFile,&size)) ioFailure(path_);
    return size.QuadPart;
}
CString CFile::GetFileName() const { return path_.substr(path_.find_last_of("\\/")+1).c_str(); }
BOOL CFile::GetStatus(const char* path, CFileStatus& out) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExA(path,GetFileExInfoStandard,&data)) return FALSE;
    out.m_size = (ULONGLONG(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
    out.m_attribute = data.dwFileAttributes; return TRUE;
}
void CFile::Remove(const char* name) { if (!DeleteFileA(name)) ioFailure(name); }
void CFile::Rename(const char* from, const char* to) { if (!MoveFileA(from,to)) ioFailure(from); }

int CStdioFile::Next() {
    if (index_ == used_) { used_ = Read(chunk_.data(),UINT(chunk_.size())); index_ = 0; }
    return index_ < used_ ? static_cast<unsigned char>(chunk_[index_++]) : -1;
}
char* CStdioFile::ReadString(char* dest, UINT capacity) {
    if (!capacity || !dest) return nullptr;
    UINT used = 0;
    while (used+1 < capacity) {
        int c = Next();
        if (c < 0) break;
        if (c == '\r') {
            const int next = Next();
            if (next == '\n') c = next;
            else if (next >= 0) --index_;
        }
        dest[used++] = static_cast<char>(c);
        if (c == '\n') break;
    }
    dest[used] = 0; return used ? dest : nullptr;
}
BOOL CStdioFile::ReadString(CString& out) {
    std::string line;
    char scratch[256];
    bool read = false;
    while (ReadString(scratch,sizeof scratch)) {
        read = true; line += scratch;
        if (!line.empty() && line.back() == '\n') { line.pop_back(); break; }
    }
    out = line.c_str(); return read;
}
void CStdioFile::WriteString(const char* text) {
    std::string output;
    for (; *text; ++text) { if (*text == '\n') output += '\r'; output += *text; }
    Write(output.data(),UINT(output.size()));
}

BOOL CFileFind::FindFile(const char* pattern) {
    Close();
    std::string full = fullName(pattern);
    directory_ = full.substr(0,full.find_last_of("\\/")+1);
    find_ = FindFirstFileA(full.c_str(), &next_);
    return find_ != INVALID_HANDLE_VALUE;
}
BOOL CFileFind::FindNextFile() {
    if (find_ == INVALID_HANDLE_VALUE) return FALSE;
    current_ = next_;
    return ::FindNextFileA(find_, &next_);
}
void CFileFind::Close() {
    if (find_ != INVALID_HANDLE_VALUE) FindClose(find_);
    find_ = INVALID_HANDLE_VALUE;
}
BOOL CFileFind::IsDots() const { return !std::strcmp(current_.cFileName,".") || !std::strcmp(current_.cFileName,".."); }
CString CFileFind::GetFileTitle() const {
    const std::string leaf(current_.cFileName);
    return leaf.substr(0,leaf.find_last_of('.')).c_str();
}

CArchive::CArchive(CFile* f, UINT mode, int, void*) : file_(f),mode_(mode) {
    if (!file_) AfxThrowArchiveException(CArchiveException::genericException);
}
CArchive::~CArchive() noexcept(false) {
    if ((mode_ & bNoFlushOnDelete) || std::uncaught_exceptions()) Abort();
    else Close();
}
ULONGLONG CArchive::GetPosition() const {
    const auto pos = file_->GetPosition();
    return IsStoring() ? pos + used_ : pos - (used_ - at_);
}
UINT CArchive::Read(void* dest, UINT size) {
    if (!file_ || IsStoring()) AfxThrowArchiveException(CArchiveException::writeOnly);
    BYTE* out = static_cast<BYTE*>(dest);
    UINT done = 0;
    while (done < size) {
        if (at_ == used_) {
            if (size - done >= bytes_.size()) {
                const UINT n = file_->Read(out+done,size-done); done += n;
                if (!n) break;
                continue;
            }
            used_ = file_->Read(bytes_.data(),UINT(bytes_.size())); at_ = 0;
            if (!used_) break;
        }
        const UINT take = (std::min)(size-done,used_-at_);
        std::memcpy(out+done,bytes_.data()+at_,take); done += take; at_ += take;
    }
    return done;
}
void CArchive::ReadExact(void* dst, UINT n) {
    if (Read(dst,n) != n) AfxThrowArchiveException(CArchiveException::endOfFile);
}
void CArchive::Write(const void* src, UINT size) {
    if (!file_ || IsLoading()) AfxThrowArchiveException(CArchiveException::readOnly);
    const BYTE* in = static_cast<const BYTE*>(src);
    while (size) {
        if (!used_ && size >= bytes_.size()) { file_->Write(in,size); return; }
        const UINT n = (std::min)(size,UINT(bytes_.size())-used_);
        std::memcpy(bytes_.data()+used_,in,n); used_ += n; in += n; size -= n;
        if (used_ == bytes_.size()) Flush();
    }
}
void CArchive::Flush() {
    if (!file_) return;
    if (IsStoring() && used_) file_->Write(bytes_.data(),used_);
    else if (IsLoading() && used_ > at_) file_->Seek(-LONGLONG(used_-at_),CFile::current);
    used_ = at_ = 0;
}
void CArchive::Close() { if (file_) { Flush(); Abort(); } }
DWORD CArchive::ReadCount() {
    WORD brief; *this >> brief;
    if (brief != 0xffff) return brief;
    DWORD n; *this >> n; return n;
}
void CArchive::WriteCount(DWORD n) {
    if (n < 0xffff) *this << WORD(n);
    else *this << WORD(0xffff) << n;
}
BOOL CArchive::ReadString(CString& out) {
    std::string s;
    bool any = false;
    BYTE c;
    while (Read(&c,1)) {
        any = true;
        if (c == '\n') { if (!s.empty() && s.back() == '\r') s.pop_back(); break; }
        s += char(c);
    }
    out = CString(s.data(),int(s.size())); return any;
}
void CArchive::WriteString(const char* text) { Write(text,UINT(std::strlen(text))); }
CArchive& CArchive::operator<<(const CString& s) {
    const DWORD len = static_cast<DWORD>(s.GetLength());
    if (len < 0xff) *this << BYTE(len);
    else if (len < 0xfffe) *this << BYTE(0xff) << WORD(len);
    else *this << BYTE(0xff) << WORD(0xffff) << len;
    Write(static_cast<const char*>(s),len); return *this;
}
std::uint32_t CArchive::ReadStringLength(bool& wide) {
    for (;;) {
        BYTE b; *this >> b; if (b != 0xff) return b;
        WORD w; *this >> w;
        if (w == 0xfffe) {
            if (wide) AfxThrowArchiveException(CArchiveException::badSchema);
            wide = true; continue;
        }
        if (w != 0xffff) return w;
        DWORD n; *this >> n;
        if (n == 0xffffffff) {
            ULONGLONG large; *this >> large;
            if (large > INT_MAX) AfxThrowArchiveException(CArchiveException::badIndex);
            return static_cast<DWORD>(large);
        }
        return n;
    }
}
CArchive& CArchive::operator>>(CString& s) {
    bool wide = false;
    const auto len = ReadStringLength(wide);
    const auto remaining = file_->GetLength() - GetPosition();
    if (len > INT_MAX || ULONGLONG(len) * (wide ? 2u : 1u) > remaining)
        AfxThrowArchiveException(CArchiveException::endOfFile);
    if (!wide) {
        std::string text(len,'\0'); ReadExact(text.data(),len);
        s = CString(text.data(),int(len));
    } else if (len) {
        std::wstring text(len,L'\0'); ReadExact(text.data(),len*2);
        const int n = WideCharToMultiByte(CP_ACP,0,text.data(),len,nullptr,0,nullptr,nullptr);
        if (!n) AfxThrowArchiveException(CArchiveException::badSchema);
        std::string converted(n,'\0');
        if (!WideCharToMultiByte(CP_ACP,0,text.data(),len,converted.data(),n,nullptr,nullptr))
            AfxThrowArchiveException(CArchiveException::badSchema);
        s = CString(converted.data(),n);
    } else s = "";
    return *this;
}
