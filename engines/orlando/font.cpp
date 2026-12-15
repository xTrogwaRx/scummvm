/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

#include "common/scummsys.h"
#include "common/stream.h"
#include "graphics/surface.h"
#include "orlando/font.h"
#include "orlando/shadow_palette.h"

namespace Orlando {

namespace {

// FUN_0046e975 / FUN_0046e7b4 remap a 16-bit color component by component
// through one of the 33 shadow palette banks.
inline uint16 remapShadowColor(uint16 color, int mode) {
	const uint8_t *palette = kShadowPalette[mode];
	const uint8_t b = palette[color & 0x1f];
	const uint8_t g = palette[32 + ((color >> 5) & 0x3f)];
	const uint8_t r = palette[96 + ((color >> 11) & 0x1f)];
	return (uint16)((r << 11) | (g << 5) | b);
}

} // End of anonymous namespace

struct FontChar {
	int offset;
	int width;
	int height;
	byte *data;
};

Font::Font(Common::SeekableReadStream *stream) : _chars(nullptr), _width(0), _height(0) {
	_chars = new FontChar[kNumChars];
	// Read character metrics
	for (int i = 0; i < kNumChars; i++) {
		_chars[i].offset = stream->readUint16LE();
		_chars[i].width = stream->readByte();
		_chars[i].height = stream->readByte();
		_chars[i].data = new byte[_chars[i].width * _chars[i].height];

		_width = MAX(_width, _chars[i].width);
		_height = MAX(_height, _chars[i].height);
	}
	// Read pixel data
	for (int i = 0; i < kNumChars; i++) {
		stream->seek(_chars[i].offset);
		stream->read(_chars[i].data, _chars[i].width * _chars[i].height);
	}
	delete stream;
}

Font::~Font() {
	for (int i = 0; i < kNumChars; i++) {
		delete _chars[i].data;
	}
	delete[] _chars;
}

int Font::getCharWidth(uint32 chr) const
{
	if (chr >= kNumChars)
		return 0;
	return _chars[chr].width;
}

int Font::measureText(const Common::U32String &text) const {
	int total = 0;
	int spacing = 1;
	uint i = 0;
	while (i < text.size()) {
		const uint32 chr = text[i];
		if (chr == '/' && i + 1 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '9') {
			spacing = text[i + 1] - '0';
			i += 2;
			continue;
		}
		total += getCharWidth(chr) + spacing;
		i++;
	}
	return total;
}

void Font::drawText(Graphics::Surface *dst, const Common::U32String &text, int x, int y, uint32 color) const {
	int curX = x;
	int spacing = 1;
	uint i = 0;
	while (i < text.size()) {
		const uint32 chr = text[i];
		if (chr == '/' && i + 1 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '9') {
			spacing = text[i + 1] - '0';
			i += 2;
			continue;
		}
		drawChar(dst, chr, curX, y, color);
		curX += getCharWidth(chr) + spacing;
		i++;
	}
}

void Font::drawTextShadow(Graphics::Surface *dst, const Common::U32String &text, int x, int y,
		const uint16 *background, int bgPitch, int bgWidth, int bgHeight,
		int bgOriginX, int bgOriginY) const {
	uint16 *dstPixels = (uint16 *)dst->getPixels();
	const int dstPitch = dst->pitch / 2;
	int curX = x;
	int spacing = 1;
	uint i = 0;
	while (i < text.size()) {
		const uint32 chr = text[i];
		if (chr == '/' && i + 1 < text.size() && text[i + 1] >= '0' && text[i + 1] <= '9') {
			spacing = text[i + 1] - '0';
			i += 2;
			continue;
		}
		if (chr < kNumChars) {
			const FontChar &fc = _chars[chr];
			for (int yy = 0; yy < fc.height; yy++) {
				for (int xx = 0; xx < fc.width; xx++) {
					const byte px = fc.data[yy * fc.width + xx];
					if (px == 0)
						continue;
					const int tx = curX + xx + 2;
					const int ty = y + yy + 2;
					const int bx = tx - bgOriginX;
					const int by = ty - bgOriginY;
					if (bx < 0 || by < 0 || bx >= bgWidth || by >= bgHeight)
						continue;
					if (tx < 0 || ty < 0 || tx >= dst->w || ty >= dst->h)
						continue;
					const uint16 bgColor = background[by * bgPitch + bx];
					// Original font markers: 1 = glyph border (shadow bank 10),
					// any other non-zero marker = fill (shadow bank 6).
					const int mode = (px == 1) ? 10 : 6;
					dstPixels[ty * dstPitch + tx] = remapShadowColor(bgColor, mode);
				}
			}
		}
		curX += getCharWidth(chr) + spacing;
		i++;
	}
}

void Font::drawChar(Graphics::Surface *dst, uint32 chr, int x, int y, uint32 color) const
{
	if (chr >= kNumChars)
		return;

	uint16 fill = color; // high 16 bits
	uint16 border = color >> 16; // low 16 bits

	byte *data = _chars[chr].data;
	for (int yy = 0; yy < _chars[chr].height; yy++) {
		for (int xx = 0; xx < _chars[chr].width; xx++) {
			if (*data > 0 && x + xx >= 0 && x + xx < dst->w && y + yy >= 0 && y + yy < dst->h) {
				uint16 *pixel = (uint16*)dst->getBasePtr(x + xx, y + yy);
				if (*data == 1)
					*pixel = border;
				else if (*data == 2)
					*pixel = fill;
			}
			data++;
		}
	}
}

} // End of namespace Orlando
