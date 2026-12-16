// SPDX-License-Identifier: GPL-3.0-or-later

#include <winsock2.h>
#include <windows.h>
#include <intrin.h>
#include <shlobj.h>
#include <stdio.h>
#include <string.h>
#include "PasswordTool.h"
#include "ConfigPaths.h"
#include "vncauth.h"
#include "common/inifile.h"

static unsigned short getVolumeHash()
{
	DWORD serialNum = 0;
	GetVolumeInformation("c:\\", NULL, 0, &serialNum, NULL, NULL, NULL, 0);
	return (unsigned short)((serialNum + (serialNum >> 16)) & 0xFFFF);
}

static unsigned short getCpuHash()
{
	int cpuinfo[4] = { 0, 0, 0, 0 };
	__cpuid(cpuinfo, 0);
	unsigned short hash = 0;
	unsigned short* ptr = (unsigned short*)(&cpuinfo[0]);
	for (int i = 0; i < 8; i++)
		hash += ptr[i];
	return hash;
}

void vncSetMachineKey()
{
	unsigned char key[8] = { 23,82,107,6,35,78,88,7 };
	SYSTEM_INFO siSysInfo;
	GetSystemInfo(&siSysInfo);
	key[0] = LOBYTE((siSysInfo.dwOemId + siSysInfo.dwNumberOfProcessors + siSysInfo.dwProcessorType));
	key[1] = LOBYTE(getVolumeHash());
	key[2] = LOBYTE(getCpuHash());
	key[3] = HIBYTE((siSysInfo.dwOemId + siSysInfo.dwNumberOfProcessors + siSysInfo.dwProcessorType));
	key[4] = HIBYTE(getVolumeHash());
	key[5] = HIBYTE(getCpuHash());
	vncSetDynKey(key);
}

// Same rule as the installer's /setpasswd check for a supplied password.
static bool IsValidPassword(const char* password)
{
	if (password == NULL || password[0] == '-')
		return false;
	size_t len = strlen(password);
	if (len < 1 || len > MAXPWLEN || password[len - 1] == '\\')
		return false;
	for (size_t i = 0; i < len; i++) {
		if (password[i] < 0x20 || password[i] > 0x7E || password[i] == '"')
			return false;
	}
	return true;
}

int RunSetPasswd(const char* password)
{
	if (!IsValidPassword(password))
		return 1;

	ConfigLocation shared = GetConfigLocation(CSIDL_COMMON_APPDATA);
	if (shared.ini[0] == '\0')
		return 1;
	if (!IsReadableFile(shared.ini) && !CreateSharedConfigFolder())
		return 1;

	IniFile ini;
	ini.setIniFile(shared.ini);
	bool secure = ini.ReadInt("admin", "Secure", 0) != 0;
	if (secure)
		vncSetMachineKey();

	char record[MAXPWLEN];
	vncEncryptPasswd((char*)password, record, secure);
	return ini.WritePassword(record) ? 0 : 1;
}
