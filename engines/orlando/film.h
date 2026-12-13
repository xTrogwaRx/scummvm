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

#ifndef ORLANDO_FILM_H
#define ORLANDO_FILM_H

#include "common/str.h"
#include "common/array.h"
#include "common/rect.h"

namespace Graphics {
	struct Surface;
}

namespace Orlando {

class TextParser;
class Scene;

/**
 * Represents a stand-alone animation.
 */
class GraphicsManager;

class Film {
	struct Effect {
		int frame;
		Common::String sound;
		int channel;
		int left;
		int right;
	};

	Common::String _id;
	Common::Array<Graphics::Surface*> _frames;
	Common::Array<Effect> _effects;
	Graphics::Surface *_mask;
	Scene *_scene;
	uint _effectCursor;
	int _delay;
	int _frame;
	uint32 _frameTime;
	Common::Point _pos;
	bool _verticalFlip;
	bool _playing;
	int _mode;

public:
	Film(const Common::String &id);
	~Film();
	bool load(TextParser &parser, Scene *scene);
	void play(const Common::Point &pos, int mode, uint32 time);
	void update(uint32 time);
	void draw(GraphicsManager *graphics) const;
	void stop() { _playing = false; }
	bool isPlaying() const { return _playing; }
};

} // End of namespace Orlando

#endif
