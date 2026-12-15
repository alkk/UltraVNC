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
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <vector>

class vncDesktop;

// DXGI Desktop Duplication of every output that meets the captured area.
class DxgiSource : public CaptureSource
{
public:
	// A candidate seeds beside the live GDI source: prepare acquires and releases
	// frames and never needs a commit, until promote().
	explicit DxgiSource(vncDesktop* desktop, bool candidate = false) : m_desktop(desktop), m_candidate(candidate) {}
	~DxgiSource() override { stop(); }

	HRESULT start(const rfb::Rect& area) override;
	bool ready() const override;
	PrepareResult prepare() override;
	void commit(rfb::Region2D& region) override;
	void finish() override;
	void stop() override;
	const char* name() const override { return "DXGI"; }
	bool usesCopyRects() const override { return false; }
	// The GDI fill stays pending until the first live commit: the candidate's last
	// acquire can consume a change that no GDI poll captured.
	void promote() { m_candidate = false; }

private:
	struct Output {
		Microsoft::WRL::ComPtr<ID3D11Device> device;
		Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
		Microsoft::WRL::ComPtr<IDXGIOutputDuplication> duplication;
		Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
		DXGI_OUTDUPL_DESC desc{};
		RECT desktop{};
		// The size of the acquired frame texture, unrotated.
		int width = 0;
		int height = 0;
		bool seeded = false;
		// The pass state between prepare and finish.
		bool acquired = false;
		Microsoft::WRL::ComPtr<ID3D11Texture2D> frame;
		bool mapped = false;
		bool seedFrame = false;
		// The whole output is new: a seed frame, or a frame without rectangles.
		bool whole = false;
		D3D11_MAPPED_SUBRESOURCE map{};
		std::vector<DXGI_OUTDUPL_MOVE_RECT> moves;
		std::vector<RECT> dirty;
		bool updated() const { return whole || !moves.empty() || !dirty.empty(); }
	};

	HRESULT duplicate(IDXGIAdapter1* adapter, IDXGIOutput* output, const DXGI_OUTPUT_DESC& desc);
	HRESULT acquire(size_t index);
	HRESULT readBack(Output& output);
	bool pointerSeparate();

	vncDesktop* m_desktop;
	bool m_candidate;
	rfb::Rect m_area;
	std::vector<Output> m_outputs;
	// Armed by the first prepare: Startup can come seconds before the first pass.
	ULONGLONG m_seedDeadline = 0;
	bool m_ready = false;
	// The first commit fills the DIB with GDI, so it holds a complete image while
	// the outputs seed; parts of the area no output covers keep it. start() runs
	// outside the update lock when GDI retries DXGI, so it does not write the DIB.
	bool m_fillPending = false;
	// A GDI blit of a pass failed after DXGI had consumed its damage: the next
	// prepare fails, so GDI takes over with a full check.
	bool m_failed = false;
	HRESULT m_failure = S_OK;
	// The pointer as DXGI reports it: the output that reported it last, as the
	// Desktop Duplication sample tracks it.
	bool m_pointerKnown = false;
	bool m_pointerVisible = false;
	size_t m_pointerOwner = 0;
	LONGLONG m_pointerTime = 0;
	// GetCursorInfo shows the pointer on a duplicated output and DXGI has not
	// confirmed it as separate there: the image can contain it, so the pass takes
	// DXGI's changed areas with GDI instead.
	bool m_pointerUnconfirmed = false;
};
