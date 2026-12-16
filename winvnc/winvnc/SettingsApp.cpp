// SPDX-License-Identifier: GPL-3.0-or-later

#include "stdhdrs.h"
#include "common/branding.h"
#include <commctrl.h>
#include <shlobj.h>
#include "ConfigPaths.h"
#include "PasswordTool.h"
#include "SettingsManager.h"
#include "PropertiesDialog.h"

HINSTANCE hInstResDLL;
char winvncFolder[MAX_PATH];
char configFile[MAX_PATH];

static int Fail(const char* what, DWORD error)
{
	char message[512];
	_snprintf_s(message, _TRUNCATE, "%s: %s.", what, ErrorText(error).c_str());
	MessageBoxA(NULL, message, NXVNC_PRODUCT_NAME " - Settings", MB_OK | MB_ICONERROR);
	return 1;
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, PSTR, int)
{
	SetDllDirectory(TEXT(""));
	SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
	hInstResDLL = hInstance;

	HANDLE mutex = CreateMutexA(NULL, FALSE, NXVNC_SETTINGS_MUTEX);
	if (!mutex)
		return Fail("Cannot create the setup marker", GetLastError());

	DWORD length = GetModuleFileNameA(NULL, winvncFolder, MAX_PATH);
	if (length == 0 || length >= MAX_PATH)
		return Fail("Cannot resolve the program folder", length ? ERROR_FILENAME_EXCED_RANGE : GetLastError());
	if (char* slash = strrchr(winvncFolder, '\\'))
		*slash = '\0';

	ConfigLocation shared = GetConfigLocation(CSIDL_COMMON_APPDATA);
	if (shared.ini[0] == '\0')
		return Fail("Cannot resolve the configuration path", ERROR_PATH_NOT_FOUND);
	if (!IsReadableFile(shared.ini)) {
		// Loading an unreadable INI would show defaults, and Save would write them over it.
		DWORD error = GetLastError();
		if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND)
			return Fail("Cannot read the configuration file", error);
		if (!CreateSharedConfigFolder())
			return Fail("Cannot create the configuration folder", GetLastError());
	}
	strcpy_s(configFile, shared.ini);

	INITCOMMONCONTROLSEX controls = { sizeof(controls),
		ICC_STANDARD_CLASSES | ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES };
	InitCommonControlsEx(&controls);
	vncSetMachineKey();

	settings = SettingsManager::getInstance();
	settings->Initialize(configFile);
	PropertiesDialog dialog;
	int result = dialog.ShowDialog();
	if (result == -1)
		Fail("Cannot open the settings window", GetLastError());

	delete settings;
	CloseHandle(mutex);
	return result == -1 ? 1 : 0;
}
