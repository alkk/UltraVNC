// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2025 UltraVNC Team Members. All Rights Reserved.
// SPDX-FileCopyrightText: Copyright (C) 1999-2002 Vdacc-VNC & eSVNC Projects. All Rights Reserved.
//


#include "stdhdrs.h"
#include "UltraVncZ.h"

UltraVncZ::UltraVncZ()
{
	compStreamInitedZlib = false;
	compStreamInitedZstd = false;
	use_zstd = false;
}
void UltraVncZ::set_use_zstd(bool use_zstd)
{
	this->use_zstd = use_zstd;
	if (use_zstd)
		MAX_SIZE = ZSTD_CStreamInSize();
	else
		MAX_SIZE = 8192;
}

UltraVncZ::~UltraVncZ()
{
	if (compStreamInitedZlib)
		deflateEnd(&compStream);
	if (compStreamInitedZstd) {
		ZSTD_freeCStream(cstream);
		delete outBufferC;
		delete inBufferC;
	}
}


UINT UltraVncZ::compress(int compresslevel, UINT avail_in, UINT avail_out, BYTE * next_in, BYTE *next_out)
{
	if (use_zstd)
		return compressZstd(compresslevel, avail_in, avail_out, next_in, next_out);
	else
		return compressZlib(compresslevel, avail_in, avail_out, next_in, next_out);
}

UINT UltraVncZ::compressZlib (int compresslevel, UINT avail_in, UINT avail_out, BYTE * next_in, BYTE *next_out)
{
	compStream.next_in = next_in;
	compStream.avail_out = avail_out;
	compStream.next_out = next_out;
	compStream.avail_in = avail_in;

	int previousTotalOut;
	int deflateResult;
	if (!compStreamInitedZlib) {
		compStream.total_in = 0;
		compStream.total_out = 0;
		compStream.zalloc = Z_NULL;
		compStream.zfree = Z_NULL;
		compStream.opaque = Z_NULL;
		compStream.data_type = Z_BINARY;
		deflateResult = deflateInit2(&compStream, compresslevel, Z_DEFLATED, MAX_WBITS, MAX_MEM_LEVEL, Z_DEFAULT_STRATEGY);
		if (deflateResult != Z_OK)
			return 0;
		compStreamInitedZlib = true;
		this->compresslevel = compresslevel;
	}
	previousTotalOut = compStream.total_out;
	if (this->compresslevel != compresslevel) {
		deflateParams(&compStream, compresslevel, Z_DEFAULT_STRATEGY);
		this->compresslevel = compresslevel;
	}
	deflateResult = deflate(&compStream, Z_SYNC_FLUSH);
	if (deflateResult != Z_OK)
		return 0;
	return compStream.total_out - previousTotalOut;
}

UINT UltraVncZ::compressZstd(int compresslevel, UINT avail_in, UINT avail_out, BYTE * next_in, BYTE *next_out)
{
	compresslevel = compresslevel - 7;
	unsigned int rc = 0;
	if (!compStreamInitedZstd) {		
		cstream = ZSTD_createCStream();
		if (cstream ==NULL)			
			return 0;
		if (ZSTD_isError(ZSTD_initCStream(cstream, compresslevel)))
			return 0;
		{
			ZSTD_strategy initStrategy = (compresslevel <= 1) ? ZSTD_fast : ZSTD_dfast;
			if (ZSTD_isError(ZSTD_CCtx_setParameter(cstream, ZSTD_c_strategy, initStrategy)))
				return 0;
		}
		outBufferC = new ZSTD_outBuffer;
		inBufferC = new ZSTD_inBuffer;
		compStreamInitedZstd = true;
		this->compresslevel = compresslevel;
	}

	inBufferC->src = next_in;
	inBufferC->size = avail_in;
	inBufferC->pos = 0;
	outBufferC->dst = next_out;
	outBufferC->size =avail_out;
	outBufferC->pos = 0;
	if (this->compresslevel != compresslevel) {
		ZSTD_CCtx_setParameter(cstream, ZSTD_c_compressionLevel, compresslevel);
		ZSTD_strategy strategy = (compresslevel <= 1) ? ZSTD_fast : ZSTD_dfast;
		ZSTD_CCtx_setParameter(cstream, ZSTD_c_strategy, strategy);
		this->compresslevel = compresslevel;
	}
	rc = ZSTD_compressStream2(cstream, outBufferC, inBufferC, ZSTD_e_flush);
	if (ZSTD_isError(rc))
		return 0;
	return outBufferC->pos;
}

UINT UltraVncZ::maxSize(UINT size)
{	
	return (size > MAX_SIZE) ? size : MAX_SIZE;
}

UINT UltraVncZ::minSize()
{
	if (use_zstd)
		return 1000;
	else
		return 25;
}
