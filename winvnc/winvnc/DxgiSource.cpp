// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
//

#include "stdhdrs.h"
#include "DxgiSource.h"
#include "CaptureGeometry.h"
#include "vncdesktop.h"
#include <algorithm>

using Microsoft::WRL::ComPtr;

namespace {
// The first frames after DuplicateOutput can be black or partial, so an output
// gets this long to give a frame that was presented.
const ULONGLONG SeedTimeoutMs = 2000;

capture_geometry::Rotation ToRotation(DXGI_MODE_ROTATION rotation)
{
	switch (rotation) {
	case DXGI_MODE_ROTATION_ROTATE90: return capture_geometry::Rotation::Rotate90;
	case DXGI_MODE_ROTATION_ROTATE180: return capture_geometry::Rotation::Rotate180;
	case DXGI_MODE_ROTATION_ROTATE270: return capture_geometry::Rotation::Rotate270;
	default: return capture_geometry::Rotation::None;
	}
}
}

HRESULT DxgiSource::start(const rfb::Rect& area)
{
	stop();
	m_area = area;
	if (m_desktop->m_DIBbits == NULL || m_desktop->m_bminfo.bmi.bmiHeader.biBitCount != 32)
		return E_UNEXPECTED;

	ComPtr<IDXGIFactory1> factory;
	HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(factory.GetAddressOf()));
	if (FAILED(hr))
		return hr;

	ComPtr<IDXGIAdapter1> adapter;
	for (UINT a = 0; (hr = factory->EnumAdapters1(a, adapter.ReleaseAndGetAddressOf())) != DXGI_ERROR_NOT_FOUND; a++) {
		if (FAILED(hr)) {
			stop();
			return hr;
		}
		ComPtr<IDXGIOutput> output;
		for (UINT o = 0; (hr = adapter->EnumOutputs(o, output.ReleaseAndGetAddressOf())) != DXGI_ERROR_NOT_FOUND; o++) {
			// Session 0 gives DXGI_ERROR_NOT_CURRENTLY_AVAILABLE.
			if (FAILED(hr)) {
				stop();
				return hr;
			}
			DXGI_OUTPUT_DESC desc;
			if (FAILED(output->GetDesc(&desc)) || !desc.AttachedToDesktop)
				continue;
			const RECT& r = desc.DesktopCoordinates;
			if (r.right <= area.tl.x || r.left >= area.br.x || r.bottom <= area.tl.y || r.top >= area.br.y)
				continue;
			hr = duplicate(adapter.Get(), output.Get(), desc);
			if (FAILED(hr)) {
				stop();
				return hr;
			}
		}
	}
	if (m_outputs.empty())
		return DXGI_ERROR_NOT_FOUND;
	m_fillPending = true;
	return S_OK;
}

HRESULT DxgiSource::duplicate(IDXGIAdapter1* adapter, IDXGIOutput* output, const DXGI_OUTPUT_DESC& desc)
{
	Output out;
	out.desktop = desc.DesktopCoordinates;
	HRESULT hr = D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, NULL, 0, NULL, 0, D3D11_SDK_VERSION,
		out.device.GetAddressOf(), NULL, out.context.GetAddressOf());
	if (FAILED(hr))
		return hr;
	ComPtr<IDXGIOutput1> output1;
	hr = output->QueryInterface(__uuidof(IDXGIOutput1), reinterpret_cast<void**>(output1.GetAddressOf()));
	if (FAILED(hr))
		return hr;
	hr = output1->DuplicateOutput(out.device.Get(), out.duplication.GetAddressOf());
	if (FAILED(hr))
		return hr;
	out.duplication->GetDesc(&out.desc);
	m_outputs.push_back(std::move(out));
	return S_OK;
}

bool DxgiSource::ready() const
{
	return m_ready && !m_failed;
}

DxgiSource::PrepareResult DxgiSource::prepare()
{
	if (m_failed)
		return { Prepared::Failed, m_failure };
	const ULONGLONG now = GetTickCount64();
	if (m_seedDeadline == 0)
		m_seedDeadline = now + SeedTimeoutMs;

	bool updated = false;
	for (size_t i = 0; i < m_outputs.size(); i++) {
		const HRESULT hr = acquire(i);
		if (FAILED(hr))
			return { Prepared::Failed, hr };
		updated = updated || m_outputs[i].updated();
	}
	if (!m_ready && now > m_seedDeadline &&
		std::any_of(m_outputs.begin(), m_outputs.end(), [](const Output& o) { return !o.seeded && !o.seedFrame; }))
		return { Prepared::Failed, DXGI_ERROR_WAIT_TIMEOUT };

	// The live source captures every change this acquire consumes, so a candidate
	// only needs its outputs to present once.
	if (m_candidate) {
		for (Output& output : m_outputs)
			if (output.seedFrame)
				output.seeded = true;
		m_ready = std::all_of(m_outputs.begin(), m_outputs.end(), [](const Output& o) { return o.seeded; });
		finish();
		return { Prepared::Nothing, S_OK };
	}

	// An image with the pointer in it would show it twice, or to a rich-cursor viewer.
	// Until DXGI confirms a separate pointer, commit takes the changed areas with GDI,
	// which never contains the pointer, and the image is not read back.
	m_pointerUnconfirmed = !pointerSeparate();
	if (!m_pointerUnconfirmed) {
		for (Output& output : m_outputs) {
			if (!output.updated())
				continue;
			const HRESULT hr = readBack(output);
			if (FAILED(hr))
				return { Prepared::Failed, hr };
		}
	}
	return { updated || m_fillPending ? Prepared::Frames : Prepared::Nothing, S_OK };
}

bool DxgiSource::pointerSeparate()
{
	CURSORINFO cursor{};
	cursor.cbSize = sizeof(cursor);
	if (!GetCursorInfo(&cursor) || !(cursor.flags & CURSOR_SHOWING))
		return true;
	for (size_t i = 0; i < m_outputs.size(); i++)
		if (PtInRect(&m_outputs[i].desktop, cursor.ptScreenPos))
			return m_pointerKnown && m_pointerVisible && m_pointerOwner == i;
	return true;
}

HRESULT DxgiSource::acquire(size_t index)
{
	Output& output = m_outputs[index];
	DXGI_OUTDUPL_FRAME_INFO info;
	ComPtr<IDXGIResource> resource;
	HRESULT hr = output.duplication->AcquireNextFrame(0, &info, resource.GetAddressOf());
	if (hr == DXGI_ERROR_WAIT_TIMEOUT)
		return S_OK;
	if (FAILED(hr))
		return hr;
	output.acquired = true;

	// As the Desktop Duplication sample: a hidden report counts only from the output
	// that reported the pointer last. A report from another output counts only if it
	// is newer than the last accepted one, also when that one was hidden.
	if (info.LastMouseUpdateTime.QuadPart != 0) {
		const bool visible = info.PointerPosition.Visible != FALSE;
		const bool fromOwner = !m_pointerKnown || m_pointerOwner == index;
		const bool stale = !fromOwner && m_pointerTime > info.LastMouseUpdateTime.QuadPart;
		if ((visible || fromOwner) && !stale) {
			m_pointerKnown = true;
			m_pointerVisible = visible;
			m_pointerOwner = index;
			m_pointerTime = info.LastMouseUpdateTime.QuadPart;
		}
	}

	// A pointer-only frame has no image update.
	if (info.AccumulatedFrames == 0)
		return S_OK;

	hr = resource->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(output.frame.GetAddressOf()));
	if (FAILED(hr))
		return hr;
	// The frame is unrotated; DXGI_OUTDUPL_DESC.ModeDesc can be in desktop orientation.
	D3D11_TEXTURE2D_DESC frameDesc;
	output.frame->GetDesc(&frameDesc);
	const bool turned = output.desc.Rotation == DXGI_MODE_ROTATION_ROTATE90 || output.desc.Rotation == DXGI_MODE_ROTATION_ROTATE270;
	const LONG desktopWidth = output.desktop.right - output.desktop.left;
	const LONG desktopHeight = output.desktop.bottom - output.desktop.top;
	if ((LONG)(turned ? frameDesc.Height : frameDesc.Width) != desktopWidth || (LONG)(turned ? frameDesc.Width : frameDesc.Height) != desktopHeight) {
		vnclog.Print(LL_INTERR, VNCLOG("DXGI frame %ux%u, rotation %d, does not cover the output %ldx%ld\n"),
			frameDesc.Width, frameDesc.Height, (int)output.desc.Rotation, desktopWidth, desktopHeight);
		return DXGI_ERROR_ACCESS_LOST;
	}
	if (output.width == 0)
		vnclog.Print(LL_INTINFO, VNCLOG("DXGI output at %ld,%ld: frame %ux%u, mode %ux%u, rotation %d\n"),
			output.desktop.left, output.desktop.top, frameDesc.Width, frameDesc.Height,
			output.desc.ModeDesc.Width, output.desc.ModeDesc.Height, (int)output.desc.Rotation);
	output.width = (int)frameDesc.Width;
	output.height = (int)frameDesc.Height;

	if (!output.seeded) {
		// The first frames after DuplicateOutput can be black or partial.
		output.seedFrame = info.LastPresentTime.QuadPart != 0;
		output.whole = output.seedFrame;
		return S_OK;
	}
	// A changed image without rectangles: the changed area is not known.
	if (info.TotalMetadataBufferSize == 0) {
		output.whole = true;
		return S_OK;
	}

	std::vector<BYTE> metadata(info.TotalMetadataBufferSize);
	UINT size = 0;
	hr = output.duplication->GetFrameMoveRects((UINT)metadata.size(), reinterpret_cast<DXGI_OUTDUPL_MOVE_RECT*>(metadata.data()), &size);
	if (FAILED(hr))
		return hr;
	const DXGI_OUTDUPL_MOVE_RECT* moves = reinterpret_cast<const DXGI_OUTDUPL_MOVE_RECT*>(metadata.data());
	output.moves.assign(moves, moves + size / sizeof(DXGI_OUTDUPL_MOVE_RECT));
	hr = output.duplication->GetFrameDirtyRects((UINT)metadata.size(), reinterpret_cast<RECT*>(metadata.data()), &size);
	if (FAILED(hr))
		return hr;
	const RECT* dirty = reinterpret_cast<const RECT*>(metadata.data());
	output.dirty.assign(dirty, dirty + size / sizeof(RECT));
	return S_OK;
}

HRESULT DxgiSource::readBack(Output& output)
{
	D3D11_TEXTURE2D_DESC staging{};
	if (output.staging)
		output.staging->GetDesc(&staging);
	if (!output.staging || (int)staging.Width != output.width || (int)staging.Height != output.height) {
		output.staging.Reset();
		staging = D3D11_TEXTURE2D_DESC{};
		staging.Width = output.width;
		staging.Height = output.height;
		staging.MipLevels = 1;
		staging.ArraySize = 1;
		staging.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
		staging.SampleDesc.Count = 1;
		staging.Usage = D3D11_USAGE_STAGING;
		staging.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		const HRESULT hr = output.device->CreateTexture2D(&staging, NULL, output.staging.GetAddressOf());
		if (FAILED(hr))
			return hr;
	}
	output.context->CopyResource(output.staging.Get(), output.frame.Get());
	const HRESULT hr = output.context->Map(output.staging.Get(), 0, D3D11_MAP_READ, 0, &output.map);
	if (FAILED(hr))
		return hr;
	output.mapped = true;
	return S_OK;
}

void DxgiSource::commit(rfb::Region2D& region)
{
	m_desktop->m_buffer.SetAccuracy(1);
	const capture_geometry::AreaBuffer buffer{ static_cast<uint8_t*>(m_desktop->m_DIBbits), (size_t)m_desktop->m_bytesPerRow,
		{ m_area.tl.x, m_area.tl.y, m_area.br.x, m_area.br.y } };
	// GDI batches BitBlt: drain earlier work, so the flush below reports only these blits.
	if (m_pointerUnconfirmed || m_fillPending)
		GdiFlush();

	bool blitFailed = false;
	if (m_fillPending && !m_desktop->BlitScreen(m_desktop->m_bmrect, m_area.tl.x, m_area.tl.y)) {
		blitFailed = true;
		m_failure = HRESULT_FROM_WIN32(GetLastError());
	}
	std::vector<Output*> seeds;
	for (Output& output : m_outputs) {
		if (!output.updated())
			continue;
		const capture_geometry::OutputImage image{ output.mapped ? static_cast<const uint8_t*>(output.map.pData) : NULL, output.map.RowPitch,
			output.width, output.height, ToRotation(output.desc.Rotation), output.desktop.left, output.desktop.top };
		auto copy = [&](const RECT& r) {
			capture_geometry::Rect written;
			if (m_pointerUnconfirmed) {
				const capture_geometry::Rect texture = capture_geometry::Intersect({ r.left, r.top, r.right, r.bottom }, { 0, 0, image.width, image.height });
				const capture_geometry::Rect local = capture_geometry::RotateRect(texture, image.rotation, image.width, image.height);
				const capture_geometry::Rect desktop{ local.left + image.left, local.top + image.top, local.right + image.left, local.bottom + image.top };
				const capture_geometry::Rect clipped = capture_geometry::Intersect(desktop, buffer.area);
				if (capture_geometry::IsEmpty(clipped))
					return;
				written = { clipped.left - buffer.area.left, clipped.top - buffer.area.top, clipped.right - buffer.area.left, clipped.bottom - buffer.area.top };
				if (!m_desktop->BlitScreen(rfb::Rect(written.left, written.top, written.right, written.bottom), m_area.tl.x, m_area.tl.y)) {
					blitFailed = true;
					m_failure = HRESULT_FROM_WIN32(GetLastError());
				}
			}
			else
				written = capture_geometry::CopyToArea(image, { r.left, r.top, r.right, r.bottom }, buffer);
			if (!capture_geometry::IsEmpty(written))
				region.assign_union(rfb::Rect(written.left, written.top, written.right, written.bottom));
		};
		if (output.whole)
			copy(RECT{ 0, 0, image.width, image.height });
		else {
			for (const DXGI_OUTDUPL_MOVE_RECT& move : output.moves)
				copy(move.DestinationRect);
			for (const RECT& dirty : output.dirty)
				copy(dirty);
		}
		if (output.seedFrame)
			seeds.push_back(&output);
	}
	if ((m_pointerUnconfirmed || m_fillPending) && !GdiFlush())
		blitFailed = true;
	m_fillPending = false;

	if (blitFailed) {
		vnclog.Print(LL_INTERR, VNCLOG("DXGI: GDI blit of a changed area failed\n"));
		m_failed = true;
		if (!FAILED(m_failure))
			m_failure = E_FAIL;
		return;
	}
	for (Output* seed : seeds)
		seed->seeded = true;
	if (!m_ready) {
		m_ready = std::all_of(m_outputs.begin(), m_outputs.end(), [](const Output& o) { return o.seeded; });
		if (m_ready)
			region.assign_union(m_desktop->m_Cliprect);
	}
}

void DxgiSource::finish()
{
	for (Output& output : m_outputs) {
		if (output.mapped)
			output.context->Unmap(output.staging.Get(), 0);
		output.frame.Reset();
		if (output.acquired)
			output.duplication->ReleaseFrame();
		output.mapped = false;
		output.acquired = false;
		output.seedFrame = false;
		output.whole = false;
		output.moves.clear();
		output.dirty.clear();
	}
}

void DxgiSource::stop()
{
	finish();
	m_outputs.clear();
	m_seedDeadline = 0;
	m_ready = false;
	m_fillPending = false;
	m_failed = false;
	m_failure = S_OK;
	m_pointerKnown = false;
	m_pointerVisible = false;
	m_pointerOwner = 0;
	m_pointerTime = 0;
	m_pointerUnconfirmed = false;
}
