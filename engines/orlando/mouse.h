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

#ifndef ORLANDO_MOUSE_H
#define ORLANDO_MOUSE_H

#include "common/array.h"
#include "common/rect.h"

namespace Common {
	struct Event;
}

namespace Graphics {
	struct Surface;
}

namespace Orlando {

class OrlandoEngine;
class GraphicsManager;

enum ButtonState {
	kButtonNormal,	///< Button is inactive
	kButtonPressed,	///< Button is currently held down
	kButtonReleased	///< Button has just been released (used to detect clicks)
};

enum CursorMode {
	kCursorPointer,
	kCursorExamine,
	kCursorHit,
	kCursorGun,
	kCursorTake,
	kCursorItem,
	kCursorArrowLeft,
	kCursorArrowRight,
	kCursorArrowDown,
	kCursorArrowIn,
	kCursorArrowUp,
	kCursorArrowOut,
	kCursorScrollLeft,
	kCursorScrollRight
};

/**
 * Represents the mouse cursor and handles associated events.
 */
class Mouse {
	static const int kCursorModes = 14;

	OrlandoEngine *_vm;
	ButtonState _leftButton, _rightButton;
	CursorMode _cursor;
	CursorMode _lastNonItemCursor;
	bool _modeSwitchEnabled;
	bool _escapePressed;
	bool _suppressLeftClick;
	bool _rightClickPending;
	bool _suppressRightClick;
	Common::Array<Graphics::Surface *> _cursorFrames[kCursorModes];

	// Cursor frame animations (original FUN_00425670 state).
	int _pointerFrame;
	int _pointerDir;
	int _examineFrame;
	int _examineDir;
	int _actionFrame;
	int _actionCounter;
	int _lastMouseX;
	int _cursorAnimTimer;
	uint32 _cursorAnimAccumulator;
	uint32 _cursorAnimLastTime;
	bool _cursorTarget;

	// Cursor type transition (original FUN_00426300 shrink/grow effect).
	CursorMode _renderedMode;
	const Graphics::Surface *_lastRenderedSurface;
	bool _transitionActive;
	float _transitionScale;
	float _transitionStep;
	const Graphics::Surface *_transitionOldSurface;
	Graphics::Surface *_transitionSurface;
	bool _cursorVisualDirty;

	// Dynamic item cursor surface while an inventory item is held (mode 5).
	const Graphics::Surface *_itemCursorSurface;

	// Bullet action menu (original POCISK.BM / POCISK2.BM elements).
	bool _bulletMenuActive;
	bool _bulletUseGun;
	Common::Point _bulletMenuPos;
	bool _bulletHover[kCursorItem];
	bool _bulletPrevHover[kCursorItem];
	Graphics::Surface *_bulletBackground[2];
	Graphics::Surface *_bulletIcons[2][kCursorItem];

	const Graphics::Surface *getCurrentCursorFrame() const;
	void updateCursorVisual();
	void updateCursorFrameState(bool dialogueActive);
	void updateCursorFollowMouse();
	void advanceCursorTransition();
	void renderScaledCursor(const Graphics::Surface *source, float scale);
	void closeBulletMenu();

public:
	Mouse(OrlandoEngine *vm);
	~Mouse();
	/**
	 * Loads and sets up the various cursor modes.
	 * @return False if a cursor graphic is missing.	
	 */
	bool initialize();
	/** Resets the mouse button states. */
	void reset();
	/** Handles mouse events. */
	void onEvent(const Common::Event &event);
	/** Marks the Cancel/Skip action as pressed for the current frame. */
	void setEscapePressed() { _escapePressed = true; }
	/** Prevents the current left-button click from reaching the scene. */
	void suppressLeftClick();
	/** Consumes the right-button press edge from this frame (if any). */
	bool consumeRightClick();
	/** Prevents the current right-button press from reaching the scene/bullet menu. */
	void suppressRightClick();
	/**
	 * Gets the current mouse position.
	 * @return Position in screen coordinates.
	 */
	Common::Point getPosition() const;
	/** Raw hardware cursor position (before the per-mode script offset). */
	Common::Point getRawPosition() const;
	/** Sets the bitmap used by the held-item cursor (mode 5). */
	void setItemCursorSurface(const Graphics::Surface *surface);
	/** RAMKA.BM overlay used around the held-item cursor on targets. */
	const Graphics::Surface *getItemFrameSurface() const;
	/** Whether a valid hover target was found for the current cursor mode. */
	bool isCursorTarget() const { return _cursorTarget; }
	/**
	 * Checks if the mouse is over a screen region.
	 * @param rect Region coordinates.
	 * @return True if the mouse is inside.
	 */
	bool isOver(const Common::Rect &rect) const;
	/** Returns the state of the left mouse button. */
	ButtonState getLeftButton() const { return _leftButton; }
	/** Returns the state of the right mouse button. */
	ButtonState getRightButton() const { return _rightButton; }
	/** Returns the visibility of the mouse cursor. */
	bool getVisible() const;
	/** Changes the visibility of the mouse cursor. */
	void setVisible(bool visible) const;

	CursorMode getCursor() const { return _cursor; }
	/** Last non-held-item cursor mode (original DAT_008fbafa). */
	CursorMode getLastNonItemCursor() const { return _lastNonItemCursor; }

	void setCursor(CursorMode mode) {
		if (_cursor != mode) {
			if (mode != kCursorItem && mode != kCursorScrollLeft && mode != kCursorScrollRight)
				_lastNonItemCursor = mode;
			_cursor = mode;
			_cursorVisualDirty = true;
		}
	}

	/** Resets cursor frame animation/transition state on scene load. */
	void resetCursorAnimationState();
	/** Advances cursor frame animation/transition and updates the OS cursor. */
	void updateCursorAnimation(uint32 time, bool targetApplicable, bool dialogueActive);

	/** Enables or disables the right-button bullet menu. */
	void setModeSwitchEnabled(bool enabled) { _modeSwitchEnabled = enabled; }
	bool isModeSwitchEnabled() const { return _modeSwitchEnabled; }

	/** Resets the bullet menu state and selects the POCISK/POCISK2 asset set. */
	void resetBulletMenu(bool useGun);
	/** Updates the right-button bullet menu; returns true if it consumed input. */
	bool updateBulletMenu(bool allowed);
	/** Draws the active bullet menu into the current UI buffer. */
	void drawBulletMenu(GraphicsManager *graphics) const;
	bool isBulletMenuActive() const { return _bulletMenuActive; }

	Common::String getCursorMacroName(const Common::String &id) const;
};

} // End of namespace Orlando

#endif
