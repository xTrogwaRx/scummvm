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
#include "math/utils.h"
#include "graphics/surface.h"

#include "orlando/person.h"
#include "orlando/text_parser.h"
#include "orlando/scene.h"
#include "orlando/graphics.h"
#include "orlando/insertion.h"
#include "orlando/util.h"
#include "orlando/window.h"

namespace Orlando {

Person::Person(const Common::String &id) : _id(id), _scene(nullptr), _lastDrawSurface(nullptr), _lastDrawPos(0, 0), _lastDrawScale(1.0f), _lastDrawFlipped(false), _window(nullptr), _ins(nullptr), _hasInsertionDrawPos(false), _hasInsertionShadowOffset(false), _hasSecondInsertionShadowOffset(false), _flipped(false), _prevFacing(0), _dir(kDirectionS), _time(0), _delay(0),
	_shadowSequence(0), _walkSpeed(0), _perspYMin(0), _perspYMax(0), _curFrame(0), _dirWalk(1), _scalePersp(2.0f), _scaleDraw(1.0f), _shadowScale(1.0f), _shadowEnabled(false), _checkPriority(true), _checkDistance(false), _shown(false) {
}

Person::~Person() {
	for (int j = 0; j < ARRAYSIZE(_framesWalk); j++) {
		for (Common::Array<PFrame>::const_iterator i = _framesWalk[j].begin(); i != _framesWalk[j].end(); ++i) {
			if (i->surface != nullptr) {
				i->surface->free();
				delete i->surface;
			}
		}
	}
	delete _window;
}

bool Person::load(TextParser &parser, Scene *scene) {
	_scene = scene;
	parser.readInt();
	int frames = parser.readInt();
	const int shadowType = parser.readInt();
	_shadowScale = parser.readFloat();
	parser.readInt();
	// The original stores this value in DAT_006a19b0: 0 and 2 disable the
	// default mask, other values enable it.
	_shadowEnabled = shadowType != 0 && shadowType != 2;
	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty() || id.firstChar() == '[') {
			parser.rewind();
			break;
		}
		int direction = toInt(id);
		for (int i = 0; i < frames; i++) {
			PFrame frame;
			frame.surface = scene->loadSurface(parser.readString(), 8);
			if (!frame.surface)
				return false;
			frame.offsetX = parser.readInt();
			frame.offsetXFlip = parser.readInt();
			frame.offsetY = parser.readInt();
			frame.shadowX = 0;
			frame.shadowY = 0;
			frame.shadowX2 = 0;
			frame.shadowY2 = 0;
			_framesWalk[direction].push_back(frame);
		}
		_dir = (FacingDirection)direction;
	}
	_perspYMin = scene->getPerspectiveYMin();
	_perspYMax = scene->getPerspectiveYMax();
	_scalePersp = scene->getPerspectiveScale();
	return true;
}

void Person::calcDrawScale() {
	if (_scalePersp == 3.0f) {
		// TODO
	} else if (_scalePersp == 2.0f) {
		_scaleDraw = 1.0f;
	} else {
		_scaleDraw = (_pos.y - _perspYMin) * _scalePersp / (_perspYMax - _perspYMin);
	}
	_scaleDraw = CLIP(_scaleDraw, 0.1f, 1.0f);
}

void Person::setData(uint32 delay, float scale, int perspective, int walk) {
	_delay = delay;
	_scalePersp = scale;
	_perspYMax = perspective;
	_walkSpeed = walk;
}

void Person::setFrame(int frame, int mode) {
	// Original SETFRAME (case 0x26 in FUN_0041a2c0, command 0x27):
	//   mode 0: store the requested frame directly;
	//   mode 2: use the mirrored frame (frame + 6) % 12 unless the
	//           person's current facing sign is +1;
	//   mode 4: same test against the facing sign saved by the previous
	//           WalkTo; for Jack the saved sign is also decremented first.
	if (mode != 0 && mode != 2 && mode != 4)
		return;

	if (mode == 0) {
		_curFrame = frame;
		return;
	}

	const int mirroredFrame = (frame + 6) % 12;
	const int frameToUse = (_flipped ? -1 : 1) == 1 ? frame : mirroredFrame;
	if (mode == 2) {
		_curFrame = frameToUse;
		return;
	}

	if (_id == "JACK") {
		_prevFacing--;
		_curFrame = (_prevFacing == 0) ? mirroredFrame : frame;
	} else {
		_curFrame = (_prevFacing == 1) ? frame : mirroredFrame;
	}
}

void Person::update(uint32 time, Scene *scene) {
	// Original FUN_0042b660 skips the regular person update while an
	// insertion is active (0x433d51..0x433d79): a still-walking NPC stops
	// advancing so the insertion frames stay at the scripted SETPOSITION.
	// This matters in SC023, where JWK is still finishing WalkTo when
	// INIT starts its door-entry insertion.
	if (_ins == nullptr) {
		const int kMaxCatchUpSteps = 3;
		const uint32 delay = _delay ? _delay : 1;
		int steps = 0;

		while (isWalking() && time >= _time + delay && steps < kMaxCatchUpSteps) {
			_time += delay;
			_curFrame = wrap(_curFrame + _dirWalk, 0, (int)_framesWalk[_dir].size());

			for (Common::Array<WalkEffect>::const_iterator i = _walkEffects.begin(); i != _walkEffects.end(); ++i) {
				if (i->frame == _curFrame && i->left + i->right > 0)
					scene->playEffect(i->sound, i->left, i->right);
			}

			// The original checks arrival before moving, clears the walking
			// flag, but still applies the velocity and draws this frame once
			// more (FUN_0042b660). Stopping before that last step leaves the
			// person 4 px short for OLDLADY and leaves both sprite and shadow
			// at the wrong position relative to the scene.
			const bool arrived = ABS(_pos.x - _dest.x) < 10 && ABS(_pos.y - _dest.y) < 5;
			setPosition(_pos + _walk * _scaleDraw);
			// CHKDISTANCE runs right after the position update, while the
			// person's velocity is still the walking velocity (FUN_0042a780).
			scene->updateCheckDistance(this, time);
			draw(_framesWalk[_dir][_curFrame], _flipped);
			// The original draws the new frame first and then runs the overlap
			// based priority check on the freshly drawn rectangle.
			scene->zSort(this);
			if (arrived)
				stay();
			steps++;
		}

		// If we are still behind after the catch-up limit, drop the remaining
		// backlog. Those frames would be skipped anyway, and keeping the backlog
		// would make the animation play in slow motion after a long stall.
		if (isWalking() && time >= _time + delay)
			_time = (time > delay) ? time - delay : 0;
	}

	if (_ins != nullptr) {
		// The insertion loop in FUN_0042b660 also runs the priority check
		// after drawing each new insertion frame, then the CHKDISTANCE check.
		if (_ins->nextFrame(time, this))
			scene->zSort(this);
		scene->updateCheckDistance(this, time);
	}
}

void Person::redraw() {
	if (_window == nullptr)
		return;
	if (_dir < 0 || _dir >= kDirections)
		return;
	if (_curFrame < 0 || _curFrame >= (int)_framesWalk[_dir].size())
		return;
	draw(_framesWalk[_dir][_curFrame], _flipped);
}

void Person::addWalkEffect(int frame, const Common::String &sound, int left, int right) {
	if (frame < 0) {
		warning("Person: Invalid walk effect frame %d", frame);
		return;
	}

	WalkEffect effect;
	effect.frame = frame;
	effect.sound = sound;
	effect.left = left;
	effect.right = right;
	_walkEffects.push_back(effect);
}

void Person::cacheInsertionShadow() {
	_hasInsertionShadowOffset = false;
	_hasSecondInsertionShadowOffset = false;
	if (_ins == nullptr)
		return;

	// FUN_0042b660 adds the insertion frame's shadow offsets to the person
	// position. With the fixed draw-scale mode (SetPersonData scale == 2.0)
	// the offsets are used as-is; otherwise they are scaled by the draw scale
	// at the moment the insertion frame is drawn. The shadow belongs to that
	// drawn frame and must not change when later commands modify
	// SETPERSONDATA/SETPOSITION before STAY redraws the normal frame.
	const float scale = (_scalePersp == 2.0f) ? 1.0f : _scaleDraw;
	Common::Point offset;
	if (_ins->getShadowAnchorOffset(offset)) {
		_insertionShadowOffset = Vector2(offset.x * scale, offset.y * scale);
		_hasInsertionShadowOffset = true;
	}
	if (_ins->getSecondShadowAnchorOffset(offset)) {
		_secondInsertionShadowOffset = Vector2(offset.x * scale, offset.y * scale);
		_hasSecondInsertionShadowOffset = true;
	}
}

bool Person::getInsertionShadowOffset(float &dx, float &dy) const {
	if (_ins == nullptr || !_hasInsertionShadowOffset)
		return false;
	dx = _insertionShadowOffset.x;
	dy = _insertionShadowOffset.y;
	return true;
}

bool Person::getSecondInsertionShadowOffset(float &dx, float &dy) const {
	if (_ins == nullptr || !_hasSecondInsertionShadowOffset)
		return false;
	dx = _secondInsertionShadowOffset.x;
	dy = _secondInsertionShadowOffset.y;
	return true;
}

bool Person::hasInsertionShadowPair() const {
	return _ins != nullptr && _hasInsertionShadowOffset && _hasSecondInsertionShadowOffset;
}

Common::Rect Person::getDrawRect() {
	calcDrawScale();

	if (_framesWalk[_dir].empty() || _curFrame < 0 || _curFrame >= (int)_framesWalk[_dir].size())
		return Common::Rect();

	const PFrame &frame = _framesWalk[_dir][_curFrame];
	if (frame.surface == nullptr)
		return Common::Rect();

	Vector2 offset(frame.offsetX, frame.offsetY);
	if (_flipped)
		offset.x = frame.offsetXFlip;
	const Vector2 drawPos = _pos - offset * _scaleDraw;
	const int width = (int)(frame.surface->w * _scaleDraw);
	const int height = (int)(frame.surface->h * _scaleDraw);

	return Common::Rect((int)drawPos.x, (int)drawPos.y, (int)drawPos.x + width, (int)drawPos.y + height);
}

void Person::draw(const PFrame &frame, bool flipped) {
	drawAt(frame, flipped, Vector2());
}

void Person::drawAt(const PFrame &frame, bool flipped, const Vector2 &screenOffset) {
	if (frame.surface == nullptr || _window == nullptr)
		return;

	calcDrawScale();
	_shadowSequence++;

	Vector2 offset(frame.offsetX, frame.offsetY);
	if (flipped)
		offset.x = frame.offsetXFlip;
	Vector2 drawPos = _pos + screenOffset - offset * _scaleDraw;
	const float brightness = (_scene != nullptr)
		? _scene->getPersonBrightness(_pos.x, _pos.y, _scaleDraw, _shadowScale)
		: 1.0f;
	_window->drawFrom(frame.surface, (Common::Point)drawPos, flipped, _scaleDraw, brightness);
	_shown = true;
	_lastDrawRect = Common::Rect((int)drawPos.x, (int)drawPos.y,
		(int)drawPos.x + (int)(frame.surface->w * _scaleDraw),
		(int)drawPos.y + (int)(frame.surface->h * _scaleDraw));
	_lastDrawSurface = frame.surface;
	_lastDrawPos = (Common::Point)drawPos;
	_lastDrawScale = _scaleDraw;
	_lastDrawFlipped = flipped;
}

void Person::walkTo(const Common::Point &dest, uint32 time, int dir) {
	const float kScaleY = 0.3f;
	const float kDirAngles[] = { 22.0f, 67.0f, 112.0f, 157.0f, 202.0f, 248.0f, 292.0f, 338.0f };

	_dest = dest;
	_time = time;
	// Original WalkTo saves the current facing sign (DAT_008763c4 /
	// DAT_0050378c) and does not reset the frame selected by SETFRAME.
	_prevFacing = _flipped ? -1 : 1;
	_ins = nullptr;

	float angle = atan2((_dest.y - _pos.y) / kScaleY, _dest.x - _pos.x);
	_walk.x = cos(angle) * _walkSpeed;
	_walk.y = sin(angle) * _walkSpeed * kScaleY;

	if (dir == kDirectionNone) {
		// Determine direction based on angle
		float angleDeg = Math::rad2deg(angle);
		if (angleDeg < 0.0f)
			angleDeg += 360.0f;
		for (int i = 0; i < kDirections - 1; i++) {
			if (angleDeg >= kDirAngles[i] && angleDeg <= kDirAngles[i + 1]) {
				dir = (i + 7) % kDirections;
				break;
			}
		}
		if (dir == kDirectionNone) {
			dir = kDirectionE;
		}
	}
	setDirection(dir);
	draw(_framesWalk[_dir][_curFrame], _flipped);
}

void Person::setDirection(int dir) {
	const int kDirAlternatives[][5] = {
		{ 1, 7, 100, 100, 100 },
		{ -7, 0, 2, -6, 100 },
		{ -6, 1, 3, -5, -7 },
		{ -5, 2, 4, -6, 100 },
		{ 3, 5, 100, 100, 100 },
		{ -3, 4, 6, -2, 100 },
		{ -2, 5, 7, -1, -3 },
		{ -1, 0, 6, -2, 100 }
	};
	// Find closest sprite
	if (_framesWalk[ABS(dir)].empty()) {
		for (int i = 0; i < 5; i++) {
			int newDir = kDirAlternatives[ABS(dir)][i];
			if (newDir == kDirectionNone) {
				break;
			}
			if (!_framesWalk[ABS(newDir)].empty()) {
				dir = newDir;
				break;
			}
		}
	}
	_flipped = (dir < 0);
	_dir = (FacingDirection)ABS(dir);
}

void Person::stay(int dir) {
	_walk = Vector2(0, 0);
}

bool Person::hitTest(const Common::Point &pos) const {
	if (!_shown || _lastDrawSurface == nullptr || _window == nullptr || !_window->isVisible())
		return false;
	if (_lastDrawSurface->format.bytesPerPixel != 2 || _lastDrawScale <= 0.0f)
		return false;

	const int destW = (int)(_lastDrawSurface->w * _lastDrawScale);
	const int destH = (int)(_lastDrawSurface->h * _lastDrawScale);
	const int destX = pos.x - _lastDrawPos.x;
	const int destY = pos.y - _lastDrawPos.y;
	if (destX < 0 || destY < 0 || destX >= destW || destY >= destH)
		return false;

	int srcX = (int)(destX / _lastDrawScale);
	int srcY = (int)(destY / _lastDrawScale);
	if (srcX < 0 || srcY < 0 || srcX >= _lastDrawSurface->w || srcY >= _lastDrawSurface->h)
		return false;
	if (_lastDrawFlipped)
		srcX = _lastDrawSurface->w - 1 - srcX;

	const uint16 *row = (const uint16 *)_lastDrawSurface->getPixels() + srcY * (_lastDrawSurface->pitch / 2);
	return row[srcX] != 0;
}

bool Person::isOver(const Common::Point& pos) const {
	if (!_window->isVisible())
		return false;
	return _pos.y > pos.y;
}

bool Person::isUnder(const Common::Point &pos) const {
	if (!_window->isVisible())
		return false;
	return _pos.y < pos.y;
}

} // End of namespace Orlando
