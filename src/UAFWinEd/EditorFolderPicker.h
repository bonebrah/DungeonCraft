// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// S_OK selects a folder. S_FALSE means Cancel. Failures are reported to the user.
HRESULT ChooseEditorFolder(HWND owner, LPCWSTR title, const CString& initial, CString& folder);
