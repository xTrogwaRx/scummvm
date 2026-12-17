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
#include "common/events.h"
#include "graphics/cursorman.h"
#include "graphics/surface.h"

#include "orlando/mouse.h"
#include "orlando/orlando.h"
#include "orlando/resource.h"
#include "orlando/graphics.h"

namespace Orlando {

namespace {

// Original bullet-menu geometry (DAT_00502b88..DAT_00502b9a):
// icon offsets inside POCISK/POCISK2 and their strict hit rectangles.
static const int kBulletIconX[5] = { 54, 90, 121, 71, 74 };
static const int kBulletIconY[5] = { 70, 111, 90, 80, 49 };
static const int kBulletHitW[5] = { 22, 20, 32, 36, 42 };
static const int kBulletHitH[5] = { 38, 26, 32, 23, 34 };
// Processing order of the original hover branches (LUPA, STRZA, REKA, PIESC, SPLUWA).
static const int kBulletActionOrder[5] = {
	kCursorExamine, kCursorPointer, kCursorTake, kCursorHit, kCursorGun
};

static bool insideStrict(int left, int top, int right, int bottom, const Common::Point &pt) {
	return pt.x > left && pt.x < right && pt.y > top && pt.y < bottom;
}

} // End of anonymous namespace

Mouse::Mouse(OrlandoEngine *vm) : _vm(vm), _leftButton(kButtonNormal), _rightButton(kButtonNormal), _cursor(kCursorPointer), _modeSwitchEnabled(true),
		_escapePressed(false), _bulletMenuActive(false), _bulletUseGun(false), _bulletMenuPos(0, 0) {
	for (int i = 0; i < kCursorModes; i++)
		_cursorSurfaces[i] = nullptr;
	for (int i = 0; i < kCursorItem; i++) {
		_bulletHover[i] = false;
		_bulletPrevHover[i] = false;
	}
	for (int i = 0; i < 2; i++) {
		_bulletBackground[i] = nullptr;
		for (int j = 0; j < kCursorItem; j++)
			_bulletIcons[i][j] = nullptr;
	}
}

Mouse::~Mouse() {
	for (int i = 0; i < kCursorModes; i++) {
		if (_cursorSurfaces[i] != nullptr) {
			_cursorSurfaces[i]->free();
			delete _cursorSurfaces[i];
		}
	}
	for (int i = 0; i < 2; i++) {
		if (_bulletBackground[i] != nullptr) {
			_bulletBackground[i]->free();
			delete _bulletBackground[i];
		}
		for (int j = 0; j < kCursorItem; j++) {
			if (_bulletIcons[i][j] != nullptr) {
				_bulletIcons[i][j]->free();
				delete _bulletIcons[i][j];
			}
		}
	}
}

static const char *cursorMacros[] = {
    "POKAZANIE",  // kCursorPointer
    "PATRZENIE",  // kCursorExamine
    "UDERZENIE",  // kCursorHit
    "STRZELANIE", // kCursorGun
    "BRANIE",     // kCursorTake
    "PIERDOLA",   // kCursorItem
    "LEWO",       // kCursorArrowLeft
    "PRAWO",      // kCursorArrowRight
    "DOL",        // kCursorArrowDown
    "TO_IN",      // kCursorArrowIn
    "UP",         // kCursorArrowUp
    "TO_OUT",     // kCursorArrowOut
    "",           // kCursorScrollLeft
    "",           // kCursorScrollRight
};

static const char *cursorGraphics[] = {
    "WSK08.BM",    // kCursorPointer
    "BLIR00.BM",   // kCursorExamine
    "FIS09.BM",    // kCursorHit
    "KOLT01.BM",   // kCursorGun
    "HAN10.BM",    // kCursorTake
    "RAMKA.BM",    // kCursorItem
    "LEFT015.BM",  // kCursorArrowLeft
    "RIGHT15.BM",  // kCursorArrowRight
    "STDN0001.BM", // kCursorArrowDown
    "TOIN0001.BM", // kCursorArrowIn
    "STUP0001.BM", // kCursorArrowUp
    "TOUT0015.BM", // kCursorArrowOut
    "SCLF0001.BM", // kCursorScrollLeft
    "SCRG0001.BM", // kCursorScrollRight
};

// POCISK.BM/POCISK2.BM and their highlighted icon overlays. Variant 0 is
// used when the script variable GUN is 0, variant 1 when GUN is 1.
static const char *bulletBackgrounds[2] = {
    "POCISK.BM",
    "POCISK2.BM",
};

static const char *bulletIcons[2][5] = {
    { "STRZA_1.BM", "LUPA_1.BM", "PIESC_1.BM", nullptr,      "REKA_1.BM" },
    { "STRZA_2.BM", "LUPA_2.BM", "PIESC_2.BM", "SPLUWA_2.BM", "REKA_2.BM" },
};

void Mouse::updateCursor() const {
	Graphics::Surface *surface = _cursorSurfaces[_cursor];
	CursorMan.replaceCursor(surface->getPixels(), surface->w, surface->h, 0, 0, 0, false, &surface->format);
}

bool Mouse::initialize() {
	ResourceManager *resources = _vm->getResourceManager();

	for (int i = 0; i < kCursorModes; i++) {
		if (Common::File *file = resources->loadResourceFile(cursorGraphics[i])) {
			_cursorSurfaces[i] = _vm->getGraphicsManager()->loadRawBitmap(file);
		} else {
			return false;
		}
	}

	for (int variant = 0; variant < 2; variant++) {
		Common::File *bgFile = resources->loadResourceFile(bulletBackgrounds[variant]);
		if (bgFile == nullptr)
			return false;
		_bulletBackground[variant] = _vm->getGraphicsManager()->loadRawBitmap(bgFile);

		for (int mode = 0; mode < kCursorItem; mode++) {
			if (bulletIcons[variant][mode] == nullptr)
				continue;
			Common::File *iconFile = resources->loadResourceFile(bulletIcons[variant][mode]);
			if (iconFile == nullptr)
				return false;
			_bulletIcons[variant][mode] = _vm->getGraphicsManager()->loadRawBitmap(iconFile);
		}
	}

	updateCursor();
	setVisible(true);

	return true;
}

void Mouse::reset() {
	_escapePressed = false;
	if (_leftButton == kButtonReleased)
		_leftButton = kButtonNormal;
	if (_rightButton == kButtonReleased)
		_rightButton = kButtonNormal;
}

void Mouse::onEvent(const Common::Event &event) {
	switch (event.type) {
	case Common::EVENT_LBUTTONDOWN:
		_leftButton = kButtonPressed;
		break;
	case Common::EVENT_LBUTTONUP:
		_leftButton = kButtonReleased;
		break;
	case Common::EVENT_RBUTTONDOWN:
		_rightButton = kButtonPressed;
		break;
	case Common::EVENT_RBUTTONUP:
		_rightButton = kButtonReleased;
		break;
	case Common::EVENT_KEYDOWN:
		if (event.kbd.keycode == Common::KEYCODE_ESCAPE)
			_escapePressed = true;
		break;
	default:
		break;
	}
}

void Mouse::closeBulletMenu() {
	_bulletMenuActive = false;
	for (int i = 0; i < kCursorItem; i++) {
		_bulletHover[i] = false;
		_bulletPrevHover[i] = false;
	}
}

void Mouse::resetBulletMenu(bool useGun) {
	_bulletUseGun = useGun;
	_bulletMenuPos = Common::Point(0, 0);
	closeBulletMenu();
}

bool Mouse::updateBulletMenu(bool allowed, int scrollX) {
	if (!allowed || !_modeSwitchEnabled) {
		if (_bulletMenuActive)
			closeBulletMenu();
		return false;
	}

	// Original b660 order: Escape closes an active bullet first, then a held
	// right button may open it (if the menu is not already open).
	if (_bulletMenuActive && _escapePressed)
		closeBulletMenu();

	if (!_bulletMenuActive && _rightButton == kButtonPressed && _cursor != kCursorItem) {
		const Graphics::Surface *bg = _bulletBackground[_bulletUseGun ? 1 : 0];
		if (bg == nullptr)
			return false;

		_bulletMenuActive = true;
		for (int i = 0; i < kCursorItem; i++) {
			_bulletHover[i] = false;
			_bulletPrevHover[i] = false;
		}
		setCursor(kCursorPointer);

		const Common::Point mousePos = getPosition();
		// The original places the bullet at rawMouse - (102,97) and tests hits
		// with the pointer-mode script cursor at rawMouse - (9,12). In ports
		// ScummVM's cursor hotspot is (0,0), so getPosition() is that script
		// point (arrow tip); convert the same relative placement to it.
		int x = mousePos.x - 93;
		int y = mousePos.y - 85;
		const int minX = scrollX + 10;
		const int maxX = scrollX + 630 - bg->w;
		if (x < minX)
			x = minX;
		if (x > maxX)
			x = maxX;
		const int maxY = 470 - bg->h;
		if (y < 15)
			y = 15;
		if (y > maxY)
			y = maxY;
		_bulletMenuPos = Common::Point(x, y);
	}

	if (!_bulletMenuActive)
		return false;

	// Compute all hover flags before handling transitions, matching the
	// original b660 order. The hit tests use strict inequalities.
	const Common::Point mousePos = getPosition();
	const bool leftHeld = (_leftButton == kButtonPressed);
	bool hover[kCursorItem];
	for (int mode = 0; mode < kCursorItem; mode++) {
		hover[mode] = false;
		if (!leftHeld)
			continue;
		if (mode == kCursorGun && !_bulletUseGun)
			continue;
		const int left = _bulletMenuPos.x + kBulletIconX[mode];
		const int top = _bulletMenuPos.y + kBulletIconY[mode];
		if (insideStrict(left, top, left + kBulletHitW[mode], top + kBulletHitH[mode], mousePos))
			hover[mode] = true;
	}

	for (int i = 0; i < 5; i++) {
		const int mode = kBulletActionOrder[i];
		const bool cur = hover[mode];
		if (_bulletPrevHover[mode] != cur) {
			// The original activates an action when the left-button hover
			// flag transitions from true to false while the pointer is still
			// inside that action's rectangle (i.e. on release inside it).
			if (!cur) {
				const int left = _bulletMenuPos.x + kBulletIconX[mode];
				const int top = _bulletMenuPos.y + kBulletIconY[mode];
				if (insideStrict(left, top, left + kBulletHitW[mode], top + kBulletHitH[mode], mousePos)) {
					_bulletMenuActive = false;
					setCursor((CursorMode)mode);
				}
			}
		}
		_bulletPrevHover[mode] = cur;
	}

	if (!_bulletMenuActive) {
		for (int i = 0; i < kCursorItem; i++) {
			_bulletHover[i] = false;
			_bulletPrevHover[i] = false;
		}
		return true;
	}

	for (int i = 0; i < kCursorItem; i++)
		_bulletHover[i] = hover[i];
	return true;
}

void Mouse::drawBulletMenu(GraphicsManager *graphics) const {
	if (!_bulletMenuActive || graphics == nullptr)
		return;
	const int variant = _bulletUseGun ? 1 : 0;
	if (_bulletBackground[variant] == nullptr)
		return;

	graphics->drawTransparent(*_bulletBackground[variant], _bulletMenuPos);
	for (int mode = 0; mode < kCursorItem; mode++) {
		if (!_bulletHover[mode])
			continue;
		if (_bulletIcons[variant][mode] == nullptr)
			continue;
		const Common::Point iconPos(_bulletMenuPos.x + kBulletIconX[mode], _bulletMenuPos.y + kBulletIconY[mode]);
		graphics->drawTransparent(*_bulletIcons[variant][mode], iconPos);
	}
}

Common::Point Mouse::getPosition() const {
	return _vm->getEventManager()->getMousePos();
}

bool Mouse::isOver(const Common::Rect &rect) const {
	return rect.contains(getPosition());
}

bool Mouse::getVisible() const {
	return CursorMan.isVisible();
}

void Mouse::setVisible(bool visible) const {
	CursorMan.showMouse(visible);
}

Common::String Mouse::getCursorMacroName(const Common::String &id) const {
	Common::String macroName = cursorMacros[_cursor];
	macroName += "-";
	macroName += id;
	return macroName;
}

} // End of namespace Orlando
