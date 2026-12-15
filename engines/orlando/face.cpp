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
#include "orlando/face.h"
#include "orlando/text_parser.h"
#include "orlando/scene.h"
#include "orlando/graphics.h"

namespace Orlando {

Face::Face(const Common::String &id) : _id(id), _textColor(0xffff), _talkCursor(0), _talkLength(0), _talkDuration(0), _talkStartTime(0), _talkTimingStarted(false), _blinkStartTime(0), _blinkTimingStarted(false), _head(nullptr) {
	memset(_eyes, 0, sizeof(_eyes));
	memset(_mouth, 0, sizeof(_mouth));
}

Face::~Face() {
	for (int i = 0; i < ARRAYSIZE(_mouth); i++)
		delete _mouth[i];
	for (int i = 0; i < ARRAYSIZE(_eyes); i++)
		delete _eyes[i];
	delete _head;
}

bool Face::loadGlobal(Scene *scene, const Common::String &head, const char * const *eyes,
		const char * const *mouths, const Common::Point &eyesPos, const Common::Point &mouthPos) {
	_head = scene->loadSurface(head, 8);
	if (!_head)
		return false;
	_eyesPos = eyesPos;
	for (int i = 0; i < ARRAYSIZE(_eyes); i++) {
		_eyes[i] = scene->loadSurface(eyes[i], 8);
		if (!_eyes[i])
			return false;
	}
	_mouthPos = mouthPos;
	for (int i = 0; i < ARRAYSIZE(_mouth); i++) {
		_mouth[i] = scene->loadSurface(mouths[i], 8);
		if (!_mouth[i])
			return false;
	}
	return true;
}

bool Face::loadFromFcc(TextParser &parser, Scene *scene) {
	_head = scene->loadSurface(parser.readString(), 8);
	if (!_head)
		return false;
	_eyesPos.x = parser.readInt();
	_eyesPos.y = parser.readInt();
	for (int i = 0; i < ARRAYSIZE(_eyes); i++) {
		_eyes[i] = scene->loadSurface(parser.readString(), 8);
		if (!_eyes[i])
			return false;
	}
	_mouthPos.x = parser.readInt();
	_mouthPos.y = parser.readInt();
	for (int i = 0; i < ARRAYSIZE(_mouth); i++) {
		_mouth[i] = scene->loadSurface(parser.readString(), 8);
		if (!_mouth[i])
			return false;
	}
	return true;
}

void Face::startTalking(uint32 length, uint32 durationMs) {
	_talkCursor = 0;
	_talkLength = length;
	_talkDuration = durationMs;
	_talkStartTime = 0;
	_talkTimingStarted = false;
	_blinkStartTime = 0;
	_blinkTimingStarted = false;
}

void Face::stopTalking() {
	_talkCursor = 0;
	_talkLength = 0;
	_talkDuration = 0;
	_talkStartTime = 0;
	_talkTimingStarted = false;
}

void Face::draw(GraphicsManager *graphics, const Common::Point &pos, uint32 time) {
	if (_head != nullptr)
		graphics->drawTransparent(*_head, pos);

	// FUN_00413dc0 advances DAT_0086324e while the TALK/DIALOG cursor
	// scheduler is active. The total cursor duration comes from the voice
	// length (or the synthetic length when there is no voice) and the
	// original 0.014/0.013 rate factors, so spread the text cursor over it.
	static const uint32 kCursorInterval = 33;
	if (_talkLength > 0) {
		if (!_talkTimingStarted) {
			_talkStartTime = time;
			_talkTimingStarted = true;
		}

		uint32 targetCursor = 0;
		if (_talkDuration > 0) {
			const uint32 elapsed = time - _talkStartTime;
			if (elapsed >= _talkDuration)
				targetCursor = _talkLength;
			else
				targetCursor = (uint32)((uint64)elapsed * _talkLength / _talkDuration);
		} else {
			targetCursor = (time - _talkStartTime) / kCursorInterval;
		}
		if (targetCursor > _talkLength)
			targetCursor = _talkLength;

		while (_talkCursor < targetCursor)
			_talkCursor++;
	}

	// DAT_005036c4 is a five-step blink. The original normally triggers it
	// from the dialogue cursor; making it time-based also keeps portraits
	// blinking while a dialogue menu or a paused talk is on screen.
	static const byte kBlinkSequence[] = { 0, 1, 0, 1, 2 };
	static const uint32 kBlinkInterval = 100 * 33;
	static const uint32 kBlinkFrameTime = 33;
	if (!_blinkTimingStarted) {
		_blinkStartTime = time;
		_blinkTimingStarted = true;
	} else if (time - _blinkStartTime >= kBlinkInterval) {
		_blinkStartTime = time;
	}

	int eyeFrame = 0;
	const uint32 blinkStep = (time - _blinkStartTime) / kBlinkFrameTime;
	if (blinkStep < ARRAYSIZE(kBlinkSequence))
		eyeFrame = kBlinkSequence[blinkStep];

	if (_eyes[0] != nullptr)
		graphics->drawTransparent(*_eyes[eyeFrame], pos + _eyesPos);

	// DAT_005036cc is the original 10-step mouth sequence.
	static const byte kMouthSequence[] = { 2, 0, 3, 4, 2, 1, 3, 4, 3, 1 };
	int mouthFrame = 0;
	if (_talkCursor < _talkLength)
		mouthFrame = kMouthSequence[_talkCursor % ARRAYSIZE(kMouthSequence)] % ARRAYSIZE(_mouth);

	if (_mouth[0] != nullptr)
		graphics->drawTransparent(*_mouth[mouthFrame], pos + _mouthPos);
}

} // End of namespace Orlando
