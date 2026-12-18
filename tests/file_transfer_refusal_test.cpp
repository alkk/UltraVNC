// SPDX-License-Identifier: GPL-3.0-or-later

#include <cstdint>
#include <cstdio>
#include <cstring>

// rfb.h makes CARD32 an unsigned long, which is 8 bytes on LP64 hosts.
typedef std::uint8_t CARD8;
typedef std::uint16_t CARD16;
typedef std::uint32_t CARD32;
#include "../rfb/rfbproto.h"
#include "FileTransferRefusal.h"

namespace {

typedef unsigned char Wire[sz_rfbFileTransferMsg];

void Put16(unsigned char* p, unsigned v)
{
	p[0] = (unsigned char)(v >> 8);
	p[1] = (unsigned char)v;
}

void Put32(unsigned char* p, std::uint32_t v)
{
	p[0] = (unsigned char)(v >> 24);
	p[1] = (unsigned char)(v >> 16);
	p[2] = (unsigned char)(v >> 8);
	p[3] = (unsigned char)v;
}

rfbFileTransferMsg Request(unsigned contentType, unsigned contentParam, std::uint32_t size, const unsigned char* length)
{
	Wire w;
	w[0] = rfbFileTransfer;
	w[1] = (unsigned char)contentType;
	Put16(w + 2, contentParam);
	Put32(w + 4, size);
	std::memcpy(w + 8, length, 4);
	rfbFileTransferMsg msg;
	std::memcpy(&msg, w, sizeof msg);
	return msg;
}

int failures = 0;

void Check(unsigned contentType, unsigned contentParam, std::uint32_t size, const unsigned char* length, int expectedType)
{
	const rfbFileTransferMsg request = Request(contentType, contentParam, size, length);
	rfbFileTransferMsg reply;
	std::memset(&reply, 0xA5, sizeof reply);
	const bool ok = file_transfer_refusal::Refuse(request, reply);

	const char* problem = nullptr;
	if (expectedType < 0) {
		if (ok)
			problem = "accepted, expected close";
	} else if (!ok) {
		problem = "closed, expected a reply";
	} else {
		Wire expected = { rfbFileTransfer, (unsigned char)expectedType, 0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0, 0, 0 };
		if (std::memcmp(&reply, expected, sizeof expected) != 0)
			problem = "wrong reply bytes";
	}
	if (problem) {
		std::fprintf(stderr, "contentType=%u contentParam=%u size=%u length=%02x%02x%02x%02x: %s\n",
			contentType, contentParam, (unsigned)size, length[0], length[1], length[2], length[3], problem);
		++failures;
	}
}

}

int main()
{
	const unsigned char zero[4] = {};
	const unsigned params[] = { 0, 3, 0x1234 };
	for (unsigned type = 0; type < 256; ++type) {
		for (unsigned param : params) {
			int expected = -1;
			if (type == rfbAbortFileTransfer)
				expected = param == 0 ? rfbAbortFileTransfer : rfbFileTransferAccess;
			else if (type == rfbFileTransferAccess)
				expected = rfbFileTransferAccess;
			Check(type, param, 0x01020304, zero, expected);
		}
	}

	const struct {
		unsigned type;
		unsigned param;
	} accepted[] = {
		{ rfbAbortFileTransfer, 0 },
		{ rfbAbortFileTransfer, 3 },
		{ rfbFileTransferAccess, 0 },
		{ rfbFileTransferAccess, 3 },
	};
	for (const auto& row : accepted) {
		for (int bit = 0; bit < 32; ++bit) {
			unsigned char length[4] = {};
			length[3 - bit / 8] = (unsigned char)(1u << (bit % 8));
			Check(row.type, row.param, 0x01020304, length, -1);
		}
		const unsigned char all[4] = { 0xFF, 0xFF, 0xFF, 0xFF };
		Check(row.type, row.param, 0x01020304, all, -1);
	}

	if (failures)
		return 1;
	std::puts("file_transfer_refusal_test: ok");
	return 0;
}
