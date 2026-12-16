// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999-2002 Vdacc-VNC & eSVNC Projects. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 2002 RealVNC Ltd. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999 AT&T Laboratories Cambridge. All Rights Reserved.


#define _WINSOCK_DEPRECATED_NO_WARNINGS 1
#pragma warning(disable: 4995)
// vncMenu


#include "stdhdrs.h"
#include "common/branding.h"
#include "winvnc.h"
#include "vncconndialog.h"
#include <lmcons.h>
#include <wininet.h>
#include <shlobj.h>
#include <userenv.h>

// Header

#include "vncmenu.h"
#include "HideDesktop.h"
#include "common/win32_helpers.h"
#include "vncOSVersion.h"
#include "SettingsManager.h"
#include "dwmapi.h"
#include "Localization.h"

#ifndef __GNUC__
// [v1.0.2-jp1 fix]
#pragma comment(lib, "imm32.lib")
#endif
#include <WtsApi32.h>
#pragma comment(lib, "Dwmapi.lib")

BOOL g_restore_ActiveDesktop = FALSE;
// [v1.0.2-jp1 fix] Load resouce from dll
extern HINSTANCE	hInstResDLL;

extern bool	fShutdownOrdered;

static BOOL AeroWasEnabled = FALSE;

//HACK to use name in autoreconnect from service with dyn dns
extern char dnsname[255];

BOOL pfnDwmEnableCompositiond = FALSE;
static inline VOID DisableAero(VOID)
{
	if (!(SUCCEEDED(DwmIsCompositionEnabled(&pfnDwmEnableCompositiond))))
		return;

	if (SUCCEEDED(DwmEnableComposition(FALSE))) {
		AeroWasEnabled = pfnDwmEnableCompositiond;
	}
}

static inline VOID ResetAero(VOID)
{
	vnclog.Print(LL_INTINFO, VNCLOG("Reset %i \n"), AeroWasEnabled);
	if (AeroWasEnabled)
	{
		DwmEnableComposition(AeroWasEnabled);
	}
}

// adzm - 2010-07 - Disable more effects or font smoothing
static bool IsUserDesktop()
{
	//only kill wallpaper if desktop is user desktop
	HDESK desktop = GetThreadDesktop(GetCurrentThreadId());
	DWORD dummy;
	char new_name[256]{};
	if (GetUserObjectInformation(desktop, UOI_NAME, &new_name, 256, &dummy))
	{
		if (strcmp(new_name, "Default") == 0) {
			return true;
		}
	}

	return false;
}

// adzm - 2010-07 - Disable more effects or font smoothing
static void KillWallpaper()
{
	HideDesktop();
}

static void RestoreWallpaper()
{
	RestoreDesktop();
}

// adzm - 2010-07 - Disable more effects or font smoothing
static void KillEffects()
{
	DisableEffects();
}

// adzm - 2010-07 - Disable more effects or font smoothing
static void RestoreEffects()
{
	EnableEffects();
}

// adzm - 2010-07 - Disable more effects or font smoothing
static void KillFontSmoothing()
{
	DisableFontSmoothing();
}

// adzm - 2010-07 - Disable more effects or font smoothing
static void RestoreFontSmoothing()
{
	EnableFontSmoothing();
}

// Implementation

vncMenu::vncMenu(vncServer* server)
{
	vnclog.Print(LL_INTERR, VNCLOG("vncmenu(server)\n"));

	ChangeWindowMessageFilter(postHelper::MENU_AUTO_RECONNECT_MSG, MSGFLT_ADD);
	ChangeWindowMessageFilter(postHelper::MENU_STOP_RECONNECT_MSG, MSGFLT_ADD);
	ChangeWindowMessageFilter(postHelper::MENU_STOP_ALL_RECONNECT_MSG, MSGFLT_ADD);
	ChangeWindowMessageFilter(postHelper::MENU_REPEATER_ID_MSG, MSGFLT_ADD);

	m_server = server;
	processHelper::CurrentUser((char*)&m_username, sizeof(m_username));

	WNDCLASSEX wndclass{};
	wndclass.cbSize = sizeof(wndclass);
	wndclass.lpfnWndProc = vncMenu::WndProc;
	wndclass.hInstance = hAppInstance;
	wndclass.lpszClassName = MENU_CLASS_NAME;
	RegisterClassEx(&wndclass);

	// Top-level, not HWND_MESSAGE: FindWindow and the end-session broadcasts must reach it.
	m_hwnd = CreateWindow(MENU_CLASS_NAME, MENU_CLASS_NAME, WS_OVERLAPPEDWINDOW,
		CW_USEDEFAULT, CW_USEDEFAULT, 200, 200, NULL, NULL, hAppInstance, NULL);
	G_MENU_HWND = m_hwnd;
	if (m_hwnd == NULL)
	{
		PostQuitMessage(0);
		return;
	}

	helper::SafeSetWindowUserData(m_hwnd, (LONG_PTR)this);

	// Subscribe before listening: the client handlers react to these notifications.
	server->AddNotify(m_hwnd);
	server->ApplyStartupSettings();

	if (settings->getAllowInjection()) {
		ChangeWindowMessageFilter(postHelper::MENU_ADD_CLIENT_MSG, MSGFLT_ADD);
		ChangeWindowMessageFilter(postHelper::MENU_ADD_CLIENT_MSG_INIT, MSGFLT_ADD);
		ChangeWindowMessageFilter(postHelper::MENU_ADD_CLIENT6_MSG, MSGFLT_ADD);
		ChangeWindowMessageFilter(postHelper::MENU_ADD_CLIENT6_MSG_INIT, MSGFLT_ADD);
	}

	SetTimer(m_hwnd, 1, 5000, NULL);
}

vncMenu::~vncMenu()
{
	KillTimer(m_hwnd, 1);
	vnclog.Print(LL_INTERR, VNCLOG("vncmenu killed\n"));

	m_server->RemNotify(m_hwnd);
	if (G_MENU_HWND == m_hwnd)
		G_MENU_HWND = NULL;

	if (settings->getRemoveWallpaper())
		RestoreWallpaper();
	// adzm - 2010-07 - Disable more effects or font smoothing
	if (settings->getRemoveEffects())
		RestoreEffects();
	if (settings->getRemoveFontSmoothing())
		RestoreFontSmoothing();
	if (settings->getRemoveWallpaper())
		ResetAero();
}

// sf@2007
void vncMenu::Shutdown(bool kill_client)
{
	vnclog.Print(LL_INTERR, VNCLOG("vncMenu::Shutdown: Close menu - Disconnect all - Shutdown server\n"));
	SendMessage(m_hwnd, WM_CLOSE, 0, 0);
	if (kill_client) m_server->KillAuthClients();
	G_MENU_HWND = NULL;
}
char newuser[UNLEN + 1];
// Process window messages
LRESULT CALLBACK vncMenu::WndProc(HWND hwnd, UINT iMsg, WPARAM wParam, LPARAM lParam)
{
	// This is a static method, so we don't know which instantiation we're
	// dealing with. We use Allen Hadden's (ahadden@taratec.com) suggestion
	// from a newsgroup to get the pseudo-this.
	vncMenu* _this = helper::SafeGetWindowUserData<vncMenu>(hwnd);
	//	Beep(100,10);
	//	vnclog.Print(LL_INTINFO, VNCLOG("iMsg 0x%x \n"),iMsg);

	switch (iMsg) {
	case WM_TIMER:
		if (wParam == 1) {
			if (ClientTimerReconnect == true) {
				vnclog.Print(LL_INTERR, VNCLOG("Add client reconnect from timer\n"));
				ClientTimerReconnect = false;
				PostMessage(hwnd, postHelper::MENU_ADD_CLIENT_MSG, 1111, 1111);
			}
			_this->updateUser(hwnd);
		}
		else if (wParam == 2) {
			if (settings->RunningFromExternalService() && settings->getRdpmode()) {
				fShutdownOrdered = TRUE;
				vnclog.Print(LL_INTINFO, VNCLOG("RdpMode auto 30s auto reset \n"));
				_this->m_server->KillAuthClients();
				PostMessage(hwnd, WM_CLOSE, 0, 0);
			}
		}
		break;

		// DEAL WITH NOTIFICATIONS FROM THE SERVER:
	case WM_SRV_CLIENT_AUTHENTICATED:
	case WM_SRV_CLIENT_DISCONNECT:
		if (_this->m_server->AuthClientCount() != 0) {
			// adzm - 2010-07 - Disable more effects or font smoothing
			if (IsUserDesktop()) {
				if (settings->getRemoveWallpaper())
					KillWallpaper();
				if (settings->getRemoveEffects())
					KillEffects();
				if (settings->getRemoveFontSmoothing())
					KillFontSmoothing();
			}
			if (settings->getRemoveWallpaper()) // Moved, redundant if //PGM @ Advantig
				DisableAero(); // Moved, redundant if //PGM @ Advantig
			VNC_OSVersion::getInstance()->SetAeroState();
			KillTimer(hwnd, 2);
		}
		else {
			if (settings->getRemoveWallpaper()) // Moved, redundant if //PGM @ Advantig
				ResetAero(); // Moved, redundant if //PGM @ Advantig
			if (settings->getRemoveWallpaper()) { // Added { //PGM @ Advantig
				Sleep(2000); // Added 2 second delay to help wallpaper restore //PGM @ Advantig
				RestoreWallpaper();
			} //PGM @ Advantig
			// adzm - 2010-07 - Disable more effects or font smoothing
			if (settings->getRemoveEffects()) {
				RestoreEffects();
			}
			if (settings->getRemoveFontSmoothing()) {
				RestoreFontSmoothing();
			}
			SetTimer(hwnd, 2, 30000, NULL);
		}
		return 0;

	case WM_COMMAND:
		switch (LOWORD(wParam)) {
		case ID_CLOSE:
		case ID_CLOSE_SILENT:
			fShutdownOrdered = TRUE;
			vnclog.Print(LL_INTINFO, VNCLOG("KillAuthClients() ID_CLOSE \n"));
			_this->m_server->KillAuthClients();
			PostMessage(hwnd, WM_CLOSE, 0, 0);
			break;
		}
		return 0;

	case WM_CLOSE:
		// tnatsni Wallpaper fix
		if (settings->getRemoveWallpaper())
			RestoreWallpaper();
		// adzm - 2010-07 - Disable more effects or font smoothing
		if (settings->getRemoveEffects())
			RestoreEffects();
		if (settings->getRemoveFontSmoothing())
			RestoreFontSmoothing();
		if (settings->getRemoveWallpaper())
			ResetAero();

		vnclog.Print(LL_INTERR, VNCLOG("vncMenu WM_CLOSE call - All cleanup done\n"));
		//Sleep(2000);
		DestroyWindow(hwnd);
		break;

	case WM_DESTROY:
		vnclog.Print(LL_INTINFO, VNCLOG("quitting from WM_DESTROY\n"));
		PostQuitMessage(0);
		return 0;

	case WM_QUERYENDSESSION:
	{
		//shutdown or reboot
		if ((lParam & ENDSESSION_LOGOFF) != ENDSESSION_LOGOFF) {
			fShutdownOrdered = TRUE;
			Sleep(1000);
			vnclog.Print(LL_INTERR, VNCLOG("SHUTDOWN OS detected\n"));
			vnclog.Print(LL_INTINFO, VNCLOG("KillAuthClients() ID_CLOSE \n"));
			_this->m_server->OS_Shutdown = true;
			_this->m_server->KillAuthClients();
			HANDLE hEndSessionEvent = OpenEvent(EVENT_MODIFY_STATE, FALSE, NXVNC_EVENT_END_SESSION);
			if (hEndSessionEvent != NULL) {
				SetEvent(hEndSessionEvent);
				CloseHandle(hEndSessionEvent);
			}
		}
	}
	return 1;

	case WM_ENDSESSION:
		fShutdownOrdered = TRUE;
		vnclog.Print(LL_INTERR, VNCLOG("WM_ENDSESSION\n"));
		DestroyWindow(hwnd);
		return 0;

	default:
		// Deal with any of our custom message types
		// wa@2005 -- added support for the AutoReconnectId
		// removed the previous code that used 999,999
		if (iMsg == postHelper::MENU_STOP_RECONNECT_MSG)
		{
			_this->m_server->AutoReconnect(false);
		}
		if (iMsg == postHelper::MENU_STOP_ALL_RECONNECT_MSG)
		{
			_this->m_server->StopReconnectAll();
		}
		if (iMsg == postHelper::MENU_AUTO_RECONNECT_MSG)
		{
			char szId[MAX_PATH] = { 0 };
			UINT ret = 0;
			if (lParam != 0)
			{
				ret = GlobalGetAtomName((ATOM)lParam, szId, sizeof(szId));
				GlobalDeleteAtom((ATOM)lParam);
			}
			_this->m_server->AutoReconnect(true);

			if (ret > 0)
				_this->m_server->AutoReconnectId(szId);

			return 0;
		}
		if (iMsg == postHelper::MENU_REPEATER_ID_MSG)
		{
			char szId[MAX_PATH] = { 0 };
			UINT ret = 0;
			if (lParam != 0)
			{
				ret = GlobalGetAtomName((ATOM)lParam, szId, sizeof(szId));
				GlobalDeleteAtom((ATOM)lParam);
			}
			_this->m_server->IdReconnect(true);

			if (ret > 0)
				_this->m_server->AutoReconnectId(szId);

			return 0;
		}

		if (settings->getIPV6()) {

			if (iMsg == postHelper::MENU_ADD_CLIENT6_MSG || iMsg == postHelper::MENU_ADD_CLIENT6_MSG_INIT)
			{
				if (iMsg == postHelper::MENU_ADD_CLIENT6_MSG_INIT)
					_this->m_server->AutoReconnectAdr("");

				// Add Client message. This message includes an IP address
				// of a listening client, to which we should connect.

				//adzm 2009-06-20 - Check for special add repeater client message
				if (wParam == 0xFFFFFFFF && (ULONG)lParam == 0xFFFFFFFF) {
					auto newconn = std::make_unique<vncConnDialog>(_this->m_server);
					if (newconn)
					{
						if (IDOK != newconn->DoDialog()) {
							if (settings->getScPrompt() && _this->m_server->AuthClientCount() == 0 && _this->m_server->UnauthClientCount() == 0) {
								PostMessage(hwnd, WM_COMMAND, ID_CLOSE, 0);
							}
						}
					}
					return 0;
				}

				// If there is no IP address then show the connection dialog
				if (!lParam) {
					auto newconn = std::make_unique<vncConnDialog>(_this->m_server);
					if (newconn)
					{
						newconn->DoDialog();
						// winvnc -connect fixed
						//CHECH memeory leak
						//			delete newconn;
					}
					return 0;
				}

				unsigned short nport = 0;
				char* nameDup = 0;
				char szAdrName[64];
				char szId[MAX_PATH] = { 0 };
				// sf@2003 - Values are already converted

				if (WaitForSingleObject(_this->m_server->retryThreadHandle, 0) == WAIT_OBJECT_0 && fShutdownOrdered)
					Sleep(5000);

				if ((_this->m_server->AutoReconnect() || _this->m_server->IdReconnect()) && strlen(_this->m_server->AutoReconnectAdr()) > 0)
				{
					struct in6_addr address;
					memset(&address, 0, sizeof(address));
					nport = _this->m_server->AutoReconnectPort();
					VCard32 ipaddress = VSocket::Resolve6(_this->m_server->AutoReconnectAdr(), &address);
					char straddr[INET6_ADDRSTRLEN];
					memset(straddr, 0, INET6_ADDRSTRLEN);
					PCSTR test = inet_ntop(AF_INET6, &address, straddr, sizeof(straddr));
					if (strlen(straddr) == 0) return 0;
					nameDup = _strdup(straddr);
					if (nameDup == 0)
						return 0;
					strcpy_s(szAdrName, nameDup);
					// Free the duplicate name
					if (nameDup != 0) free(nameDup);
				}
				else
				{
					// Get the IP address stringified
					struct in6_addr address;
					memset(&address, 0, sizeof(address));
					char straddr[INET6_ADDRSTRLEN];
					memset(straddr, 0, INET6_ADDRSTRLEN);
					memcpy(&address, &postHelper::G_LPARAM_IN6, sizeof(in6_addr));
					PCSTR test = inet_ntop(AF_INET6, &address, straddr, sizeof(straddr));
					if (strlen(straddr) == 0) return 0;
					nameDup = _strdup(straddr);
					if (nameDup == 0) return 0;
					strcpy_s(szAdrName, nameDup);
					// Free the duplicate name
					if (nameDup != 0) free(nameDup);
					// Get the port number
					nport = (unsigned short)wParam;
					if (nport == 0) nport = INCOMING_PORT_OFFSET;
				}
				// wa@2005 -- added support for the AutoReconnectId
				// (but it's not required)
				bool bId = (strlen(_this->m_server->AutoReconnectId()) > 0);
				if (bId)
					strcpy_s(szId, _this->m_server->AutoReconnectId());

				// sf@2003
				// Stores the client adr/ports the first time we try to connect
				// This way we can call this message again later to reconnect with the same values
				if ((_this->m_server->AutoReconnect() || _this->m_server->IdReconnect()) && strlen(_this->m_server->AutoReconnectAdr()) == 0)
				{
					if (strlen(dnsname) > 0) _this->m_server->AutoReconnectAdr(dnsname);
					else
						_this->m_server->AutoReconnectAdr(szAdrName);
					strcpy_s(dnsname, "");

					_this->m_server->AutoReconnectPort(nport);
				}

				if (_this->m_server->AutoReconnect())
				{
					_this->m_server->AutoConnectRetry();
				}
				else
				{
					// Attempt to create a new socket
					VSocket* tmpsock;
					tmpsock = new VSocket;
					if (tmpsock) {
						// Connect out to the specified host on the UltraVNC Viewer listen port
						if (tmpsock->CreateConnect(szAdrName, nport))
						{
							if (bId)
							{
								// wa@2005 -- added support for the AutoReconnectId
								// Set the ID for this client -- code taken from vncconndialog.cpp (ln:142)
								tmpsock->Send(szId, 250);
								tmpsock->SetTimeout(0);

								// adzm 2009-07-05 - repeater IDs
								// Add the new client to this server
								// adzm 2009-08-02
								_this->m_server->AddClient(tmpsock, !settings->getReverseAuthRequired(), TRUE, 0, NULL, szId, szAdrName, nport, true);
							}
							else {
								// Add the new client to this server
								// adzm 2009-08-02
								_this->m_server->AddClient(tmpsock, !settings->getReverseAuthRequired(), TRUE, 0, NULL, NULL, szAdrName, nport, true);
							}
						}
						else {
							delete tmpsock;
						}
					}
				}

				return 0;
			}

			if (iMsg == postHelper::MENU_ADD_CLIENT_MSG || iMsg == postHelper::MENU_ADD_CLIENT_MSG_INIT)
			{
				if (iMsg == postHelper::MENU_ADD_CLIENT_MSG_INIT)
					_this->m_server->AutoReconnectAdr("");

				// Add Client message. This message includes an IP address
				// of a listening client, to which we should connect.

				//adzm 2009-06-20 - Check for special add repeater client message
				if (wParam == 0xFFFFFFFF && (ULONG)lParam == 0xFFFFFFFF) {
					auto newconn = std::make_unique<vncConnDialog>(_this->m_server);
					if (newconn)
					{
						if (IDOK != newconn->DoDialog()) {
							if (settings->getScPrompt() && _this->m_server->AuthClientCount() == 0 && _this->m_server->UnauthClientCount() == 0) {
								PostMessage(hwnd, WM_COMMAND, ID_CLOSE, 0);
							}
						}
					}
					return 0;
				}

				// If there is no IP address then show the connection dialog
				if (!lParam) {
					auto newconn = std::make_unique<vncConnDialog>(_this->m_server);
					if (newconn)
					{
						newconn->DoDialog();
						// winvnc -connect fixed
						//CHECH memeory leak
						//			delete newconn;
					}
					return 0;
				}

				unsigned short nport = 0;
				char* nameDup = 0;
				char szAdrName[64];
				char szId[MAX_PATH] = { 0 };
				// sf@2003 - Values are already converted

				if (WaitForSingleObject(_this->m_server->retryThreadHandle, 0) == WAIT_OBJECT_0 && fShutdownOrdered)
					Sleep(5000);
				if ((_this->m_server->AutoReconnect() || _this->m_server->IdReconnect()) && strlen(_this->m_server->AutoReconnectAdr()) > 0)
				{
					struct in_addr address;
					nport = _this->m_server->AutoReconnectPort();
					VCard32 ipaddress = VSocket::Resolve(_this->m_server->AutoReconnectAdr());
					unsigned long ipaddress_long = ipaddress;
					address.S_un.S_addr = ipaddress_long;
					char* name = inet_ntoa(address);
					if (name == 0)
						return 0;
					nameDup = _strdup(name);
					if (nameDup == 0)
						return 0;
					strcpy_s(szAdrName, nameDup);
					// Free the duplicate name
					if (nameDup != 0) free(nameDup);
				}
				else
				{
					// Get the IP address stringified
					struct in_addr address;
					address.S_un.S_addr = lParam;
					char* name = inet_ntoa(address);
					if (name == 0)
						return 0;
					nameDup = _strdup(name);
					if (nameDup == 0)
						return 0;
					strcpy_s(szAdrName, nameDup);
					// Free the duplicate name
					if (nameDup != 0) free(nameDup);

					// Get the port number
					nport = (unsigned short)wParam;
					if (nport == 0)
						nport = INCOMING_PORT_OFFSET;
				}
				// wa@2005 -- added support for the AutoReconnectId
				// (but it's not required)
				bool bId = (strlen(_this->m_server->AutoReconnectId()) > 0);
				if (bId)
					strcpy_s(szId, _this->m_server->AutoReconnectId());

				// sf@2003
				// Stores the client adr/ports the first time we try to connect
				// This way we can call this message again later to reconnect with the same values
				if ((_this->m_server->AutoReconnect() || _this->m_server->IdReconnect()) && strlen(_this->m_server->AutoReconnectAdr()) == 0)
				{
					if (strlen(dnsname) > 0) _this->m_server->AutoReconnectAdr(dnsname);
					else
						_this->m_server->AutoReconnectAdr(szAdrName);
					strcpy_s(dnsname, "");

					_this->m_server->AutoReconnectPort(nport);
				}

				if (_this->m_server->AutoReconnect())
				{
					_this->m_server->AutoConnectRetry();
				}
				else
				{
					// Attempt to create a new socket
					VSocket* tmpsock;
					tmpsock = new VSocket;
					if (tmpsock) {
						// Connect out to the specified host on the UltraVNC Viewer listen port
						if (tmpsock->CreateConnect(szAdrName, nport))
						{
							if (bId)
							{
								// wa@2005 -- added support for the AutoReconnectId
								// Set the ID for this client -- code taken from vncconndialog.cpp (ln:142)
								tmpsock->Send(szId, 250);
								tmpsock->SetTimeout(0);

								// adzm 2009-07-05 - repeater IDs
								// Add the new client to this server
								// adzm 2009-08-02
								_this->m_server->AddClient(tmpsock, !settings->getReverseAuthRequired(), TRUE, 0, NULL, szId, szAdrName, nport, true);
							}
							else {
								// Add the new client to this server
								// adzm 2009-08-02
								_this->m_server->AddClient(tmpsock, !settings->getReverseAuthRequired(), TRUE, 0, NULL, NULL, szAdrName, nport, true);
							}
						}
						else {
							delete tmpsock;
						}
					}
				}

				return 0;
			}
		}
		//////////////////////////////////////////////////////////////
		else {
		if (iMsg == postHelper::MENU_ADD_CLIENT_MSG || iMsg == postHelper::MENU_ADD_CLIENT_MSG_INIT)
		{
			if (iMsg == postHelper::MENU_ADD_CLIENT_MSG_INIT)
				_this->m_server->AutoReconnectAdr("");

			// Add Client message. This message includes an IP address
			// of a listening client, to which we should connect.

			//adzm 2009-06-20 - Check for special add repeater client message
			if (wParam == 0xFFFFFFFF && (ULONG)lParam == 0xFFFFFFFF) {


//////////////////////////////////////////////////////////////////////////////////////
				if (strlen(g_szRepeaterHost) > 0 && (strlen(_this->m_server->AutoReconnectId()) > 0)) {
					int port;
					char actualhostname[_MAX_PATH];
					strcpy_s(actualhostname, g_szRepeaterHost);
					char* portp = strchr(actualhostname, ':');
					char finalidcode[_MAX_PATH];
					char idcode[MAX_PATH];
					strcpy_s(idcode, _this->m_server->AutoReconnectId());

					//adzm 2010-08 - this was sending uninitialized data over the wire
					ZeroMemory(finalidcode, sizeof(finalidcode));

					size_t i = 0;
					for (i = 0; i < strlen(_this->m_server->AutoReconnectId()); i++) {
						finalidcode[i] = toupper(idcode[i]);
					}
					finalidcode[i] = 0;
					if (0 != strncmp("ID:", idcode, 3)) {
						strcpy_s(finalidcode, "ID:");
						for (i = 0; i < strlen(idcode); i++) {
							finalidcode[i + 3] = toupper(idcode[i]);
						}
						finalidcode[i + 3] = 0;
					}


					port = INCOMING_PORT_OFFSET;
					if (portp)
					{
						*portp++ = '\0';
						if (*portp == ':') // Tight127 method
						{
							port = atoi(++portp);		// Port number after "::"
						}
						else // RealVNC method
						{
							if (atoi(portp) < 100)		// If < 100 after ":" -> display number
								port += atoi(portp);
							else
								port = atoi(portp);	    // If > 100 after ":" -> Port number
						}
					}
					VSocket* tmpsock;
					tmpsock = new VSocket;
					if (!tmpsock)
						return TRUE;

					tmpsock->Create();
					if (tmpsock->Connect(actualhostname, port)) {				
						tmpsock->Send(finalidcode, 250);
						tmpsock->SetTimeout(0);
						_this->m_server->AddClient(tmpsock, !settings->getReverseAuthRequired(), TRUE, 0, NULL, finalidcode, actualhostname, port, true);

					}
					else {
						// Print up an error message
						MessageBoxSecure(NULL,
							sz_ID_FAILED_CONNECT_LISTING_VIEW,
							sz_ID_OUTGOING_CONNECTION,
							MB_OK | MB_ICONEXCLAMATION);
						delete tmpsock;
					}
				}
				else {
					auto newconn = std::make_unique<vncConnDialog>(_this->m_server);
					if (newconn) {
						if (IDOK != newconn->DoDialog()) {
							if (settings->getScPrompt() && _this->m_server->AuthClientCount() == 0 && _this->m_server->UnauthClientCount() == 0) {
								PostMessage(hwnd, WM_COMMAND, ID_CLOSE, 0);
							}
						}
					}
				}
				return 0;
			}

			// If there is no IP address then show the connection dialog
			if (!lParam) {
				auto newconn = std::make_unique<vncConnDialog>(_this->m_server);
				if (newconn) {
					newconn->DoDialog();
					// winvnc -connect fixed
					// CHECH memeory leak
					// delete newconn;
				}
				return 0;
			}

			unsigned short nport = 0;
			char* nameDup = 0;
			char szAdrName[64]{};
			char szId[MAX_PATH] = { 0 };
			// sf@2003 - Values are already converted

			if (WaitForSingleObject(_this->m_server->retryThreadHandle, 0) == WAIT_OBJECT_0 && fShutdownOrdered)
				Sleep(5000);

			if ((_this->m_server->AutoReconnect() || _this->m_server->IdReconnect()) && strlen(_this->m_server->AutoReconnectAdr()) > 0)
			{
				struct in_addr address {};
				nport = _this->m_server->AutoReconnectPort();
				VCard32 ipaddress = VSocket::Resolve(_this->m_server->AutoReconnectAdr());
				unsigned long ipaddress_long = ipaddress;
				address.S_un.S_addr = ipaddress_long;
				char* name = inet_ntoa(address);
				if (name == 0)
					return 0;
				nameDup = _strdup(name);
				if (nameDup == 0)
					return 0;
				strcpy_s(szAdrName, nameDup);
				// Free the duplicate name
				if (nameDup != 0) free(nameDup);
			}
			else
			{
				// Get the IP address stringified
				struct in_addr address {};
				address.S_un.S_addr = lParam;
				char* name = inet_ntoa(address);
				if (name == 0)
					return 0;
				nameDup = _strdup(name);
				if (nameDup == 0)
					return 0;
				strcpy_s(szAdrName, nameDup);
				// Free the duplicate name
				if (nameDup != 0) free(nameDup);

				// Get the port number
				nport = (unsigned short)wParam;
				if (nport == 0)
					nport = INCOMING_PORT_OFFSET;
			}

			// wa@2005 -- added support for the AutoReconnectId
			// (but it's not required)
			bool bId = (strlen(_this->m_server->AutoReconnectId()) > 0);
			if (bId)
				strcpy_s(szId, _this->m_server->AutoReconnectId());

			// sf@2003
			// Stores the client adr/ports the first time we try to connect
			// This way we can call this message again later to reconnect with the same values
			if ((_this->m_server->AutoReconnect() || _this->m_server->IdReconnect()) && strlen(_this->m_server->AutoReconnectAdr()) == 0)
			{
				if (strlen(dnsname) > 0) _this->m_server->AutoReconnectAdr(dnsname);
				else
					_this->m_server->AutoReconnectAdr(szAdrName);
				strcpy_s(dnsname, "");

				_this->m_server->AutoReconnectPort(nport);
			}

			if (!fShutdownOrdered && _this->m_server->AutoReconnect())
			{
				_this->m_server->AutoConnectRetry();
			}
			else if (!fShutdownOrdered)
			{
				// Attempt to create a new socket
				VSocket* tmpsock;
				tmpsock = new VSocket;
				if (tmpsock) {
					{
						tmpsock->Create();
						if (tmpsock->Connect(szAdrName, nport)) {
							if (bId)
							{
								// wa@2005 -- added support for the AutoReconnectId
								// Set the ID for this client -- code taken from vncconndialog.cpp (ln:142)
								tmpsock->Send(szId, 250);
								tmpsock->SetTimeout(0);

								// adzm 2009-07-05 - repeater IDs
								// Add the new client to this server
								// adzm 2009-08-02
								_this->m_server->AddClient(tmpsock, !settings->getReverseAuthRequired(), TRUE, 0, NULL, szId, szAdrName, nport, true);
							}
							else {
								// Add the new client to this server
								// adzm 2009-08-02
								_this->m_server->AddClient(tmpsock, !settings->getReverseAuthRequired(), TRUE, 0, NULL, NULL, szAdrName, nport, true);
							}
						}
						else {
							delete tmpsock;
						}
					}
				}
			}

			return 0;
		}
	}

		// Process File Transfer asynchronous Send Packet Message
		if (iMsg == postHelper::FileTransferSendPacketMessage)
		{
			vncClient* pClient = (vncClient*)wParam;
			if (_this->m_server->IsClient(pClient)) pClient->SendFileChunk();
		}

	}

	// Message not recognised
	return DefWindowProc(hwnd, iMsg, wParam, lParam);
}

void vncMenu::updateUser(HWND hwnd)
{
	if (settings->RunningFromExternalService()) {
		strcpy_s(newuser, "");
		if (processHelper::CurrentUser((char*)&newuser, sizeof(newuser))) {
			// Check whether the user name has changed!
			if (_stricmp(newuser, m_username) != 0) {
				Sleep(1000);
				vnclog.Print(LL_INTINFO, VNCLOG("user name has changed\n"));
				// User has changed!
				strcpy_s(m_username, newuser);
				// Order impersonation thread killing
				PostQuitMessage(0);
			}
		}
	}
}
