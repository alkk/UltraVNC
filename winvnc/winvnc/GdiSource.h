// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
//

#pragma once

#include "CaptureSource.h"

class vncDesktop;

// GDI BitBlt polling: each pass scans the whole area for changes.
class GdiSource : public CaptureSource
{
public:
	explicit GdiSource(vncDesktop* desktop) : m_desktop(desktop) {}

	HRESULT start(const rfb::Rect& area) override;
	bool ready() const override { return m_complete && !m_passFailed; }
	PrepareResult prepare() override { return { Prepared::Frames, S_OK }; }
	void commit(rfb::Region2D& region) override;
	void finish() override {}
	void stop() override {}
	const char* name() const override { return "GDI"; }
	bool takeExactCheck() override;

private:
	vncDesktop* m_desktop;
	int m_passesSinceFullCheck = 0;
	// The periodic full check is exact: a sampled one compares the same pixels every
	// time on a static screen.
	bool m_exactCheck = false;
	// A full-area blit succeeded since start.
	bool m_complete = false;
	// A blit of this pass failed, so the DIB is stale where the region says it changed.
	bool m_passFailed = false;
	DWORD m_lastAlphaRemoval = 0;
};
