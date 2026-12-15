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

#include "common/debug.h"
#include "common/rect.h"
#include "common/stream.h"
#include "common/system.h"
#include "common/ustr.h"
#include "engines/util.h"
#include "graphics/font.h"
#include "graphics/surface.h"
#include "graphics/managed_surface.h"

#include "orlando/graphics.h"
#include "orlando/orlando.h"
#include "orlando/shadow_palette.h"
#include "orlando/resource.h"
#include "orlando/mouse.h"
#include "orlando/scene.h"

namespace Orlando {

namespace {

// Original FUN_0040c8e0 advances each wrapped line by 0x18 pixels.
static const int kTextLineHeight = 24;

/**
 * Wraps a line of text using the engine font. The Russian releases use
 * one byte per glyph instead of UTF-8, so their text is converted to raw
 * font indices for measurement and back to bytes for drawing.
 */
Common::Array<Common::String> wrapText(OrlandoEngine *vm, Graphics::Font *font, const Common::String &text, int width) {
	Common::Array<Common::String> lines;
	if (font == nullptr)
		return lines;

	if (!vm->isVersionRU()) {
		font->wordWrapText(text, width, lines);
		return lines;
	}

	Common::U32String raw;
	for (uint i = 0; i < text.size(); i++)
		raw += (Common::U32String::value_type)(byte)text[i];

	Common::Array<Common::U32String> rawLines;
	font->wordWrapText(raw, width, rawLines);

	for (uint i = 0; i < rawLines.size(); i++) {
		Common::String line;
		for (uint j = 0; j < rawLines[i].size(); j++)
			line += (char)(byte)rawLines[i][j];
		lines.push_back(line);
	}

	return lines;
}

} // End of anonymous namespace

const Graphics::PixelFormat GraphicsManager::kScreenFormat(2, 5, 6, 5, 0, 11, 5, 0, 0); // RGB565

GraphicsManager::GraphicsManager(OrlandoEngine *vm) : _vm(vm), _screenBuffer(nullptr), _outputBuffer(nullptr), _uiBuffer(nullptr), _brightnessValue(1.0f), _uiActive(false) {
}

GraphicsManager::~GraphicsManager() {
	delete _uiBuffer;
	delete _outputBuffer;
	delete _screenBuffer;
}

void GraphicsManager::clearUI() {
	if (_uiBuffer != nullptr)
		_uiBuffer->fillRect(Common::Rect(kScreenWidth, kScreenHeight), 0xf81f);
}

bool GraphicsManager::setupScreen() {
	initGraphics(kScreenWidth, kScreenHeight, &kScreenFormat);
	if (_vm->_system->getScreenFormat() != kScreenFormat) {
		return false;
	}

	_screenBuffer = new Graphics::ManagedSurface(kScreenWidth, kScreenHeight, kScreenFormat);
	_outputBuffer = new Graphics::ManagedSurface(kScreenWidth, kScreenHeight, kScreenFormat);
	_uiBuffer = new Graphics::ManagedSurface(kScreenWidth, kScreenHeight, kScreenFormat);
	clearUI();
	return true;
}

void GraphicsManager::drawShadow(const Graphics::Surface &mask, const Common::Point &pos, float scale, int mode,
		const Common::Rect *clip) {
	if (_screenBuffer == nullptr || scale <= 0.0f || mode < 0 || mode >= ARRAYSIZE(kShadowPalette))
		return;

	const int destW = (int)(mask.w * scale);
	const int destH = (int)(mask.h * scale);
	if (destW <= 0 || destH <= 0)
		return;

	const uint8_t *palette = kShadowPalette[mode];
	const uint16 *src = (const uint16 *)mask.getPixels();
	const int srcPitch = mask.pitch / sizeof(uint16);
	uint16 *dst = (uint16 *)_screenBuffer->getPixels();
	const int dstPitch = _screenBuffer->pitch / sizeof(uint16);

	for (int y = 0; y < destH; y++) {
		const int dy = pos.y + y;
		if (dy < 0 || dy >= kScreenHeight)
			continue;
		const int sy = (int)(y / scale);
		if (sy < 0 || sy >= mask.h)
			continue;

		for (int x = 0; x < destW; x++) {
			const int dx = pos.x + x;
			if (dx < 0 || dx >= kScreenWidth)
				continue;
			if (clip != nullptr && !clip->contains(dx, dy))
				continue;
			const int sx = (int)(x / scale);
			if (sx < 0 || sx >= mask.w)
				continue;
			if (src[sy * srcPitch + sx] == 0)
				continue;

			const uint16 color = dst[dy * dstPitch + dx];
			// The original palette banks are indexed in pixel-memory order:
			// low 5 bits (blue in RGB565), middle 6 bits (green), high 5 bits (red).
			const uint8_t b = palette[color & 0x1f];
			const uint8_t g = palette[32 + ((color >> 5) & 0x3f)];
			const uint8_t r = palette[96 + ((color >> 11) & 0x1f)];
			dst[dy * dstPitch + dx] = (uint16)((r << 11) | (g << 5) | b);
		}
	}
}

void GraphicsManager::applyBrightness(float brightness) {
	if (_screenBuffer == nullptr || brightness >= 0.999f)
		return;

	if (brightness != _brightnessValue) {
		for (uint32 color = 0; color < 65536; color++) {
			if (color == 0) {
				_brightnessLut[color] = 0;
				continue;
			}

			// FUN_00415090 scales the raw RGB565 components (5/6/5),
			// then forces zero components to 1. Do not go through 8-bit RGB:
			// that changes rounding and the resulting colors.
			uint16 r = (color >> 11) & 0x1f;
			uint16 g = (color >> 5) & 0x3f;
			uint16 b = color & 0x1f;
			r = (uint16)(r * brightness);
			g = (uint16)(g * brightness);
			b = (uint16)(b * brightness);

			if (r == 0)
				r = 1;
			if (g == 0)
				g = 1;
			if (b == 0)
				b = 1;

			_brightnessLut[color] = (r << 11) | (g << 5) | b;
		}
		_brightnessValue = brightness;
	}

	uint16 *pixels = (uint16 *)_screenBuffer->getPixels();
	const int pitch = _screenBuffer->pitch / 2;
	for (int y = 0; y < kScreenHeight; y++) {
		for (int x = 0; x < kScreenWidth; x++)
			pixels[y * pitch + x] = _brightnessLut[pixels[y * pitch + x]];
	}
}

void GraphicsManager::drawFilmMask(const Graphics::Surface &mask, const Common::Point &pos) {
	if (_screenBuffer == nullptr)
		return;

	const int width = _screenBuffer->w;
	const int height = _screenBuffer->h;
	const int maskPitch = mask.pitch / 2;
	uint16 *screen = (uint16 *)_screenBuffer->getPixels();
	const uint16 *maskPixels = (const uint16 *)mask.getPixels();
	const int screenPitch = _screenBuffer->pitch / 2;

	for (int y = 0; y < mask.h; y++) {
		const int sy = pos.y + y;
		if (sy < 0 || sy >= height)
			continue;
		for (int x = 0; x < mask.w; x++) {
			const uint16 m = maskPixels[y * maskPitch + x];
			if (m == 0)
				continue;
			const int sx = pos.x + x;
			if (sx < 0 || sx >= width)
				continue;

			uint8 mr, mg, mb;
			kScreenFormat.colorToRGB(m, mr, mg, mb);
			const float alpha = (mr + mg + mb) * (1.0f / (3.0f * 255.0f)) * 0.25f;
			if (alpha <= 0.0f)
				continue;

			uint8 r, g, b;
			kScreenFormat.colorToRGB(screen[sy * screenPitch + sx], r, g, b);
			r = (uint8)(r * (1.0f - alpha));
			g = (uint8)(g * (1.0f - alpha));
			b = (uint8)(b * (1.0f - alpha));
			screen[sy * screenPitch + sx] = kScreenFormat.RGBToColor(r, g, b);
		}
	}
}

void GraphicsManager::updateScreen() {
	OSystem *system = _vm->_system;

	_outputBuffer->blitFrom(*_screenBuffer);
	if (_uiBuffer != nullptr)
		_outputBuffer->transBlitFrom(*_uiBuffer, 0xf81f);

	system->copyRectToScreen(_outputBuffer->getPixels(), _outputBuffer->pitch, 0, 0, kScreenWidth, kScreenHeight);
	system->updateScreen();
}

Graphics::Surface *GraphicsManager::loadRawBitmap(Common::SeekableReadStream *stream) const {
	int width = stream->readUint16LE();
	int height = stream->readUint16LE();

	Graphics::Surface *surface = new Graphics::Surface();
	surface->create(width, height, kScreenFormat);
	stream->read(surface->getPixels(), width * height * kScreenFormat.bytesPerPixel);

	delete stream;
	return surface;
}

Graphics::Surface *GraphicsManager::loadPaletteBitmap(Common::SeekableReadStream *stream) const {
	int width = stream->readUint16LE();
	int height = stream->readUint16LE();
	uint16 palette[128];
	stream->read(palette, 128 * sizeof(uint16));

	Graphics::Surface *surface = new Graphics::Surface();
	surface->create(width, height, kScreenFormat);

	uint16 *pixel = (uint16*)surface->getPixels();
	do {
		int color = stream->readByte();
		if (stream->eos())
			break;

		int repeat = 1;
		// RLE byte
		if (color & 1) {
			repeat = stream->readByte();
		}

		color = color >> 1;
		for (int i = 0; i < repeat; i++) {
			*pixel = palette[color];
			pixel++;
		}
	} while (!stream->eos());

	delete stream;
	return surface;
}

void GraphicsManager::draw(const Graphics::Surface &surface, const Common::Point &pos) {
	_screenBuffer->blitFrom(surface, pos);
}

void GraphicsManager::drawTransparent(const Graphics::Surface &surface, const Common::Point &pos, const Common::Rect &window, bool flipped, float scale) {
	Common::Rect srcRect(surface.w, surface.h);
	Common::Rect destRect(surface.w * scale, surface.h * scale);
	destRect.translate(pos.x, pos.y);
	if (!window.isEmpty()) {
		destRect.clip(window);
		srcRect = destRect;
		srcRect.translate(-pos.x, -pos.y);
		srcRect.left /= scale;
		srcRect.top /= scale;
		srcRect.right /= scale;
		srcRect.bottom /= scale;
	}
	Graphics::ManagedSurface *dst = _uiActive && _uiBuffer != nullptr ? _uiBuffer : _screenBuffer;
	dst->transBlitFrom(surface, srcRect, destRect, 0, flipped);
}

void GraphicsManager::drawText(const Common::String &text, const Common::Point &pos, int width, const TextColor &color, Graphics::TextAlign align) {
	Graphics::Font *font = _vm->getResourceManager()->getFont();
	Graphics::ManagedSurface *dst = _uiActive && _uiBuffer != nullptr ? _uiBuffer : _screenBuffer;

	if (_vm->isVersionRU()) {
		// The Russian releases store text in a keyboard-layout/Cyrillic
		// byte encoding, and their embedded font maps each byte value to
		// a glyph.  Bypass UTF-8 decoding and draw the bytes one by one.
		Common::U32String raw;
		for (uint i = 0; i < text.size(); i++)
			raw += (Common::U32String::value_type)(byte)text[i];
		font->drawString(dst, raw, pos.x, pos.y, width, color.toUint(), align);
	} else {
		font->drawString(dst, text, pos.x, pos.y, width, color.toUint(), align);
	}
}

void GraphicsManager::drawTextWrapped(const Common::String &text, const Common::Point &pos, int width, const TextColor &color, Graphics::TextAlign align) {
	Graphics::Font *font = _vm->getResourceManager()->getFont();
	if (font == nullptr) {
		drawText(text, pos, width, color, align);
		return;
	}

	Common::Array<Common::String> lines = wrapText(_vm, font, text, width);
	for (uint i = 0; i < lines.size(); i++)
		drawText(lines[i], Common::Point(pos.x, pos.y + i * kTextLineHeight), width, color, align);
}

void GraphicsManager::drawTextBottom(const Common::String &text, int centerX, int bottomY, int width, const TextColor &color, Graphics::TextAlign align) {
	Graphics::Font *font = _vm->getResourceManager()->getFont();
	if (font == nullptr)
		return;

	Common::Array<Common::String> lines = wrapText(_vm, font, text, width);
	const int top = bottomY - lines.size() * kTextLineHeight;
	for (uint i = 0; i < lines.size(); i++)
		drawText(lines[i], Common::Point(centerX - width / 2, top + i * kTextLineHeight), width, color, align);
}

void GraphicsManager::drawBevelRect(const Common::Rect &rect, float shadow, int bevel) {
	const int left = MAX<int>(0, rect.left);
	const int top = MAX<int>(0, rect.top);
	const int right = MIN<int>(kScreenWidth, rect.right);
	const int bottom = MIN<int>(kScreenHeight, rect.bottom);

	for (int y = top; y < bottom; y++) {
		for (int x = left; x < right; x++) {
			float alpha = shadow;
			if (x < left + bevel || y < top + bevel)
				alpha -= shadow / 2.0f;
			if (x >= right - bevel || y >= bottom - bevel)
				alpha += shadow / 2.0f;

			uint16 *pixel = (uint16 *)_screenBuffer->getBasePtr(x, y);
			*pixel = colorAlpha(*pixel, 1.0f - CLIP<float>(alpha, 0.0f, 1.0f));
		}
	}
}

void GraphicsManager::drawShadowRect(const Common::Rect &rect, float shadow, int bevel) {
	// TODO: Figure out the original game blending formula
	Common::Rect fill(rect);
	fill.grow(-bevel);
	for (int y = rect.top; y < rect.bottom; ++y) {
		for (int x = rect.left; x < rect.right; ++x) {
			float alpha = shadow;
			if (!fill.contains(x, y)) {
				if ((x <= rect.left + bevel && y < rect.bottom - (x - rect.left)) ||
					(y <= rect.top + bevel && x < rect.right - (y - rect.top))) {
					// Top-left bevel (brighter)
					alpha += shadow / 2;
				} else {
					// Bottom-right bevel (darker)
					alpha -= shadow / 2;
				}
			}
			uint16 *pixel = (uint16*)_screenBuffer->getBasePtr(x, y);
			*pixel = colorAlpha(*pixel, alpha);
		}
	}
}

bool GraphicsManager::drawButton(const Common::String &text, const Common::Rect &rect, const TextColor &color) {
	Mouse *mouse = _vm->getMouse();
	bool isPressed = (mouse->getLeftButton() == kButtonPressed && mouse->isOver(rect));

	// Draw background
	int bevel = 5;
	if (isPressed) {
		bevel = 2;
	}
	drawShadowRect(rect, 1.5f, bevel);

	// Draw label
	int y = (rect.height() - _vm->getResourceManager()->getFont()->getFontHeight()) / 2 + 2;
	Common::Point pos = Common::Point(rect.left, rect.top + y);
	if (isPressed) {
		pos += Common::Point(1, 1);
	}
	drawText(text, pos, rect.width(), color, Graphics::kTextAlignCenter);

	return (mouse->getLeftButton() == kButtonReleased && mouse->isOver(rect));
}

void GraphicsManager::drawPolygon(const Common::Rect &rect, uint16 color) {
	_screenBuffer->frameRect(rect, color);
}

void GraphicsManager::drawPolygon(const Common::Point points[], int numPoints, uint16 color) {
	for (int i = 0; i < numPoints; i++) {
		int j = (i + 1) % numPoints;
		_screenBuffer->drawLine(points[i].x, points[i].y, points[j].x, points[j].y, color);
	}
}

} // End of namespace Orlando
