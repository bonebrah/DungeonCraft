// Copyright (c) 2026 Dungeon Craft contributors.
// SPDX-License-Identifier: GPL-2.0-or-later

#include <windows.h>
#include <objbase.h>



#include "GameExport.h"
#include "DesignRecovery.h"
#include <algorithm>
#include <string>
#include <vector>

namespace GameExport
{
namespace
{
struct Failure { CString message; };
void Fail(const CString& message) { throw Failure{message}; }

void WinFailure(const char* operation, const CString& path, DWORD code = GetLastError())
{
  CString message;
  message.Format("%s (Windows error %lu):\n%s", operation, code, (LPCSTR)path);
  Fail(message);
}

CString Join(const CString& dir, const CString& name)
{
  CString path = dir + (dir.Right(1) == "\\" ? "" : "\\") + name;
  if (path.GetLength() >= MAX_PATH) Fail("The native player needs a shorter path:\n" + path);
  return path;
}

bool SafeName(const CString& name)
{
  if (name.IsEmpty() || name.GetLength() > 255 || name[0] == '.' ||
      name.Right(1) == " " || name.Right(1) == "." || name.FindOneOf("\\/:*?\"<>|") >= 0) return false;
  for (int i = 0; i < name.GetLength(); ++i)
    if ((unsigned char)name[i] < 32) return false;
  CString stem = name.SpanExcluding(".");
  stem.TrimRight();
  stem.MakeUpper();
  if (stem == "CON" || stem == "PRN" || stem == "AUX" || stem == "NUL" ||
      stem == "CONIN$" || stem == "CONOUT$" || stem == "CLOCK$") return false;
  CStringW device(stem);
  const wchar_t* value = device.GetString();
  return !(device.GetLength() == 4 && (!wcsncmp(value, L"COM", 3) || !wcsncmp(value, L"LPT", 3))
           && wcschr(L"0123456789\u00b9\u00b2\u00b3", value[3]));
}

DWORD Attributes(const CString& path)
{
  DWORD a = GetFileAttributes(path);
  if (a == INVALID_FILE_ATTRIBUTES)
  {
    DWORD e = GetLastError();
    if (e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) WinFailure("Cannot inspect", path, e);
  }
  return a;
}

void Regular(const CString& path, bool directory)
{
  DWORD a = Attributes(path);
  if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_REPARSE_POINT) ||
      !!(a & FILE_ATTRIBUTE_DIRECTORY) != directory)
    Fail("Missing, linked, or unexpected " + CString(directory ? "folder" : "file") + ":\n" + path);
}

CString FullPath(CString path)
{
  path.Replace('/', '\\');
  if (!(path.GetLength() >= 3 && path[1] == ':' && path[2] == '\\') && path.Left(2) != "\\\\")
    Fail("Choose an absolute Windows path:\n" + path);
  if (path.Left(4) == "\\\\?\\" || path.Left(4) == "\\\\.\\")
    Fail("Choose a normal Windows folder:\n" + path);
  char full[MAX_PATH];
  DWORD count = GetFullPathName(path, MAX_PATH, full, NULL);
  if (!count || count >= MAX_PATH) Fail("Cannot resolve path or path is too long:\n" + path);
  CString result(full);
  if (result.GetLength() > 3) result.TrimRight("\\");
  return result;
}

struct Handle
{
  HANDLE h;
  explicit Handle(HANDLE handle) : h(handle) {}
  ~Handle() { if (h != INVALID_HANDLE_VALUE) CloseHandle(h); }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
};

// Resolve aliases such as mapped drives and DOS short paths before comparing directories.
CString DirectoryIdentity(const CString& path)
{
  Regular(path, true);
  Handle handle(CreateFile(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           NULL, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL));
  if (handle.h == INVALID_HANDLE_VALUE) WinFailure("Cannot identify folder", path);
  wchar_t value[32768];
  DWORD n = GetFinalPathNameByHandleW(handle.h, value, _countof(value), FILE_NAME_NORMALIZED | VOLUME_NAME_NT);
  if (!n || n >= _countof(value)) WinFailure("Cannot resolve folder", path);
  CString result(value);
  result.TrimRight("\\");
  return result;
}

void CheckAncestors(const CString& path)
{
  // Check the selected directory and each component below the drive/share root.
  CString current(path);
  const bool unc = current.Left(2) == "\\\\";
  int server = unc ? current.Find('\\', 2) : -1;
  int share = unc && server >= 0 ? current.Find('\\', server+1) : -1;
  int root = unc ? (share >= 0 ? share : current.GetLength()) : 3;
  for (;;)
  {
    Regular(current, true);
    if (current.GetLength() <= root) return;
    current = current.Left((std::max)(root, current.ReverseFind('\\')));
  }
}

bool Within(const CString& path, const CString& root)
{
  return path.CompareNoCase(root) == 0 || path.Left(root.GetLength()+1).CompareNoCase(root+"\\") == 0;
}

struct Entry { CString name; bool directory, link; };
std::vector<Entry> Entries(const CString& root)
{
  WIN32_FIND_DATA f;
  HANDLE find = FindFirstFile(Join(root, "*"), &f);
  if (find == INVALID_HANDLE_VALUE)
  {
    if (GetLastError() == ERROR_FILE_NOT_FOUND) return {};
    WinFailure("Cannot list folder", root);
  }
  std::vector<Entry> entries;
  try
  {
    do
    {
      if (!strcmp(f.cFileName, ".") || !strcmp(f.cFileName, "..")) continue;
      entries.push_back({f.cFileName, !!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY),
                         !!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)});
    } while (FindNextFile(find, &f));
    if (GetLastError() != ERROR_NO_MORE_FILES) WinFailure("Cannot finish reading folder", root);
  }
  catch (...) { FindClose(find); throw; }
  FindClose(find);
  std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b)
            { return a.name.CompareNoCase(b.name) < 0; });
  return entries;
}

std::string Quote(const CString& text)
{
  CStringW wide(text);
  int size = WideCharToMultiByte(CP_UTF8, 0, wide, wide.GetLength(), NULL, 0, NULL, NULL);
  std::string bytes(size, '\0');
  if (size) WideCharToMultiByte(CP_UTF8, 0, wide, wide.GetLength(), &bytes[0], size, NULL, NULL);
  std::string quoted = "\"";
  for (unsigned char c : bytes)
  {
    if (c == '\\' || c == '"') { quoted += '\\'; quoted += char(c); }
    else if (c < 32) { char escape[7]; sprintf_s(escape, "\\u%04x", (unsigned)c); quoted += escape; }
    else quoted += char(c);
  }
  return quoted + "\"";
}

struct FileRecord
{
  CString name, category, origin, hash;
  ULONGLONG size;
};

// A private sibling and a single same-volume, no-replace directory rename isolate
// both failure and interruption. Cleanup only touches paths created by this attempt.
struct Staging
{
  CString root, destination;
  std::vector<CString> files, dirs;
  std::vector<FileRecord> records;

  void Begin(const CString& parent, const CString& final)
  {
    destination = final;
    GUID guid;
    if (FAILED(CoCreateGuid(&guid))) Fail("Cannot create a unique export folder.");
    WCHAR id[40]; StringFromGUID2(guid, id, _countof(id));
    CString candidate = Join(parent, ".dc-export-" + CString(id) + ".partial");
    if (!CreateDirectory(candidate, NULL)) WinFailure("Cannot prepare export", candidate);
    root = candidate;
  }
  void Publish()
  {
    // A file indexer or scanner can briefly deny renaming a closed file's
    // containing directory. Never replace an existing directory on retry.
    for (int attempt = 0; ; ++attempt)
    {
      if (MoveFileEx(root, destination, MOVEFILE_WRITE_THROUGH)) { root.Empty(); return; }
      DWORD code = GetLastError();
      if (Attributes(destination) != INVALID_FILE_ATTRIBUTES)
        Fail("The destination already exists. Choose a new package name:\n" + destination);
      if (attempt == 24 || (code != ERROR_ACCESS_DENIED && code != ERROR_SHARING_VIOLATION
                            && code != ERROR_LOCK_VIOLATION))
        WinFailure("Could not publish the new package", destination, code);
      Sleep(100);
    }
  }
  ~Staging()
  {
    if (root.IsEmpty()) return;
    for (auto p = files.rbegin(); p != files.rend(); ++p) DeleteFile(*p);
    for (auto p = dirs.rbegin(); p != dirs.rend(); ++p) RemoveDirectory(*p);
    RemoveDirectory(root);
  }
  void Directory(const CString& relative)
  {
    Join(destination, relative);
    CString path = Join(root, relative);
    if (!CreateDirectory(path, NULL)) WinFailure("Cannot create export directory", path);
    dirs.push_back(path);
  }
  void Record(const CString& relative, const CString& category, const CString& origin)
  {
    CString path = Join(root, relative), digest, error;
    if (!HashDesignFile(path, digest, error)) Fail(error);
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesEx(path, GetFileExInfoStandard, &data)) WinFailure("Cannot measure export file", path);
    CString portable(relative); portable.Replace('\\','/');
    records.push_back({portable, category, origin, digest,
                       ((ULONGLONG)data.nFileSizeHigh << 32) | data.nFileSizeLow});
  }
  void Copy(const CString& from, const CString& rel, const CString& category, const CString& origin)
  {
    Join(destination, rel);
    Regular(from, false);
    // Deny writers/replacement while copying and comparing this file.
    Handle input(CreateFile(from, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT, NULL));
    if (input.h == INVALID_HANDLE_VALUE) WinFailure("Cannot read export input", from);
    BY_HANDLE_FILE_INFORMATION info;
    if (!GetFileInformationByHandle(input.h, &info) || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
      Fail("Cannot copy a linked or unreadable input:\n" + from);
    const CString path = Join(root, rel);
    if (Attributes(path) != INVALID_FILE_ATTRIBUTES) Fail("Two inputs collide in the package:\n" + rel);
    files.push_back(path);
    if (!CopyFile(from, path, TRUE)) WinFailure("Cannot copy export input", from);
    // Saves and game resources must work when the author used a read-only source.
    if (!SetFileAttributes(path, FILE_ATTRIBUTE_NORMAL)) WinFailure("Cannot prepare copied file", path);
    Record(rel, category, origin);
    CString original, error;
    if (!HashDesignFile(from, original, error)) Fail(error);
    if (original != records.back().hash) Fail("A copied file failed SHA-256 verification:\n" + rel);
  }
  void Write(const CString& rel, const void* bytes, DWORD size)
  {
    Join(destination, rel);
    CString path = Join(root, rel);
    Handle file(CreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL));
    if (file.h == INVALID_HANDLE_VALUE) WinFailure("Cannot create export document", path);
    files.push_back(path);
    DWORD written;
    if (!WriteFile(file.h, bytes, size, &written, NULL) || written != size || !FlushFileBuffers(file.h))
      WinFailure("Cannot finish export document", path);
  }
  void Notice(const char* resource, const char* name)
  {
    HMODULE module = GetModuleHandle(NULL);
    HRSRC id = FindResource(module, resource, RT_RCDATA);
    HGLOBAL data = id ? LoadResource(module, id) : NULL;
    DWORD size = id ? SizeofResource(module, id) : 0;
    const void* text = data ? LockResource(data) : NULL;
    if (!text || !size) Fail("The editor lacks a required distribution notice: " + CString(name));
    CString relative = Join("Notices", name);
    Write(relative, text, size);
    Record(relative, "notice", "editor distribution");
  }
};

bool DataFile(const CString& leaf)
{
  CString n(leaf); n.MakeLower();
  if (n.GetLength() == 12 && n.Left(5) == "level" && n.Right(4) == ".lvl"
      && n.Mid(5,3).SpanIncluding("0123456789").GetLength() == 3) return true;
  static const char* const names[] = {"game.dat","items.dat","monsters.dat","spells.dat","races.dat",
    "classes.dat","baseclass.dat","ability.dat","specialabilities.dat","traits.dat","spellgroups.dat",
    "config.txt","ai_script.blk","sound.ini","messagemap.txt"};
  for (const char* name : names) if (n == name) return true;
  // SHAZAM_CACHE in RunEvent.cpp tries compiled and plain-text conversations.
  if (n.Left(4) == "talk" && (n.Right(4) == ".bin" || n.Right(4) == ".txt")) return true;
  return false;
}
bool Credits(const CString& leaf)
{
  CString n(leaf); n.MakeLower();
  CString stem = n.SpanExcluding(".");
  CString ext = n.Mid(stem.GetLength());
  if (n == "copying.lib" || n == "copying.lesser") return true;
  if (ext != "" && ext != ".txt" && ext != ".md" && ext != ".rtf" && ext != ".pdf" && ext != ".html" && ext != ".htm") return false;
  for (const char* base : {"readme","credits","license","licence","copying","notice","notices","copyright","attribution"})
    if (stem == base || stem.Left((int)strlen(base)+1) == CString(base)+"-" ||
        stem.Left((int)strlen(base)+1) == CString(base)+"_") return true;
  return false;
}
bool AuthoringOnly(CString name, bool directory)
{
  name.MakeLower();
  if (name.Left(1) == ".") return true;
  if (directory)
  {
    for (const char* dir : {"authoringtextures","authorinputs","editorresources","backup","backups",
                           "tests","fixtures","obj","debug","release","bld","__pycache__"})
      if (name == dir) return true;
    return false;
  }
  int dot = name.ReverseFind('.');
  CString ext = dot >= 0 ? name.Mid(dot) : "";
  for (const char* suffix : {".exe",".dll",".pdb",".ilk",".map",".obj",".lib",".exp",".cod",".tlog",
        ".bak",".tmp",".txn",".part",".log",".replay",".pty",".chr",".psd",".pspimage",".xcf",
        ".vcxproj",".sln",".cpp",".h",".cmd",".bat",".ps1",".py"})
    if (ext == suffix) return true;
  return name == "thumbs.db" || name == "desktop.ini";
}
CString MediaCategory(CString leaf)
{
  leaf.MakeLower();
  int dot = leaf.ReverseFind('.');
  CString ext = dot >= 0 ? leaf.Mid(dot) : "";
  if (ext == ".ttf" || ext == ".otf" || ext == ".ttc" || ext == ".fon") return "font";
  for (const char* audio : {".wav",".mid",".midi",".rmi",".mp3",".ogg",".mod",".s3m",".xm",".it",".aif",".wma"})
    if (ext == audio) return "audio";
  for (const char* art : {".png",".bmp",".dib",".jpg",".jpeg",".pcx",".gif",".tga",".ico"})
    if (ext == art) return "artwork";
  return Credits(leaf) ? "notice" : "resource";
}
enum class Content { Media, Notices, Talk };
void CopyContentTree(Staging& stage, const CString& input, const CString& relative, Content kind)
{
  for (const Entry& e : Entries(input))
  {
    if (AuthoringOnly(e.name, e.directory)) continue;
    if (kind == Content::Talk && !e.directory && e.name.Right(4).CompareNoCase(".bin") != 0 &&
        e.name.Right(4).CompareNoCase(".txt") != 0) continue;
    CString rel = Join(relative, e.name);
    if (e.link || !SafeName(e.name)) Fail("Cannot export this resource. Replace links or rename it:\n" + rel);
    CString source = Join(input, e.name);
    if (e.directory) { stage.Directory(rel); CopyContentTree(stage, source, rel, kind); }
    else {
      CString category = MediaCategory(e.name);
      if (kind == Content::Notices) category = "notice";
      if (kind == Content::Talk) category = "conversation";
      stage.Copy(source, rel, category, "saved design");
    }
  }
}
bool NoticeDirectory(CString name)
{
  name.MakeLower();
  return name == "licenses" || name == "licences" || name == "notices" || name == "credits" || name == "attributions";
}
void StartingContent(Staging& stage, const CString& design, const Options& o)
{
  if (o.partyFile.IsEmpty() && !o.includeCharacters) return;
  CString saves = Join(design, "Saves");
  Regular(saves, true);
  if (!o.partyFile.IsEmpty())
  {
    CString n(o.partyFile); n.MakeUpper();
    if (n.GetLength() != 9 || n.Left(4) != "SAVE" || n.Right(4) != ".PTY" ||
        n[4] < 'A' || n[4] > 'Z') Fail("Choose a single starting slot named SaveA.pty through SaveZ.pty.");
    CString src = Join(saves, o.partyFile);
    if (Attributes(src+".txn") != INVALID_FILE_ATTRIBUTES || Attributes(src+".bak") != INVALID_FILE_ATTRIBUTES)
      Fail("This party has pending recovery files. Load it in a separate design copy and save to a fresh slot before selecting it:\n"+src);
    stage.Copy(src, Join("Saves",o.partyFile), "starting-party", "selected saved party");
  }
  if (o.includeCharacters)
    for (const Entry& e : Entries(saves))
      if (!e.directory && e.name.Right(4).CompareNoCase(".chr")==0 && SafeName(e.name))
        stage.Copy(Join(saves,e.name),Join("Saves",e.name),"starting-character","selected roster");
}
struct PlayerBuild
{
  CString revision;
  bool profileRecorded;
  bool moviePlayback;
  bool dynamicRuntime;
};

PlayerBuild InspectPlayer(const CString& path)
{
  // Inspect the copied image as data. Its name or the host editor's build
  // cannot identify which player the designer actually staged.
  HMODULE module = LoadLibraryEx(path, NULL, LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
  if (!module) WinFailure("Cannot inspect the companion player", path);
  HRSRC resource = FindResource(module, "DC_ENGINE_SOURCE_V2", RT_RCDATA);
  HGLOBAL loaded = resource ? LoadResource(module, resource) : NULL;
  LPCSTR data = loaded ? static_cast<LPCSTR>(LockResource(loaded)) : NULL;
  DWORD size = resource ? SizeofResource(module, resource) : 0;
  PlayerBuild build = {};
  if (data && (size == 40 || size == 111)) build.revision.SetString(data, size);
  // Pre-profile, source-stamped players are still valid export companions.
  HRSRC profile = FindResource(module, "DC_PLAYER_BUILD_V1", RT_RCDATA);
  if (profile)
  {
    HGLOBAL loadedProfile = LoadResource(module, profile);
    const WORD *flags = loadedProfile ? static_cast<const WORD*>(LockResource(loadedProfile)) : NULL;
    if (flags && SizeofResource(module, profile) == 2*sizeof(WORD) && flags[0] <= 1 && flags[1] <= 1)
    {
      build.profileRecorded = true;
      build.moviePlayback = flags[0] != 0;
      build.dynamicRuntime = flags[1] != 0;
    }
  }
  FreeLibrary(module);
  if (profile && !build.profileRecorded) Fail("The companion player's embedded build profile is invalid.");
  const char *hex = "0123456789abcdef";
  if (build.revision.Left(40).SpanIncluding(hex).GetLength() != 40 ||
      (size != 40 && (build.revision.Mid(40,7) != "+local." || build.revision.Mid(47).SpanIncluding(hex).GetLength() != 64)))
    Fail("Install the companion DungeonCraft.exe from a current native build in the editor's TemplateDesign.dsn folder. This player has no recognized source revision and audio contract.");

  if (build.revision != "88de04775ff7b1a3cd67fb97c960c22fa1ca13b8" ||
      !build.profileRecorded || build.moviePlayback || build.dynamicRuntime)
    Fail("Install the verified LLVM-MinGW player and its SDL3.dll in TemplateDesign.dsn.");

  return build;
}

void Manifest(Staging& stage, const Options& o, const PlayerBuild& build)
{
  std::string profile;
  CString runtimeReview = "Review this player's direct imports, linked libraries and target Windows prerequisites.";

  profile = ",\n  \"playerProfile\": \"OpenLLVM\",\n  \"moviePlayback\": false";












  std::string m = "{\n  \"format\": 2,\n  \"game\": "+Quote(o.gameName)+",\n  \"executable\": "+Quote(o.executableName)+
    ",\n  \"engineSourceRevision\": "+Quote(build.revision.Left(40))+",\n  \"engineBuildStamp\": "+Quote(build.revision)+profile+
    ",\n  \"sourceDistribution\": \"When redistributing the GPL player, accompany it with the exact corresponding source, local changes, linked dependency sources, configuration and build scripts. See Notices/LICENSE.txt and THIRD_PARTY_NOTICES.md. The source revision and payload hash identify this binary; a manifest alone does not supply source.\","
    "\n  \"systemFonts\": \"The game uses Windows-installed typefaces selected by the saved game and its configuration. Review any separately shipped fonts individually.\","
    "\n  \"startingParty\": "+Quote(o.partyFile)+",\n  \"characterRosterSelected\": "+(o.includeCharacters?"true":"false")+
    ",\n  \"technicalStatus\": \"Saved runtime package; validation cannot evaluate every script.\","
    "\n  \"selection\": \"All runtime Resources, including dynamically named media. Authoring, tool, source, backup and test artifacts are excluded. Data contains recognized native runtime files. Saves contains only the starting content selected above.\","
    "\n  \"commercialClearance\": \"Pending component and content review before distribution.\","
    "\n  \"components\": ["
    "\n    {\"name\":\"Dungeon Craft Win32 player\",\"review\":\"GPL-2.0-or-later core; provide matching corresponding source and review all linked components. See Notices.\"},"

    "\n    {\"name\":\"SDL 3.4.22\",\"delivery\":\"SDL3.dll\",\"notice\":\"Notices/SDL-LICENSE.txt\"},"
    "\n    {\"name\":\"LLVM libc++, libc++abi, libunwind, compiler-rt and MinGW-w64 startup\",\"delivery\":\"linked\",\"notice\":\"Notices/THIRD_PARTY_NOTICES.md\"},"
    "\n    {\"name\":\"Windows audio, imaging and system runtime\",\"delivery\":\"operating system\"},"






    "\n    {\"name\":\"Adventure media, character data and databases\",\"review\":\"Verify each listed asset's provenance and credits, including inherited template and tutorial content.\"}"
    "\n  ],\n  \"files\": [";
  for (size_t i=0; i<stage.records.size(); ++i)
  {
    const FileRecord& f=stage.records[i];
    m += i ? ",\n    " : "\n    ";
    m += "{\"path\":"+Quote(f.name)+",\"category\":"+Quote(f.category)+",\"source\":"+Quote(f.origin)+
         ",\"size\":"+std::to_string(f.size)+",\"sha256\":"+Quote(f.hash)+"}";
  }
  m += "\n  ]\n}\n";
  stage.Write("ExportManifest.json", m.data(), (DWORD)m.size());
}
} // namespace

bool Publish(const Options& o, CString& packageDir, CString& error)
{
  packageDir.Empty(); error.Empty();
  try
  {
    if (!SafeName(o.gameName)) Fail("Choose a package name that is a valid Windows folder name.");
    if (!SafeName(o.executableName) || o.executableName.Right(4).CompareNoCase(".exe") != 0)
      Fail("Choose a simple Windows executable filename ending in .exe.");
    CString design = FullPath(o.designDir), parent = FullPath(o.destinationParent), player = FullPath(o.playerPath);
    CheckAncestors(design);
    CheckAncestors(parent);
    CheckAncestors(player.Left(player.ReverseFind('\\')));
    if (Within(DirectoryIdentity(parent), DirectoryIdentity(design)))
      Fail("Choose an output folder outside the source adventure.");
    CString final = Join(parent, o.gameName);
    if (Attributes(final) != INVALID_FILE_ATTRIBUTES) Fail("The destination already exists. Choose a new package name:\n"+final);
    DesignReadGuard lease;
    if (!lease.OpenForInspection(design, error)) return false;
    for (const char* dir : {"Data","Resources"}) Regular(Join(design,dir), true);
    for (const char* required : {"game.dat","config.txt","AI_Script.BLK"})
      Regular(Join(Join(design,"Data"),required), false);
    Staging stage;
    stage.Begin(parent, final);
    for (const char* dir : {"Data","Resources","Saves","Notices"}) stage.Directory(dir);
    // Substantive package inputs come only from the saved design and the
    // known player bundled with the editor. Leave the author's project intact.
    for (const Entry& e : Entries(Join(design,"Data")))
    {
      if (e.directory && e.name.Left(4).CompareNoCase("talk") == 0)
      {
        if (e.link || !SafeName(e.name)) Fail("Cannot export conversation folder:\n"+e.name);
        CString rel = Join("Data",e.name);
        stage.Directory(rel);
        CopyContentTree(stage,Join(design,rel),rel,Content::Talk);
      }
      if (!e.directory && (DataFile(e.name) || Credits(e.name)))
      {
        CString rel = Join("Data", e.name), category = "database";
        if (e.name.Right(4).CompareNoCase(".lvl")==0) category="map";
        else if (Credits(e.name)) category="notice";
        else if (e.name.Left(4).CompareNoCase("talk")==0) category="conversation";
        else if (e.name.Right(4).CompareNoCase(".dat")!=0) category="runtime-configuration";
        stage.Copy(Join(design,rel),rel,category,"saved design");
      }
    }
    CopyContentTree(stage,Join(design,"Resources"),"Resources",Content::Media);
    bool adventureNotices = false;
    for (const Entry& e : Entries(design))
    {
      if (!e.directory && Credits(e.name)) stage.Copy(Join(design,e.name),e.name,"notice","saved design");
      if (e.directory && NoticeDirectory(e.name))
      {
        if (e.link) Fail("Replace the linked notice folder before export:\n"+e.name);
        if (!adventureNotices) { stage.Directory("Notices\\Adventure"); adventureNotices = true; }
        CString rel = Join("Notices\\Adventure",e.name);
        stage.Directory(rel);
        CopyContentTree(stage,Join(design,e.name),rel,Content::Notices);
      }
    }
    StartingContent(stage,design,o);
    stage.Notice("DC_EXPORT_GPL","LICENSE.txt");

    stage.Notice("DC_EXPORT_LGPL", "COPYING.LIB.txt");
    stage.Notice("DC_EXPORT_THIRD_PARTY", "THIRD_PARTY_NOTICES.md");
    stage.Notice("DC_EXPORT_DENZI", "NOTICE-DENZI.txt");
    stage.Notice("DC_EXPORT_SDL", "SDL-LICENSE.txt");
    stage.Notice("DC_EXPORT_WINDOWS_RUNTIME", "WINDOWS-RUNTIME-SUPPLEMENT.txt");
    stage.Notice("DC_EXPORT_STB", "SDL-stb_image-LICENSE-excerpt.txt");
    stage.Notice("DC_EXPORT_LIBCXX", "LLVM-libcxx-LICENSE.TXT");
    stage.Notice("DC_EXPORT_CXXABI", "LLVM-libcxxabi-LICENSE.TXT");
    stage.Notice("DC_EXPORT_UNWIND", "LLVM-libunwind-LICENSE.TXT");
    stage.Notice("DC_EXPORT_BUILTINS", "LLVM-compiler-rt-LICENSE.TXT");
    stage.Notice("DC_EXPORT_MINGW", "LLVM-MinGW-target-COPYING.txt");
    stage.Notice("DC_EXPORT_MINGWCRT", "LLVM-MinGW-target-COPYING.MinGW-w64-runtime.txt");
    stage.Copy(player, o.executableName, "player", "editor's verified LLVM-MinGW player");
    if (stage.records.back().hash.CompareNoCase("63b66ec52634b6109b2f4b76301cbb73ffcb14956eed61c584a2bb7b78282355"))
      Fail("The companion player does not match the verified LLVM-MinGW build. Re-extract the editor kit.");
    CString runtime = Join(player.Left(player.ReverseFind('\\')), "SDL3.dll");
    stage.Copy(runtime, "SDL3.dll", "runtime", "SDL 3.4.22 x86");
    if (stage.records.back().hash.CompareNoCase("60ca56ab31709c5f764ca5fe722be09300f1c3f592679826566144b479e581de"))
      Fail("SDL3.dll does not match the verified x86 player runtime. Re-extract the editor kit.");








    Manifest(stage,o,InspectPlayer(Join(stage.root,o.executableName)));
    stage.Publish();
    packageDir = final;
    return true;
  }
  catch (const Failure& failure) { error=failure.message; return false; }
}
} // namespace GameExport

// Modified 2026-12-10 for distribution: select Win32/SDL3 release branches.
// Modified 2026-12-10: verify the independently built RC3 SDL companion on export.
