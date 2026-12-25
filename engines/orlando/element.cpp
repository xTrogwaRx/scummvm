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
#include "common/file.h"
#include "graphics/surface.h"
#include "orlando/element.h"
#include "orlando/text_parser.h"
#include "orlando/graphics.h"
#include "orlando/scene.h"
#include "orlando/animation.h"
#include "orlando/window.h"

namespace Orlando {

Element::Element(const Common::String &id) : _id(id), _bpp(16), _window(nullptr), _surface(nullptr), _anim(nullptr) {
}

Element::~Element() {
	delete _anim;
	if (_surface != nullptr) {
		_surface->free();
	}
	delete _surface;
	delete _window;
}

bool Element::load(TextParser &parser, Scene *scene) {
	_bpp = parser.readInt();
	_pos.x = parser.readInt();
	_pos.y = parser.readInt();
	parser.readFloat();
	parser.readFloat();
	for (int i = 0; i < _walkRegion.kPoints; i++) {
		_walkRegion.p[i].x = parser.readInt();
		_walkRegion.p[i].y = parser.readInt();
	}

	if (!_id.hasPrefix("FLX")) {
		_surface = loadSurface(_id, scene);
		if (_surface == nullptr)
			return false;
	}
	// Negative bpp (-8) elements are darkness/animation overlays such as
	// SC005 SZYBY.PBM. The original marks them in DAT_0085ce08 (0x4483a1)
	// and skips them in the static element loop (FUN_0040df90); they are
	// only drawn through their active ACI animation (0x4363a9/0x436759).
	if (_bpp > 0)
		draw();
	return true;
}

Graphics::Surface *Element::loadSurface(const Common::String &name, Scene *scene) {
	// TODO: Figure out -8, seems to make the sprite half-transparent
	return scene->loadSurface(name, ABS(_bpp));
}

namespace {

// Original BRIGHTNESSE (FUN_0041a2c0 case 0x40, 0x41e7af..0x41e979)
// scales the 5/6/5 RGB components of every non-zero palette entry with
// __ftol truncation and forces zero components to 1. The port expands the
// 8bpp palette into the surface at load time, so applying the same formula
// to every non-zero pixel matches the original palette mutation in place.
inline uint16 scaleElementBrightness(uint16 color, float brightness) {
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
	return (r << 11) | (g << 5) | b;
}

} // End of anonymous namespace

void Element::applyBrightness(float brightness) {
	if (_surface == nullptr)
		return;
	if (_surface->format.bytesPerPixel == 2) {
		uint16 *pixels = (uint16 *)_surface->getPixels();
		const int pitch = _surface->pitch / 2;
		for (int y = 0; y < _surface->h; y++) {
			uint16 *row = pixels + y * pitch;
			for (int x = 0; x < _surface->w; x++) {
				if (row[x] != 0)
					row[x] = scaleElementBrightness(row[x], brightness);
			}
		}
	}
	draw();
}

void Element::update(uint32 time) const {
	if (_anim != nullptr) {
		_anim->nextFrame(time, this);
	}
}

void Element::draw() const {
	// Negative bpp elements have no static sprite: they are rendered only
	// while their ACI animation is active. This keeps SC005 SZYBY.PBM (the
	// SAM_INS windows) hidden in the LAST=24 branch where Anima is not run.
	if (_bpp < 0 && (_anim == nullptr || !_anim->isPlaying())) {
		_window->drawFrom(nullptr, _pos);
		return;
	}
	if (_anim != nullptr) {
		const AFrame *frame = _anim->getFrame();
		if (frame != nullptr) {
			const Common::Rect *srcRect = frame->srcRect.isEmpty() ? nullptr : &frame->srcRect;
			_window->drawFrom(frame->surface, _pos + frame->offset, false, 1.0f, 1.0f, srcRect);
		} else {
			_window->drawFrom(nullptr, _pos);
		}
	} else if (_surface != nullptr) {
		_window->drawFrom(_surface, _pos);
	}
}

bool Element::contains(const Common::Point &p) const {
	if (!_window->isVisible())
		return false;
	if (_surface != nullptr) {
		Common::Rect rect(_surface->w, _surface->h);
		rect.moveTo(_pos);
		return rect.contains(p);
	}
	return false;
}

bool Element::isOver(const Common::Point &pos) const {
	if (!_window->isVisible())
		return false;
	int16 baseY = _walkRegion.p[0].y;
	for (uint32 i = 1; i < _walkRegion.kPoints; i++) {
		baseY = MAX(baseY, _walkRegion.p[i].y);
	}
	return _pos.y + baseY > pos.y;
}

bool Element::isUnder(const Common::Point &pos) const {
	if (!_window->isVisible())
		return false;
	int16 baseY = _walkRegion.p[0].y;
	for (uint32 i = 1; i < _walkRegion.kPoints; i++) {
		baseY = MAX(baseY, _walkRegion.p[i].y);
	}
	return _pos.y + baseY < pos.y;
}

/** Original FUN_004031c0: point Y is above (<=) every quad vertex. */
bool Element::priorityAboveAllVertices(int y) const {
	for (uint32 i = 0; i < _walkRegion.kPoints; i++) {
		if (y > _pos.y + _walkRegion.p[i].y)
			return false;
	}
	return true;
}

/** Original FUN_00403240: point Y is below (>=) every quad vertex. */
bool Element::priorityBelowAllVertices(int y) const {
	for (uint32 i = 0; i < _walkRegion.kPoints; i++) {
		if (y < _pos.y + _walkRegion.p[i].y)
			return false;
	}
	return true;
}

namespace {

// Original FUN_00403430. The callers only pass left-to-right edges (x2 > x1),
// so the orientation test reduces to pointY >= lineY at pointX. This matches
// the original float slope test and returns true when the point is on or
// below the edge.
bool pointBelowOrOnEdge(int px, int py, int x1, int y1, int x2, int y2) {
	const int dx = x2 - x1;
	if (dx <= 0)
		return false;
	return (py - y1) * dx >= (px - x1) * (y2 - y1);
}

} // End of anonymous namespace

/** Original FUN_004032c0: point is above some right-going quad edge. */
bool Element::priorityAboveRightEdges(int x, int y) const {
	for (uint32 i = 0; i < _walkRegion.kPoints; i++) {
		uint32 j = (i + 1) % _walkRegion.kPoints;
		if (_walkRegion.p[j].x <= _walkRegion.p[i].x)
			continue;
		const Common::Point a = _pos + _walkRegion.p[i];
		const Common::Point b = _pos + _walkRegion.p[j];
		if (!pointBelowOrOnEdge(x, y, a.x, a.y, b.x, b.y))
			return true;
	}
	return false;
}

/** Original FUN_004034f0: point is on or below some left-going quad edge. */
bool Element::priorityBelowLeftEdges(int x, int y) const {
	for (uint32 i = 0; i < _walkRegion.kPoints; i++) {
		uint32 j = (i + 1) % _walkRegion.kPoints;
		if (_walkRegion.p[j].x >= _walkRegion.p[i].x)
			continue;
		// Reverse the edge so x2 > x1, as the original does.
		const Common::Point a = _pos + _walkRegion.p[j];
		const Common::Point b = _pos + _walkRegion.p[i];
		if (pointBelowOrOnEdge(x, y, a.x, a.y, b.x, b.y))
			return true;
	}
	return false;
}

Common::Rect Element::getDrawRegion() const {
	Common::Rect rect(_surface->w, _surface->h);
	rect.moveTo(_pos);
	return rect;
}

Quad Element::getWalkRegion() const {
	Quad quad = Quad();
	for (int i = 0; i < _walkRegion.kPoints; i++) {
		quad.p[i] = _pos + _walkRegion.p[i];
	}
	return quad;
}

} // End of namespace Orlando
