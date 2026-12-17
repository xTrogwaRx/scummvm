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
class GraphicsManager;

/**
 * Represents a stand-alone animation.
 */
class Film {
	struct Effect {
		int frame;
		Common::String sound;
		int channel;
		int volume;

		Effect() : frame(0), channel(0), volume(0) {}
	};

	Common::String _id;
	Common::Array<Graphics::Surface*> _frames;
	// Per-frame crop offsets for FCM sections whose delay is negative
	// (original DAT_008a69b8 / DAT_00875a28 / DAT_00875f10).
	Common::Array<Common::Point> _frameOffsets;
	Common::Array<Effect> _effects;
	// CM*.BIN row corner widths used to clear the rounded corners in the
	// negative-delay/masked FCM path.
	Common::Array<uint16> _cornerWidths;
	Graphics::Surface *_mask;
	Scene *_scene;
	uint _effectCursor;
	int _delayMs;
	int _postDelayMs;
	int _frame;
	uint32 _frameTime;
	bool _holdingLastFrame;
	uint32 _holdEndTime;
	Common::Point _pos;
	int _displayWidth;
	int _displayHeight;
	bool _hasFrameOffsets;
	bool _horizontalFlip;
	bool _playing;
	int _mode;

	void playEffect(const Effect &effect);
	void playEffectsThrough(int frame);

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
