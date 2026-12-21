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

#include "orlando/insertion.h"
#include "orlando/text_parser.h"
#include "orlando/scene.h"
#include "orlando/person.h"
#include "orlando/util.h"

namespace Orlando {

Insertion::Insertion(const Common::String &id) : _id(id), _time(0), _curFrame(0), _playing(false), _flipped(false), _shadowSign(1) {
}

Insertion::~Insertion() {
	for (Common::Array<PFrame>::const_iterator i = _frames.begin(); i != _frames.end(); ++i) {
		if (i->surface != nullptr) {
			i->surface->free();
			delete i->surface;
		}
	}
}

bool Insertion::load(TextParser &parser, Scene *scene) {
	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty() || id.firstChar() == '[') {
			parser.rewind();
			break;
		}
		if (id.equalsIgnoreCase("EFFECT")) {
			parser.readString();
			parser.readInt();
			parser.readInt();
			parser.readInt();
		} else {
			PFrame frame;
			frame.surface = scene->loadSurface(id, 8);
			if (!frame.surface)
				return false;
			frame.offsetX = parser.readInt();
			frame.offsetXFlip = parser.readInt();
			frame.offsetY = parser.readInt();
			// The four remaining ICS fields are two shadow anchor offsets:
			// JACK insertion frames draw one CIEN1 shadow at each pair.
			frame.shadowX = parser.readInt();
			frame.shadowY = parser.readInt();
			frame.shadowX2 = parser.readInt();
			frame.shadowY2 = parser.readInt();
			_frames.push_back(frame);
		}
	}
	return true;
}

void Insertion::init(bool play, bool flip, uint32 time, Person *person) {
	_playing = play;
	_flipped = flip;
	_shadowSign = flip ? -1 : 1;
	_curFrame = 0;
	_time = time;
	person->setInsertionDrawPos(person->getPosition());
	person->draw(_frames[_curFrame], _flipped);
	person->cacheInsertionShadow();
	// This reveals hidden objects
	person->getWindow()->setVisible(true);
}

bool Insertion::getShadowAnchorOffset(Common::Point &offset) const {
	if (_frames.empty() || _curFrame >= _frames.size())
		return false;
	const PFrame &frame = _frames[_curFrame];
	// FUN_0042b660 skips the insertion shadow if the first shadow offset is
	// >= 1000 (the ICS "no shadow offset" sentinel).
	if (frame.shadowX >= 1000)
		return false;
	offset.x = (_shadowSign == 1) ? frame.shadowX : -frame.shadowX;
	offset.y = frame.shadowY;
	return true;
}

bool Insertion::getSecondShadowAnchorOffset(Common::Point &offset) const {
	if (_frames.empty() || _curFrame >= _frames.size())
		return false;
	const PFrame &frame = _frames[_curFrame];
	if (frame.shadowX2 >= 1000)
		return false;
	offset.x = (_shadowSign == 1) ? frame.shadowX2 : -frame.shadowX2;
	offset.y = frame.shadowY2;
	return true;
}

bool Insertion::nextFrame(uint32 time, Person *person) {
	const int kMaxCatchUpSteps = 3;
	// FUN_0042b660 resets the insertion frame timer from the person's
	// SETPERSONDATA animSpeed value (DAT_008ace48, or DAT_00503794 for JACK).
	// The float argument parsed by RUNINSERTION is never read by the original
	// command handler. A zero delay advances once per main-loop iteration.
	const uint32 delay = person->getDelay() ? person->getDelay() : kMainLoopTickMs;
	int steps = 0;
	bool drew = false;

	while (_playing && time >= _time + delay && steps < kMaxCatchUpSteps) {
		_time += delay;
		_curFrame++;
		if (_curFrame >= _frames.size()) {
			_playing = false;
			_curFrame = _frames.size() - 1;
			break;
		}
		person->setInsertionDrawPos(person->getPosition());
		person->draw(_frames[_curFrame], _flipped);
		person->cacheInsertionShadow();
		drew = true;
		steps++;
	}

	if (_playing && time >= _time + delay)
		_time = (time > delay) ? time - delay : 0;

	return drew;
}

} // End of namespace Orlando
