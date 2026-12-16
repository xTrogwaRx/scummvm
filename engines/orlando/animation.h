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

#ifndef ORLANDO_ANIMATION_H
#define ORLANDO_ANIMATION_H

#include "common/str.h"
#include "common/rect.h"
#include "common/array.h"

namespace Graphics {
	struct Surface;
}
namespace Common {
	class SeekableReadStream;
}

namespace Orlando {

class TextParser;
class FlxAnimation;
class Scene;
class Element;

struct AFrame {
	Graphics::Surface *surface;
	Common::Point offset;
	Common::Rect srcRect;
};

enum PlayMode
{
	kPlayNone = 0,
	kPlayOnce,
	kPlayLoop,
	kPlayRecOnce,
	kPlayRecLoop,
	kPlayFlxOnce,
	kPlayFlxLoop,
};

/** Sequence of frames */
typedef Common::Array<int> Record;

/**
 * Represents an animation for a graphical element.
 */
class Animation {
	Common::String _id;
	Common::Array<Record> _records;
	Common::Array<AFrame> _frames;
	Common::Array<FlxAnimation *> _flxAnims;
	Common::Array<AFrame> _flxFrames;
	mutable AFrame _flxFrame;
	FlxAnimation *_activeFlx;
	Scene *_scene;

	/** Event registered by ANIMAEFFECT (original arrays DAT_008a69c8 etc.). */
	struct AnimEffect {
		int record;
		int frame;
		Common::String sound;
		int channel;
		int volume;

		AnimEffect() : record(0), frame(0), channel(0), volume(0) {}
	};
	Common::Array<AnimEffect> _effects;

	PlayMode _mode;
	int _curFrame, _curRecord, _recordPos, _dir, _flxEntry;
	uint32 _time, _delay, _reloadDelay;
	bool _playing, _loop, _rec;
	bool _stopAtNegative;

	bool _hasBackup, _paused;
	uint32 _pausedAt;
	PlayMode _savedMode;
	int _savedDir, _savedCurFrame, _savedCurRecord, _savedRecordPos, _savedFlxEntry;
	bool _savedLoop, _savedRec;
	uint32 _savedDelay, _savedReloadDelay;

	uint32 effectiveReloadDelay() const;
	void advance(uint32 time);
	void triggerEffects(int frameKey);
	void saveState();
	void restoreState();
public:
	Animation(const Common::String &id);
	~Animation();
	void addFrame(const AFrame &frame) { _frames.push_back(frame); }
	bool isPlaying() const { return _playing; }

	bool load(TextParser &parser, Scene *scene);
	void loadFlx(Common::SeekableReadStream *flx, Scene *scene, uint32 time);
	void play(bool reverse, int delay, PlayMode mode, int rec, uint32 time);
	void nextFrame(uint32 time, const Element *element);
	void stop(uint32 time);
	void continuePlay(uint32 time);
	void stopAtNegative() { _stopAtNegative = true; }
	void setDelay(int delay);
	void clearBuffer();
	void addEffect(int record, int frame, const Common::String &sound, int channel, int volume);
	void showFrame(int frame, const Element *element);
	void setFrame(int first, int second, const Element *element);
	int getCurrentPhysicalFrame() const { return _curFrame; }
	const AFrame *getFrame() const;
};

} // End of namespace Orlando

#endif
