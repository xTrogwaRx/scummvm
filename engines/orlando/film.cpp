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
#include "orlando/film.h"
#include "orlando/text_parser.h"
#include "orlando/scene.h"
#include "orlando/graphics.h"

namespace Orlando {

Film::Film(const Common::String &id) : _id(id), _mask(nullptr), _scene(nullptr), _effectCursor(0),
	_delay(100), _frame(0), _frameTime(0), _verticalFlip(false), _playing(false), _mode(0) {
}

Film::~Film() {
	for (Common::Array<Graphics::Surface*>::const_iterator i = _frames.begin(); i != _frames.end(); ++i) {
		if ((*i) != nullptr) {
			(*i)->free();
			delete (*i);
		}
	}
	if (_mask != nullptr) {
		_mask->free();
		delete _mask;
	}
}

bool Film::load(TextParser &parser, Scene *scene) {
	_scene = scene;
	_delay = MAX<int>(1, parser.readInt());
	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty() || id.firstChar() == '[') {
			parser.rewind();
			break;
		}
		if (id.equalsIgnoreCase("EFFECT")) {
			Effect effect;
			effect.frame = (int)_frames.size();
			effect.sound = parser.readString();
			effect.channel = parser.readInt();
			effect.left = parser.readInt();
			effect.right = parser.readInt();
			_effects.push_back(effect);
		} else {
			Graphics::Surface *surface = scene->loadSurface(id, 8);
			if (!surface)
				return false;
			_frames.push_back(surface);
		}
	}
	if (_frames.empty())
		return false;

	// The original selects a pre-rendered border mask by frame width
	// (FUN_0040f3f0 switch): 310 and 316 both use IM312.PBM.
	const int width = _frames[0]->w;
	const char *maskName = nullptr;
	switch (width) {
	case 240:
		maskName = "IM240.PBM";
		break;
	case 260:
		maskName = "IM260.PBM";
		break;
	case 280:
		maskName = "IM280.PBM";
		break;
	case 300:
		maskName = "IM300.PBM";
		break;
	case 310:
	case 316:
		maskName = "IM312.PBM";
		break;
	default:
		break;
	}
	if (maskName != nullptr)
		_mask = scene->loadSurface(maskName, 8);
	return true;
}

void Film::play(const Common::Point &pos, int mode, uint32 time) {
	// RUNFILMP passes the center of the film. In the original draw routine
	// (FUN_0046df60) the direction argument controls a vertical flip; modes
	// 1 and 3 pass a negative direction. There is no horizontal flip.
	_pos = pos;
	_mode = mode;
	_verticalFlip = (mode == 1 || mode == 3);
	_frame = 0;
	_effectCursor = 0;
	_frameTime = time;
	_playing = !_frames.empty();
}

void Film::update(uint32 time) {
	if (!_playing)
		return;

	while (_playing && time >= _frameTime + (uint32)_delay) {
		_frameTime += _delay;
		_frame++;

		// FCM effects are stored between frame entries. Play every effect
		// whose frame boundary has been reached.
		while (_effectCursor < _effects.size() && _effects[_effectCursor].frame <= _frame) {
			const Effect &effect = _effects[_effectCursor++];
			if (_scene != nullptr)
				_scene->playEffect(effect.sound, effect.left, effect.right);
		}

		if (_frame >= (int)_frames.size())
			_playing = false;
	}
}

static Common::Point centeredFilmPosition(const Common::Point &center, int width, int height) {
	// FUN_0040f3f0 clamps the frame top-left to 6..(640-width-10) and
	// 6..(480-height-10).
	int x = center.x - width / 2;
	int y = center.y - height / 2;
	const int maxX = MAX<int>(6, 640 - width - 10);
	const int maxY = MAX<int>(6, 480 - height - 10);
	x = MAX<int>(6, MIN<int>(x, maxX));
	y = MAX<int>(6, MIN<int>(y, maxY));
	return Common::Point(x, y);
}



void Film::draw(GraphicsManager *graphics) const {
	if (_frames.empty() || _frame < 0 || _frame >= (int)_frames.size())
		return;

	const Graphics::Surface *frame = _frames[_frame];
	const Common::Point pos = centeredFilmPosition(_pos, frame->w, frame->h);

	if (_mask != nullptr && (_mode == 2 || _mode == 3)) {
		const Common::Point maskPos(pos.x - (_mask->w - frame->w) / 2,
					pos.y - (_mask->h - frame->h) / 2);
		graphics->drawFilmMask(*_mask, maskPos);
	}

	if (_verticalFlip) {
		Graphics::Surface flipped;
		flipped.copyFrom(*frame);
		flipped.flipVertical(Common::Rect(flipped.w, flipped.h));
		graphics->drawTransparent(flipped, pos);
		flipped.free();
		return;
	}

	graphics->drawTransparent(*frame, pos);
}

} // End of namespace Orlando
