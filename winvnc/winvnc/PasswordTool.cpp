// SPDX-License-Identifier: GPL-3.0-or-later

#include <winsock2.h>
#include <windows.h>
#include <bcrypt.h>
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

// Same rule as the installer's /setpasswd check.
static bool IsValidPassword(const char* password)
{
	size_t len = strlen(password);
	if (len < 1 || len > MAXPWLEN || password[len - 1] == '\\')
		return false;
	for (size_t i = 0; i < len; i++) {
		if (password[i] < 0x20 || password[i] > 0x7E || password[i] == '"')
			return false;
	}
	return true;
}

static bool GenerateRandomPassword(char* password)
{
	static const char alphanum[] =
		"0123456789"
		"ABCDEFGHIJKLMNOPQRSTUVWXYZ"
		"abcdefghijklmnopqrstuvwxyz";
	const unsigned int nAlpha = (unsigned int)(sizeof(alphanum) - 1);
	// Reject bytes past the last whole multiple of 62 to avoid modulo bias.
	const unsigned int limit = (256 / nAlpha) * nAlpha;

	for (int i = 0; i < MAXPWLEN; i++) {
		unsigned char b;
		do {
			if (BCryptGenRandom(NULL, &b, 1, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
				return false;
		} while (b >= limit);
		password[i] = alphanum[b % nAlpha];
	}
	password[MAXPWLEN] = '\0';
	return true;
}

static bool IsValidRecord(const char* record)
{
	for (int i = 0; i < MAXPWLEN; i++) {
		if (record[i] != 0)
			return true;
	}
	return false;
}

typedef bool (IniFile::*ReadRecord)(char*, int);
typedef bool (IniFile::*WriteRecord)(const char*);

static bool FillMissingSlot(IniFile& ini, ReadRecord read, WriteRecord write, bool secure)
{
	char record[MAXPWLEN] = {};
	if ((ini.*read)(record, MAXPWLEN) && IsValidRecord(record))
		return true;
	char password[MAXPWLEN + 1];
	if (!GenerateRandomPassword(password))
		return false;
	vncEncryptPasswd(password, record, secure);
	SecureZeroMemory(password, sizeof(password));
	return (ini.*write)(record);
}

int RunSetPasswd(const char* appFolder, const char* password)
{
	bool random = password == NULL || password[0] == '\0' || strcmp(password, "-random") == 0;
	if (!random && !IsValidPassword(password))
		return 1;

	char iniPath[MAX_PATH];
	if (IsPortableMode(appFolder)) {
		if (_snprintf_s(iniPath, sizeof(iniPath), _TRUNCATE, "%s\\%s", appFolder, INIFILE_NAME) < 0)
			return 1;
	}
	else {
		ConfigLocation shared = GetConfigLocation(CSIDL_COMMON_APPDATA);
		if (shared.ini[0] == '\0')
			return 1;
		if (!IsReadableFile(shared.ini) && !CreateSharedConfigFolder())
			return 1;
		strcpy_s(iniPath, shared.ini);
	}

	IniFile ini;
	ini.setIniFile(iniPath);
	bool secure = ini.ReadInt("admin", "Secure", 0) != 0;
	if (secure)
		vncSetMachineKey();

	if (random) {
		return FillMissingSlot(ini, &IniFile::ReadPassword, &IniFile::WritePassword, secure)
			&& FillMissingSlot(ini, &IniFile::ReadPasswordViewOnly, &IniFile::WritePasswordViewOnly, secure) ? 0 : 1;
	}

	char record[MAXPWLEN];
	vncEncryptPasswd((char*)password, record, secure);
	return ini.WritePassword(record) ? 0 : 1;
}
