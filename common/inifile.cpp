// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999-2002 Vdacc-VNC & eSVNC Projects. All Rights Reserved.
//


//#include "stdhdrs.h"
#include "inifile.h"
#pragma warning( disable : 4100 )

IniFile::IniFile()
{
}

void IniFile::setIniFile(char* iniFile)
{
	strcpy_s(strIniFile, iniFile);
}

IniFile::~IniFile()
{
}

bool
IniFile::WriteString(const char*key1, const char*key2,char *value)
{
	//vnclog.Print(LL_INTERR, VNCLOG("%s \n"),strIniFile);
	return (FALSE != WritePrivateProfileString(key1,key2, value,strIniFile));
}

bool
IniFile::WriteInt(const char*key1, const char*key2,int value)
{
	char       buf[32];
	wsprintf(buf, "%d", value);
	//vnclog.Print(LL_INTERR, VNCLOG("%s \n"),strIniFile);
	int result=WritePrivateProfileString(key1,key2, buf,strIniFile);
	if (result==0) return false;
	return true;
}

int
IniFile::ReadInt(const char*key1, const char*key2,int Defaultvalue)
{
	//vnclog.Print(LL_INTERR, VNCLOG("%s \n"),strIniFile);
	return GetPrivateProfileInt(key1, key2, Defaultvalue, strIniFile);
}

void
IniFile::ReadString(const char*key1, const char*key2,char *value,int valuesize)
{
	//vnclog.Print(LL_INTERR, VNCLOG("%s \n"),strIniFile);
	GetPrivateProfileString(key1,key2, "",value,valuesize,strIniFile);
}

bool
IniFile::ReadPassword(char *value,int valuesize)
{
	return FALSE != GetPrivateProfileStruct(NXVNC_INI_SECTION,"passwd",value,8,strIniFile);
}

bool
IniFile::ReadPasswordViewOnly(char *value,int valuesize) //PGM
{ 
	return FALSE != GetPrivateProfileStruct(NXVNC_INI_SECTION,"passwd2",value,8,strIniFile); //PGM
}

bool
IniFile::WritePassword(const char *value)
{
	return (FALSE != WritePrivateProfileStruct(NXVNC_INI_SECTION,"passwd", (LPVOID)value,8,strIniFile));
}

bool 
IniFile::WritePasswordViewOnly(const char*value)
{ 
	return (FALSE != WritePrivateProfileStruct(NXVNC_INI_SECTION,"passwd2", (LPVOID)value,8,strIniFile));
} 

bool
IniFile::ClearPassword()
{
	return (FALSE != WritePrivateProfileString(NXVNC_INI_SECTION, "passwd", NULL, strIniFile));
}

bool
IniFile::ClearPasswordViewOnly()
{
	return (FALSE != WritePrivateProfileString(NXVNC_INI_SECTION, "passwd2", NULL, strIniFile));
}

bool IniFile::IsWritable()
{
    bool writable = WriteInt("Permissions", "isWritable",1);
    if (writable)
        WritePrivateProfileSection("Permissions", "", strIniFile);

    return writable;
}

void
IniFile::ReadHash(char* value, int valuesize)
{
	GetPrivateProfileStruct(NXVNC_INI_SECTION, "hash", value, valuesize, strIniFile);
}

bool
IniFile::WriteHash(char* value, int valuesize)
{
	return (FALSE != WritePrivateProfileStruct(NXVNC_INI_SECTION, "hash", value, valuesize, strIniFile));
}