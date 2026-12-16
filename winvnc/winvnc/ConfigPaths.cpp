// SPDX-License-Identifier: GPL-3.0-or-later

#include "ConfigPaths.h"
#include <shlobj.h>
#include <sddl.h>
#include <stdio.h>
#include "common/branding.h"

bool IsReadableFile(const char* path)
{
	HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (h == INVALID_HANDLE_VALUE)
		return false;
	CloseHandle(h);
	return true;
}

bool IsPortableMode(const char* appFolder)
{
	char marker[MAX_PATH];
	if (_snprintf_s(marker, sizeof(marker), _TRUNCATE, "%s\\%s", appFolder, NXVNC_PORTABLE_MARKER) < 0)
		return false;
	return IsReadableFile(marker);
}

ConfigLocation GetConfigLocation(int csidl)
{
	ConfigLocation loc{};
	char base[MAX_PATH]{};
	if (SHGetFolderPathA(NULL, csidl, NULL, 0, base) != S_OK)
		return loc;
	if (_snprintf_s(loc.folder, sizeof(loc.folder), _TRUNCATE, "%s\\" NXVNC_VENDOR_FOLDER "\\" NXVNC_PRODUCT_FOLDER, base) < 0
		|| _snprintf_s(loc.ini, sizeof(loc.ini), _TRUNCATE, "%s\\" NXVNC_INI_NAME, loc.folder) < 0)
		return ConfigLocation{};
	return loc;
}

static bool CreateFolder(const char* path, LPSECURITY_ATTRIBUTES sa)
{
	return CreateDirectoryA(path, sa) || GetLastError() == ERROR_ALREADY_EXISTS;
}

bool CreateSharedConfigFolder()
{
	ConfigLocation loc = GetConfigLocation(CSIDL_COMMON_APPDATA);
	if (loc.folder[0] == '\0') {
		SetLastError(ERROR_PATH_NOT_FOUND);
		return false;
	}

	char parent[MAX_PATH];
	strcpy_s(parent, loc.folder);
	*strrchr(parent, '\\') = '\0';
	if (!CreateFolder(parent, NULL))
		return false;

	PSECURITY_DESCRIPTOR sd = NULL;
	if (!ConvertStringSecurityDescriptorToSecurityDescriptorA("D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;FRFX;;;BU)",
		SDDL_REVISION_1, &sd, NULL))
		return false;
	SECURITY_ATTRIBUTES sa = { sizeof(sa), sd, FALSE };
	bool ok = CreateFolder(loc.folder, &sa);
	DWORD error = GetLastError();
	LocalFree(sd);
	SetLastError(error);
	return ok;
}
