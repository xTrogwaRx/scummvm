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
#include "orlando/font.h"

namespace Orlando {

namespace {

// Original FUN_0040c8e0 advances each wrapped line by 0x18 pixels and uses
// a 25-pixel-high text surface per line.
static const int kTextLineHeight = 24;
static const int kTextLineBoxHeight = 25;
static const int kMaxTextLines = 5;

// Text bytes are font glyph indices directly in both versions: English uses
// ASCII byte values, Russian uses the keyboard-layout byte values.
Common::U32String toGlyphString(const Common::String &text) {
	Common::U32String glyphs;
	for (uint i = 0; i < text.size(); i++)
		glyphs += (Common::U32String::value_type)(byte)text[i];
	return glyphs;
}

/**
 * Original FUN_0040cea0/FUN_0040c8e0 word wrapping. Words stay on a line while
 * the measured width (including its trailing space) is strictly less than the
 * text box width; the last word is measured too and moves to the next line if
 * it does not fit. At most five lines are drawn.
 */
Common::Array<Common::U32String> wrapGlyphText(Font *font, const Common::U32String &text, int maxWidth) {
	Common::Array<Common::U32String> lines;
	if (text.empty() || font == nullptr || maxWidth <= 0)
		return lines;

	Common::U32String current;
	uint pos = 0;
	int lineIndex = 0;
	while (pos < text.size() && lineIndex < kMaxTextLines) {
		uint space = pos;
		while (space < text.size() && text[space] != ' ')
			space++;
		const bool hasNextWord = space < text.size();
		const Common::U32String chunk = text.substr(pos, hasNextWord ? space - pos + 1 : text.size() - pos);
		const Common::U32String candidate = current + chunk;

		if (font->measureText(candidate) < maxWidth || current.empty()) {
			current = candidate;
			if (!hasNextWord) {
				pos = text.size();
				break;
			}
			pos = space + 1;
		} else {
			while (!current.empty() && current.lastChar() == ' ')
				current.deleteLastChar();
			lines.push_back(current);
			current.clear();
			lineIndex++;
		}
	}

	if (!current.empty()) {
		while (!current.empty() && current.lastChar() == ' ')
			current.deleteLastChar();
		lines.push_back(current);
	}
	return lines;
}

} // End of anonymous namespace

const Graphics::PixelFormat GraphicsManager::kScreenFormat(2, 5, 6, 5, 0, 11, 5, 0, 0); // RGB565

GraphicsManager::GraphicsManager(OrlandoEngine *vm) : _vm(vm), _screenBuffer(nullptr), _outputBuffer(nullptr), _uiBuffer(nullptr), _uiActive(false) {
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
		const Common::Rect *clip, bool flipped) {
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
			int sx = (int)(x / scale);
			if (flipped)
				sx = mask.w - 1 - sx;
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

static int maskBlendChannel(int oldValue, int targetValue, int alpha) {
	// FUN_0046f650 uses precomputed tables equivalent to rounding
	// (target - old) * alpha / 32 to nearest, with ties to even.
	const int value = (targetValue - oldValue) * alpha;
	const int sign = value < 0 ? -1 : 1;
	const int magnitude = value < 0 ? -value : value;
	int result = magnitude / 32;
	const int remainder = magnitude % 32;
	if (remainder > 16 || (remainder == 16 && (result & 1)))
		result++;
	return oldValue + sign * result;
}

void GraphicsManager::drawFilmMask(const Graphics::Surface &mask, const Common::Point &pos) {
	if (_screenBuffer == nullptr)
		return;

	// FUN_0040f3f0 / FUN_0046f650: the mask PBM palette stores an alpha
	// value in its low 5 bits and blends the captured screen rectangle
	// toward FUN_0047d520(0xffff, 0, 1.5f) == 0x39e7.
	static const int kMaskTargetRed = (0x39e7 >> 11) & 0x1f;
	static const int kMaskTargetGreen = (0x39e7 >> 5) & 0x3f;
	static const int kMaskTargetBlue = 0x39e7 & 0x1f;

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
			const int alpha = m & 0x1f;
			if (alpha == 0)
				continue;
			const int sx = pos.x + x;
			if (sx < 0 || sx >= width)
				continue;

			const uint16 color = screen[sy * screenPitch + sx];
			const int r = maskBlendChannel((color >> 11) & 0x1f, kMaskTargetRed, alpha);
			const int g = maskBlendChannel((color >> 5) & 0x3f, kMaskTargetGreen, alpha);
			const int b = maskBlendChannel(color & 0x1f, kMaskTargetBlue, alpha);
			screen[sy * screenPitch + sx] = (uint16)((r << 11) | (g << 5) | b);
		}
	}
}

static uint16 filmBevelShade(uint16 color, int level) {
	// FUN_0046d590 / FUN_0046d650 use precomputed 33-level RGB555 tables.
	// For the film bevel levels 6, 10 and 13 they are exactly
	// (value * (32 - level) + 15) >> 5, except that the red table has a
	// minimum of 1.
	const int factor = 32 - level;
	int r = (((color >> 11) & 0x1f) * factor + 15) >> 5;
	int g = (((color >> 5) & 0x3f) * factor + 15) >> 5;
	int b = ((color & 0x1f) * factor + 15) >> 5;
	if (r < 1)
		r = 1;
	return (uint16)((r << 11) | (g << 5) | b);
}

void GraphicsManager::drawFilmBevel(const Common::Rect &rect, int bevel) {
	if (_screenBuffer == nullptr)
		return;

	// FUN_00465950(w, h, 4, surface): the loop is inclusive (e = 0..4).
	// The fifth ring lies under the film frame, leaving a visible 4 px
	// border around it. Top/left use shade 6, bottom/right shade 13 and
	// the top-right / bottom-left corners shade 10.
	const int boxWidth = rect.width();
	const int boxHeight = rect.height();
	if (boxWidth <= 0 || boxHeight <= 0)
		return;

	const int screenWidth = _screenBuffer->w;
	const int screenHeight = _screenBuffer->h;
	const int screenPitch = _screenBuffer->pitch / 2;
	uint16 *screen = (uint16 *)_screenBuffer->getPixels();

	auto shadePixel = [&](int x, int y, int level) {
		const int sx = rect.left + x;
		const int sy = rect.top + y;
		if (sx < 0 || sx >= screenWidth || sy < 0 || sy >= screenHeight)
			return;
		uint16 &pixel = screen[sy * screenPitch + sx];
		pixel = filmBevelShade(pixel, level);
	};

	for (int e = 0; e <= bevel; e++) {
		shadePixel(boxWidth - e - 1, e, 10);
		shadePixel(e, boxHeight - e - 1, 10);

		for (int x = e; x <= boxWidth - e - 2; x++)
			shadePixel(x, e, 6);
		for (int y = e + 1; y <= boxHeight - e - 2; y++)
			shadePixel(boxWidth - e - 1, y, 13);
		for (int x = e + 1; x <= boxWidth - e - 1; x++)
			shadePixel(x, boxHeight - e - 1, 13);
		for (int y = e + 1; y <= boxHeight - e - 2; y++)
			shadePixel(e, y, 6);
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

void GraphicsManager::draw(const Graphics::Surface &surface, const Common::Rect &srcRect, const Common::Point &pos) {
	Common::Rect clipped = srcRect;
	clipped.clip(Common::Rect(surface.w, surface.h));
	if (!clipped.isEmpty())
		_screenBuffer->blitFrom(surface, clipped, pos);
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

void GraphicsManager::drawTextLines(const Common::Array<Common::U32String> &lines, int boxLeft, int boxTop,
		int width, uint32 color, Graphics::TextAlign align) {
	if (lines.empty() || width <= 0 || _screenBuffer == nullptr)
		return;

	Graphics::Font *baseFont = _vm->getResourceManager()->getFont();
	if (baseFont == nullptr)
		return;
	Font *font = static_cast<Font *>(baseFont);

	Graphics::ManagedSurface *target = (_uiActive && _uiBuffer != nullptr) ? _uiBuffer : _screenBuffer;
	Graphics::Surface *dst = target->surfacePtr();
	const uint16 *screenPixels = (const uint16 *)_screenBuffer->getPixels();
	const int screenPitch = _screenBuffer->pitch / 2;
	const uint16 *uiPixels = (_uiActive && _uiBuffer != nullptr) ? (const uint16 *)_uiBuffer->getPixels() : nullptr;
	const int uiPitch = uiPixels != nullptr ? _uiBuffer->pitch / 2 : 0;
	static const uint16 kUiTransparent = 0xf81f;

	const int blockHeight = (int)lines.size() * kTextLineBoxHeight;
	Common::Array<uint16> background;
	background.resize((uint)(width * blockHeight));
	for (int y = 0; y < blockHeight; y++) {
		const int sy = boxTop + y;
		for (int x = 0; x < width; x++) {
			const int sx = boxLeft + x;
			uint16 colorValue = 0;
			if (sx >= 0 && sx < kScreenWidth && sy >= 0 && sy < kScreenHeight) {
				colorValue = screenPixels[sy * screenPitch + sx];
				if (uiPixels != nullptr) {
					const uint16 uiColor = uiPixels[sy * uiPitch + sx];
					if (uiColor != kUiTransparent)
						colorValue = uiColor;
				}
			}
			background[y * width + x] = colorValue;
		}
	}

	// FUN_0040c8e0 draws each line's shadow first, then the foreground text.
	for (uint i = 0; i < lines.size(); i++) {
		const Common::U32String &line = lines[i];
		const int lineWidth = font->measureText(line);
		int lineX = boxLeft;
		if (align == Graphics::kTextAlignCenter)
			lineX = boxLeft + (width - lineWidth) / 2;
		else if (align == Graphics::kTextAlignRight)
			lineX = boxLeft + width - lineWidth;
		const int lineY = boxTop + (int)i * kTextLineHeight;
		font->drawTextShadow(dst, line, lineX, lineY, background.data(), width, width, blockHeight,
			boxLeft, boxTop);
		font->drawText(dst, line, lineX, lineY, color);
	}
}

void GraphicsManager::drawText(const Common::String &text, const Common::Point &pos, int width, const TextColor &color, Graphics::TextAlign align) {
	Common::Array<Common::U32String> lines;
	lines.push_back(toGlyphString(text));
	drawTextLines(lines, pos.x, pos.y, width, color.toUint(), align);
}

void GraphicsManager::drawTextWrapped(const Common::String &text, const Common::Point &pos, int width, const TextColor &color, Graphics::TextAlign align) {
	Graphics::Font *baseFont = _vm->getResourceManager()->getFont();
	if (baseFont == nullptr)
		return;
	Font *font = static_cast<Font *>(baseFont);
	Common::Array<Common::U32String> lines = wrapGlyphText(font, toGlyphString(text), width);
	int topY = pos.y;
	const int advance = (int)lines.size() * kTextLineHeight;
	if (topY < 0)
		topY = 1;
	else if (topY + advance > kScreenHeight - 1)
		topY = (kScreenHeight - 1) - advance;
	drawTextLines(lines, pos.x, topY, width, color.toUint(), align);
}

void GraphicsManager::drawTextBottom(const Common::String &text, int centerX, int bottomY, int width, const TextColor &color, Graphics::TextAlign align) {
	Graphics::Font *baseFont = _vm->getResourceManager()->getFont();
	if (baseFont == nullptr)
		return;
	Font *font = static_cast<Font *>(baseFont);
	Common::Array<Common::U32String> lines = wrapGlyphText(font, toGlyphString(text), width);

	const int halfWidth = width / 2;
	int left = centerX - halfWidth;
	if (left < 0) {
		centerX = 1 + halfWidth;
		left = centerX - halfWidth;
	} else if (centerX + halfWidth > kScreenWidth) {
		centerX = (kScreenWidth - 1) - halfWidth;
		left = centerX - halfWidth;
	}

	const int advance = (int)lines.size() * kTextLineHeight;
	int anchorY = bottomY;
	if (anchorY - advance < 0)
		anchorY = 1;
	else if (anchorY > kScreenHeight - 1)
		anchorY = (kScreenHeight - 1) - advance;
	const int topY = anchorY - advance;
	drawTextLines(lines, left, topY, width, color.toUint(), align);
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
