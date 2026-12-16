/**
 * Copyright (c) 2006-2016 LOVE Development Team
 *
 * This software is provided 'as-is', without any express or implied
 * warranty.  In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 **/

#include "PNGHandler.h"

// LOVE
#include "common/Exception.h"
#include "common/math.h"

// LodePNG
#include "lodepng/lodepng.h"

#ifdef LOVE_VITA
#include <png.h>
#include <setjmp.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <malloc.h>
#include <SDL.h>
extern "C" void vita_trace(const char *);
extern "C" void *vita_big_alloc(size_t size);
extern "C" int vita_big_free(void *p);
extern "C" void vita_big_stats(char *buf, int len);
#endif

// zlib
#include <zlib.h>

// C++
#include <algorithm>

// C
#include <cstdlib>

namespace love
{
namespace image
{
namespace magpie
{

// Custom PNG decompression function for LodePNG, using zlib.
static unsigned zlibDecompress(unsigned char **out, size_t *outsize, const unsigned char *in,
                               size_t insize, const LodePNGDecompressSettings* /*settings*/)
{
	int status = Z_OK;

	uLongf outdatasize = insize;
	size_t sizemultiplier = 0;
	unsigned char *outdata = out != nullptr ? *out : nullptr;

	while (true)
	{
		// Enough size to hold the decompressed data, hopefully.
		outdatasize = insize << (++sizemultiplier);

		// LodePNG uses malloc, realloc, and free.
		// Since version 2014-08-23, LodePNG passes in an existing pointer in
		// the 'out' argument that it expects to be realloc'd. Not doing so can
		// result in a memory leak.
		if (outdata != nullptr)
			outdata = (unsigned char *) realloc(outdata, outdatasize);
		else
			outdata = (unsigned char *) malloc(outdatasize);

		if (!outdata)
			return 83; // "Memory allocation failed" error code for LodePNG.

		// Use zlib to decompress the PNG data.
		status = uncompress(outdata, &outdatasize, in, insize);

		// If the out buffer was big enough, break out of the loop.
		if (status != Z_BUF_ERROR)
			break;

		// Otherwise delete the out buffer and try again with a larger size...
		free(outdata);
		outdata = nullptr;
	}

	if (status != Z_OK)
	{
		free(outdata);
		return 10000; // "Unknown error code" for LodePNG.
	}

	if (out != nullptr)
		*out = outdata;

	if (outsize != nullptr)
		*outsize = outdatasize;

	return 0; // Success.
}

// Custom PNG compression function for LodePNG, using zlib.
static unsigned zlibCompress(unsigned char **out, size_t *outsize, const unsigned char *in,
                             size_t insize, const LodePNGCompressSettings* /*settings*/)
{
	// Get the maximum compressed size of the data.
	uLongf outdatasize = compressBound(insize);

	// LodePNG uses malloc, realloc, and free.
	unsigned char *outdata = (unsigned char *) malloc(outdatasize);

	if (!outdata)
		return 83; // "Memory allocation failed" error code for LodePNG.

	// Use zlib to compress the PNG data.
	int status = compress(outdata, &outdatasize, in, insize);

	if (status != Z_OK)
	{
		free(outdata);
		return 10000; // "Unknown error code" for LodePNG.
	}

	if (out != nullptr)
		*out = outdata;

	if (outsize != nullptr)
		*outsize = (size_t) outdatasize;

	return 0; // Success.
}

bool PNGHandler::canDecode(love::filesystem::FileData *data)
{
	unsigned int width = 0, height = 0;
	unsigned char *indata = (unsigned char *) data->getData();
	size_t insize = data->getSize();

	lodepng::State state;
	unsigned status = lodepng_inspect(&width, &height, &state, indata, insize);

	return status == 0 && width > 0 && height > 0;
}

bool PNGHandler::canEncode(ImageData::EncodedFormat format)
{
	return format == ImageData::ENCODED_PNG;
}

#ifdef LOVE_VITA
// lodepng keeps the inflated scanlines and the RGBA output in memory at once
// (2 x 16 MB for a 2048x2048 atlas, grown with realloc). On the Vita that
// fragments the heap until decodes fail, so decode with libpng row by row
// straight into one output buffer instead.
struct VitaPNGRead { const unsigned char *p; size_t left; };

static void vitaPNGReadFn(png_structp png, png_bytep out, png_size_t n)
{
	VitaPNGRead *r = (VitaPNGRead *) png_get_io_ptr(png);
	if (n > r->left)
		png_error(png, "unexpected end of file");
	memcpy(out, r->p, n);
	r->p += n;
	r->left -= n;
}

static void vitaPNGError(png_structp png, png_const_charp msg)
{
	char *buf = (char *) png_get_error_ptr(png);
	if (buf)
		snprintf(buf, 128, "%s", msg);
	longjmp(png_jmpbuf(png), 1);
}

static void vitaPNGWarning(png_structp, png_const_charp) {}

static bool vitaDecodePNG(const unsigned char *indata, size_t insize, PNGHandler::DecodedImage &img, char *err)
{
	png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, err, vitaPNGError, vitaPNGWarning);
	if (!png)
	{
		snprintf(err, 128, "memory allocation failed");
		return false;
	}
	png_infop info = png_create_info_struct(png);
	unsigned char *volatile out = nullptr;
	png_bytep *volatile rows = nullptr;
	if (!info || setjmp(png_jmpbuf(png)))
	{
		if (out && !vita_big_free(out))
			free(out);
		free(rows);
		png_destroy_read_struct(&png, info ? &info : nullptr, nullptr);
		if (!err[0])
			snprintf(err, 128, "memory allocation failed");
		return false;
	}

	VitaPNGRead r = { indata, insize };
	png_set_read_fn(png, &r, vitaPNGReadFn);
	png_read_info(png, info);

	png_uint_32 w = png_get_image_width(png, info);
	png_uint_32 h = png_get_image_height(png, info);
	int bitdepth = png_get_bit_depth(png, info);
	int ctype = png_get_color_type(png, info);

	if (ctype == PNG_COLOR_TYPE_PALETTE)
		png_set_palette_to_rgb(png);
	if (ctype == PNG_COLOR_TYPE_GRAY && bitdepth < 8)
		png_set_expand_gray_1_2_4_to_8(png);
	if (png_get_valid(png, info, PNG_INFO_tRNS))
		png_set_tRNS_to_alpha(png);
	if (bitdepth == 16)
		png_set_strip_16(png);
	if (ctype == PNG_COLOR_TYPE_GRAY || ctype == PNG_COLOR_TYPE_GRAY_ALPHA)
		png_set_gray_to_rgb(png);
	png_set_filler(png, 0xFF, PNG_FILLER_AFTER);
	png_set_interlace_handling(png);
	png_read_update_info(png, info);

	if (png_get_rowbytes(png, info) != (size_t) w * 4)
	{
		snprintf(err, 128, "unsupported PNG layout");
		png_error(png, err);
	}

	// Big pixel buffers come from their own kernel memory blocks so they do
	// not fragment the main heap (which made 16 MB allocations fail after a
	// few levels even with 70+ MB free).
	out = (unsigned char *) vita_big_alloc((size_t) w * h * 4);
	if (!out)
		out = (unsigned char *) malloc((size_t) w * h * 4);
	rows = (png_bytep *) malloc(sizeof(png_bytep) * h);
	if (!out || !rows)
	{
		snprintf(err, 128, "memory allocation failed");
		png_error(png, err);
	}
	for (png_uint_32 y = 0; y < h; y++)
		rows[y] = out + (size_t) y * w * 4;

	png_read_image(png, rows);
	png_read_end(png, nullptr);
	png_destroy_read_struct(&png, &info, nullptr);
	free(rows);

	img.data = out;
	img.width = (int) w;
	img.height = (int) h;
	img.size = (size_t) w * h * 4;
	return true;
}
#endif

PNGHandler::DecodedImage PNGHandler::decode(love::filesystem::FileData *fdata)
{
#ifdef LOVE_VITA
	{
		DecodedImage vimg;
		char err[128] = {0};
		// If RAM is short, wait a little: the main thread frees memory as it
		// drops the previous screen's assets.
		for (int attempt = 0; attempt < 20; attempt++)
		{
			err[0] = 0;
			if (vitaDecodePNG((const unsigned char *) fdata->getData(), fdata->getSize(), vimg, err))
				return vimg;
			struct mallinfo mi = mallinfo();
			char msg[200];
			snprintf(msg, sizeof(msg), "png decode failed (%s) try %d; heap arena %d used %d free %d MB",
			         err, attempt, (int)(mi.arena >> 20), (int)(mi.uordblks >> 20), (int)(mi.fordblks >> 20));
			vita_trace(msg);
			vita_big_stats(msg, sizeof(msg));
			vita_trace(msg);
			if (strcmp(err, "memory allocation failed") != 0)
				break;
			SDL_Delay(250);
		}
		throw love::Exception("Could not decode PNG image (%s)", err);
	}
#endif
	unsigned int width = 0, height = 0;
	unsigned char *indata = (unsigned char *) fdata->getData();
	size_t insize = fdata->getSize();

	DecodedImage img;

	lodepng::State state;

	state.info_raw.colortype = LCT_RGBA;
	state.info_raw.bitdepth = 8;

	state.decoder.zlibsettings.custom_zlib = zlibDecompress;

	unsigned status = lodepng_decode(&img.data, &width, &height,
	                                 &state, indata, insize);

	if (status != 0)
	{
		const char *err = lodepng_error_text(status);
		throw love::Exception("Could not decode PNG image (%s)", err);
	}

	img.width  = (int) width;
	img.height = (int) height;
	img.size   = width * height * 4;

	return img;
}

PNGHandler::EncodedImage PNGHandler::encode(const DecodedImage &img, ImageData::EncodedFormat format)
{
	if (format != ImageData::ENCODED_PNG)
		throw love::Exception("PNG encoder cannot encode to non-PNG format.");

	EncodedImage encimg;

	lodepng::State state;

	state.info_raw.colortype = LCT_RGBA;
	state.info_raw.bitdepth = 8;

	// TODO: support plain RGB (24-bit) encoding in the future?
	state.info_png.color.colortype = LCT_RGBA;
	state.info_png.color.bitdepth = 8;

	state.encoder.zlibsettings.custom_zlib = zlibCompress;

	unsigned status = lodepng_encode(&encimg.data, &encimg.size,
	                                 img.data, img.width, img.height, &state);

	if (status != 0)
	{
		const char *err = lodepng_error_text(status);
		throw love::Exception("Could not encode PNG image (%s)", err);
	}

	return encimg;
}

void PNGHandler::free(unsigned char *mem)
{
	// LodePNG uses malloc, realloc, and free.
#ifdef LOVE_VITA
	if (mem && vita_big_free(mem))
		return;
#endif
	if (mem)
		::free(mem);
}

} // magpie
} // image
} // love
