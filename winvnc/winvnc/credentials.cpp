// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999-2002 Vdacc-VNC & eSVNC Projects. All Rights Reserved.


#include "stdhdrs.h"
#include "lmcons.h"
#include "vncOSVersion.h"
#include "common/ScopeGuard.h"
#include "SettingsManager.h"
#include "credentials.h"
#include <wtsapi32.h>

DesktopUsersToken* DesktopUsersToken::instance = nullptr;

DesktopUsersToken* DesktopUsersToken::getInstance() {
	if (instance == nullptr) {
		instance = new DesktopUsersToken();
	}
	return instance;
}

DesktopUsersToken::DesktopUsersToken()
{
	hProcess = NULL;
	hPToken = NULL;
}

DesktopUsersToken::~DesktopUsersToken()
{
	if (hProcess)
		CloseHandle(hProcess);
	if (hPToken)
		CloseHandle(hPToken);
}

HANDLE DesktopUsersToken::getDesktopUsersToken()
{
	DWORD explorerLogonPid = processHelper::GetExplorerLogonPid();

	if (explorerLogonPid != 0 && dwExplorerLogonPid != explorerLogonPid) {
		vnclog.Print(LL_INTWARN, VNCLOG("GetExplorerLogonPid %i\n"), explorerLogonPid);
		if (hProcess) { CloseHandle(hProcess); hProcess = NULL; }
		if (hPToken) { CloseHandle(hPToken); hPToken = NULL; }
		hProcess = OpenProcess(MAXIMUM_ALLOWED, FALSE, explorerLogonPid);
		if (hProcess == NULL) {
			vnclog.Print(LL_LOGSCREEN, "UsersToken Failed");
			vnclog.Print(LL_INTWARN, VNCLOG("DesktopUsersToken failed OpenProcess error %i\n"), GetLastError());
			dwExplorerLogonPid = 0;
			return NULL;
		}
		vnclog.Print(LL_LOGSCREEN, "UsersToken found");
		if (!OpenProcessToken(hProcess, TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY
			| TOKEN_DUPLICATE | TOKEN_ASSIGN_PRIMARY | TOKEN_ADJUST_SESSIONID
			| TOKEN_READ | TOKEN_WRITE, &hPToken)) {
			vnclog.Print(LL_INTWARN, VNCLOG("OpenProcessToken failed  %i\n"), GetLastError());
			vnclog.Print(LL_LOGSCREEN, "OpenProcessToken Failed");
			dwExplorerLogonPid = 0;
			return NULL;
		}
		vnclog.Print(LL_LOGSCREEN, "OpenProcessToken OK");
		dwExplorerLogonPid = explorerLogonPid;
	} else if (explorerLogonPid == 0) {
		vnclog.Print(LL_LOGSCREEN, "explorer shell NOT found, trying WTSQueryUserToken");
		// No explorer/shell running (kiosk mode) - fall back to active console session token
		DWORD dwSessionId = WTSGetActiveConsoleSessionId();
		HANDLE hWtsToken = NULL;
		if (WTSQueryUserToken(dwSessionId, &hWtsToken)) {
			if (hPToken) CloseHandle(hPToken);
			hPToken = hWtsToken;
			dwExplorerLogonPid = 0;
			vnclog.Print(LL_LOGSCREEN, "WTSQueryUserToken OK (kiosk/no-shell mode)");
		} else {
			vnclog.Print(LL_INTWARN, VNCLOG("WTSQueryUserToken failed error %i\n"), GetLastError());
		}
	}

	return hPToken;
}

bool DesktopUsersToken::GetConsoleUser(char* buffer, UINT size)
{
	HANDLE hPToken = DesktopUsersToken::getInstance()->getDesktopUsersToken();
	if (hPToken == NULL) {
		strcpy_s(buffer, UNLEN + 1, "");
		return 0;
	}

	if (hPToken == save_hPtoken) {
		strcpy_s(buffer, UNLEN + 1, username);
		return strlen(username) != 0;
	}

	save_hPtoken = hPToken;
	char aa[16384]{};
	// token user
	TOKEN_USER* ptu;
	DWORD needed;
	ptu = (TOKEN_USER*)aa;
	if (GetTokenInformation(hPToken, TokenUser, ptu, 16384, &needed))
	{
		char  DomainName[64];
		memset(DomainName, 0, sizeof(DomainName));
		DWORD DomainSize;
		DomainSize = sizeof(DomainName) - 1;
		SID_NAME_USE SidType;
		DWORD dwsize = size;
		LookupAccountSid(NULL, ptu->User.Sid, buffer, &dwsize, DomainName, &DomainSize, &SidType);
		strcpy_s(username, UNLEN + 1, buffer);
		return 1;
	}
	strcpy_s(buffer, UNLEN + 1, "");
	strcpy_s(username, UNLEN + 1, "");
	return 0;
}