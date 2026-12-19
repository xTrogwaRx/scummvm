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

#include "graphics/managed_surface.h"

#include "orlando/window.h"
#include "orlando/graphics.h"

namespace Orlando {

namespace {

// FUN_0042b660/FUN_00414680 scale the raw RGB565 components of a PBM
// palette entry (5/6/5), truncating each component and forcing zero
// components of non-zero colors to 1.
inline uint16 scaleBrightness(uint16 color, float brightness) {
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

Window::Window(const Common::Rect &bounds, uint32 order) :
	_surface(new Graphics::ManagedSurface(bounds.width(), bounds.height(), GraphicsManager::kScreenFormat)),
	_clip(bounds), _pos(bounds.left, bounds.top), _visible(true), _order(order), _lastDrawRect() {
	_surface->fillRect(Common::Rect(0, 0, _surface->w, _surface->h), 0);
}

Window::~Window() {
	delete _surface;
}

void Window::setClip(const Common::Rect &clip) {
	_clip = clip;
}

void Window::drawFrom(const Graphics::Surface *surface, const Common::Point &pos, bool flipped, float scale, float brightness, const Common::Rect *srcRect) {
	const Common::Rect bounds(0, 0, _surface->w, _surface->h);

	// CHWINDOW (FUN_00413390 -> FUN_00479e10) sets the window clip
	// rectangle used by the original blitter. The port keeps a full-screen
	// off-screen surface, so clearing only the current clip leaves sprite
	// copies drawn earlier outside it; they reappear when a later CHWINDOW
	// expands the clip. Clear the current clip and the complete rectangle
	// written by the previous draw instead.
	Common::Rect clearRect = _clip;
	clearRect.translate(-_pos.x, -_pos.y);
	clearRect.clip(bounds);
	if (!clearRect.isEmpty())
		_surface->fillRect(clearRect, 0);
	if (!_lastDrawRect.isEmpty()) {
		Common::Rect previousRect = _lastDrawRect;
		previousRect.clip(bounds);
		if (!previousRect.isEmpty())
			_surface->fillRect(previousRect, 0);
	}
	_lastDrawRect = Common::Rect();

	if (surface != nullptr) {
		Common::Rect sourceRect;
		if (srcRect != nullptr && !srcRect->isEmpty())
			sourceRect = *srcRect;
		else
			sourceRect = Common::Rect(surface->w, surface->h);
		sourceRect.clip(Common::Rect(surface->w, surface->h));
		if (!sourceRect.isEmpty()) {
			Common::Rect destRect((int)(sourceRect.width() * scale), (int)(sourceRect.height() * scale));
			destRect.moveTo(pos - _pos);
			_surface->transBlitFrom(*surface, sourceRect, destRect, 0, flipped);

			_lastDrawRect = destRect;
			_lastDrawRect.clip(bounds);

			// The original scales the PBM palette of person/insertion frames
			// before blitting them; raw background/element surfaces stay
			// undarkened. Applying the same scaling to the copied sprite
			// pixels in the window gives the same result without mutating
			// shared frame surfaces.
			if (brightness < 1.0f) {
				Common::Rect brightRect = destRect;
				brightRect.clip(bounds);
				if (!brightRect.isEmpty()) {
					uint16 *pixels = (uint16 *)_surface->getPixels();
					const int pitch = _surface->pitch / 2;
					for (int y = brightRect.top; y < brightRect.bottom; y++) {
						uint16 *row = pixels + y * pitch;
						for (int x = brightRect.left; x < brightRect.right; x++) {
							if (row[x] != 0)
								row[x] = scaleBrightness(row[x], brightness);
						}
					}
				}
			}
		}
	}
}

void Window::drawTo(GraphicsManager *graphics, int shiftX) const {
	if (!_visible)
		return;
	// Window surfaces and CHWINDOW clips use world coordinates; translate
	// them into the 640x480 screen viewport after applying the camera shift.
	Common::Point pos(_pos.x - shiftX, _pos.y);
	Common::Rect clip = _clip;
	clip.translate(-shiftX, 0);
	clip.clip(Common::Rect(0, 0, 640, 480));
	if (!clip.isEmpty())
		graphics->drawTransparent(*_surface, pos, clip);
}

bool Window::isOver(const Window *window) const {
	return _order > window->getOrder();
}

bool Window::isUnder(const Window *window) const {
	return _order < window->getOrder();
}

} // End of namespace Orlando
