// Copyright (c) 2026 Dungeon Craft continuation contributors.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "CompatCore.h"
#include <windows.h>
#include <array>
#include <cstdint>
#include <exception>
#include <string>
#include <type_traits>

// Pointer exceptions bridge the existing callers that catch and Delete them.
// No Microsoft runtime object crosses this boundary.
class CException : public std::exception {
public:
    explicit CException(std::string message = {}) : message_(std::move(message)) {}
    const char* what() const noexcept override { return message_.c_str(); }
    virtual BOOL GetErrorMessage(char* dest, UINT size, UINT* context = nullptr) const;
    void Delete() { delete this; }
protected:
    std::string message_;
};
class CFileException : public CException {
public:
    enum Cause { none, generic, fileNotFound, badPath, tooManyOpenFiles, accessDenied,
                 invalidFile, removeCurrentDir, directoryFull, badSeek, hardIO,
                 sharingViolation, lockViolation, diskFull, endOfFile };
    CFileException(int cause = none, LONG error = 0, const char* name = nullptr);
    int m_cause;
    LONG m_lOsError;
    CString m_strFileName;
};
class CArchiveException : public CException {
public:
    enum Cause { none, genericException, readOnly, endOfFile, writeOnly, badIndex,
                 badClass, badSchema, bufferFull };
    explicit CArchiveException(int cause, const char* path = nullptr);
    int m_cause;
};
[[noreturn]] void AfxThrowArchiveException(int cause, const char* path = nullptr);
[[noreturn]] void AfxThrowFileException(int cause, LONG error = 0, const char* path = nullptr);

struct CFileStatus { ULONGLONG m_size = 0; DWORD m_attribute = 0; };

class CFile {
public:
    enum OpenFlags { modeRead = 0, modeWrite = 1, modeReadWrite = 2,
                     shareExclusive = 0x10, shareDenyWrite = 0x20, shareDenyRead = 0x30,
                     shareDenyNone = 0x40, modeCreate = 0x1000, modeNoTruncate = 0x2000,
                     typeText = 0x4000, typeBinary = 0x8000 };
    enum SeekPosition { begin = FILE_BEGIN, current = FILE_CURRENT, end = FILE_END };
    inline static const HANDLE hFileNull = INVALID_HANDLE_VALUE;
    HANDLE m_hFile = INVALID_HANDLE_VALUE;
    CFile() = default;
    CFile(const char* path, UINT flags);
    virtual ~CFile() { Abort(); }
    CFile(const CFile&) = delete;
    CFile& operator=(const CFile&) = delete;

    BOOL Open(const char* path, UINT flags, CFileException* failure = nullptr);
    void Close();
    void Abort() noexcept;
    void Flush();
    UINT Read(void* dest, UINT count);
    void Write(const void* source, UINT count);
    ULONGLONG Seek(LONGLONG offset, UINT origin);
    void SeekToBegin() { Seek(0, begin); }
    ULONGLONG GetPosition() const;
    ULONGLONG GetLength() const;
    CString GetFilePath() const { return path_.c_str(); }
    CString GetFileName() const;
    static BOOL GetStatus(const char*, CFileStatus&);
    static void Remove(const char*);
    static void Rename(const char*, const char*);
private:
    std::string path_;
};

class CStdioFile : public CFile {
public:
    BOOL Open(const char* path, UINT flags, CFileException* failure = nullptr) {
        index_ = used_ = 0;
        return CFile::Open(path, flags, failure);
    }
    char* ReadString(char* dest, UINT capacity);
    BOOL ReadString(CString& line);
    void WriteString(const char* text);
private:
    int Next();
    std::array<char, 4096> chunk_{};
    size_t index_ = 0, used_ = 0;
};

class CFileFind {
public:
    ~CFileFind() { Close(); }
    BOOL FindFile(const char* pattern);
    BOOL FindNextFile();
    void Close();
    BOOL IsDots() const;
    BOOL IsDirectory() const { return MatchesMask(FILE_ATTRIBUTE_DIRECTORY); }
    BOOL MatchesMask(DWORD mask) const { return (current_.dwFileAttributes & mask) == mask; }
    CString GetFileName() const { return current_.cFileName; }
    CString GetFileTitle() const;
    CString GetFilePath() const { return (directory_ + current_.cFileName).c_str(); }
private:
    HANDLE find_ = INVALID_HANDLE_VALUE;
    WIN32_FIND_DATAA next_{}, current_{};
    std::string directory_;
};

class CArchive {
public:
    enum Mode { store = 0, load = 1, bNoFlushOnDelete = 2 };
    CArchive(CFile* file, UINT mode, int = 4096, void* = nullptr);
    ~CArchive() noexcept(false);
    CArchive(const CArchive&) = delete;
    CArchive& operator=(const CArchive&) = delete;
    BOOL IsStoring() const { return !(mode_ & load); }
    BOOL IsLoading() const { return (mode_ & load) != 0; }
    CFile* GetFile() const { return file_; }
    ULONGLONG GetPosition() const;
    UINT Read(void* dest, UINT count);
    void ReadExact(void* dest, UINT count);
    void Write(const void* src, UINT count);
    void Close();
    void Abort() noexcept { file_ = nullptr; used_ = at_ = 0; }
    void Flush();
    DWORD ReadCount();
    void WriteCount(DWORD count);
    BOOL ReadString(CString& line);
    void WriteString(const char* text);
    CArchive& operator<<(const POINT& point) { return *this << point.x << point.y; }
    CArchive& operator>>(POINT& point) { return *this >> point.x >> point.y; }
    CArchive& operator<<(const CString& s);
    CArchive& operator>>(CString& s);
    CArchive& operator<<(const char* p) { return *this << CString(p); }
    template<class T, typename std::enable_if_t<std::is_arithmetic_v<T> || std::is_enum_v<T>, int> = 0>
    CArchive& operator<<(T value) {
        static_assert(sizeof(void*) == 4, "The native adventure records require a Win32 target");
        Write(&value, sizeof(value)); return *this;
    }
    template<class T, typename std::enable_if_t<std::is_arithmetic_v<T> || std::is_enum_v<T>, int> = 0>
    CArchive& operator>>(T& value) { ReadExact(&value, sizeof(value)); return *this; }
private:
    std::uint32_t ReadStringLength(bool& wide);
    CFile* file_;
    UINT mode_;
    std::array<BYTE,4096> bytes_;
    UINT used_ = 0, at_ = 0;
};

template<class T> void AFXAPI SerializeElements(CArchive& ar, T* values, int count) {
    if (count < 0 || static_cast<size_t>(count) > UINT_MAX / sizeof(T))
        AfxThrowArchiveException(CArchiveException::badIndex);
    if constexpr (std::is_trivially_copyable_v<T>) {
        const UINT size = static_cast<UINT>(count * sizeof(T));
        if (ar.IsStoring()) ar.Write(values, size);
        else ar.ReadExact(values, size);
    } else if constexpr (std::is_same_v<T,CString>) {
        for (int i=0; i<count; ++i) {
            if (ar.IsStoring()) ar << values[i];
            else ar >> values[i];
        }
    } else {
        for (int i=0; i<count; ++i) values[i].Serialize(ar);
    }
}
