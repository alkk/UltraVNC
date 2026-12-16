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
	HWND sheet = NULL;
	RulesListView *rulesListView;
	// Set and clear wait for the commit. Plain text, encrypted with the Secure
	// mode the commit writes.
	struct StagedPassword {
		bool changed = false;
		char plain[MAXPWLEN + 1] = {};
	};
	StagedPassword stagedPasswd, stagedViewOnly;
	bool rulesEdited = false;
	bool applying = false;
	// The service took the settings: the next PSN_APPLY only closes the sheet.
	bool closing = false;
	bool closeWhenApplied = false;
	// Apply restarted the service and nothing was edited since: OK does not restart it again.
	bool restarted = false;
	// The text as the page showed it at load or last save, and as it is now; without CR.
	std::wstring blankTextBaseline, blankTextValue;
	COLORREF blankBackground = 0, blankTextColor = 0;
	HBRUSH backgroundBrush = NULL, textColorBrush = NULL;
	void initBlankPage(HWND hwnd);
	void collectBlankPage(HWND hwnd);
	void browseLogo(HWND hwnd);
	void chooseColor(HWND hwnd, int button);
	void collectTab(HWND hwnd);
	void collect();
	bool commit(char* error, size_t errorSize);
	void setBusy(bool busy);
	bool passwordSet(bool viewOnly);
	void stagePassword(HWND hwnd, bool viewOnly, const char* plain);
	void rulesChanged(HWND page, bool edited);
	LONG_PTR onApply(HWND page, bool ok);

public:
	PropertiesDialog();
	~PropertiesDialog();

	int ShowDialog();
	void DlgInitDialog(HWND hwnd);
	INT_PTR onNotify(HWND page, NMHDR* header);
	bool onCommand(int command, HWND hwnd, int subcommand);
	void markChanged(HWND page);
	HBRUSH swatchBrush(int id);
	void onApplyDone(bool applied, char* reason);
};
