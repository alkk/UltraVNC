// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999-2002 Vdacc-VNC & eSVNC Projects. All Rights Reserved.
//


#pragma once
#include "stdhdrs.h"
#include "vncauth.h"
#include <string>

// FormatMessage text without its trailing period and line break, with the code.
std::string ErrorText(DWORD error);

class RulesListView;

class PropertiesDialog
{
private:
	HWND hTabControl, hTabAuthentication, hTabIncoming, hTabInput, hTabMisc, hTabNotifications,
		hTabNetwork, hTabRules, hTabLog;
	RulesListView *rulesListView;
	// Set and clear wait for the commit. Plain text, encrypted with the Secure
	// mode the commit writes.
	struct StagedPassword {
		bool changed = false;
		char plain[MAXPWLEN + 1] = {};
	};
	StagedPassword stagedPasswd, stagedViewOnly;
	bool rulesEdited = false;
	void collectTab(HWND hwnd);
	void collect();
	bool commit(char* error, size_t errorSize);
	bool applying = false;
	void setBusy(HWND hwnd, bool busy);
	bool passwordSet(bool viewOnly);
	void stagePassword(HWND hwnd, bool viewOnly, const char* plain);

public:
	PropertiesDialog();
	~PropertiesDialog();

	HWND PropertiesDialogHwnd = NULL;
	int ShowDialog();
	int HandleNotify(HWND hwndDlg, WPARAM wParam, LPARAM lParam);
	bool InitDialog(HWND hwnd);
	bool DlgInitDialog(HWND hwnd);
	bool onCommand(int command, HWND hwnd, int subcommand);
	void onSave(HWND hwnd);
	void onApply(HWND hwnd);
	void onApplyDone(HWND hwnd, bool applied, char* reason);
	bool isApplying() const { return applying; }
};
