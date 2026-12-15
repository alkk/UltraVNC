// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999-2002 Vdacc-VNC & eSVNC Projects. All Rights Reserved.
//


// System headers
#include <assert.h>
#include "stdhdrs.h"

// Custom headers
//#include <WinAble.h>
#include <omnithread.h>
#include "winvnc.h"
#include "vncserver.h"
#include "vnckeymap.h"
#include "rfbRegion.h"
#include "rfbRect.h"
#include "vncdesktop.h"

#include "mmsystem.h" // sf@2002
#include "TextChat.h" // sf@2002
#include "vncdesktopthread.h"
#include "common/win32_helpers.h"

void 
vncDesktop::Checkmonitors()
{
	nr_monitors = 0;
	int nr = 1;
	DISPLAY_DEVICE dd;
	ZeroMemory(&dd, sizeof(dd));
	dd.cb = sizeof(dd);
	for (int i = 0; EnumDisplayDevicesA(NULL, i, &dd, 0); i++) {
		if ((dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) && !(dd.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER)) {
			DEVMODE devMode;
			devMode.dmSize = sizeof(DEVMODE);
			EnumDisplaySettings(dd.DeviceName, ENUM_CURRENT_SETTINGS, &devMode);
			nr_monitors++;
			if (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) {
				mymonitor[MULTI_MON_PRIMARY].offsetx = devMode.dmPosition.x;
				mymonitor[MULTI_MON_PRIMARY].offsety = devMode.dmPosition.y;
				mymonitor[MULTI_MON_PRIMARY].Width = devMode.dmPelsWidth;
				mymonitor[MULTI_MON_PRIMARY].Height = devMode.dmPelsHeight;
				mymonitor[MULTI_MON_PRIMARY].Depth = devMode.dmBitsPerPel;
			}
			else {
				mymonitor[nr].offsetx = devMode.dmPosition.x;
				mymonitor[nr].offsety = devMode.dmPosition.y;
				mymonitor[nr].Width = devMode.dmPelsWidth;
				mymonitor[nr].Height = devMode.dmPelsHeight;
				mymonitor[nr].Depth = devMode.dmBitsPerPel;
				nr++;
			}
		}
	}
	mymonitor[MULTI_MON_ALL].offsetx = GetSystemMetrics(SM_XVIRTUALSCREEN);
	mymonitor[MULTI_MON_ALL].offsety = GetSystemMetrics(SM_YVIRTUALSCREEN);
	mymonitor[MULTI_MON_ALL].Width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
	mymonitor[MULTI_MON_ALL].Height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
	mymonitor[MULTI_MON_ALL].Depth = mymonitor[MULTI_MON_PRIMARY].Depth;//depth primary monitor is used
}