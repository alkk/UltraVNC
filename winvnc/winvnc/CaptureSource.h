// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
//

#pragma once

#include <windows.h>
#include "rfbRegion.h"

// A source of screen pixels for the desktop thread. One pass calls prepare()
// without the update lock, commit() under it and finish() after it.
class CaptureSource
{
public:
	enum class Prepared { Nothing, Frames, Failed };
	struct PrepareResult {
		Prepared kind;
		HRESULT error;
	};

	virtual ~CaptureSource() = default;
	// area is the captured area in desktop coordinates. Never waits.
	virtual HRESULT start(const rfb::Rect& area) = 0;
	// The DIB holds a complete image of the area.
	virtual bool ready() const = 0;
	virtual PrepareResult prepare() = 0;
	// Writes all pixels into the DIB and adds the region that may have changed.
	virtual void commit(rfb::Region2D& region) = 0;
	// Releases what prepare() acquired, also after a pass that stopped early.
	virtual void finish() = 0;
	virtual void stop() = 0;
	virtual const char* name() const = 0;
	// Window moves become RFB CopyRect.
	virtual bool usesCopyRects() const { return true; }
	// The last commit wants its region compared pixel by pixel. Reading clears it.
	virtual bool takeExactCheck() { return false; }
};
