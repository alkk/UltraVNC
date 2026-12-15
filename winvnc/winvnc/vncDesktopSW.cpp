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
#include <omnithread.h>
#include "winvnc.h"
#include "vncserver.h"
#include "rfbRegion.h"
#include "rfbRect.h"
#include "vncdesktop.h"



rfb::Rect vncDesktop::GetSize()
{
	m_SWOffsetx = 0;
	m_SWOffsety = 0;
	return rfb::Rect(0, 0, m_scrinfo.framebufferWidth, m_scrinfo.framebufferHeight);
}

void
vncDesktop::SetBitmapRectOffsetAndClipRect(int offesetx, int offsety, int width, int height)
{
	if (width == 0)
		width = mymonitor[MULTI_MON_ALL].Width;
	if (height == 0)
		height = mymonitor[MULTI_MON_ALL].Height;

	if (show_all_monitors) {
		m_ScreenOffsetx = mymonitor[MULTI_MON_ALL].offsetx;
		m_ScreenOffsety = mymonitor[MULTI_MON_ALL].offsety;
	}
	else {
		m_ScreenOffsetx = mymonitor[MULTI_MON_PRIMARY].offsetx;
		m_ScreenOffsety = mymonitor[MULTI_MON_PRIMARY].offsety;
	}
	m_bmrect = rfb::Rect(offesetx, offsety, width, height);
	m_SWOffsetx = m_bmrect.tl.x;
	m_SWOffsety = m_bmrect.tl.y;
	m_Cliprect.tl.x = 0;
	m_Cliprect.tl.y = 0;
	m_Cliprect.br.x = m_bmrect.br.x;
	m_Cliprect.br.y = m_bmrect.br.y;
}

