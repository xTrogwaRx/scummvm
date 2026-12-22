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

#ifndef ORLANDO_PERSON_H
#define ORLANDO_PERSON_H

#include "common/str.h"
#include "common/array.h"
#include "common/rect.h"
#include "orlando/vector.h"
#include "orlando/window.h"

namespace Graphics {
	struct Surface;
}

namespace Orlando {

class TextParser;
class Scene;
class Insertion;

enum FacingDirection {
	kDirectionS = 0,
	kDirectionSW,
	kDirectionW,
	kDirectionNW,
	kDirectionN,
	kDirectionNE,
	kDirectionE,
	kDirectionSE,
	kDirectionNone = 100
};

struct PFrame {
	Graphics::Surface *surface;
	int16 offsetX, offsetXFlip, offsetY;
	// Insertion frames carry two shadow anchor offsets (ICS fields 4/5 and
	// 6/7; the original Jack insertion block draws two CIEN1 shadows).
	int16 shadowX, shadowY;
	int16 shadowX2, shadowY2;
};

/**
 * Represents a walkable character on a scene.
 */
class Person {
protected:
	static const int kDirections = 8;

	struct WalkEffect {
		int frame;
		Common::String sound;
		int left, right;
	};

	Common::String _id;
	Scene *_scene;
	Common::Array<PFrame> _framesWalk[kDirections];
	Common::Array<WalkEffect> _walkEffects;
	Vector2 _pos, _walk, _insertionDrawPos;
	Vector2 _insertionShadowOffset, _secondInsertionShadowOffset;
	Common::Point _dest;
	Common::Rect _lastDrawRect;
	const Graphics::Surface *_lastDrawSurface;
	Common::Point _lastDrawPos;
	float _lastDrawScale;
	bool _lastDrawFlipped;
	Window *_window;
	Insertion *_ins;
	bool _hasInsertionDrawPos;
	bool _hasInsertionShadowOffset, _hasSecondInsertionShadowOffset;
	bool _flipped;
	int _prevFacing;
	FacingDirection _dir;
	uint32 _time, _delay;
	uint32 _shadowSequence;
	int _walkSpeed, _perspYMin, _perspYMax, _curFrame, _dirWalk;
	float _scalePersp, _scaleDraw;
	float _shadowScale;
	bool _shadowEnabled;
	bool _checkPriority;
	bool _checkDistance;
	bool _shown;

	void calcDrawScale();
	void setDirection(int dir);
	/** Draws a frame at an optional screen-space offset from the person position. */
	void drawAt(const PFrame &frame, bool flipped, const Vector2 &screenOffset);
public:
	Person(const Common::String &id);
	virtual ~Person();
	const Common::String &getId() const { return _id; }
	Insertion *getInsertion() { return _ins; }
	void setInsertion(Insertion *ins) { _ins = ins; }
	void setInsertionDrawPos(const Vector2 &pos) {
		_insertionDrawPos = pos;
		_hasInsertionDrawPos = true;
	}
	/** Freezes the insertion frame's shadow offsets/scaling at draw time. */
	void cacheInsertionShadow();
	Vector2 getInsertionShadowBasePos() const {
		return _hasInsertionDrawPos ? _insertionDrawPos : _pos;
	}
	Vector2 getPosition() const { return _pos; }
	Common::Point getDestination() const { return _dest; }
	bool isFlipped() const { return _flipped; }
	bool getInsertionShadowOffset(float &dx, float &dy) const;
	bool getSecondInsertionShadowOffset(float &dx, float &dy) const;
	bool hasInsertionShadowPair() const;
	Common::Rect getDrawRect();
	Common::Rect getLastDrawRect() const { return _lastDrawRect; }
	/** Pixel-accurate hit test against the last drawn frame (transparent pixels do not hit). */
	bool hitTest(const Common::Point &pos) const;
	float getDrawScale() const { return _scaleDraw; }
	/** Recomputes the perspective draw scale from the current position. */
	void refreshDrawScale() { calcDrawScale(); }
	const Vector2 &getVelocity() const { return _walk; }
	float getShadowScale() const { return _shadowScale; }
	bool hasShadow() const { return _shadowEnabled; }
	/** True after the person's first frame has been drawn in this scene. */
	bool isShown() const { return _shown; }
	bool isCheckPriorityEnabled() const { return _checkPriority; }
	void setCheckPriority(bool enabled) { _checkPriority = enabled; }
	bool isCheckDistanceEnabled() const { return _checkDistance; }
	void setCheckDistance(bool enabled) { _checkDistance = enabled; }
	virtual void setPosition(const Vector2 &pos) { _pos = pos; }
	void setPerspectiveYMin(int perspective) { _perspYMin = perspective; }
	virtual void setScene(Scene *scene) { _scene = scene; }
	Window *getWindow() { return _window; }
	void setWindow(Window *window) {
		delete _window;
		_window = window;
		_shown = false;
	}
	bool isWalking() const { return _walk != Vector2(0, 0); }
	uint32 getDelay() const { return _delay; }
	uint32 getShadowSequence() const { return _shadowSequence; }
	void setDirWalk(bool invert) { _dirWalk = (invert) ? -1 : 1; }
	/** Implements the SETFRAME script command for walk-frame selection. */
	void setFrame(int frame, int mode);

	bool load(TextParser &parser, Scene *scene);
	void setData(uint32 delay, float scale, int perspective, int walk);
	virtual void update(uint32 time, Scene *scene);
	/** Redraws the current walk frame (used by SETFRAME's forced update). */
	void redraw();
	void draw(const PFrame &frame, bool flipped);
	void addWalkEffect(int frame, const Common::String &sound, int left, int right);
	virtual void walkTo(const Common::Point &dest, uint32 time, int dir = kDirectionNone);
	virtual void stay(int dir = kDirectionNone);
	bool isOver(const Common::Point &pos) const;
	bool isUnder(const Common::Point &pos) const;
};

} // End of namespace Orlando

#endif
