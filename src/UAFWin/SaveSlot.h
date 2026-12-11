// Dungeon Craft continuation, 2026-11-24. GPL-2.0-or-later.
#pragma once

CString PlayerSlotPath(int number);
bool PlayerSlotExists(int number);
bool OpenPlayerSlot(const CString& path, CFile& file, CString& detail);
bool WritePlayerSlot(int number, void (*serialize)(CFile&, int), CString& detail);

#ifdef DC_SAVE_TEST
void SaveSlotTestPoint(int number, const char *point);
#else
inline void SaveSlotTestPoint(int, const char *) {}
#endif
