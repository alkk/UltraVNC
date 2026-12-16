// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999-2002 Vdacc-VNC & eSVNC Projects. All Rights Reserved.
//


#include "PropertiesDialog.h"
#include "common/branding.h"
#include "resource.h"
#include "SettingsManager.h"
#include "vncpasswd.h"
#include "vncOSVersion.h"
#include "common/win32_helpers.h"
#include "RulesListView.h"
#include "DlgChangePassword.h"
#include "HostRules.h"
#include <commctrl.h>
#include <string>

extern HINSTANCE	hInstResDLL;
extern char configFile[MAX_PATH];

#define WM_APPLY_DONE (WM_APP + 1)


BOOL CALLBACK DlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
BOOL CALLBACK PropertiesDlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	PropertiesDialog* _this;
	if (uMsg == WM_INITDIALOG) {
		_this = (PropertiesDialog*)lParam;
		helper::SafeSetWindowUserData(hwnd, lParam);		
	}
	else
		_this = (PropertiesDialog*)helper::SafeGetWindowUserData<PropertiesDialog>(hwnd);

	switch (uMsg) {
		case WM_INITDIALOG:
			return _this->InitDialog(hwnd);

		case WM_NOTIFY:
			return _this->HandleNotify(hwnd, wParam, lParam);

		case WM_APPLY_DONE:
			_this->onApplyDone(hwnd, wParam != 0, (char*)lParam);
			return TRUE;

		case WM_COMMAND:
			switch (LOWORD(wParam)) {
			case IDCANCEL:
				if (!_this->isApplying())
					EndDialog(hwnd, IDCANCEL);
				return TRUE;
			case IDOK:
				if (!_this->isApplying())
					_this->onSave(hwnd);
				return TRUE;
			case IDC_APPLY:
				if (!_this->isApplying())
					_this->onApply(hwnd);
				return TRUE;
			default:
				break;
			}
		case WM_CLOSE:
			if (_this && _this->isApplying())
				return TRUE;
			return FALSE;
		case WM_DESTROY:
			EndDialog(hwnd, FALSE);
			return TRUE;
	}
	return 0;
}

bool PropertiesDialog::InitDialog(HWND hwnd)
{
	PropertiesDialogHwnd = hwnd;
	SetForegroundWindow(hwnd);
	HICON hIcon = LoadIcon(GetModuleHandle(NULL), MAKEINTRESOURCE(IDI_WINVNC));
	SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIcon);
	SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcon);

	char szTitle[MAX_PATH + 64];
	_snprintf_s(szTitle, _TRUNCATE, NXVNC_PRODUCT_NAME " - Settings - %s", configFile);
	SetWindowText(hwnd, szTitle);

	hTabControl = GetDlgItem(hwnd, IDC_PROPERTIESTAB);
	TCITEM item;
	item.mask = TCIF_TEXT;
	item.pszText = "Security";
	TabCtrl_InsertItem(hTabControl, 0, &item);
	item.pszText = "Connection";
	TabCtrl_InsertItem(hTabControl, 1, &item);
	item.pszText = "Input/FT";
	TabCtrl_InsertItem(hTabControl, 2, &item);
	item.pszText = "Misc";
	TabCtrl_InsertItem(hTabControl, 3, &item);
	item.pszText = "Notifications";
	TabCtrl_InsertItem(hTabControl, 4, &item);
	item.pszText = "Network";
	TabCtrl_InsertItem(hTabControl, 5, &item);
	item.pszText = "Rules";
	TabCtrl_InsertItem(hTabControl, 6, &item);
	item.pszText = "Log";
	TabCtrl_InsertItem(hTabControl, 7, &item);


	hTabAuthentication = CreateDialogParam(hInstResDLL,
		MAKEINTRESOURCE(IDD_FORM_AUTHENTICATION),
		hwnd,
		(DLGPROC)DlgProc,
		(LONG_PTR)this);
	hTabIncoming = CreateDialogParam(hInstResDLL,
		MAKEINTRESOURCE(IDD_FORM_Incoming),
		hwnd,
		(DLGPROC)DlgProc,
		(LONG_PTR)this);
	hTabInput = CreateDialogParam(hInstResDLL,
		MAKEINTRESOURCE(IDD_FORM_input_FT),
		hwnd,
		(DLGPROC)DlgProc,
		(LONG_PTR)this);
	hTabMisc = CreateDialogParam(hInstResDLL,
		MAKEINTRESOURCE(IDD_FORM_Misc),
		hwnd,
		(DLGPROC)DlgProc,
		(LONG_PTR)this);
	hTabNotifications = CreateDialogParam(hInstResDLL,
		MAKEINTRESOURCE(IDD_FORM_Notifications),
		hwnd,
		(DLGPROC)DlgProc,
		(LONG_PTR)this);
	hTabNetwork = CreateDialogParam(hInstResDLL,
		MAKEINTRESOURCE(IDD_FORM_Network),
		hwnd,
		(DLGPROC)DlgProc,
		(LONG_PTR)this);
	hTabRules = CreateDialogParam(hInstResDLL,
		MAKEINTRESOURCE(IDD_FORM_Rules),
		hwnd,
		(DLGPROC)DlgProc,
		(LONG_PTR)this);
	hTabLog = CreateDialogParam(hInstResDLL,
		MAKEINTRESOURCE(IDD_FORM_Log),
		hwnd,
		(DLGPROC)DlgProc,
		(LONG_PTR)this);
	RECT rc;
	GetWindowRect(hTabControl, &rc);
	MapWindowPoints(NULL, hwnd, (POINT*)&rc, 2);
	TabCtrl_AdjustRect(hTabControl, FALSE, &rc);
	SetWindowPos(hTabAuthentication, HWND_TOP, rc.left, rc.top,
		rc.right - rc.left, rc.bottom - rc.top,
		SWP_SHOWWINDOW);
	SetWindowPos(hTabIncoming, HWND_TOP, rc.left, rc.top,
		rc.right - rc.left, rc.bottom - rc.top,
		SWP_HIDEWINDOW);
	SetWindowPos(hTabInput, HWND_TOP, rc.left, rc.top,
		rc.right - rc.left, rc.bottom - rc.top,
		SWP_HIDEWINDOW);
	SetWindowPos(hTabMisc, HWND_TOP, rc.left, rc.top,
		rc.right - rc.left, rc.bottom - rc.top,
		SWP_HIDEWINDOW);
	SetWindowPos(hTabNotifications, HWND_TOP, rc.left, rc.top,
		rc.right - rc.left, rc.bottom - rc.top,
		SWP_HIDEWINDOW);
	SetWindowPos(hTabNetwork, HWND_TOP, rc.left, rc.top,
		rc.right - rc.left, rc.bottom - rc.top,
		SWP_HIDEWINDOW);
	SetWindowPos(hTabRules, HWND_TOP, rc.left, rc.top,
		rc.right - rc.left, rc.bottom - rc.top,
		SWP_HIDEWINDOW);
	SetWindowPos(hTabLog, HWND_TOP, rc.left, rc.top,
		rc.right - rc.left, rc.bottom - rc.top,
		SWP_HIDEWINDOW);
	return TRUE;
};
int PropertiesDialog::HandleNotify(HWND hwndDlg, WPARAM wParam, LPARAM lParam)
{
	LPNMHDR pn = (LPNMHDR)lParam;
	switch (pn->code) {
	case TCN_SELCHANGE:
		switch (pn->idFrom) {
		case IDC_PROPERTIESTAB:
			int i = TabCtrl_GetCurFocus(hTabControl);
			switch (i) {
			case 0:
				ShowWindow(hTabAuthentication, SW_SHOW);
				SetFocus(hTabAuthentication);
				return 0;
			case 1:
				ShowWindow(hTabIncoming, SW_SHOW);
				SetFocus(hTabIncoming);
				return 0;

			case 2:
				ShowWindow(hTabInput, SW_SHOW);
				SetFocus(hTabInput);
				return 0;

			case 3:
				ShowWindow(hTabMisc, SW_SHOW);
				SetFocus(hTabMisc);
				return 0;

			case 4:
				ShowWindow(hTabNotifications, SW_SHOW);
				SetFocus(hTabNotifications);
				return 0;

			case 5:
				ShowWindow(hTabNetwork, SW_SHOW);
				SetFocus(hTabNetwork);
				return 0;

			case 6:
				ShowWindow(hTabRules, SW_SHOW);
				SetFocus(hTabRules);
				return 0;
			case 7:
				ShowWindow(hTabLog, SW_SHOW);
				SetFocus(hTabLog);
				return 0;
			}
			return 0;
		}
		return 0;
	case TCN_SELCHANGING:
		switch (pn->idFrom) {
		case IDC_PROPERTIESTAB:
			int i = TabCtrl_GetCurFocus(hTabControl);
			switch (i) {
			case 0:
				ShowWindow(hTabAuthentication, SW_HIDE);
				break;
			case 1:
				ShowWindow(hTabIncoming, SW_HIDE);
				break;

			case 2:
				ShowWindow(hTabInput, SW_HIDE);
				break;

			case 3:
				ShowWindow(hTabMisc, SW_HIDE);
				break;

			case 4:
				ShowWindow(hTabNotifications, SW_HIDE);
				break;

			case 5:
				ShowWindow(hTabNetwork, SW_HIDE);
				break;

			case 6:
				ShowWindow(hTabRules, SW_HIDE);
				break;
			case 7:
				ShowWindow(hTabLog, SW_HIDE);
				break;
			}
			return 0;
		}
		return 0;
	}
	return 0;
}


BOOL CALLBACK DlgProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	PropertiesDialog* _this;
	if (uMsg == WM_INITDIALOG) {
		_this = (PropertiesDialog*)lParam;
		helper::SafeSetWindowUserData(hwnd, lParam);
	}
	else
		_this = (PropertiesDialog*)helper::SafeGetWindowUserData<PropertiesDialog>(hwnd);

	switch (uMsg)
	{
	case WM_INITDIALOG: {
		_this = (PropertiesDialog*)lParam;
		return _this->DlgInitDialog(hwnd);
	}
	case WM_CTLCOLORDLG:
		return (INT_PTR)GetStockObject(WHITE_BRUSH);
	case WM_CTLCOLORSTATIC: {
		HDC hdcStatic = (HDC)wParam;
		SetTextColor(hdcStatic, RGB(0, 0, 0));
		SetBkMode(hdcStatic, TRANSPARENT);
		return (LONG)(INT_PTR)GetStockObject(WHITE_BRUSH);
	}
	case WM_NOTIFY:
		{
		int a = 0;
		LPNMHDR nmhdr = (LPNMHDR)lParam;
		if (nmhdr->idFrom == IDC_SLIDERFPS) {
			int fps = SendMessage(GetDlgItem(hwnd, IDC_SLIDERFPS), TBM_GETPOS, 0, 0L);
			CHAR temp[250];
			sprintf_s(temp, "%d", fps);
			SetDlgItemText(hwnd, IDC_STATICFPS, temp);
			}
		}
		return true;
	case WM_COMMAND:
		_this->onCommand(LOWORD(wParam), hwnd, HIWORD(wParam));
		break;
	case WM_DESTROY:
		// Free language combobox item data (combo lives in the Misc tab)
		if (GetDlgItem(hwnd, IDC_LANGUAGE_COMBO)) {
			HWND hCombo = GetDlgItem(hwnd, IDC_LANGUAGE_COMBO);
			int count = (int)SendMessage(hCombo, CB_GETCOUNT, 0, 0);
			for (int i = 0; i < count; i++) {
				wchar_t* langCode = (wchar_t*)SendMessage(hCombo, CB_GETITEMDATA, i, 0);
				if (langCode) free(langCode);
			}
		}
		break;
	}
	return (INT_PTR)FALSE;
}
bool PropertiesDialog::DlgInitDialog(HWND hwnd)
{
	if (GetDlgItem(hwnd, IDC_CHANGEPASSWORD)) {
		SetWindowText(GetDlgItem(hwnd, IDC_CHANGEPASSWORD), passwordSet(false) ? "CHANGE" : "SET");
	}
	if (GetDlgItem(hwnd, IDC_CHANGEPASSWORDVO)) {
		SetWindowText(GetDlgItem(hwnd, IDC_CHANGEPASSWORDVO), passwordSet(true) ? "CHANGE" : "SET");
	}

	BOOL bConnectSock = settings->getEnableConnections();

	if (GetDlgItem(hwnd, IDC_CONNECT_SOCK)) {
		SetFocus(GetDlgItem(hwnd, IDC_CONNECT_SOCK));
		SendMessage(GetDlgItem(hwnd, IDC_CONNECT_SOCK), BM_SETCHECK, bConnectSock, 0);
	}

	// Set display/ports settings
	BOOL bAutoPort = settings->getAutoPortSelect();
	UINT port_rfb = settings->getPortNumber();

	if (GetDlgItem(hwnd, IDC_PORTNO_AUTO)) {
		CheckDlgButton(hwnd, IDC_PORTNO_AUTO, bAutoPort ? BST_CHECKED : BST_UNCHECKED);
		EnableWindow(GetDlgItem(hwnd, IDC_PORTNO_AUTO), bConnectSock);
	}

	if (GetDlgItem(hwnd, IDC_SPECPORT)) {
		CheckDlgButton(hwnd, IDC_SPECPORT, bAutoPort ? BST_UNCHECKED : BST_CHECKED);
		EnableWindow(GetDlgItem(hwnd, IDC_SPECPORT), bConnectSock);
	}

	if (GetDlgItem(hwnd, IDC_PORTRFB)) {
		SetDlgItemInt(hwnd, IDC_PORTRFB, port_rfb, FALSE);
		EnableWindow(GetDlgItem(hwnd, IDC_PORTRFB), bConnectSock && !bAutoPort);
	}

	if (GetDlgItem(hwnd, IDC_FILETRANSFER))
		SendMessage(GetDlgItem(hwnd, IDC_FILETRANSFER), BM_SETCHECK, settings->getEnableFileTransfer(), 0);

	if (GetDlgItem(hwnd, IDC_FTUSERIMPERSONATION_CHECK))
		SendMessage(GetDlgItem(hwnd, IDC_FTUSERIMPERSONATION_CHECK), BM_SETCHECK, settings->getFTUserImpersonation(), 0);

	if (GetDlgItem(hwnd, IDC_BLANK)) {
		SendMessage(GetDlgItem(hwnd, IDC_BLANK), BM_SETCHECK, settings->getEnableBlankMonitor(), 0);
		if (!VNC_OSVersion::getInstance()->OS_WIN10_TRANS && VNC_OSVersion::getInstance()->OS_WIN10)
			SetDlgItemText(hwnd, IDC_BLANK, "Enable Blank Monitor on Viewer Request require Min Win10 build 19041 ");
		if (VNC_OSVersion::getInstance()->OS_WIN8)
			SetDlgItemText(hwnd, IDC_BLANK, "Enable Blank Monitor on Viewer Not supported on windows 8 ");
	}

	if (GetDlgItem(hwnd, IDC_BLANK2)) //PGM
		SendMessage(GetDlgItem(hwnd, IDC_BLANK2), BM_SETCHECK, settings->getBlankInputsOnly(), 0); //PGM

	if (GetDlgItem(hwnd, IDC_ALLOWLOOPBACK)) {
		BOOL fLoopback = settings->getAllowLoopback();
		SendMessage(GetDlgItem(hwnd, IDC_ALLOWLOOPBACK), BM_SETCHECK, fLoopback, 0);
	}

	if (GetDlgItem(hwnd, IDC_IPV6)) {
		BOOL fIPV6 = settings->getIPV6();
		SendMessage(GetDlgItem(hwnd, IDC_IPV6), BM_SETCHECK, fIPV6, 0);
	}

	if (GetDlgItem(hwnd, IDC_LOOPBACKONLY)) {
		BOOL fLoopbackonly = settings->getLoopbackOnly();
		SendMessage(GetDlgItem(hwnd, IDC_LOOPBACKONLY), BM_SETCHECK, fLoopbackonly, 0);
	}

	if (GetDlgItem(hwnd, IDC_RDPMODE)) {
		BOOL frdpmode = settings->getRdpmode();
		SendMessage(GetDlgItem(hwnd, IDC_RDPMODE), BM_SETCHECK, frdpmode, 0);
	}

	if (GetDlgItem(hwnd, IDC_NOSCREENSAVER)) {
		BOOL fNoScrensaver = settings->getnoscreensaver();
		SendMessage(GetDlgItem(hwnd, IDC_NOSCREENSAVER), BM_SETCHECK, fNoScrensaver, 0);
	}

	if (GetDlgItem(hwnd, IDC_LOG))
		CheckDlgButton(hwnd, IDC_LOG, settings->getDebugMode() >= 2 ? BST_CHECKED : BST_UNCHECKED);

	if (GetDlgItem(hwnd, IDC_EDIT_PATH))
		SetDlgItemText(hwnd, IDC_EDIT_PATH, settings->getDebugPath());

	if (GetDlgItem(hwnd, IDC_SAVEPASSWORDSECURE))
		SendMessage(GetDlgItem(hwnd, IDC_SAVEPASSWORDSECURE), BM_SETCHECK, settings->getSecure(), 0);

	if (GetDlgItem(hwnd, IDC_REVERSEAUTH))
		SendMessage(GetDlgItem(hwnd, IDC_REVERSEAUTH), BM_SETCHECK, settings->getReverseAuthRequired(), 0);

	if (GetDlgItem(hwnd, IDC_CHECKBRIDGE))
		SendMessage(GetDlgItem(hwnd, IDC_CHECKBRIDGE), BM_SETCHECK, settings->getUseBridge(), 0);
	

	SetDlgItemInt(hwnd, IDC_SCALE, settings->getDefaultScale(), false);

	// Remote input settings
	if (GetDlgItem(hwnd, IDC_DISABLE_INPUTS))
		SendMessage(GetDlgItem(hwnd, IDC_DISABLE_INPUTS), BM_SETCHECK, !(settings->getEnableRemoteInputs()), 0);

	// Local input settings
	if (GetDlgItem(hwnd, IDC_DISABLE_LOCAL_INPUTS))
		SendMessage(GetDlgItem(hwnd, IDC_DISABLE_LOCAL_INPUTS), BM_SETCHECK, settings->getDisableLocalInputs(), 0);

	// japanese keybaord
	if (GetDlgItem(hwnd, IDC_JAP_INPUTS))
		SendMessage(GetDlgItem(hwnd, IDC_JAP_INPUTS), BM_SETCHECK, settings->getEnableJapInput(), 0);

	if (GetDlgItem(hwnd, IDC_FORCE_SHAPE))
		SendMessage(GetDlgItem(hwnd, IDC_FORCE_SHAPE), BM_SETCHECK, settings->getForceCursorShape(), 0);

	if (GetDlgItem(hwnd, IDC_UNICODE_INPUTS))
		SendMessage(GetDlgItem(hwnd, IDC_UNICODE_INPUTS), BM_SETCHECK, settings->getEnableUnicodeInput(), 0);

	// Remove the wallpaper
	if (GetDlgItem(hwnd, IDC_REMOVE_WALLPAPER))
		SendMessage(GetDlgItem(hwnd, IDC_REMOVE_WALLPAPER), BM_SETCHECK, settings->getRemoveWallpaper(), 0);

	if (GetDlgItem(hwnd, IDC_LOCKSETTING_LOCK)) {
		HWND hLockSetting{};
		switch (settings->getLockSettings()) {
		case 1:
			hLockSetting = GetDlgItem(hwnd, IDC_LOCKSETTING_LOCK);
			break;
		case 2:
			hLockSetting = GetDlgItem(hwnd, IDC_LOCKSETTING_LOGOFF);
			break;
		default:
			hLockSetting = GetDlgItem(hwnd, IDC_LOCKSETTING_NOTHING);
		};
		SendMessage(hLockSetting,
			BM_SETCHECK,
			TRUE,
			0);
	}

	if (GetDlgItem(hwnd, IDC_MV1)) {
		HWND hmvSetting = 0;
		switch (settings->getConnectPriority()) {
		case 0:
			hmvSetting = GetDlgItem(hwnd, IDC_MV1);
			break;
		case 1:
			hmvSetting = GetDlgItem(hwnd, IDC_MV2);
			break;
		case 2:
			hmvSetting = GetDlgItem(hwnd, IDC_MV3);
			break;
		case 3:
			hmvSetting = GetDlgItem(hwnd, IDC_MV4);
			break;
		};
		SendMessage(hmvSetting,
			BM_SETCHECK,
			TRUE,
			0);
	}

	if (GetDlgItem(hwnd, IDC_MAXREFUSE)) {
		HWND hMaxViewerSetting = NULL;
		switch (settings->getMaxViewerSetting()) {
		case 0:
			hMaxViewerSetting = GetDlgItem(hwnd, IDC_MAXREFUSE);
			break;
		case 1:
			hMaxViewerSetting = GetDlgItem(hwnd, IDC_MAXDISCONNECT);
			break;
		default:
			hMaxViewerSetting = GetDlgItem(hwnd, IDC_MAXREFUSE);
		};
		SendMessage(hMaxViewerSetting,
			BM_SETCHECK,
			TRUE,
			0);
	}

	if (GetDlgItem(hwnd, IDC_COLLABO))
		SendMessage(GetDlgItem(hwnd, IDC_COLLABO), BM_SETCHECK, settings->getCollabo(), 0);

	if (GetDlgItem(hwnd, IDC_FRAME))
		SendMessage(GetDlgItem(hwnd, IDC_FRAME), BM_SETCHECK, settings->getFrame(), 0);

	if (GetDlgItem(hwnd, IDC_OSD))
		SendMessage(GetDlgItem(hwnd, IDC_OSD), BM_SETCHECK, settings->getOSD(), 0);

	char maxviewersChar[128]{};
	UINT maxviewers = settings->getMaxViewers();
	sprintf_s(maxviewersChar, "%d", (int)maxviewers);
	SetDlgItemText(hwnd, IDC_MAXVIEWERS, (const char*)maxviewersChar);

	// Query window option - Taken from TightVNC advanced properties
	if (GetDlgItem(hwnd, IDC_DREFUSE)) {
		HWND hQuerySetting{};
		int QueryAccept = 0;
		if (settings->getQuerySetting() == 2)
			QueryAccept = 0;
		else
			QueryAccept = settings->getQueryAccept();

		switch (QueryAccept) {
		case 0:
			hQuerySetting = GetDlgItem(hwnd, IDC_DREFUSE);
			break;
		case 1:
			hQuerySetting = GetDlgItem(hwnd, IDC_DACCEPT);
			break;
		case 2:
			hQuerySetting = GetDlgItem(hwnd, IDC_DRefuseOnly);
			break;
		default:
			hQuerySetting = GetDlgItem(hwnd, IDC_DREFUSE);
		};
		SendMessage(hQuerySetting,
			BM_SETCHECK,
			TRUE,
			0);
	}

	BOOL queryEnabled = (settings->getQuerySetting() == 4);

	if (GetDlgItem(hwnd, IDQUERY))
		SendMessage(GetDlgItem(hwnd, IDQUERY), BM_SETCHECK, queryEnabled, 0);
	if (GetDlgItem(hwnd, IDQUERYTIMEOUT)) {
		EnableWindow(GetDlgItem(hwnd, IDQUERYTIMEOUT), queryEnabled);
		char timeout[128]{};
		UINT t = settings->getQueryTimeout();
		sprintf_s(timeout, "%d", (int)t);
		SetDlgItemText(hwnd, IDQUERYTIMEOUT, (const char*)timeout);
	}
	if (GetDlgItem(hwnd, IDC_QUERYDISABLETIME)) {
		EnableWindow(GetDlgItem(hwnd, IDC_QUERYDISABLETIME), queryEnabled);
		char disableTime[128]{};
		UINT tt = settings->getQueryDisableTime();
		sprintf_s(disableTime, "%d", (int)tt);
		SetDlgItemText(hwnd, IDC_QUERYDISABLETIME, (const char*)disableTime);
	}
	if (GetDlgItem(hwnd, IDC_DREFUSE))
		EnableWindow(GetDlgItem(hwnd, IDC_DREFUSE), queryEnabled);
	if (GetDlgItem(hwnd, IDC_DRefuseOnly))
		EnableWindow(GetDlgItem(hwnd, IDC_DRefuseOnly), queryEnabled);
	if (GetDlgItem(hwnd, IDC_DACCEPT))
		EnableWindow(GetDlgItem(hwnd, IDC_DACCEPT), queryEnabled);
	if (GetDlgItem(hwnd, IDC_QNOLOGON))
		EnableWindow(GetDlgItem(hwnd, IDC_QNOLOGON), queryEnabled);
	if (GetDlgItem(hwnd, IDC_EDITQUERYTEXT))
		EnableWindow(GetDlgItem(hwnd, IDC_EDITQUERYTEXT), queryEnabled);



	//////////////////

	if (GetDlgItem(hwnd, IDC_SERVICE_COMMANDLINE))
		SetDlgItemText(hwnd, IDC_SERVICE_COMMANDLINE, settings->getService_commandline());
	if (GetDlgItem(hwnd, IDC_EDITQUERYTEXT))
		SetDlgItemText(hwnd, IDC_EDITQUERYTEXT, settings->getAccept_reject_mesg());

	if (GetDlgItem(hwnd, IDC_SLIDERFPS)) {
		HWND slider = GetDlgItem(hwnd, IDC_SLIDERFPS);
		SendMessage(slider, TBM_SETRANGE, (WPARAM)1, (LPARAM)MAKELONG(5, 60));
		SendMessage(slider, TBM_SETTICFREQ, 1, 10);
		SendMessage(slider, TBM_SETPOS, true, settings->getMaxFPS());
	}

	if (GetDlgItem(hwnd, IDC_STATICFPS)) {
		CHAR temp[250];
		sprintf_s(temp, "%d", settings->getMaxFPS());
		SetDlgItemText(hwnd, IDC_STATICFPS, temp);
	}

	if (GetDlgItem(hwnd, IDC_MAXCPU))
		SetDlgItemInt(hwnd, IDC_MAXCPU, settings->getMaxCpu(), false);

	if (GetDlgItem(hwnd, IDC_IDLETIME))
		SetDlgItemInt(hwnd, IDC_IDLETIME, settings->getIdleTimeout(), FALSE);
	if (GetDlgItem(hwnd, IDC_IDLETIMEINPUT))
		SetDlgItemInt(hwnd, IDC_IDLETIMEINPUT, settings->getIdleInputTimeout(), FALSE);
	if (GetDlgItem(hwnd, IDC_KINTERVAL))
		SetDlgItemInt(hwnd, IDC_KINTERVAL, settings->getkeepAliveInterval(), FALSE);

	if (GetDlgItem(hwnd, IDC_AUTHREQUIRED))
		CheckDlgButton(hwnd, IDC_AUTHREQUIRED, (settings->getAuthRequired() == 1) ? BST_CHECKED : BST_UNCHECKED);
	EnableWindow(GetDlgItem(hwnd, IDC_CLEARPASSWORD), settings->getAuthRequired() == 0);
	EnableWindow(GetDlgItem(hwnd, IDC_CLEARPASSWORDVO), settings->getAuthRequired() == 0);

	if (GetDlgItem(hwnd, IDC_QNOLOGON))
		SendMessage(GetDlgItem(hwnd, IDC_QNOLOGON), BM_SETCHECK, !settings->getQueryIfNoLogon(), 0);

	if (GetDlgItem(hwnd, IDC_IP_ACCESS_CONTROL_LIST))
		rulesListView->init(GetDlgItem(hwnd, IDC_IP_ACCESS_CONTROL_LIST));

	if (GetDlgItem(hwnd, IDC_PRIM))
		SendMessage(GetDlgItem(hwnd, IDC_PRIM), BM_SETCHECK, settings->getPrimary(), 0);
	if (GetDlgItem(hwnd, IDC_SEC))
		SendMessage(GetDlgItem(hwnd, IDC_SEC), BM_SETCHECK, settings->getSecondary(), 0);

	// Initialize language combobox by scanning languages folder for DLLs
	if (GetDlgItem(hwnd, IDC_LANGUAGE_COMBO)) {
		HWND hCombo = GetDlgItem(hwnd, IDC_LANGUAGE_COMBO);
		SendMessage(hCombo, CB_RESETCONTENT, 0, 0);
		
		// Add English as default (always available, no DLL needed)
		int idx = (int)SendMessageW(hCombo, CB_ADDSTRING, 0, (LPARAM)L"English");
		SendMessage(hCombo, CB_SETITEMDATA, idx, (LPARAM)_wcsdup(L"en"));
		
		// Get exe path to find languages folder (use Unicode for proper international support)
		wchar_t exePathW[MAX_PATH];
		wchar_t languagesPathW[MAX_PATH];
		wchar_t dllPathW[MAX_PATH];
		GetModuleFileNameW(NULL, exePathW, MAX_PATH);
		wchar_t* lastSlashW = wcsrchr(exePathW, L'\\');
		if (lastSlashW) *lastSlashW = L'\0';
		
		swprintf_s(languagesPathW, L"%s\\languages\\" NXVNC_LANG_DLL_PREFIX L"*.dll", exePathW);
		
		WIN32_FIND_DATAW findDataW;
		HANDLE hFind = FindFirstFileW(languagesPathW, &findDataW);
		
		if (hFind != INVALID_HANDLE_VALUE) {
			do {
				// Extract language code from filename (nxvnclang_XX.dll)
				wchar_t* underscoreW = wcsstr(findDataW.cFileName, L"_");
				wchar_t* dotW = wcsstr(findDataW.cFileName, L".");
				
				if (underscoreW && dotW && dotW > underscoreW) {
					wchar_t langCodeW[32] = {0};
					size_t len = (size_t)(dotW - underscoreW - 1);
					if (len > 31) len = 31;
					wcsncpy_s(langCodeW, underscoreW + 1, len);
					
					// Build full path to DLL
					swprintf_s(dllPathW, L"%s\\languages\\%s", exePathW, findDataW.cFileName);
					
					// Load DLL temporarily to read language name
					HMODULE hLangDll = LoadLibraryExW(dllPathW, NULL, LOAD_LIBRARY_AS_DATAFILE);
					wchar_t displayNameW[64] = {0};
					
					if (hLangDll) {
						// Try to load IDS_LANGUAGE_NAME string resource from DLL using Unicode
						if (LoadStringW(hLangDll, IDS_LANGUAGE_NAME, displayNameW, _countof(displayNameW)) > 0) {
							// Successfully loaded language name from DLL
							idx = (int)SendMessageW(hCombo, CB_ADDSTRING, 0, (LPARAM)displayNameW);
							SendMessage(hCombo, CB_SETITEMDATA, idx, (LPARAM)_wcsdup(langCodeW));
						}
						else {
							// Fallback: use language code if string not found
							swprintf_s(displayNameW, _countof(displayNameW), L"Language (%s)", langCodeW);
							idx = (int)SendMessageW(hCombo, CB_ADDSTRING, 0, (LPARAM)displayNameW);
							SendMessage(hCombo, CB_SETITEMDATA, idx, (LPARAM)_wcsdup(langCodeW));
						}
						FreeLibrary(hLangDll);
					}
					else {
						// DLL couldn't be loaded, use code as fallback
						swprintf_s(displayNameW, _countof(displayNameW), L"Language (%s)", langCodeW);
						idx = (int)SendMessageW(hCombo, CB_ADDSTRING, 0, (LPARAM)displayNameW);
						SendMessage(hCombo, CB_SETITEMDATA, idx, (LPARAM)_wcsdup(langCodeW));
					}
				}
			} while (FindNextFileW(hFind, &findDataW));
			FindClose(hFind);
		}
		
		// Select current language
		const char* currentLang = settings->getLanguage();
		wchar_t currentLangW[32] = {0};
		MultiByteToWideChar(CP_UTF8, 0, currentLang, -1, currentLangW, 32);
		
		int count = (int)SendMessage(hCombo, CB_GETCOUNT, 0, 0);
		for (int i = 0; i < count; i++) {
			wchar_t* langCodeW = (wchar_t*)SendMessage(hCombo, CB_GETITEMDATA, i, 0);
			if (langCodeW && _wcsicmp(langCodeW, currentLangW) == 0) {
				SendMessage(hCombo, CB_SETCURSEL, i, 0);
				break;
			}
		}
		// If no match found, select English (index 0)
		if (SendMessage(hCombo, CB_GETCURSEL, 0, 0) == CB_ERR) {
			SendMessage(hCombo, CB_SETCURSEL, 0, 0);
		}
	}

	SetForegroundWindow(hwnd);
	return FALSE; // Because we've set the focus
}

PropertiesDialog::PropertiesDialog()
{
	hTabControl = NULL;
	rulesListView = new RulesListView();
};

PropertiesDialog::~PropertiesDialog()
{
	delete rulesListView;
};

int PropertiesDialog::ShowDialog()
{
	return (int)DialogBoxParam(hInstResDLL, MAKEINTRESOURCE(IDD_PROPERTIESDIALOG),
		NULL, (DLGPROC)PropertiesDlgProc, (LONG_PTR)this);
};

void PropertiesDialog::collect()
{
	for (HWND tab : { hTabAuthentication, hTabIncoming, hTabInput, hTabMisc, hTabNotifications,
		hTabNetwork, hTabRules, hTabLog })
		collectTab(tab);
}

static bool PreparePassword(const char* staged, bool viewOnly, IniFile& disk, bool diskSecure)
{
	char plain[MAXPWLEN + 1] = {};
	if (staged) {
		strcpy_s(plain, staged);
	}
	else {
		// An unchanged slot keeps the record on disk, which can be newer than the
		// one loaded at start; it is rewritten only to follow a Secure change.
		if (diskSecure == (settings->getSecure() != FALSE))
			return false;
		char record[MAXPWLEN];
		if (!(viewOnly ? disk.ReadPasswordViewOnly(record, MAXPWLEN) : disk.ReadPassword(record, MAXPWLEN)))
			return false;
		vncPasswd::ToText text(record, diskSecure);
		strncpy_s(plain, text, _TRUNCATE);
	}
	if (plain[0] == '\0') {
		viewOnly ? settings->clearPasswdViewOnly() : settings->clearPasswd();
	}
	else {
		vncPasswd::FromText record(plain, settings->getSecure());
		viewOnly ? settings->setPasswdViewOnly(record) : settings->setPasswd(record);
	}
	SecureZeroMemory(plain, sizeof(plain));
	return true;
}

bool PropertiesDialog::commit(char* error, size_t errorSize)
{
	collect();
	SettingsManager::Changes changes;
	if (rulesEdited) {
		std::string rules = rulesListView->getAuthHost();
		if (rules.size() >= SettingsManager::AuthHostsSize) {
			_snprintf_s(error, errorSize, _TRUNCATE, "Settings were not saved: the access rules are longer than %u characters.",
				(unsigned)SettingsManager::AuthHostsSize - 1);
			return false;
		}
		settings->setAuthhosts(rules.data());
		changes.authHosts = true;
	}

	IniFile disk;
	disk.setIniFile(configFile);
	bool diskSecure = disk.ReadInt("admin", "Secure", FALSE) != 0;
	changes.password = PreparePassword(stagedPasswd.changed ? stagedPasswd.plain : nullptr, false, disk, diskSecure);
	changes.viewOnlyPassword = PreparePassword(stagedViewOnly.changed ? stagedViewOnly.plain : nullptr, true, disk, diskSecure);

	DWORD result = settings->save(changes);
	if (result != ERROR_SUCCESS) {
		_snprintf_s(error, errorSize, _TRUNCATE, "Settings were not saved: %s.", ErrorText(result).c_str());
		return false;
	}
	SecureZeroMemory(&stagedPasswd, sizeof(stagedPasswd));
	SecureZeroMemory(&stagedViewOnly, sizeof(stagedViewOnly));
	rulesEdited = false;
	return true;
}

void PropertiesDialog::onSave(HWND hwnd)
{
	char error[512];
	if (commit(error, sizeof(error)))
		EndDialog(hwnd, IDOK);
	else
		MessageBoxA(hwnd, error, NXVNC_PRODUCT_NAME " - Settings", MB_OK | MB_ICONERROR);
}

std::string ErrorText(DWORD error)
{
	char text[256] = "";
	DWORD length = FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, error,
		0, text, sizeof(text), NULL);
	while (length > 0 && (text[length - 1] == '\r' || text[length - 1] == '\n' || text[length - 1] == '.'))
		text[--length] = '\0';
	char code[32];
	sprintf_s(code, " (error %lu)", error);
	return std::string(length ? text : "unknown error") + code;
}

static bool QueryState(SC_HANDLE service, SERVICE_STATUS_PROCESS& status, std::string& reason)
{
	DWORD needed;
	if (QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO, (LPBYTE)&status, sizeof(status), &needed))
		return true;
	reason = "cannot query the service: " + ErrorText(GetLastError());
	return false;
}

static bool StartStoppedService(SC_HANDLE service, std::string& reason)
{
	DWORD needed = 0;
	QueryServiceConfigA(service, NULL, 0, &needed);
	DWORD size = needed ? needed : sizeof(QUERY_SERVICE_CONFIGA);
	auto config = (QUERY_SERVICE_CONFIGA*)malloc(size);
	bool queried = config && QueryServiceConfigA(service, config, size, &needed);
	DWORD error = queried ? NO_ERROR : (config ? GetLastError() : ERROR_NOT_ENOUGH_MEMORY);
	bool disabled = queried && config->dwStartType == SERVICE_DISABLED;
	free(config);
	if (!queried) {
		reason = "cannot query the service: " + ErrorText(error);
		return false;
	}
	if (disabled) {
		reason = "the service is disabled";
		return false;
	}
	if (!StartServiceA(service, 0, NULL) && GetLastError() != ERROR_SERVICE_ALREADY_RUNNING) {
		reason = "cannot start the service: " + ErrorText(GetLastError());
		return false;
	}
	ULONGLONG deadline = GetTickCount64() + 45000;
	SERVICE_STATUS_PROCESS status;
	while (QueryState(service, status, reason)) {
		if (status.dwCurrentState == SERVICE_RUNNING)
			return true;
		if (status.dwCurrentState == SERVICE_STOPPED) {
			reason = "the service stopped: " + ErrorText(status.dwWin32ExitCode);
			return false;
		}
		if (GetTickCount64() >= deadline) {
			reason = "the service did not start within 45 seconds";
			return false;
		}
		Sleep(250);
	}
	return false;
}

static bool ApplyToService(std::string& reason)
{
	SC_HANDLE scm = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT);
	if (!scm) {
		reason = "cannot open the service manager: " + ErrorText(GetLastError());
		return false;
	}
	SC_HANDLE service = OpenServiceA(scm, NXVNC_SERVICE_NAME,
		SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG | SERVICE_START | SERVICE_USER_DEFINED_CONTROL);
	bool applied = false;
	SERVICE_STATUS_PROCESS status;
	if (!service) {
		DWORD error = GetLastError();
		reason = error == ERROR_SERVICE_DOES_NOT_EXIST ? "the service is not installed" : "cannot open the service: " + ErrorText(error);
	}
	else if (QueryState(service, status, reason)) {
		switch (status.dwCurrentState) {
		case SERVICE_RUNNING: {
			SERVICE_STATUS ignored;
			applied = ControlService(service, NXVNC_CONTROL_APPLY, &ignored) != FALSE;
			if (!applied)
				reason = "the service refused the request: " + ErrorText(GetLastError());
			break;
		}
		case SERVICE_STOPPED:
			applied = StartStoppedService(service, reason);
			break;
		default:
			reason = "the service is starting or stopping, try again";
			break;
		}
	}
	if (service)
		CloseServiceHandle(service);
	CloseServiceHandle(scm);
	return applied;
}

static DWORD WINAPI ApplyThread(LPVOID param)
{
	HWND hwnd = (HWND)param;
	std::string reason;
	bool applied = ApplyToService(reason);
	PostMessage(hwnd, WM_APPLY_DONE, applied, (LPARAM)_strdup(reason.c_str()));
	return 0;
}

void PropertiesDialog::setBusy(HWND hwnd, bool busy)
{
	applying = busy;
	for (HWND window : { hTabControl, hTabAuthentication, hTabIncoming, hTabInput, hTabMisc,
		hTabNotifications, hTabNetwork, hTabRules, hTabLog,
		GetDlgItem(hwnd, IDOK), GetDlgItem(hwnd, IDCANCEL), GetDlgItem(hwnd, IDC_APPLY) })
		EnableWindow(window, !busy);
	EnableMenuItem(GetSystemMenu(hwnd, FALSE), SC_CLOSE, MF_BYCOMMAND | (busy ? MF_GRAYED : MF_ENABLED));
}

void PropertiesDialog::onApply(HWND hwnd)
{
	char error[512];
	if (!commit(error, sizeof(error))) {
		MessageBoxA(hwnd, error, NXVNC_PRODUCT_NAME " - Settings", MB_OK | MB_ICONERROR);
		return;
	}
	setBusy(hwnd, true);
	HANDLE thread = CreateThread(NULL, 0, ApplyThread, hwnd, 0, NULL);
	if (thread)
		CloseHandle(thread);
	else
		onApplyDone(hwnd, false, _strdup(("cannot start the apply thread: " + ErrorText(GetLastError())).c_str()));
}

void PropertiesDialog::onApplyDone(HWND hwnd, bool applied, char* reason)
{
	setBusy(hwnd, false);
	if (applied) {
		free(reason);
		EndDialog(hwnd, IDOK);
		return;
	}
	char message[512];
	_snprintf_s(message, _TRUNCATE, "Settings saved, but not applied: %s.", reason ? reason : "out of memory");
	free(reason);
	MessageBoxA(hwnd, message, NXVNC_PRODUCT_NAME " - Settings", MB_OK | MB_ICONWARNING);
}

bool PropertiesDialog::passwordSet(bool viewOnly)
{
	const StagedPassword& staged = viewOnly ? stagedViewOnly : stagedPasswd;
	if (staged.changed)
		return staged.plain[0] != '\0';
	return viewOnly ? settings->isPasswdViewOnlySet() : settings->isPasswdSet();
}

void PropertiesDialog::stagePassword(HWND hwnd, bool viewOnly, const char* plain)
{
	StagedPassword& staged = viewOnly ? stagedViewOnly : stagedPasswd;
	staged.changed = true;
	strncpy_s(staged.plain, plain, _TRUNCATE);
	SetWindowText(GetDlgItem(hwnd, viewOnly ? IDC_CHANGEPASSWORDVO : IDC_CHANGEPASSWORD),
		passwordSet(viewOnly) ? "CHANGE" : "SET");
}

bool PropertiesDialog::onCommand( int command, HWND hwnd, int subcommand)
{
	switch (command) {
	case IDC_REMOVE_BUTTON:
		rulesEdited |= rulesListView->removeSelectedItem();
		break;
	case IDC_MOVE_DOWN_BUTTON:
		rulesEdited |= rulesListView->moveDown();
		break;
	case IDC_MOVE_UP_BUTTON:
		rulesEdited |= rulesListView->moveUp();
		break;
	case IDC_ADD_BUTTON:
		rulesEdited |= rulesListView->add(PropertiesDialogHwnd);
		break;
	case IDC_EDIT_BUTTON:
		rulesEdited |= rulesListView->edit(PropertiesDialogHwnd);
		break;
	case IDC_BLANK:
	{
		// only enable alpha blanking if blanking is enabled
		HWND hBlank = ::GetDlgItem(hwnd, IDC_BLANK);
		HWND hBlank2 = ::GetDlgItem(hwnd, IDC_BLANK2); //PGM
		::EnableWindow(hBlank2, ::SendMessage(hBlank, BM_GETCHECK, 0, 0) == BST_CHECKED); //PGM
	}
	break;

	case IDC_CONNECT_SOCK:
		// TightVNC 1.2.7 method
		// The user has clicked on the socket connect tickbox
	{
		BOOL bConnectSock =
			(SendDlgItemMessage(hwnd, IDC_CONNECT_SOCK,
				BM_GETCHECK, 0, 0) == BST_CHECKED);

		HWND hPortNoAuto = GetDlgItem(hwnd, IDC_PORTNO_AUTO);
		EnableWindow(hPortNoAuto, bConnectSock);
		HWND hSpecPort = GetDlgItem(hwnd, IDC_SPECPORT);
		EnableWindow(hSpecPort, bConnectSock);
		EnableWindow(GetDlgItem(hwnd, IDC_PORTRFB), bConnectSock &&
			(SendMessage(hSpecPort, BM_GETCHECK, 0, 0) == BST_CHECKED));
	}
	return TRUE;

	// TightVNC 1.2.7 method
	case IDC_PORTNO_AUTO:
	{
		EnableWindow(GetDlgItem(hwnd, IDC_PORTRFB), FALSE);
		SetDlgItemText(hwnd, IDC_PORTRFB, "");
	}
	return TRUE;

	case IDC_SPECPORT:
		{
			EnableWindow(GetDlgItem(hwnd, IDC_PORTRFB), TRUE);
			SetDlgItemInt(hwnd, IDC_PORTRFB, settings->getPortNumber(), FALSE);

			SetFocus(GetDlgItem(hwnd, IDC_PORTRFB));
			SendDlgItemMessage(hwnd, IDC_PORTRFB, EM_SETSEL, 0, (LPARAM)-1);
		}
		return TRUE;

	// Query window option - Taken from TightVNC advanced properties code
	case IDQUERY:
		{
			HWND hQuery = GetDlgItem(hwnd, IDQUERY);
			BOOL queryon = (SendMessage(hQuery, BM_GETCHECK, 0, 0) == BST_CHECKED);
			settings->setQuerySetting(queryon ? 4 : 2);

			EnableWindow(GetDlgItem(hwnd, IDQUERYTIMEOUT), queryon);
			EnableWindow(GetDlgItem(hwnd, IDC_QUERYDISABLETIME), queryon);
			EnableWindow(GetDlgItem(hwnd, IDC_DREFUSE), queryon);
			EnableWindow(GetDlgItem(hwnd, IDC_DRefuseOnly), queryon);
			EnableWindow(GetDlgItem(hwnd, IDC_DACCEPT), queryon);
			EnableWindow(GetDlgItem(hwnd, IDC_QNOLOGON), queryon);
			EnableWindow(GetDlgItem(hwnd, IDC_EDITQUERYTEXT), queryon);
		}
		return TRUE;

	case IDC_AUTHREQUIRED:{
		bool checked = (SendMessage(GetDlgItem(hwnd, IDC_AUTHREQUIRED), BM_GETCHECK, 0, 0) == BST_CHECKED);
		EnableWindow(GetDlgItem(hwnd, IDC_CLEARPASSWORD), checked == 0);
		EnableWindow(GetDlgItem(hwnd, IDC_CLEARPASSWORDVO), checked == 0);
	}


	return TRUE;

	case IDC_CHANGEPASSWORD:
	case IDC_CHANGEPASSWORDVO:
	{
		bool viewOnly = command == IDC_CHANGEPASSWORDVO;
		char title[128];
		_snprintf_s(title, _TRUNCATE, NXVNC_PRODUCT_NAME " - %s %sPassword",
			passwordSet(viewOnly) ? "Change" : "Set", viewOnly ? "View-only " : "");
		DlgChangePassword dialog;
		if (dialog.ShowDlg(PropertiesDialogHwnd, title, MAXPWLEN) == TRUE)
			stagePassword(hwnd, viewOnly, dialog.getPassword());
		return true;
	}
	case IDC_CLEARPASSWORD:
	case IDC_CLEARPASSWORDVO:
		stagePassword(hwnd, command == IDC_CLEARPASSWORDVO, "");
		return true;
	case IDC_CHECKIP:
	{
		char host[25];
		GetDlgItemText(hwnd, IDC_IP_FOR_CHECK_EDIT, host, sizeof(host));
		unsigned querySetting = IsDlgButtonChecked(hwnd, IDQUERY) ? 4 : 2;
		const char* result = "Reject";
		std::string rules = rulesEdited ? rulesListView->getAuthHost() : settings->getAuthhosts();
		switch (host_rules::Match(host, rules, querySetting, false)) {
		case host_rules::Result::Accept: result = "Accept"; break;
		case host_rules::Result::Query: result = "Query"; break;
		case host_rules::Result::Reject: break;
		}
		SetDlgItemText(hwnd, IDC_IP_CHECK_RESULT_LABEL, result);
		break;
	}
	case IDC_JAP_INPUTS:
	{
		// If enabling Japanese/Alternate keyboard, disable Unicode/International keys
		// Both options enabled simultaneously causes "End of stream" connection failures
		HWND hJap = GetDlgItem(hwnd, IDC_JAP_INPUTS);
		BOOL japChecked = (SendMessage(hJap, BM_GETCHECK, 0, 0) == BST_CHECKED);
		if (japChecked) {
			SendDlgItemMessage(hwnd, IDC_UNICODE_INPUTS, BM_SETCHECK, BST_UNCHECKED, 0);
		}
	}
	return TRUE;

	case IDC_UNICODE_INPUTS:
	{
		// If enabling Unicode/International keys, disable Japanese/Alternate keyboard
		// Both options enabled simultaneously causes "End of stream" connection failures
		HWND hUnicode = GetDlgItem(hwnd, IDC_UNICODE_INPUTS);
		BOOL unicodeChecked = (SendMessage(hUnicode, BM_GETCHECK, 0, 0) == BST_CHECKED);
		if (unicodeChecked) {
			SendDlgItemMessage(hwnd, IDC_JAP_INPUTS, BM_SETCHECK, BST_UNCHECKED, 0);
		}
	}
	return TRUE;

	default:
		break;
	}
	return TRUE;
}
void PropertiesDialog::collectTab(HWND hwnd)
{
	if (GetDlgItem(hwnd, IDC_PRIM))
		settings->setPrimary(SendMessage(GetDlgItem(hwnd, IDC_PRIM), BM_GETCHECK, 0, 0) == BST_CHECKED);
	if (GetDlgItem(hwnd, IDC_SEC))
		settings->setSecondary(SendMessage(GetDlgItem(hwnd, IDC_SEC), BM_GETCHECK, 0, 0) == BST_CHECKED);

	// Save language setting (restart required for changes to take effect)
	if (GetDlgItem(hwnd, IDC_LANGUAGE_COMBO)) {
		HWND hCombo = GetDlgItem(hwnd, IDC_LANGUAGE_COMBO);
		int sel = (int)SendMessage(hCombo, CB_GETCURSEL, 0, 0);
		if (sel >= 0) {
			wchar_t* langCodeW = (wchar_t*)SendMessage(hCombo, CB_GETITEMDATA, sel, 0);
			if (langCodeW) {
				char langCodeA[32] = {0};
				WideCharToMultiByte(CP_UTF8, 0, langCodeW, -1, langCodeA, sizeof(langCodeA), NULL, NULL);
				settings->setLanguage(langCodeA);
			}
		}
	}

	if (GetDlgItem(hwnd, IDC_MAXCPU)) {
		int maxcpu = GetDlgItemInt(hwnd, IDC_MAXCPU, NULL, FALSE);
		settings->setMaxCpu(maxcpu);
	}

	if (GetDlgItem(hwnd, IDC_SLIDERFPS)) {
		int pos = SendMessage(GetDlgItem(hwnd, IDC_SLIDERFPS), TBM_GETPOS, 0, 0L);
		settings->setMaxFPS(pos);
	}

	if (GetDlgItem(hwnd, IDC_EDIT_PATH)) {
		char path[512];
		GetDlgItemText(hwnd, IDC_EDIT_PATH, path, sizeof(path));
		settings->setDebugPath(path);
	}

	if (GetDlgItem(hwnd, IDC_SAVEPASSWORDSECURE))
		settings->setSecure(IsDlgButtonChecked(hwnd, IDC_SAVEPASSWORDSECURE) == BST_CHECKED);

	if (GetDlgItem(hwnd, IDC_PORTNO_AUTO)) {

		// Save the new settings to the server
		int state = (int)SendDlgItemMessage(hwnd, IDC_PORTNO_AUTO, BM_GETCHECK, 0, 0);
		settings->setAutoPortSelect(state == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_PORTRFB)) {

		// Save the port number if we're not auto selecting
		if (!settings->getAutoPortSelect()) {
			BOOL ok{};
			UINT port_rfb = GetDlgItemInt(hwnd, IDC_PORTRFB, &ok, TRUE);
			if (ok)
				settings->setPortNumber(port_rfb);
		}
	}

	if (GetDlgItem(hwnd, IDC_CONNECT_SOCK)) {
		HWND hConnectSock = GetDlgItem(hwnd, IDC_CONNECT_SOCK);
		settings->setEnableConnections(SendMessage(hConnectSock, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_DISABLE_INPUTS)) {
		HWND hEnableRemoteInputs = GetDlgItem(hwnd, IDC_DISABLE_INPUTS);
		settings->setEnableRemoteInputs(SendMessage(hEnableRemoteInputs, BM_GETCHECK, 0, 0) != BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_DISABLE_LOCAL_INPUTS)) {
		HWND hDisableLocalInputs = GetDlgItem(hwnd, IDC_DISABLE_LOCAL_INPUTS);
		settings->setDisableLocalInputs(SendMessage(hDisableLocalInputs, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_JAP_INPUTS)) {
		HWND hJapInputs = GetDlgItem(hwnd, IDC_JAP_INPUTS);
		settings->setEnableJapInput(SendMessage(hJapInputs, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_FORCE_SHAPE)) {
		HWND hForceCursorShape = GetDlgItem(hwnd, IDC_FORCE_SHAPE);
		settings->setForceCursorShape(SendMessage(hForceCursorShape, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_UNICODE_INPUTS)) {
		HWND hUnicodeInputs = GetDlgItem(hwnd, IDC_UNICODE_INPUTS);
		BOOL unicodeChecked = (SendMessage(hUnicodeInputs, BM_GETCHECK, 0, 0) == BST_CHECKED);
		// Safety check: Ensure both JapInput and UnicodeInput are not enabled simultaneously
		// This prevents the "End of stream" connection failure bug
		if (unicodeChecked && settings->getEnableJapInput()) {
			unicodeChecked = FALSE;
			SendDlgItemMessage(hwnd, IDC_UNICODE_INPUTS, BM_SETCHECK, BST_UNCHECKED, 0);
		}
		settings->setEnableUnicodeInput(unicodeChecked);
	}

	if (GetDlgItem(hwnd, IDC_REMOVE_WALLPAPER)) {
		HWND hRemoveWallpaper = GetDlgItem(hwnd, IDC_REMOVE_WALLPAPER);
		settings->setRemoveWallpaper(SendMessage(hRemoveWallpaper, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_LOCKSETTING_LOCK) && GetDlgItem(hwnd, IDC_LOCKSETTING_LOGOFF)) {
		if (SendMessage(GetDlgItem(hwnd, IDC_LOCKSETTING_LOCK), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setLockSettings(1);
		}
		else if (SendMessage(GetDlgItem(hwnd, IDC_LOCKSETTING_LOGOFF), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setLockSettings(2);
		}
		else {
			settings->setLockSettings(0);
		}
	}

	if (GetDlgItem(hwnd, IDC_DREFUSE) && GetDlgItem(hwnd, IDC_DACCEPT)) {
		if (SendMessage(GetDlgItem(hwnd, IDC_DREFUSE), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setQueryAccept(0);
		}
		else if (SendMessage(GetDlgItem(hwnd, IDC_DACCEPT), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setQueryAccept(1);
		}
		else if (SendMessage(GetDlgItem(hwnd, IDC_DRefuseOnly), BM_GETCHECK, 0, 0)
			== BST_CHECKED) {
			settings->setQueryAccept(2);
		}
	}
	if (GetDlgItem(hwnd, IDC_QNOLOGON))
		settings->setQueryIfNoLogon(!SendDlgItemMessage(hwnd, IDC_QNOLOGON, BM_GETCHECK, 0, 0));

	if (GetDlgItem(hwnd, IDC_MAXREFUSE) && GetDlgItem(hwnd, IDC_MAXDISCONNECT)) {
		if (SendMessage(GetDlgItem(hwnd, IDC_MAXREFUSE), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setMaxViewerSetting(0);
		}
		else if (SendMessage(GetDlgItem(hwnd, IDC_MAXDISCONNECT), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setMaxViewerSetting(1);
		}
	}

	if (GetDlgItem(hwnd, IDC_IDLETIME)) {
		char timeout[256];
		GetDlgItemText(hwnd, IDC_IDLETIME, timeout, sizeof(timeout));
		settings->setIdleTimeout(atoi(timeout));
	}
	if (GetDlgItem(hwnd, IDC_IDLETIMEINPUT)) {
		char timeout[256];
		GetDlgItemText(hwnd, IDC_IDLETIMEINPUT, timeout, sizeof(timeout));
		settings->setIdleInputTimeout(atoi(timeout));
	}
	if (GetDlgItem(hwnd, IDC_KINTERVAL)) {
		char timeout[256];
		GetDlgItemText(hwnd, IDC_KINTERVAL, timeout, sizeof(timeout));
		settings->setkeepAliveInterval(atoi(timeout));
	}

	if (GetDlgItem(hwnd, IDC_MAXVIEWERS)) {
		char maxViewerChar[256];
		strcpy_s(maxViewerChar, "128");
		if (GetDlgItemText(hwnd, IDC_MAXVIEWERS, (LPSTR)&maxViewerChar, 256) == 0) {
			int value = atoi(maxViewerChar);
			if (value > 128)
				value = 128;
			settings->setMaxViewers(value);
		}
		else
			settings->setMaxViewers(atoi(maxViewerChar));
	}

	if (GetDlgItem(hwnd, IDC_COLLABO)) {
		HWND hCollabo = GetDlgItem(hwnd, IDC_COLLABO);
		settings->setCollabo(SendMessage(hCollabo, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_FRAME)) {
		HWND hwndDlg = GetDlgItem(hwnd, IDC_FRAME);
		settings->setFrame(SendMessage(hwndDlg, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_OSD)) {
		HWND hwndDlg = GetDlgItem(hwnd, IDC_OSD);
		settings->setOSD(SendMessage(hwndDlg, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_MV1)) {
		if (SendMessage(GetDlgItem(hwnd, IDC_MV1), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setConnectPriority(0);
		}
		else if (SendMessage(GetDlgItem(hwnd, IDC_MV2), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setConnectPriority(1);
		}
		else if (SendMessage(GetDlgItem(hwnd, IDC_MV3), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setConnectPriority(2);
		}
		else if (SendMessage(GetDlgItem(hwnd, IDC_MV4), BM_GETCHECK, 0, 0) == BST_CHECKED) {
			settings->setConnectPriority(3);
		}
	}

	if (GetDlgItem(hwnd, IDC_FILETRANSFER)) {
		HWND hFileTransfer = GetDlgItem(hwnd, IDC_FILETRANSFER);
		settings->setEnableFileTransfer(SendMessage(hFileTransfer, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_FTUSERIMPERSONATION_CHECK)) {
		HWND hFileTransferUserImp = GetDlgItem(hwnd, IDC_FTUSERIMPERSONATION_CHECK);
		settings->setFTUserImpersonation(SendMessage(hFileTransferUserImp, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_BLANK)) {
		HWND hBlank = GetDlgItem(hwnd, IDC_BLANK);
		settings->setEnableBlankMonitor(SendMessage(hBlank, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_BLANK2)) {
		HWND hBlank2 = GetDlgItem(hwnd, IDC_BLANK2); //PGM
		settings->setBlankInputsOnly(SendMessage(hBlank2, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_ALLOWLOOPBACK))
		settings->setAllowLoopback(IsDlgButtonChecked(hwnd, IDC_ALLOWLOOPBACK));

	if (GetDlgItem(hwnd, IDC_IPV6))
		settings->setIPV6(IsDlgButtonChecked(hwnd, IDC_IPV6));

	if (GetDlgItem(hwnd, IDC_LOOPBACKONLY)) {
		settings->setLoopbackOnly(IsDlgButtonChecked(hwnd, IDC_LOOPBACKONLY));
	}

	if (GetDlgItem(hwnd, IDC_RDPMODE))
		settings->setRdpmode(IsDlgButtonChecked(hwnd, IDC_RDPMODE));

	if (GetDlgItem(hwnd, IDC_NOSCREENSAVER)) {
		settings->setNoScreensaver(IsDlgButtonChecked(hwnd, IDC_NOSCREENSAVER));
	}

	if (GetDlgItem(hwnd, IDC_LOG)) {
		if (IsDlgButtonChecked(hwnd, IDC_LOG)) {
			settings->setDebugMode(2);
			settings->setDebugLevel(10);
		}
		else
			settings->setDebugMode(0);
	}

	if (GetDlgItem(hwnd, IDC_REVERSEAUTH)) {
		HWND hReverseAuth = GetDlgItem(hwnd, IDC_REVERSEAUTH);
		settings->setReverseAuthRequired(SendMessage(hReverseAuth, BM_GETCHECK, 0, 0) == BST_CHECKED);
	}

	if (GetDlgItem(hwnd, IDC_SCALE)) {
		int nDScale = GetDlgItemInt(hwnd, IDC_SCALE, NULL, FALSE);
		if (nDScale < 1 || nDScale > 9) nDScale = 1;
		settings->setDefaultScale(nDScale);
	}

	if (GetDlgItem(hwnd, IDQUERYTIMEOUT)) {
		char timeout[256];
		strcpy_s(timeout, "5");
		if (GetDlgItemText(hwnd, IDQUERYTIMEOUT, (LPSTR)&timeout, 256) == 0)
			settings->setQueryTimeout(atoi(timeout));
		else
			settings->setQueryTimeout(atoi(timeout));
	}

	if (GetDlgItem(hwnd, IDC_QUERYDISABLETIME)) {
		char disabletime[256];
		strcpy_s(disabletime, "5");
		if (GetDlgItemText(hwnd, IDC_QUERYDISABLETIME, (LPSTR)&disabletime, 256) == 0)
			settings->setQueryDisableTime(atoi(disabletime));
		else
			settings->setQueryDisableTime(atoi(disabletime));
	}

	if (GetDlgItem(hwnd, IDC_SERVICE_COMMANDLINE)) {
		char temp[1024]{};
		GetDlgItemText(hwnd, IDC_SERVICE_COMMANDLINE, temp, 1024);
		settings->setService_commandline(temp);
	}

	if (GetDlgItem(hwnd, IDC_EDITQUERYTEXT)) {
		char temp2[512]{};
		GetDlgItemText(hwnd, IDC_EDITQUERYTEXT, temp2, 512);
		settings->setAccept_reject_mesg(temp2);
	}

	if (GetDlgItem(hwnd, IDQUERY)) {
		HWND hQuery = GetDlgItem(hwnd, IDQUERY);
		settings->setQuerySetting((SendMessage(hQuery, BM_GETCHECK, 0, 0) == BST_CHECKED) ? 4 : 2);
	}

	if (GetDlgItem(hwnd, IDC_AUTHREQUIRED))
		settings->setAuthRequired(SendMessage(GetDlgItem(hwnd, IDC_AUTHREQUIRED), BM_GETCHECK, 0, 0) == BST_CHECKED);
}
