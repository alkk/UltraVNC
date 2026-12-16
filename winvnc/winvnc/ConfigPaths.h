// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <windows.h>

struct ConfigLocation
{
	char folder[MAX_PATH];
	char ini[MAX_PATH];
};

bool IsReadableFile(const char* path);
bool IsPortableMode(const char* appFolder);

// <csidl folder>\NetXMS\VNC Server; touches nothing on disk.
ConfigLocation GetConfigLocation(int csidl);

// Creates ProgramData\NetXMS with the inherited ACL and its "VNC Server" leaf
// with a protected ACL that lets only SYSTEM and Administrators write. A folder
// that already exists is accepted as it is, with its ACL unchanged.
// On failure GetLastError() tells why.
bool CreateSharedConfigFolder();
