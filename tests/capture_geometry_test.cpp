// Host test for winvnc/winvnc/CaptureGeometry.h: make test
#include "CaptureGeometry.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace capture_geometry;

static int failures = 0;

#define EXPECT(cond) \
	do { \
		if (!(cond)) { \
			std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #cond); \
			failures++; \
		} \
	} while (0)

static bool Same(const Rect& a, int l, int t, int r, int b)
{
	return a.left == l && a.top == t && a.right == r && a.bottom == b;
}

static void TestScaleOutward()
{
	// One pixel at scale 2 is one cell, not an empty rect.
	EXPECT(Same(ScaleOutward({ 0, 0, 1, 1 }, 2, 100, 100), 0, 0, 1, 1));
	EXPECT(Same(ScaleOutward({ 1, 1, 2, 2 }, 2, 100, 100), 0, 0, 1, 1));
	EXPECT(Same(ScaleOutward({ 3, 5, 4, 6 }, 2, 100, 100), 1, 2, 2, 3));
	EXPECT(Same(ScaleOutward({ 0, 0, 100, 100 }, 1, 100, 100), 0, 0, 100, 100));
	EXPECT(Same(ScaleOutward({ 1, 1, 7, 7 }, 3, 100, 100), 0, 0, 3, 3));
	// Odd buffer: only complete cells exist.
	EXPECT(Same(ScaleOutward({ 0, 0, 5, 7 }, 2, 5, 7), 0, 0, 2, 3));
	EXPECT(Same(ScaleOutward({ 3, 5, 5, 7 }, 2, 5, 7), 1, 2, 2, 3));
	EXPECT(Same(ScaleOutward({ 4, 6, 5, 7 }, 2, 5, 7), 2, 3, 2, 3));
	// Negative coordinates clamp to the buffer.
	EXPECT(Same(ScaleOutward({ -3, -3, 1, 1 }, 2, 10, 10), 0, 0, 1, 1));
	EXPECT(Same(ScaleOutward({ -3, -3, -1, -1 }, 2, 10, 10), 0, 0, 0, 0));
	// An empty input stays empty.
	const Rect empty = ScaleOutward({ 1, 0, 1, 2 }, 2, 10, 10);
	EXPECT(empty.right <= empty.left || empty.bottom <= empty.top);
}

static void TestCheckSample()
{
	const size_t bpp = 4;
	const int accuracies[] = { 1, 4, 8 };
	for (int accuracy : accuracies) {
		for (size_t pixels = 1; pixels <= 64; pixels++) {
			const size_t row = pixels * bpp;
			size_t covered = 0;
			size_t next = 0;
			for (int phase = 0; phase < accuracy; phase++) {
				const Sample s = CheckSample(row, bpp, accuracy, phase);
				EXPECT(s.length >= bpp);
				EXPECT(s.length % bpp == 0);
				EXPECT(s.offset % bpp == 0);
				EXPECT(s.offset + s.length <= row);
				if (pixels < static_cast<size_t>(accuracy))
					EXPECT(s.offset == 0 && s.length == row);
				else {
					// The phases are consecutive, disjoint parts of the row.
					EXPECT(s.offset == next);
					next = s.offset + s.length;
				}
				covered += s.length;
			}
			if (pixels >= static_cast<size_t>(accuracy))
				EXPECT(covered == row);
		}
	}
	// A one-pixel block at accuracy 8 compares that pixel.
	const Sample one = CheckSample(4, 4, 8, 7);
	EXPECT(one.offset == 0 && one.length == 4);
	EXPECT(CheckSample(32 * 4, 4, 8, 3).offset == 3 * 4 * 4);
	// 10 pixels at accuracy 8: the last phase reaches pixels 8 and 9.
	const Sample tail = CheckSample(10 * 4, 4, 8, 7);
	EXPECT(tail.offset + tail.length == 10 * 4);
	EXPECT(CheckSample(32 * 4, 4, 1, 0).length == 32 * 4);
}

// A texture whose pixel (x, y) holds the value y * 100 + x, in a row pitch with padding.
struct Texture {
	int width, height;
	size_t pitch;
	std::vector<uint32_t> data;
	Texture(int w, int h, int pad) : width(w), height(h), pitch((size_t)(w + pad) * 4), data((size_t)(w + pad) * h, 0xDEADBEEF)
	{
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
				data[(size_t)y * (w + pad) + x] = (uint32_t)(y * 100 + x);
	}
	OutputImage Image(Rotation rotation, int left, int top) const
	{
		return { reinterpret_cast<const uint8_t*>(data.data()), pitch, width, height, rotation, left, top };
	}
};

struct Area {
	Rect area;
	size_t stride;	// pixels per row, larger than the width
	std::vector<uint32_t> data;
	explicit Area(const Rect& r) : area(r), stride((size_t)(r.right - r.left) + 3), data(stride * (r.bottom - r.top), 0xFFFFFFFF) {}
	AreaBuffer Buffer() { return { reinterpret_cast<uint8_t*>(data.data()), stride * 4, area }; }
	uint32_t At(int desktopX, int desktopY) const { return data[(size_t)(desktopY - area.top) * stride + (desktopX - area.left)]; }
};

// The texture pixel that desktop-local (lx, ly) shows, by the forward rotation.
static uint32_t Expected(const Texture& t, Rotation rotation, int lx, int ly)
{
	for (int ty = 0; ty < t.height; ty++)
		for (int tx = 0; tx < t.width; tx++) {
			const Rect local = RotateRect({ tx, ty, tx + 1, ty + 1 }, rotation, t.width, t.height);
			if (local.left == lx && local.top == ly)
				return (uint32_t)(ty * 100 + tx);
		}
	return 0xBAD;
}

static void TestRotation()
{
	// Clockwise turns of a 3x2 texture, corner by corner.
	EXPECT(Same(RotateRect({ 0, 0, 1, 1 }, Rotation::Rotate90, 3, 2), 1, 0, 2, 1));
	EXPECT(Same(RotateRect({ 0, 0, 1, 1 }, Rotation::Rotate180, 3, 2), 2, 1, 3, 2));
	EXPECT(Same(RotateRect({ 0, 0, 1, 1 }, Rotation::Rotate270, 3, 2), 0, 2, 1, 3));
	EXPECT(Same(RotateRect({ 0, 0, 3, 2 }, Rotation::Rotate90, 3, 2), 0, 0, 2, 3));

	const Rotation rotations[] = { Rotation::None, Rotation::Rotate90, Rotation::Rotate180, Rotation::Rotate270 };
	for (Rotation rotation : rotations) {
		const Texture t(5, 3, 2);
		const bool turned = rotation == Rotation::Rotate90 || rotation == Rotation::Rotate270;
		const int w = turned ? t.height : t.width;
		const int h = turned ? t.width : t.height;
		// A negative output origin, an area that holds the whole output.
		Area a({ -10, -20, -10 + w, -20 + h });
		const Rect written = CopyToArea(t.Image(rotation, -10, -20), { 0, 0, t.width, t.height }, a.Buffer());
		EXPECT(Same(written, 0, 0, w, h));
		for (int y = 0; y < h; y++)
			for (int x = 0; x < w; x++)
				EXPECT(a.At(-10 + x, -20 + y) == Expected(t, rotation, x, y));
		// The padding after each area row stays untouched.
		EXPECT(a.data[a.stride - 1] == 0xFFFFFFFF);
	}
}

static void TestCopyClipping()
{
	const Texture t(6, 4, 1);
	// The area holds a 3x2 part of an output that starts at (100, 50).
	Area a({ 102, 51, 105, 53 });
	const Rect written = CopyToArea(t.Image(Rotation::None, 100, 50), { 1, 0, 6, 4 }, a.Buffer());
	EXPECT(Same(written, 0, 0, 3, 2));
	for (int y = 51; y < 53; y++)
		for (int x = 102; x < 105; x++)
			EXPECT(a.At(x, y) == (uint32_t)((y - 50) * 100 + (x - 100)));

	// A dirty rect outside the area writes nothing.
	Area b({ 0, 0, 4, 4 });
	EXPECT(IsEmpty(CopyToArea(t.Image(Rotation::None, 100, 50), { 0, 0, 6, 4 }, b.Buffer())));
	EXPECT(b.data[0] == 0xFFFFFFFF);

	// A rect past the texture is clipped to it.
	Area c({ 0, 0, 6, 4 });
	EXPECT(Same(CopyToArea(t.Image(Rotation::None, 0, 0), { 4, 2, 10, 10 }, c.Buffer()), 4, 2, 6, 4));
	EXPECT(c.At(5, 3) == 305 && c.At(3, 3) == 0xFFFFFFFF);

	// A rotated output to the left of the area origin, clipped on both sides.
	Area d({ -2, 0, 1, 3 });
	const Rect rotated = CopyToArea(t.Image(Rotation::Rotate90, -4, 0), { 0, 0, 6, 4 }, d.Buffer());
	EXPECT(Same(rotated, 0, 0, 2, 3));
	for (int y = 0; y < 3; y++)
		for (int x = -2; x < 0; x++)
			EXPECT(d.At(x, y) == Expected(t, Rotation::Rotate90, x + 4, y));
	EXPECT(d.At(0, 0) == 0xFFFFFFFF);
}

int main()
{
	TestScaleOutward();
	TestCheckSample();
	TestRotation();
	TestCopyClipping();
	if (failures) {
		std::fprintf(stderr, "%d failure(s)\n", failures);
		return EXIT_FAILURE;
	}
	std::printf("capture_geometry_test: ok\n");
	return EXIT_SUCCESS;
}
