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

Face::Face(const Common::String &id) : _id(id), _textColor(0xffff), _talkCursor(0), _talkDuration(0), _talkStartTime(0), _talkTimingStarted(false), _head(nullptr) {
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

void Face::startTalking(const Common::Array<byte> &mouthPattern, uint32 durationMs) {
	_talkCursor = 0;
	_mouthPattern = mouthPattern;
	_talkDuration = durationMs;
	_talkStartTime = 0;
	_talkTimingStarted = false;
}

void Face::stopTalking() {
	_talkCursor = 0;
	_mouthPattern.clear();
	_talkDuration = 0;
	_talkStartTime = 0;
	_talkTimingStarted = false;
}

void Face::draw(GraphicsManager *graphics, const Common::Point &pos, uint32 time, int idleEyeFrame, bool mirrored) {
	// SHOWFACE L uses FUN_00413dc0's sign -1 path: the source images are
	// mirrored horizontally (46e150) and the eye/mouth X positions are
	// mirrored inside the 132x132 window (130 - spriteWidth - offset).
	// SHOWFACE L* sets DAT_00728110 and uses the unmirrored layout instead.
	if (_head != nullptr) {
		const int headX = 128 - _head->w;
		graphics->drawTransparent(*_head, pos + Common::Point(headX, 0), Common::Rect(), mirrored, 1.0f);
	}

	// FUN_00413dc0 advances DAT_0086324e while the TALK/DIALOG cursor
	// scheduler is active. The total cursor duration comes from the voice
	// length (or the synthetic length when there is no voice) and the
	// original 0.014/0.013 rate factors, so spread the text cursor over it.
	static const uint32 kCursorInterval = 33;
	const uint32 patternLength = _mouthPattern.size();
	if (patternLength > 0) {
		if (!_talkTimingStarted) {
			_talkStartTime = time;
			_talkTimingStarted = true;
		}

		uint32 targetCursor = 0;
		if (_talkDuration > 0) {
			const uint32 elapsed = time - _talkStartTime;
			if (elapsed >= _talkDuration)
				targetCursor = patternLength;
			else
				targetCursor = (uint32)((uint64)elapsed * patternLength / _talkDuration);
		} else {
			targetCursor = (time - _talkStartTime) / kCursorInterval;
		}
		if (targetCursor > patternLength)
			targetCursor = patternLength;

		while (_talkCursor < targetCursor)
			_talkCursor++;
	}

	// DAT_005036c4 is the original five-step blink sequence [0,1,2,1,0].
	// Non-talking portraits blink from Scene's per-side frame counters;
	// the talking portrait's blink is driven by FUN_00413dc0, which triggers
	// at DAT_0086324e % 100 == 0 and lasts five cursor steps.
	static const byte kBlinkSequence[] = { 0, 1, 2, 1, 0 };
	int eyeFrame = idleEyeFrame;
	if (patternLength > 0) {
		const uint32 blinkPhase = _talkCursor % 100;
		eyeFrame = (blinkPhase < ARRAYSIZE(kBlinkSequence)) ? kBlinkSequence[blinkPhase] : 0;
	}

	if (_eyes[0] != nullptr) {
		const int eyeWidth = _eyes[0]->w;
		const int eyeX = mirrored ? (128 - _eyesPos.x - eyeWidth) : _eyesPos.x;
		graphics->drawTransparent(*_eyes[eyeFrame], pos + Common::Point(eyeX, _eyesPos.y), Common::Rect(), mirrored, 1.0f);
	}

	// Mouth frames come from the cursor pattern built by FUN_00406810
	// (voiced text) or FUN_00406750 (DAT_005036cc fallback). FUN_00413dc0
	// draws pattern[cursor] % 5.
	int mouthFrame = 0;
	if (_talkCursor < patternLength)
		mouthFrame = _mouthPattern[_talkCursor] % ARRAYSIZE(_mouth);

	if (_mouth[0] != nullptr) {
		const int mouthWidth = _mouth[0]->w;
		const int mouthX = mirrored ? (128 - _mouthPos.x - mouthWidth) : _mouthPos.x;
		graphics->drawTransparent(*_mouth[mouthFrame], pos + Common::Point(mouthX, _mouthPos.y), Common::Rect(), mirrored, 1.0f);
	}
}

} // End of namespace Orlando
