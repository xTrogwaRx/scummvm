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

// Original FUN_0042b080 converts the hardware cursor position to script
// coordinates (MOUSEX/MOUSEY) with a per-mode offset. The original draws the
// cursor frame centered on the hardware position (FUN_00426300), so ScummVM's
// cursor hotspot is always the frame center while game logic uses this offset.
static void cursorScriptOffset(CursorMode mode, int &offsetX, int &offsetY) {
	switch (mode) {
	case kCursorPointer:  offsetX = 9;  offsetY = 12; break;
	case kCursorExamine:  offsetX = 4;  offsetY = 4;  break;
	case kCursorHit:      offsetX = 7;  offsetY = 10; break;
	case kCursorGun:      offsetX = 0;  offsetY = 0;  break;
	case kCursorTake:     offsetX = 10; offsetY = -8; break;
	case kCursorItem:
	case kCursorScrollLeft:
	case kCursorScrollRight:
		offsetX = 0;
		offsetY = 0;
		break;
	default:
		// Directional arrow cursors (original modes 0x0a..0x11).
		offsetX = 9;
		offsetY = 12;
		break;
	}
}

} // End of anonymous namespace

Mouse::Mouse(OrlandoEngine *vm) : _vm(vm), _leftButton(kButtonNormal), _rightButton(kButtonNormal), _cursor(kCursorPointer), _lastNonItemCursor(kCursorPointer), _modeSwitchEnabled(true),
		_escapePressed(false), _suppressLeftClick(false), _rightClickPending(false), _suppressRightClick(false),
		_pointerFrame(4), _pointerDir(1), _examineFrame(9), _examineDir(1), _actionFrame(0), _actionCounter(0), _lastMouseX(0),
		_cursorAnimTimer(2), _cursorAnimAccumulator(0), _cursorAnimLastTime(0), _cursorTarget(false),
		_renderedMode(kCursorPointer), _lastRenderedSurface(nullptr), _transitionActive(false), _transitionScale(1.0f), _transitionStep(-0.08f),
		_transitionOldSurface(nullptr), _transitionSurface(nullptr), _cursorVisualDirty(true),
		_itemCursorSurface(nullptr), _bulletMenuActive(false), _bulletUseGun(false), _bulletMenuPos(0, 0) {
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
		for (Common::Array<Graphics::Surface *>::iterator j = _cursorFrames[i].begin(); j != _cursorFrames[i].end(); ++j) {
			if (*j != nullptr) {
				(*j)->free();
				delete *j;
			}
		}
	}
	if (_transitionSurface != nullptr) {
		_transitionSurface->free();
		delete _transitionSurface;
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

// Original cursor frame sets (FUN_0044c450):
// 0 pointer: WSK00..08 (9)
// 1 examine: LUPA01..09 (9) then BLIR00..04 (5)
// 2 hit: FIS00..09 (10)
// 3 gun: KOLT01..04 (4)
// 4 take: HAN01..10 (10)
// 5 item: RAMKA.BM (dynamic item cursor in the original)
// 6..13 scroll arrows: 15 frames each.
static int cursorFrameCount(CursorMode mode) {
	switch (mode) {
	case kCursorPointer: return 9;
	case kCursorExamine: return 14;
	case kCursorHit: return 10;
	case kCursorGun: return 4;
	case kCursorTake: return 10;
	case kCursorItem: return 1;
	default: return 15;
	}
}

static Common::String cursorFrameName(CursorMode mode, int index) {
	switch (mode) {
	case kCursorPointer:
		return Common::String::format("WSK%02d.BM", index);
	case kCursorExamine:
		if (index < 9)
			return Common::String::format("LUPA%02d.BM", index + 1);
		return Common::String::format("BLIR%02d.BM", index - 9);
	case kCursorHit:
		return Common::String::format("FIS%02d.BM", index);
	case kCursorGun:
		return Common::String::format("KOLT%02d.BM", index + 1);
	case kCursorTake:
		return Common::String::format("HAN%02d.BM", index + 1);
	case kCursorItem:
		return "RAMKA.BM";
	case kCursorArrowLeft:
		return Common::String::format("LEFT%03d.BM", index + 1);
	case kCursorArrowRight:
		return Common::String::format("RIGHT%02d.BM", index + 1);
	case kCursorArrowDown:
		return Common::String::format("STDN%04d.BM", index + 1);
	case kCursorArrowIn:
		return Common::String::format("TOIN%04d.BM", index + 1);
	case kCursorArrowUp:
		return Common::String::format("STUP%04d.BM", index + 1);
	case kCursorArrowOut:
		return Common::String::format("TOUT%04d.BM", index + 1);
	case kCursorScrollLeft:
		return Common::String::format("SCLF%04d.BM", index + 1);
	case kCursorScrollRight:
		return Common::String::format("SCRG%04d.BM", index + 1);
	}
	return Common::String();
}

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

const Graphics::Surface *Mouse::getCurrentCursorFrame() const {
	if (_cursor == kCursorItem && _itemCursorSurface != nullptr)
		return _itemCursorSurface;
	const Common::Array<Graphics::Surface *> &frames = _cursorFrames[_cursor];
	if (frames.empty())
		return nullptr;

	int index = 0;
	switch (_cursor) {
	case kCursorPointer:
		index = CLIP(_pointerFrame, 0, 8);
		break;
	case kCursorExamine:
		// LUPA01..09 (normal, driven by pointerFrame) or BLIR00..04
		// (hover/applicable, driven by examineFrame 9..13).
		index = _cursorTarget ? _examineFrame : _pointerFrame;
		break;
	case kCursorHit:
		index = CLIP(_actionFrame, 0, 9);
		break;
	case kCursorGun:
		index = CLIP(_actionFrame, 0, 3);
		break;
	case kCursorTake:
		index = CLIP(_actionFrame, 0, 9);
		break;
	case kCursorItem:
		index = 0;
		break;
	default:
		index = CLIP(_actionFrame, 0, 14);
		break;
	}
	index = CLIP(index, 0, (int)frames.size() - 1);
	return frames[index];
}

void Mouse::renderScaledCursor(const Graphics::Surface *source, float scale) {
	if (source == nullptr || source->w <= 0 || source->h <= 0)
		return;
	if (source->format.bytesPerPixel != 2) {
		CursorMan.replaceCursor(source->getPixels(), source->w, source->h, source->w / 2, source->h / 2, 0, false, &source->format);
		return;
	}

	const int canvasW = source->w;
	const int canvasH = source->h;
	int scaledW = (int)(canvasW * scale);
	int scaledH = (int)(canvasH * scale);
	if (scaledW < 1)
		scaledW = 1;
	if (scaledH < 1)
		scaledH = 1;
	if (scaledW > canvasW)
		scaledW = canvasW;
	if (scaledH > canvasH)
		scaledH = canvasH;

	Graphics::Surface *scaled = new Graphics::Surface();
	scaled->create(canvasW, canvasH, source->format);
	memset(scaled->getPixels(), 0, scaled->pitch * scaled->h);

	const uint16 *src = (const uint16 *)source->getPixels();
	const int srcPitch = source->pitch / 2;
	uint16 *dst = (uint16 *)scaled->getPixels();
	const int dstPitch = scaled->pitch / 2;
	const int offX = (canvasW - scaledW) / 2;
	const int offY = (canvasH - scaledH) / 2;

	// FUN_0046e580 averages the non-transparent RGB565 pixels of each source
	// block when drawing the shrinking/growing cursor during a type change.
	for (int y = 0; y < scaledH; y++) {
		const int sy0 = y * canvasH / scaledH;
		const int sy1 = MAX(sy0 + 1, (y + 1) * canvasH / scaledH);
		for (int x = 0; x < scaledW; x++) {
			const int sx0 = x * canvasW / scaledW;
			const int sx1 = MAX(sx0 + 1, (x + 1) * canvasW / scaledW);
			uint32 sumR = 0, sumG = 0, sumB = 0;
			int count = 0;
			for (int sy = sy0; sy < sy1; sy++) {
				const uint16 *row = src + sy * srcPitch;
				for (int sx = sx0; sx < sx1; sx++) {
					const uint16 color = row[sx];
					if (color != 0) {
						sumR += color & 0xF800;
						sumG += color & 0x07E0;
						sumB += color & 0x001F;
						count++;
					}
				}
			}
			if (count > 0) {
				const uint16 color = (uint16)(((sumR / count) & 0xF800) |
						((sumG / count) & 0x07E0) | ((sumB / count) & 0x001F));
				dst[(offY + y) * dstPitch + offX + x] = color;
			}
		}
	}

	CursorMan.replaceCursor(scaled->getPixels(), scaled->w, scaled->h, scaled->w / 2, scaled->h / 2, 0, false, &scaled->format);
	Graphics::Surface *old = _transitionSurface;
	_transitionSurface = scaled;
	if (old != nullptr) {
		old->free();
		delete old;
	}
}

void Mouse::updateCursorVisual() {
	const Graphics::Surface *current = getCurrentCursorFrame();
	if (current == nullptr)
		return;

	if (_transitionActive && _transitionScale < 0.999f) {
		const Graphics::Surface *source = (_transitionStep > 0.0f) ? current : _transitionOldSurface;
		if (source == nullptr)
			source = current;
		renderScaledCursor(source, _transitionScale);
	} else {
		CursorMan.replaceCursor(current->getPixels(), current->w, current->h, current->w / 2, current->h / 2, 0, false, &current->format);
		if (_transitionSurface != nullptr) {
			_transitionSurface->free();
			delete _transitionSurface;
			_transitionSurface = nullptr;
		}
	}
	_lastRenderedSurface = current;
	_cursorVisualDirty = false;
}

void Mouse::advanceCursorTransition() {
	if (!_transitionActive)
		return;
	_transitionScale += _transitionStep;
	const Graphics::Surface *current = getCurrentCursorFrame();
	if (_transitionScale <= 0.25f) {
		_transitionStep = 0.08f;
		_transitionOldSurface = current;
	}
	if (_transitionStep > 0.0f)
		_transitionOldSurface = current;
	if (_transitionScale >= 0.999f) {
		_transitionActive = false;
		_transitionScale = 1.0f;
		_transitionStep = -0.08f;
		_transitionOldSurface = nullptr;
	}
}

void Mouse::updateCursorFollowMouse() {
	const int rawX = getRawPosition().x;
	if (_lastMouseX < rawX && _pointerFrame < 8)
		_pointerFrame++;
	if (rawX < _lastMouseX && _pointerFrame > 0)
		_pointerFrame--;
	if (rawX == _lastMouseX) {
		if (_pointerFrame > 4)
			_pointerFrame--;
		if (_pointerFrame < 4)
			_pointerFrame++;
	}
	_lastMouseX = rawX;
}

void Mouse::updateCursorFrameState(bool dialogueActive) {
	if (dialogueActive) {
		// Original FUN_00425670 final branch (DAT_00856f12 or DAT_008fbb34):
		// pointer frames follow the horizontal mouse movement.
		updateCursorFollowMouse();
		return;
	}

	switch (_cursor) {
	case kCursorPointer:
		if (_cursorTarget && !_bulletMenuActive) {
			_pointerFrame += _pointerDir;
			if (_pointerFrame > 7) {
				_pointerDir = -1;
				_pointerFrame = 8;
			}
			if (_pointerFrame < 1) {
				_pointerDir = 1;
				_pointerFrame = 0;
			}
		} else {
			updateCursorFollowMouse();
		}
		break;
	case kCursorExamine:
		if (_cursorTarget) {
			_actionCounter++;
			if ((_actionCounter & 1) != 0)
				_examineFrame += _examineDir;
			if (_examineFrame > 13) {
				_examineDir = -1;
				_examineFrame = 13;
			}
			if (_examineFrame < 9) {
				_examineDir = 1;
				_examineFrame = 9;
			}
		} else {
			updateCursorFollowMouse();
		}
		break;
	case kCursorHit:
		if (_cursorTarget || _actionFrame != 4) {
			_actionCounter++;
			if ((_actionCounter & 3) != 0)
				_actionFrame += _pointerDir;
			if (_actionFrame > 8) {
				_pointerDir = -1;
				_actionFrame = 9;
			}
			if (_actionFrame < 1) {
				_pointerDir = 1;
				_actionFrame = 0;
			}
		} else {
			_pointerDir = 1;
		}
		break;
	case kCursorGun:
		if (_cursorTarget || _actionFrame != 0) {
			_actionCounter++;
			if (_actionCounter % 10 != 0)
				_actionFrame += _pointerDir;
			if (_actionFrame > 2) {
				_pointerDir = -1;
				_actionFrame = 3;
			}
			if (_actionFrame < 1) {
				_pointerDir = 1;
				_actionFrame = 0;
			}
		} else {
			_pointerDir = 1;
		}
		break;
	case kCursorTake:
		if (_cursorTarget || _actionFrame != 0) {
			_actionCounter++;
			if ((_actionCounter & 3) != 0)
				_actionFrame += _pointerDir;
			if (_actionFrame > 8) {
				_pointerDir = -1;
				_actionFrame = 9;
			}
			if (_actionFrame < 1) {
				_pointerDir = 1;
				_actionFrame = 0;
			}
		} else {
			_pointerDir = 1;
		}
		break;
	case kCursorItem:
		break;
	default:
		// Scroll-arrow cursors 10/0xb/0xd/0xe/0xf/0x11/0x14/0x15.
		_actionFrame += _pointerDir;
		if (_actionFrame > 13) {
			_pointerDir = -1;
			_actionFrame = 14;
		}
		if (_actionFrame < 1) {
			_pointerDir = 1;
			_actionFrame = 0;
		}
		break;
	}
}

void Mouse::resetCursorAnimationState() {
	if (_transitionSurface != nullptr) {
		_transitionSurface->free();
		delete _transitionSurface;
		_transitionSurface = nullptr;
	}
	_pointerFrame = 4;
	_pointerDir = 1;
	_examineFrame = 9;
	_examineDir = 1;
	_actionFrame = 0;
	_actionCounter = 0;
	_lastMouseX = getRawPosition().x;
	_cursorAnimTimer = 2;
	_cursorAnimAccumulator = 0;
	_cursorAnimLastTime = 0;
	_cursorTarget = false;
	_renderedMode = _cursor;
	_lastRenderedSurface = nullptr;
	_transitionActive = false;
	_transitionScale = 1.0f;
	_transitionStep = -0.08f;
	_transitionOldSurface = nullptr;
	_cursorVisualDirty = true;
}

void Mouse::updateCursorAnimation(uint32 time, bool targetApplicable, bool dialogueActive) {
	bool visualDirty = _cursorVisualDirty;

	if (_cursor != _renderedMode) {
		_transitionActive = true;
		_transitionScale = 1.0f;
		_transitionStep = -0.08f;
		_transitionOldSurface = _lastRenderedSurface;
		if (_transitionOldSurface == nullptr)
			_transitionOldSurface = getCurrentCursorFrame();
		_renderedMode = _cursor;
		visualDirty = true;
	}

	const bool target = targetApplicable && !dialogueActive && !_transitionActive;
	if (target != _cursorTarget) {
		_cursorTarget = target;
		visualDirty = true;
	}

	uint32 delta = 0;
	if (_cursorAnimLastTime == 0) {
		_cursorAnimLastTime = time;
	} else {
		delta = time - _cursorAnimLastTime;
		_cursorAnimLastTime = time;
	}
	_cursorAnimAccumulator += delta;
	while (_cursorAnimAccumulator >= 15) {
		_cursorAnimAccumulator -= 15;
		_cursorAnimTimer--;
	}
	if (_cursorAnimTimer < 1) {
		_cursorAnimTimer = 2;
		updateCursorFrameState(dialogueActive);
		visualDirty = true;
	}

	if (_transitionActive) {
		advanceCursorTransition();
		visualDirty = true;
	}

	if (visualDirty)
		updateCursorVisual();
}

bool Mouse::initialize() {
	ResourceManager *resources = _vm->getResourceManager();

	for (int mode = 0; mode < kCursorModes; mode++) {
		const int count = cursorFrameCount((CursorMode)mode);
		for (int i = 0; i < count; i++) {
			const Common::String name = cursorFrameName((CursorMode)mode, i);
			Common::File *file = resources->loadResourceFile(name.c_str());
			if (file == nullptr)
				return false;
			_cursorFrames[mode].push_back(_vm->getGraphicsManager()->loadRawBitmap(file));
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

	resetCursorAnimationState();
	updateCursorVisual();
	setVisible(true);

	return true;
}

void Mouse::reset() {
	_escapePressed = false;
	_rightClickPending = false;
	if (_leftButton == kButtonReleased)
		_leftButton = kButtonNormal;
	if (_rightButton == kButtonReleased)
		_rightButton = kButtonNormal;
}

void Mouse::onEvent(const Common::Event &event) {
	switch (event.type) {
	case Common::EVENT_LBUTTONDOWN:
		_suppressLeftClick = false;
		_leftButton = kButtonPressed;
		break;
	case Common::EVENT_LBUTTONUP:
		if (_suppressLeftClick) {
			_suppressLeftClick = false;
			_leftButton = kButtonNormal;
		} else {
			_leftButton = kButtonReleased;
		}
		break;
	case Common::EVENT_RBUTTONDOWN:
		_suppressRightClick = false;
		_rightButton = kButtonPressed;
		_rightClickPending = true;
		break;
	case Common::EVENT_RBUTTONUP:
		if (_suppressRightClick) {
			_suppressRightClick = false;
			_rightButton = kButtonNormal;
		} else {
			_rightButton = kButtonReleased;
		}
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

bool Mouse::updateBulletMenu(bool allowed) {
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

		const Common::Point rawMousePos = getRawPosition();
		// The original places the bullet at rawMouse - (102,97); hit tests use
		// MOUSEX/MOUSEY, which are derived from rawMouse using the current
		// cursor mode's offset in FUN_0042b080.
		int x = rawMousePos.x - 102;
		int y = rawMousePos.y - 97;
		// Original positions the menu in world coordinates and clamps it to
		// shiftX+10..shiftX+630-bgW; the renderer subtracts shiftX again, so
		// in screen space the bounds are simply 10..630-bgW.
		const int minX = 10;
		const int maxX = 630 - bg->w;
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

void Mouse::suppressLeftClick() {
	if (_leftButton == kButtonPressed || _leftButton == kButtonReleased)
		_suppressLeftClick = true;
}

bool Mouse::consumeRightClick() {
	const bool clicked = _rightClickPending;
	_rightClickPending = false;
	return clicked;
}

void Mouse::suppressRightClick() {
	if (_rightButton == kButtonPressed || _rightButton == kButtonReleased) {
		_suppressRightClick = true;
		_rightButton = kButtonNormal;
	}
	_rightClickPending = false;
}

Common::Point Mouse::getRawPosition() const {
	return _vm->getEventManager()->getMousePos();
}

void Mouse::setItemCursorSurface(const Graphics::Surface *surface) {
	if (_itemCursorSurface == surface)
		return;
	_itemCursorSurface = surface;
	_cursorVisualDirty = true;
}

const Graphics::Surface *Mouse::getItemFrameSurface() const {
	if (_cursorFrames[kCursorItem].empty())
		return nullptr;
	return _cursorFrames[kCursorItem][0];
}

Common::Point Mouse::getPosition() const {
	int offsetX, offsetY;
	cursorScriptOffset(_cursor, offsetX, offsetY);
	Common::Point pos = getRawPosition();
	pos.x -= offsetX;
	pos.y -= offsetY;
	return pos;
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
	Common::String macroName;
	if (_cursor == kCursorItem) {
		macroName = _vm->getHeldItemName();
		if (macroName.empty())
			macroName = cursorMacros[_cursor];
	} else if (_cursor >= kCursorArrowLeft && _cursor <= kCursorArrowOut) {
		// Directional exit cursors still act as the normal POKAZANIE pointer
		// (original FUN_004276d0 maps modes 0..4 and defaults to POKAZANIE);
		// the area name supplies the suffix, e.g. POKAZANIE-LEWO.
		macroName = cursorMacros[kCursorPointer];
	} else {
		macroName = cursorMacros[_cursor];
	}
	macroName += "-";
	macroName += id;
	return macroName;
}

} // End of namespace Orlando
