// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <windows.h>

void ActivateEditorDialogViewport();
void DeactivateEditorDialogViewport();
void FitEditorDialogToWorkArea(HWND dialog, const RECT& work);
