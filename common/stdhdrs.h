// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999-2002 Vdacc-VNC & eSVNC Projects. All Rights Reserved.
//


#define _WIN32_WINDOWS 0x0510
#define WINVER 0x0500

#include <winsock2.h>
#include <ws2ipdef.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <process.h>
#include <assert.h>
#include <crtdbg.h>
#include <locale.h>
#include <time.h>
#include <tchar.h>
#include <windows.h>
#include <io.h>
 
#include "rfb.h"


