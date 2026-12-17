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

#ifndef ORLANDO_FACE_H
#define ORLANDO_FACE_H

#include "common/str.h"
#include "common/rect.h"
#include "common/array.h"

namespace Graphics {
	struct Surface;
}

namespace Orlando {

class TextParser;
class Scene;
class GraphicsManager;

/**
 * Represents a conversation portrait.
 */
class Face {
	Common::String _id;
	uint16 _textColor;
	uint32 _talkCursor;
	Common::Array<byte> _mouthPattern;
	uint32 _talkDuration;
	uint32 _talkStartTime;
	bool _talkTimingStarted;
	Graphics::Surface *_head;
	Common::Point _eyesPos;
	Graphics::Surface *_eyes[3];
	Common::Point _mouthPos;
	Graphics::Surface *_mouth[5];

public:
	Face(const Common::String &id);
	~Face();
	bool loadFromFcc(TextParser &parser, Scene *scene);
	bool loadGlobal(Scene *scene, const Common::String &head, const char * const *eyes,
			const char * const *mouths, const Common::Point &eyesPos, const Common::Point &mouthPos);
	uint16 getTextColor() const { return _textColor; }
	void setTextColor(uint16 color) { _textColor = color; }
	void startTalking(const Common::Array<byte> &mouthPattern, uint32 durationMs = 0);
	void stopTalking();
	void draw(GraphicsManager *graphics, const Common::Point &pos, uint32 time, int idleEyeFrame = 0, bool mirrored = false);
};

} // End of namespace Orlando

#endif
