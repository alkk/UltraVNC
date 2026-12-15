// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
//

#pragma once

// Capture geometry without Windows dependencies, so the host compiler can test it.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace capture_geometry {

struct Rect {
	int left = 0;
	int top = 0;
	int right = 0;
	int bottom = 0;
};

// The scale cells that r touches, limited to the complete cells of a
// width x height buffer. An empty r gives an empty result.
inline Rect ScaleOutward(const Rect& r, int scale, int width, int height)
{
	if (r.right <= r.left || r.bottom <= r.top)
		return { 0, 0, 0, 0 };
	const int cellsX = width / scale;
	const int cellsY = height / scale;
	auto down = [scale](int v, int cells) { return std::clamp(v < 0 ? 0 : v / scale, 0, cells); };
	auto up = [scale](int v, int cells) { return std::clamp(v <= 0 ? 0 : (v + scale - 1) / scale, 0, cells); };
	Rect cells{ down(r.left, cellsX), down(r.top, cellsY), up(r.right, cellsX), up(r.bottom, cellsY) };
	cells.right = std::max(cells.right, cells.left);
	cells.bottom = std::max(cells.bottom, cells.top);
	return cells;
}

struct Sample {
	size_t offset;
	size_t length;
};

// The bytes CheckRect compares in one row of a block: the row's phase picks one
// of accuracy parts that together cover every pixel of the row, each at least
// one pixel. A block narrower than accuracy pixels compares its whole row.
inline Sample CheckSample(size_t bytesPerBlockRow, size_t bytesPerPixel, int accuracy, int rowPhase)
{
	const size_t pixels = bytesPerBlockRow / bytesPerPixel;
	if (accuracy <= 1 || pixels < static_cast<size_t>(accuracy))
		return { 0, bytesPerBlockRow };
	const size_t phase = static_cast<size_t>(rowPhase % accuracy);
	const size_t first = phase * pixels / accuracy;
	const size_t last = (phase + 1) * pixels / accuracy;
	return { first * bytesPerPixel, (last - first) * bytesPerPixel };
}

// How a duplicated output's image (the texture) is turned to give the desktop:
// clockwise, as DXGI_MODE_ROTATION.
enum class Rotation { None, Rotate90, Rotate180, Rotate270 };

inline Rect Intersect(const Rect& a, const Rect& b)
{
	Rect r{ std::max(a.left, b.left), std::max(a.top, b.top), std::min(a.right, b.right), std::min(a.bottom, b.bottom) };
	if (r.right <= r.left || r.bottom <= r.top)
		return { 0, 0, 0, 0 };
	return r;
}

inline bool IsEmpty(const Rect& r)
{
	return r.right <= r.left || r.bottom <= r.top;
}

// The output-local desktop rect of rect r of a width x height texture.
inline Rect RotateRect(const Rect& r, Rotation rotation, int width, int height)
{
	switch (rotation) {
	case Rotation::Rotate90:
		return { height - r.bottom, r.left, height - r.top, r.right };
	case Rotation::Rotate180:
		return { width - r.right, height - r.bottom, width - r.left, height - r.top };
	case Rotation::Rotate270:
		return { r.top, width - r.right, r.bottom, width - r.left };
	default:
		return r;
	}
}

// A 32-bpp texture of a duplicated output, and where it lies on the desktop.
struct OutputImage {
	const uint8_t* pixels;
	size_t pitch;
	int width;		// texture size
	int height;
	Rotation rotation;
	int left;		// desktop origin of the output
	int top;
};

// A 32-bpp buffer that holds the desktop rect `area`.
struct AreaBuffer {
	uint8_t* pixels;
	size_t pitch;
	Rect area;
};

// Copies texture rect r of the output into the buffer and returns the buffer
// rect it wrote, clipped to the area (empty when it does not meet the area).
inline Rect CopyToArea(const OutputImage& image, const Rect& r, const AreaBuffer& buffer)
{
	const Rect texture = Intersect(r, { 0, 0, image.width, image.height });
	if (IsEmpty(texture))
		return { 0, 0, 0, 0 };
	Rect desktop = RotateRect(texture, image.rotation, image.width, image.height);
	desktop = { desktop.left + image.left, desktop.top + image.top, desktop.right + image.left, desktop.bottom + image.top };
	desktop = Intersect(desktop, buffer.area);
	if (IsEmpty(desktop))
		return { 0, 0, 0, 0 };

	for (int y = desktop.top; y < desktop.bottom; y++) {
		uint8_t* dst = buffer.pixels + (size_t)(y - buffer.area.top) * buffer.pitch + (size_t)(desktop.left - buffer.area.left) * 4;
		const int ly = y - image.top;
		if (image.rotation == Rotation::None) {
			const uint8_t* src = image.pixels + (size_t)ly * image.pitch + (size_t)(desktop.left - image.left) * 4;
			memcpy(dst, src, (size_t)(desktop.right - desktop.left) * 4);
			continue;
		}
		for (int x = desktop.left; x < desktop.right; x++, dst += 4) {
			const int lx = x - image.left;
			int tx, ty;
			switch (image.rotation) {
			case Rotation::Rotate90:
				tx = ly;
				ty = image.height - 1 - lx;
				break;
			case Rotation::Rotate180:
				tx = image.width - 1 - lx;
				ty = image.height - 1 - ly;
				break;
			default:
				tx = image.width - 1 - ly;
				ty = lx;
				break;
			}
			memcpy(dst, image.pixels + (size_t)ty * image.pitch + (size_t)tx * 4, 4);
		}
	}
	return { desktop.left - buffer.area.left, desktop.top - buffer.area.top, desktop.right - buffer.area.left, desktop.bottom - buffer.area.top };
}

} // namespace capture_geometry
