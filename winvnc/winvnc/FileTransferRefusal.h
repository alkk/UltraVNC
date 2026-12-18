// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

// rfbproto.h has no include guard, so the includer brings it in first.
static_assert(sizeof(rfbFileTransferMsg) == sz_rfbFileTransferMsg, "rfbFileTransferMsg is not 12 bytes");

namespace file_transfer_refusal {

// nxvnc does not support file transfer. It answers the viewer's permission
// request with "denied" and keeps the session; any other FT message closes it,
// because FT messages are not framed uniformly and cannot be skipped.
// Fields are compared in wire byte order; every test is order-independent.
// Returns false when the session must close.
inline bool Refuse(const rfbFileTransferMsg& request, rfbFileTransferMsg& reply)
{
	if (request.length != 0)
		return false;

	rfbFileTransferMsg r{};
	r.type = rfbFileTransfer;
	switch (request.contentType) {
	case rfbAbortFileTransfer:
		// The UltraVNC viewer asks for permission with an abort that has a
		// nonzero contentParam, and waits for an access reply.
		r.contentType = request.contentParam == 0 ? rfbAbortFileTransfer : rfbFileTransferAccess;
		break;
	case rfbFileTransferAccess:
		r.contentType = rfbFileTransferAccess;
		break;
	default:
		return false;
	}
	r.size = 0xFFFFFFFF;
	reply = r;
	return true;
}

}
