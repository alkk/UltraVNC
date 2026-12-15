// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
//

#include "stdhdrs.h"
#include "GdiSource.h"
#include "vncdesktop.h"
#include "vncOSVersion.h"

HRESULT GdiSource::start(const rfb::Rect&)
{
	m_passesSinceFullCheck = 0;
	// A window may have moved while another source captured: CalcCopyRects must not
	// copy from its old place.
	m_desktop->m_foreground_window_rect.clear();
	m_complete = false;
	m_passFailed = false;
	return S_OK;
}

bool GdiSource::takeExactCheck()
{
	const bool exact = m_exactCheck;
	m_exactCheck = false;
	return exact;
}

void GdiSource::commit(rfb::Region2D& region)
{
	m_desktop->m_buffer.SetAccuracy(8);
	rfb::Rect area = m_desktop->GetSize();
	m_passFailed = false;
	// Queued before the capture, so a failed fallback blit of the full area keeps it pending.
	if (++m_passesSinceFullCheck > 20) {
		region.assign_union(m_desktop->m_Cliprect);
		m_passesSinceFullCheck = 0;
		m_exactCheck = true;
	}
	if (m_desktop->FastDetectChanges(region, area, 0, true))
		m_complete = true;
	else {
		rfb::RectVector rects;
		region.intersect(m_desktop->m_Cliprect).get_rects(rects, 1, 1);
		for (const rfb::Rect& rect : rects)
			if (!m_desktop->BlitScreen(rect, m_desktop->m_ScreenOffsetx, m_desktop->m_ScreenOffsety))
				m_passFailed = true;
	}

	if (VNC_OSVersion::getInstance()->OS_WINPE) {
		const DWORD now = GetTickCount();
		if (now - m_lastAlphaRemoval > 5000) {
			m_lastAlphaRemoval = now;
			VNC_OSVersion::getInstance()->removeAlpha();
		}
	}
}
