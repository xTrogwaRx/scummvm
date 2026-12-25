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
#include "common/events.h"
#include "common/file.h"
#include "common/rect.h"
#include "common/util.h"
#include "graphics/surface.h"

#include "orlando/inventory.h"
#include "orlando/orlando.h"
#include "orlando/scene.h"
#include "orlando/mouse.h"
#include "orlando/graphics.h"
#include "orlando/resource.h"
#include "orlando/jack.h"

namespace Orlando {

namespace {

// Original inventory screen geometry.
static const int kGridX = 110;       // 0x6e from FUN_0042b660
static const int kGridY = 200;       // 0xc8
static const int kCellW = 48;        // 0x30
static const int kCellH = 52;        // 0x34
static const int kIconOffset = 3;    // DAT_00502ba0 / DAT_00502ba2
static const int kUpX = 33;          // 0x21
static const int kUpY = 252;         // 0xfc
static const int kDownY = 346;       // 0x15a
static const int kOptX = 99;         // 0x63
static const int kOptY = 66;         // 0x42

static bool insideStrict(int left, int top, int right, int bottom, const Common::Point &pt) {
	return pt.x > left && pt.x < right && pt.y > top && pt.y < bottom;
}

static void destroySurface(Graphics::Surface *surface) {
	if (surface != nullptr) {
		surface->free();
		delete surface;
	}
}

} // End of anonymous namespace

Inventory::Inventory(OrlandoEngine *vm) : _vm(vm), _holding(false), _heldSurface(nullptr),
		_open(false), _scrollRow(0), _savedScrollRow(0), _restoreScrollOnClose(false),
		_savedCursor(0), _leftWasDown(false), _clickConsumed(false), _nextScrollRepeat(0),
		_upPressed(false), _downPressed(false), _optPressed(false),
		_background(nullptr), _up1(nullptr), _dn1(nullptr), _up2(nullptr), _dn2(nullptr),
		_opt1(nullptr), _opt2(nullptr) {
	for (int i = 0; i < kSlotCount; i++) {
		_slots[i].active = false;
		_slots[i].name.clear();
		_slots[i].surface = nullptr;
	}
}

Inventory::~Inventory() {
	clear();
	freeScreenAssets();
}

void Inventory::clear() {
	retireSurface(_heldSurface);
	_heldSurface = nullptr;
	_heldName.clear();
	_holding = false;

	for (int i = 0; i < kSlotCount; i++) {
		destroySurface(_slots[i].surface);
		_slots[i].surface = nullptr;
		_slots[i].active = false;
		_slots[i].name.clear();
	}
	for (Common::Array<Graphics::Surface *>::iterator i = _retiredSurfaces.begin(); i != _retiredSurfaces.end(); ++i) {
		destroySurface(*i);
	}
	_retiredSurfaces.clear();
}

void Inventory::retireSurface(Graphics::Surface *surface) {
	if (surface != nullptr)
		_retiredSurfaces.push_back(surface);
}

int Inventory::findFreeSlot() const {
	int start = 0;
	int end = kSplitSlot;
	// Original FUN_00419730 / FUN_00419b30: MARZECZY == 0 searches
	// slots 66..83, otherwise slots 0..65.
	if (_vm->getVariable("MARZECZY") == 0) {
		start = kSplitSlot;
		end = kSlotCount;
	}
	for (int i = start; i < end; i++) {
		if (!_slots[i].active)
			return i;
	}
	return -1;
}

bool Inventory::addOwnedSurface(const Common::String &name, Graphics::Surface *surface, int forcedSlot) {
	int slot = forcedSlot;
	if (slot < 0 || slot >= kSlotCount || _slots[slot].active) {
		if (forcedSlot >= 0) {
			destroySurface(surface);
			return false;
		}
		slot = findFreeSlot();
	}
	if (slot < 0) {
		destroySurface(surface);
		return false;
	}

	if (_slots[slot].surface != nullptr)
		retireSurface(_slots[slot].surface);
	_slots[slot].active = true;
	_slots[slot].name = name;
	_slots[slot].surface = surface;
	return true;
}

bool Inventory::hasItem(const Common::String &name) const {
	for (int i = 0; i < kSlotCount; i++) {
		if (_slots[i].active && _slots[i].name == name)
			return true;
	}
	return false;
}

bool Inventory::addItem(const Common::String &name, Graphics::Surface *surface) {
	return addOwnedSurface(name, surface);
}

bool Inventory::addItemFromScene(const Common::String &name, Scene *scene) {
	Graphics::Surface *surface = scene != nullptr ? scene->loadSurface(name, 16) : nullptr;
	if (surface == nullptr) {
		warning("Inventory: Could not load item bitmap '%s'", name.c_str());
	}
	return addOwnedSurface(name, surface);
}

bool Inventory::restoreItemAt(const Common::String &name, Graphics::Surface *surface, int slot) {
	if (slot < 0 || slot >= kSlotCount || _slots[slot].active) {
		destroySurface(surface);
		return false;
	}
	return addOwnedSurface(name, surface, slot);
}

void Inventory::restoreHeldItem(const Common::String &name, Graphics::Surface *surface) {
	retireSurface(_heldSurface);
	_heldSurface = surface;
	_heldName = name;
	_holding = !name.empty();
	if (_vm->getMouse() != nullptr) {
		if (_holding) {
			_vm->getMouse()->setItemCursorSurface(_heldSurface);
			_vm->getMouse()->setCursor(kCursorItem);
		} else {
			_vm->getMouse()->setItemCursorSurface(nullptr);
		}
	}
}

bool Inventory::getSlotItem(int slot, Common::String &name) const {
	if (slot < 0 || slot >= kSlotCount || !_slots[slot].active)
		return false;
	name = _slots[slot].name;
	return true;
}

const Graphics::Surface *Inventory::getSlotSurface(int slot) const {
	if (slot < 0 || slot >= kSlotCount || !_slots[slot].active)
		return nullptr;
	return _slots[slot].surface;
}

bool Inventory::removeItem(const Common::String &name, bool clearHeldIfMatch) {
	// Original FUN_0041a2c0 case 0x46: if the held item matches, only the
	// held cursor is cleared; otherwise the inventory slot is removed.
	if (clearHeldIfMatch && _holding && _heldName == name) {
		clearHeld(true);
		return true;
	}

	for (int i = 0; i < kSlotCount; i++) {
		if (_slots[i].active && _slots[i].name == name) {
			retireSurface(_slots[i].surface);
			_slots[i].surface = nullptr;
			_slots[i].active = false;
			_slots[i].name.clear();
			return true;
		}
	}
	return false;
}

bool Inventory::stowHeldItem() {
	if (!_holding)
		return false;

	int slot = findFreeSlot();
	if (slot < 0)
		return false;

	_slots[slot].active = true;
	_slots[slot].name = _heldName;
	_slots[slot].surface = _heldSurface;
	_heldSurface = nullptr;
	_heldName.clear();
	_holding = false;

	_vm->getMouse()->setItemCursorSurface(nullptr);
	_vm->getMouse()->setCursor(kCursorPointer);
	return true;
}

void Inventory::clearHeld(bool resetCursor) {
	if (!_holding && _heldSurface == nullptr)
		return;

	retireSurface(_heldSurface);
	_heldSurface = nullptr;
	_heldName.clear();
	_holding = false;

	if (_vm->getMouse() != nullptr) {
		_vm->getMouse()->setItemCursorSurface(nullptr);
		if (resetCursor)
			_vm->getMouse()->setCursor(kCursorPointer);
	}
}

bool Inventory::takeItem(const Common::String &name, Scene *scene) {
	// Original FUN_0041a2c0 case 0x21: return a previously held item to the
	// inventory first, then put the new item bitmap on the cursor.
	if (_holding)
		stowHeldItem();

	Graphics::Surface *surface = scene != nullptr ? scene->loadSurface(name, 16) : nullptr;
	if (surface == nullptr)
		warning("Inventory: Could not load taken item bitmap '%s'", name.c_str());

	retireSurface(_heldSurface);
	_heldSurface = surface;
	_heldName = name;
	_holding = true;

	if (_vm->getMouse() != nullptr) {
		_vm->getMouse()->setItemCursorSurface(_heldSurface);
		_vm->getMouse()->setCursor(kCursorItem);
	}
	return true;
}

bool Inventory::dropHeldIntoSlot(int slot) {
	if (!_holding || slot < 0 || slot >= kSlotCount || _slots[slot].active)
		return false;

	_slots[slot].active = true;
	_slots[slot].name = _heldName;
	_slots[slot].surface = _heldSurface;
	_heldSurface = nullptr;
	_heldName.clear();
	_holding = false;

	_vm->getMouse()->setItemCursorSurface(nullptr);
	_vm->getMouse()->setCursor(kCursorTake);
	return true;
}

void Inventory::compact() {
	// Original EXTRA 0x0b: compact active items in the second slot bank.
	for (int i = kSplitSlot; i < kSlotCount; i++) {
		if (!_slots[i].active)
			continue;
		for (int j = kSplitSlot; j < kSlotCount; j++) {
			if (_slots[j].active)
				continue;
			_slots[j] = _slots[i];
			_slots[i].active = false;
			_slots[i].name.clear();
			_slots[i].surface = nullptr;
			break;
		}
	}
}

Graphics::Surface *Inventory::loadGlobalBitmap(const Common::String &name) const {
	Common::File *file = _vm->getResourceManager()->loadGlobalFile(name, true);
	if (file == nullptr)
		return nullptr;
	return _vm->getGraphicsManager()->loadRawBitmap(file);
}

bool Inventory::loadScreenAssets() {
	freeScreenAssets();

	// 8fbae9 selects INV_C/INV_M and the matching arrow/OPT assets. The
	// original sets it together with JACKISWOJ when Jack changes outfit.
	const bool variantM = _vm->getVariable("JACKISWOJ") != 0;
	const char *suffix = variantM ? "_M.BM" : "_C.BM";

	_background = loadGlobalBitmap(Common::String("INV") + suffix);
	if (_background == nullptr) {
		warning("Inventory: Could not load inventory background");
		freeScreenAssets();
		return false;
	}

	_up1 = loadGlobalBitmap(Common::String("A_UP1") + suffix);
	_dn1 = loadGlobalBitmap(Common::String("A_DN1") + suffix);
	_up2 = loadGlobalBitmap(Common::String("A_UP2") + suffix);
	_dn2 = loadGlobalBitmap(Common::String("A_DN2") + suffix);
	_opt1 = loadGlobalBitmap(Common::String("OPT1") + suffix);
	_opt2 = loadGlobalBitmap(Common::String("OPT2") + suffix);
	if (_up1 == nullptr || _dn1 == nullptr || _up2 == nullptr || _dn2 == nullptr ||
			_opt1 == nullptr || _opt2 == nullptr) {
		warning("Inventory: Could not load inventory controls");
		freeScreenAssets();
		return false;
	}
	return true;
}

void Inventory::freeScreenAssets() {
	destroySurface(_background);
	destroySurface(_up1);
	destroySurface(_dn1);
	destroySurface(_up2);
	destroySurface(_dn2);
	destroySurface(_opt1);
	destroySurface(_opt2);
	_background = _up1 = _dn1 = _up2 = _dn2 = _opt1 = _opt2 = nullptr;
}

void Inventory::open(Scene *scene) {
	if (_open)
		return;

	_open = true;
	Mouse *mouse = _vm->getMouse();
	// Original saves DAT_008fbafa (the last non-item cursor mode), so closing
	// the inventory never restores the held-item mode when the item was put
	// back into a slot.
	_savedCursor = (int)mouse->getLastNonItemCursor();
	_leftWasDown = (mouse->getLeftButton() == kButtonPressed);
	_clickConsumed = _leftWasDown;
	_nextScrollRepeat = 0;
	_upPressed = _downPressed = _optPressed = false;

	// Original opens at row 66/3 unless MARZECZY is non-zero (default is 1,
	// so the last scroll row is kept).
	_restoreScrollOnClose = (_vm->getVariable("MARZECZY") == 0);
	if (_restoreScrollOnClose) {
		_savedScrollRow = _scrollRow;
		_scrollRow = kSplitSlot / kColumns;
	}

	if (!loadScreenAssets())
		warning("Inventory: Screen assets missing, drawing empty background");

	if (!_holding)
		mouse->setCursor(kCursorTake);
	mouse->setVisible(true);
}

void Inventory::close(Scene *scene) {
	if (!_open)
		return;

	Mouse *mouse = _vm->getMouse();
	mouse->suppressLeftClick();
	if (!_holding) {
		CursorMode saved = (CursorMode)_savedCursor;
		if (saved == kCursorTake)
			saved = kCursorPointer;
		mouse->setCursor(saved);
	}

	if (_restoreScrollOnClose) {
		_scrollRow = _savedScrollRow;
		_restoreScrollOnClose = false;
	}
	_upPressed = _downPressed = _optPressed = false;
	freeScreenAssets();
	_open = false;
}

bool Inventory::update(uint32 time, Scene *scene) {
	if (!_open)
		return false;

	Mouse *mouse = _vm->getMouse();

	// F1/Inventory toggles the screen, Esc/Skip closes it.
	if (_vm->consumeAction(OrlandoAction::Inventory) || _vm->consumeAction(OrlandoAction::Skip)) {
		close(scene);
		return false;
	}
	// Original 0x43a550: right mouse button also closes the inventory.
	if (mouse->consumeRightClick()) {
		mouse->suppressRightClick();
		close(scene);
		return false;
	}

	const Common::Point raw = mouse->getRawPosition();
	const ButtonState left = mouse->getLeftButton();
	const bool leftDown = (left == kButtonPressed);

	bool click = false;
	if (!_leftWasDown) {
		if (leftDown) {
			click = true;
			_clickConsumed = true;
		} else if (left == kButtonReleased && !_clickConsumed) {
			click = true;
			_clickConsumed = true;
		}
	}
	if (left == kButtonNormal)
		_clickConsumed = false;
	_leftWasDown = leftDown;

	// Grid cell calculation from FUN_0042b660.
	const int gx = raw.x - kGridX + kCellW / 2;
	const int gy = raw.y - kGridY + kCellH / 2;
	int col = 0;
	int row = 0;
	bool inGrid = (gx > 0 && gy > 0);
	if (inGrid) {
		col = gx / kCellW;
		row = gy / kCellH;
		if (col < 0 || col >= kColumns || row < 0 || row >= kRows)
			inGrid = false;
	}

	if (!_holding)
		mouse->setCursor(inGrid ? kCursorTake : kCursorPointer);

	const bool upDown = leftDown && insideStrict(kUpX, kUpY, kUpX + 40, kUpY + 40, raw);
	const bool downDown = leftDown && insideStrict(kUpX, kDownY, kUpX + 40, kDownY + 40, raw);
	const bool optDown = leftDown && insideStrict(kOptX, kOptY, kOptX + 152, kOptY + 72, raw);
	_upPressed = upDown;
	_downPressed = downDown;
	_optPressed = optDown;

	int delta = 0;
	bool home = false;
	bool end = false;
	if (_vm->consumeAction(OrlandoAction::InventoryUp))
		delta--;
	if (_vm->consumeAction(OrlandoAction::InventoryDown))
		delta++;
	if (_vm->consumeAction(OrlandoAction::InventoryPageUp))
		delta -= 4;
	if (_vm->consumeAction(OrlandoAction::InventoryPageDown))
		delta += 4;
	if (_vm->consumeAction(OrlandoAction::InventoryHome))
		home = true;
	if (_vm->consumeAction(OrlandoAction::InventoryEnd))
		end = true;

	if (upDown || downDown) {
		if (click) {
			delta += upDown ? -1 : 1;
			_nextScrollRepeat = time + 300;
		} else if (leftDown && _nextScrollRepeat != 0 && time >= _nextScrollRepeat) {
			delta += upDown ? -1 : 1;
			_nextScrollRepeat = time + 80;
		}
	} else {
		_nextScrollRepeat = 0;
	}

	if (home) {
		_scrollRow = 0;
	} else if (end) {
		_scrollRow = maxScrollRow();
	} else {
		const int steps = ABS(delta);
		for (int i = 0; i < steps; i++) {
			if (delta > 0) {
				if (_scrollRow < maxScrollRow())
					_scrollRow++;
			} else if (delta < 0) {
				if (_scrollRow > 0)
					_scrollRow--;
			}
		}
	}

	// Hidden coat buttons (FUN_0042b660): positions depend on INV_C/INV_M.
	const bool variantM = _vm->getVariable("JACKISWOJ") != 0;
	struct CoatButton { int x, y; };
	static const CoatButton kButtonsC[4] = { { 417, 197 }, { 417, 248 }, { 416, 312 }, { 417, 365 } };
	static const CoatButton kButtonsM[4] = { { 405, 211 }, { 407, 299 }, { 411, 393 }, { 319, 200 } };
	const CoatButton *buttons = variantM ? kButtonsM : kButtonsC;
	// Original checks the hidden coat buttons only while Left Ctrl is held
	// (DIK_LCONTROL 0x1d at 0x43913b). Without Ctrl the same click falls
	// through to the normal inventory grid handling.
	const bool ctrlHeld = (_vm->getEventManager()->getModifierState() & Common::KBD_CTRL) != 0;
	if (click && ctrlHeld) {
		for (int i = 0; i < 4; i++) {
			if (insideStrict(buttons[i].x - 4, buttons[i].y - 4, buttons[i].x + 4, buttons[i].y + 4, raw)) {
				if (i == 0) {
					// Original: activate TOPWARE and add MONEY.BM.
					if (scene->getMacro("TOPWARE") != nullptr)
						scene->activateMacro("TOPWARE");
					addItemFromScene("MONEY.BM", scene);
					close(scene);
					return false;
				} else if (i == 3) {
					int enabled = _vm->getVariable("JACKISMENU") != 0 ? 0 : 1;
					_vm->getVariable("JACKISMENU") = enabled;
					close(scene);
					return false;
				} else {
					warning("Inventory: Coat button %d is not implemented yet", i);
					close(scene);
					return false;
				}
			}
		}
	}

	if (optDown && click) {
		// Original closes the inventory and opens the pause/options menu
		// (FUN_0040b520); the pause menu is not ported yet.
		warning("Inventory: OPT/pause menu is not implemented yet");
		close(scene);
		return false;
	}

	if (click && inGrid) {
		const int slot = (_scrollRow + row) * kColumns + col;
		const bool validSlot = (slot >= 0 && slot < kSlotCount);
		if (validSlot && _slots[slot].active) {
			if (!_holding) {
				// Pick up item from inventory onto the cursor.
				_holding = true;
				_heldName = _slots[slot].name;
				_heldSurface = _slots[slot].surface;
				_slots[slot].active = false;
				_slots[slot].name.clear();
				_slots[slot].surface = nullptr;
				mouse->setItemCursorSurface(_heldSurface);
				mouse->setCursor(kCursorItem);
			} else {
				// Combine held item with an inventory item: trigger the
				// "<held>-<target>" macro, if the scene defines it.
				const Common::String macroName = _heldName + "-" + _slots[slot].name;
				if (scene->getMacro(macroName) != nullptr) {
					scene->activateMacro(macroName);
					retireSurface(_heldSurface);
					_heldSurface = nullptr;
					_heldName.clear();
					_holding = false;
					mouse->setItemCursorSurface(nullptr);
					mouse->setCursor(kCursorTake);
					close(scene);
					return false;
				}
			}
		} else if (validSlot && _holding) {
			// Drop held item into an empty cell.
			dropHeldIntoSlot(slot);
		}
	}

	return true;
}

void Inventory::draw(GraphicsManager *graphics) const {
	if (!_open || graphics == nullptr)
		return;

	if (_background != nullptr)
		graphics->draw(*_background);
	if (_up1 != nullptr)
		graphics->draw(*_up1, Common::Point(kUpX, kUpY));
	if (_dn1 != nullptr)
		graphics->draw(*_dn1, Common::Point(kUpX, kDownY));
	if (_opt1 != nullptr)
		graphics->draw(*_opt1, Common::Point(kOptX, kOptY));

	for (int row = 0; row < kRows; row++) {
		for (int col = 0; col < kColumns; col++) {
			const int slot = (_scrollRow + row) * kColumns + col;
			if (slot < 0 || slot >= kSlotCount || !_slots[slot].active || _slots[slot].surface == nullptr)
				continue;
			const Graphics::Surface *item = _slots[slot].surface;
			const int x = kGridX + col * kCellW + kIconOffset - item->w / 2;
			const int y = kGridY + row * kCellH + kIconOffset - item->h / 2;
			graphics->drawTransparent(*item, Common::Point(x, y));
		}
	}

	// The original highlights a control only while the left button is held
	// over it (the normal control is painted into the background surface).
	if (_upPressed && _up2 != nullptr)
		graphics->draw(*_up2, Common::Point(kUpX, kUpY));
	if (_downPressed && _dn2 != nullptr)
		graphics->draw(*_dn2, Common::Point(kUpX, kDownY));
	if (_optPressed && _opt2 != nullptr)
		graphics->draw(*_opt2, Common::Point(kOptX, kOptY));
}

} // End of namespace Orlando
