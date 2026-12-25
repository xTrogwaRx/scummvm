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

#ifndef ORLANDO_INVENTORY_H
#define ORLANDO_INVENTORY_H

#include "common/array.h"
#include "common/rect.h"
#include "common/str.h"

namespace Graphics {
	struct Surface;
}

namespace Orlando {

class GraphicsManager;
class OrlandoEngine;
class Scene;

/**
 * Persistent player inventory and the full-screen coat inventory UI.
 *
 * The item slots mirror the original arrays:
 *   0..65   items added when MARZECZY is non-zero (the default)
 *   66..83  items added while MARZECZY is zero
 * The inventory screen shows a 3 x 5 grid of slots starting at scroll row
 * DAT_008fbae4. Item surfaces are kept by the inventory and transferred to
 * the mouse item cursor while an item is held.
 */
class Inventory {
public:
	static const int kSlotCount = 84;
	static const int kSplitSlot = 66;
	static const int kColumns = 3;
	static const int kRows = 5;

private:
	struct Slot {
		bool active;
		Common::String name;
		Graphics::Surface *surface;
	};

	OrlandoEngine *_vm;
	Slot _slots[kSlotCount];
	Common::Array<Graphics::Surface *> _retiredSurfaces;

	bool _holding;
	Common::String _heldName;
	Graphics::Surface *_heldSurface;

	bool _open;
	int _scrollRow;
	int _savedScrollRow;
	bool _restoreScrollOnClose;
	int _savedCursor;
	bool _leftWasDown;
	bool _clickConsumed;
	uint32 _nextScrollRepeat;
	bool _upPressed;
	bool _downPressed;
	bool _optPressed;

	Graphics::Surface *_background;
	Graphics::Surface *_up1;
	Graphics::Surface *_dn1;
	Graphics::Surface *_up2;
	Graphics::Surface *_dn2;
	Graphics::Surface *_opt1;
	Graphics::Surface *_opt2;

	int findFreeSlot() const;
	int maxScrollRow() const { return kSplitSlot / kColumns - 6; }
	bool addOwnedSurface(const Common::String &name, Graphics::Surface *surface, int forcedSlot = -1);
	bool dropHeldIntoSlot(int slot);
	void retireSurface(Graphics::Surface *surface);
	void freeScreenAssets();
	bool loadScreenAssets();
	Graphics::Surface *loadGlobalBitmap(const Common::String &name) const;

public:
	Inventory(OrlandoEngine *vm);
	~Inventory();

	/** Removes all items and releases their surfaces. */
	void clear();

	bool hasItem(const Common::String &name) const;
	/** Adds an item; takes ownership of surface. */
	bool addItem(const Common::String &name, Graphics::Surface *surface);
	/** Loads the item bitmap from the current scene/global archives and adds it. */
	bool addItemFromScene(const Common::String &name, Scene *scene);
	/** Restores a saved item directly into its original slot (takes ownership). */
	bool restoreItemAt(const Common::String &name, Graphics::Surface *surface, int slot);
	/** Restores a saved held item and item cursor (takes ownership). */
	void restoreHeldItem(const Common::String &name, Graphics::Surface *surface);
	/** Save-state helpers. */
	bool getSlotItem(int slot, Common::String &name) const;
	const Graphics::Surface *getSlotSurface(int slot) const;
	/** Removes an item from the inventory. */
	bool removeItem(const Common::String &name, bool clearHeldIfMatch = true);
	/** TAKE: stows a previous held item, then puts the named item on the cursor. */
	bool takeItem(const Common::String &name, Scene *scene);
	/** Puts the held item into the first free inventory slot and clears the cursor. */
	bool stowHeldItem();
	/** Drops the held item and resets the cursor to the pointer. */
	void clearHeld(bool resetCursor = true);
	/** Compacts the second slot bank (original EXTRA 0x0b helper). */
	void compact();

	bool isHolding() const { return _holding; }
	const Common::String &getHeldName() const { return _heldName; }
	const Graphics::Surface *getHeldSurface() const { return _heldSurface; }

	bool isOpen() const { return _open; }
	void open(Scene *scene);
	void close(Scene *scene);
	/** Updates the inventory screen; returns true while it remains open. */
	bool update(uint32 time, Scene *scene);
	void draw(GraphicsManager *graphics) const;
};

} // End of namespace Orlando

#endif
