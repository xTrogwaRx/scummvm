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

#include "orlando/animation.h"
#include "orlando/text_parser.h"
#include "orlando/scene.h"
#include "orlando/graphics.h"
#include "orlando/element.h"
#include "orlando/flx_anim.h"
#include "orlando/util.h"

namespace Orlando {

Animation::Animation(const Common::String &id) : _id(id), _activeFlx(nullptr), _scene(nullptr), _mode(kPlayRecOnce),
	_curFrame(0), _curRecord(0), _recordPos(0), _dir(1), _flxEntry(0),
	_time(0), _delay(0), _reloadDelay(0), _playing(false), _loop(false), _rec(false),
	_stopAtNegative(false), _hasBackup(false), _paused(false), _pausedAt(0),
	_savedMode(kPlayRecOnce), _savedDir(1), _savedCurFrame(0), _savedCurRecord(0),
	_savedRecordPos(0), _savedFlxEntry(0), _savedLoop(false), _savedRec(false),
	_savedDelay(0), _savedReloadDelay(0) {
}

Animation::~Animation() {
	for (Common::Array<AFrame>::const_iterator i = _frames.begin(); i != _frames.end(); ++i) {
		if (i->surface != nullptr) {
			i->surface->free();
			delete i->surface;
		}
	}
	for (Common::Array<FlxAnimation *>::const_iterator i = _flxAnims.begin(); i != _flxAnims.end(); ++i)
		delete *i;
}

bool Animation::load(TextParser &parser, Scene *scene) {
	Element *element = scene->getElement(_id);
	if (element == nullptr) {
		warning("Animation: Missing element '%s'", _id.c_str());
		return false;
	}
	_scene = scene;

	parser.readInt();
	while (!parser.eof()) {
		Common::String rec = parser.readString();
		if (rec == "REC") {
			Record record;
			while (!parser.eof()) {
				Common::String frame = parser.readString();
				if (frame == "END") {
					_records.push_back(record);
					break;
				}
				int value = toInt(frame);
				// FUN_00446ea0 stores the first record entry as an absolute
				// value. Negative entries later in a record are stop markers
				// used by STOPANIMANEG.
				if (record.empty() && value < 0)
					value = -value;
				record.push_back(value);
			}
		} else {
			parser.rewind();
			break;
		}
	}

	if (!_id.hasPrefix("FLX")) {
		AFrame frame;
		frame.surface = element->loadSurface(_id, scene);
		frame.offset = Common::Point(0, 0);
		frame.srcRect = Common::Rect();
		_frames.push_back(frame);
	}

	while (!parser.eof()) {
		Common::String filename = parser.readString();
		if (filename.empty() || filename.firstChar() == '[') {
			parser.rewind();
			break;
		}
		AFrame frame;
		frame.srcRect = Common::Rect();
		if (filename.hasSuffix(".FLX")) {
			Common::File *flxFile = scene->loadFile(filename);
			if (flxFile == nullptr)
				return false;
			FlxAnimation *flx = new FlxAnimation(flxFile, scene->getGraphicsManager()->kScreenFormat);
			_flxAnims.push_back(flx);
			frame.surface = flx->getSurface();
			frame.offset.x = parser.readInt();
			frame.offset.y = parser.readInt();
			_flxFrames.push_back(frame);
		} else {
			frame.surface = element->loadSurface(filename, scene);
			if (!frame.surface)
				return false;
			frame.offset.x = parser.readInt();
			frame.offset.y = parser.readInt();
			_frames.push_back(frame);
		}
	}

	element->setAnimation(this);
	return true;
}

void Animation::loadFlx(Common::SeekableReadStream *flx, Scene *scene, uint32 time) {
	_scene = scene;
	FlxAnimation *anim = new FlxAnimation(flx, scene->getGraphicsManager()->kScreenFormat);
	_flxAnims.push_back(anim);
	AFrame frame;
	frame.surface = anim->getSurface();
	frame.offset = Common::Point(0, 0);
	frame.srcRect = Common::Rect();
	_flxFrames.push_back(frame);
	const int fps = anim->getFps();
	const int delay = fps > 0 ? 1000 / fps : kLogicTickMs;
	play(false, delay, kPlayFlxLoop, 0, time);
}

uint32 Animation::effectiveReloadDelay() const {
	return _reloadDelay ? _reloadDelay : kMainLoopTickMs;
}

void Animation::play(bool reverse, int delay, PlayMode mode, int rec, uint32 time) {
	_mode = mode;
	_dir = reverse ? -1 : 1;
	_loop = (mode == kPlayLoop || mode == kPlayRecLoop || mode == kPlayFlxLoop);
	_rec = (mode == kPlayRecOnce || mode == kPlayRecLoop);
	_recordPos = 0;
	_curFrame = 0;
	_flxEntry = 0;
	_activeFlx = nullptr;
	_time = time;
	_reloadDelay = delay > 0 ? (uint32)delay : 0;
	_delay = effectiveReloadDelay();
	_playing = false;
	_hasBackup = false;
	_paused = false;

	if (mode < kPlayOnce || mode > kPlayFlxLoop) {
		warning("Animation: Invalid play mode %d for '%s'", (int)mode, _id.c_str());
		return;
	}

	if (mode == kPlayFlxOnce || mode == kPlayFlxLoop) {
		_rec = false;
		if (_flxAnims.empty()) {
			warning("Animation: '%s' has no FLX entries", _id.c_str());
			return;
		}
		if (rec < 0 || rec >= (int)_flxAnims.size()) {
			warning("Animation: Invalid FLX entry %d for '%s'", rec, _id.c_str());
			return;
		}
		_flxEntry = rec;
		_curRecord = rec;
		_activeFlx = _flxAnims[rec];
		_activeFlx->reset();
		_playing = true;
		return;
	}

	if (_rec) {
		if (rec < 0 || rec >= (int)_records.size() || _records[rec].empty()) {
			warning("Animation: Invalid record %d for '%s'", rec, _id.c_str());
			return;
		}
		if (_frames.empty()) {
			warning("Animation: '%s' has no frames", _id.c_str());
			return;
		}
		_curRecord = rec;
		_recordPos = reverse ? (int)_records[rec].size() - 1 : 0;
		int raw = _records[rec][_recordPos];
		_curFrame = ABS(raw) - 1;
		if (_curFrame < 0 || _curFrame >= (int)_frames.size()) {
			warning("Animation: Frame %d out of range for '%s'", _curFrame, _id.c_str());
			_curFrame = 0;
		}
		_playing = true;
		return;
	}

	if (_frames.empty()) {
		warning("Animation: '%s' has no frames", _id.c_str());
		return;
	}
	_curFrame = reverse ? (int)_frames.size() - 1 : 0;
	_playing = true;
}

void Animation::advance(uint32 time) {
	if (_rec) {
		if (_curRecord < 0 || _curRecord >= (int)_records.size()) {
			_playing = false;
			return;
		}
		const Record &record = _records[_curRecord];
		if (record.empty() || _frames.empty()) {
			_playing = false;
			return;
		}
		int next = _recordPos + _dir;
		if (next < 0 || next >= (int)record.size()) {
			if (_loop) {
				next = (_dir > 0) ? 0 : (int)record.size() - 1;
			} else {
				_playing = false;
				return;
			}
		}
		_recordPos = next;
		int raw = record[next];
		_curFrame = ABS(raw) - 1;
		if (_curFrame < 0 || _curFrame >= (int)_frames.size()) {
			warning("Animation: Frame %d out of range for '%s'", _curFrame, _id.c_str());
			_curFrame = 0;
		}
		// In the original b660 loop a negative record entry is a stop marker.
		// STOPANIMANEG sets DAT_007ad670 so the next marker deactivates the
		// animation before its frame is drawn; otherwise the absolute value is
		// used as a normal frame number.
		if (raw < 0 && _stopAtNegative) {
			_stopAtNegative = false;
			_playing = false;
			_delay = effectiveReloadDelay();
			saveState();
			_hasBackup = true;
			_paused = true;
			_pausedAt = time;
		}
		return;
	}

	if (_frames.empty()) {
		_playing = false;
		return;
	}
	int next = _curFrame + _dir;
	if (next < 0 || next >= (int)_frames.size()) {
		if (_loop) {
			next = (_dir > 0) ? 0 : (int)_frames.size() - 1;
		} else {
			_playing = false;
			return;
		}
	}
	_curFrame = next;
}

void Animation::nextFrame(uint32 time, const Element *element) {
	const int kMaxCatchUpSteps = 3;
	int steps = 0;

	while (_playing && time >= _time + _delay && steps < kMaxCatchUpSteps) {
		uint32 interval = _delay;
		_time += interval;

		// b660 checks ANIMAEFFECT entries before drawing/decoding each frame:
		// REC modes compare the record position, normal modes compare the
		// zero-based physical frame, and FLX modes compare the frame counter.
		int frameKey = _curFrame;
		if (_mode == kPlayFlxOnce || _mode == kPlayFlxLoop) {
			frameKey = 0;
			if (_activeFlx != nullptr) {
				const int total = _activeFlx->getTotalFrames();
				int current = _activeFlx->getFrame();
				if (total > 0 && current >= total)
					current = 0;
				frameKey = current;
			}
		} else if (_rec) {
			frameKey = _recordPos;
		}
		triggerEffects(frameKey);
		if (_scene != nullptr)
			_scene->checkAnimationMacroTriggers(_id, _curRecord, frameKey);

		if (_mode == kPlayFlxOnce || _mode == kPlayFlxLoop) {
			if (_activeFlx == nullptr || !_activeFlx->nextFrame(_mode == kPlayFlxLoop)) {
				_playing = false;
				break;
			}
			// FLX chunks are decoded into the active surface before drawing;
			// after the final frame the original stops once-mode animations in
			// the same update.
			element->draw();
			if (_mode == kPlayFlxOnce && _activeFlx->getFrame() >= _activeFlx->getTotalFrames())
				_playing = false;
			else
				_delay = effectiveReloadDelay();
		} else {
			// Original b660 draws the current frame first, resets the timer,
			// then advances frame/record state for the next update.
			element->draw();
			advance(time);
			if (_playing)
				_delay = effectiveReloadDelay();
		}
		steps++;
	}

	if (_playing && time >= _time + _delay)
		_time = (time > _delay) ? time - _delay : 0;
}

void Animation::saveState() {
	_savedMode = _mode;
	_savedDir = _dir;
	_savedCurFrame = _curFrame;
	_savedCurRecord = _curRecord;
	_savedRecordPos = _recordPos;
	_savedFlxEntry = _flxEntry;
	_savedLoop = _loop;
	_savedRec = _rec;
	_savedDelay = _delay;
	_savedReloadDelay = _reloadDelay;
}

void Animation::restoreState() {
	_mode = _savedMode;
	_dir = _savedDir;
	_curFrame = _savedCurFrame;
	_curRecord = _savedCurRecord;
	_recordPos = _savedRecordPos;
	_flxEntry = _savedFlxEntry;
	_loop = _savedLoop;
	_rec = _savedRec;
	_delay = _savedDelay;
	_reloadDelay = _savedReloadDelay;
	_activeFlx = (_flxEntry >= 0 && _flxEntry < (int)_flxAnims.size()) ? _flxAnims[_flxEntry] : nullptr;
}

void Animation::stop(uint32 time) {
	saveState();
	_playing = false;
	_hasBackup = true;
	if (!_paused) {
		_paused = true;
		_pausedAt = time;
	}
}

void Animation::continuePlay(uint32 time) {
	// CONTINUEANIMA does nothing when STOPANIMANEG is pending; it only clears
	// the flag and lets the animation finish at the next negative entry.
	if (_stopAtNegative) {
		_stopAtNegative = false;
		return;
	}
	if (!_hasBackup)
		return;
	restoreState();
	_playing = true;
	if (_paused) {
		uint32 elapsed = (time >= _pausedAt) ? time - _pausedAt : 0;
		_time += elapsed;
		_paused = false;
	}
}

void Animation::setDelay(int delay) {
	_reloadDelay = delay > 0 ? (uint32)delay : 0;
}

void Animation::clearBuffer() {
	for (Common::Array<FlxAnimation *>::const_iterator i = _flxAnims.begin(); i != _flxAnims.end(); ++i)
		(*i)->clearSurface();
}

void Animation::addEffect(int record, int frame, const Common::String &sound, int channel, int volume) {
	// Parser cmd[0x2b] (the second numeric argument after the sound name) is
	// stored by FUN_0041a2c0's parser but the ANIMAEFFECT handler never copies
	// it into the event arrays; only channel (cmd[0x2a]) and volume
	// (cmd[0x2f]) are used.
	AnimEffect effect;
	effect.record = record;
	effect.frame = frame;
	effect.sound = sound;
	effect.channel = channel;
	effect.volume = volume;
	_effects.push_back(effect);
}

void Animation::triggerEffects(int frameKey) {
	if (_scene == nullptr)
		return;

	// FUN_0042b660 compares DAT_008a69c8 (trigger frame/record position) and
	// DAT_006c14a8 (record index) against the animation's current state, then
	// calls FUN_004075d0 for every match. FUN_004075d0 accepts volume 0..64,
	// doubles it and clamps to 64; channel 0 starts both channels 1 and 2.
	for (Common::Array<AnimEffect>::const_iterator i = _effects.begin(); i != _effects.end(); ++i) {
		if (i->frame != frameKey || i->record != _curRecord)
			continue;
		if (i->volume < 0 || i->volume > 64)
			continue;
		int volume = i->volume * 2;
		if (volume > 64)
			volume = 64;
		_scene->playSoundEffect(i->sound, i->channel, volume);
	}
}

void Animation::showFrame(int frame, const Element *element) {
	if (_frames.empty())
		return;
	if (frame < 0)
		frame = 0;
	if (frame >= (int)_frames.size())
		frame = (int)_frames.size() - 1;
	_curFrame = frame;
	if (element != nullptr)
		element->draw();
}

void Animation::setFrame(int first, int second, const Element *element) {
	if ((_mode == kPlayRecOnce || _mode == kPlayRecLoop) &&
			first >= 0 && first < (int)_records.size() &&
			second >= 0 && second < (int)_records[first].size() && !_frames.empty()) {
		int raw = _records[first][second];
		int frame = ABS(raw) - 1;
		if (frame >= 0 && frame < (int)_frames.size())
			_curFrame = frame;
		if (first == _curRecord)
			_recordPos = second;
	} else if (!_frames.empty()) {
		int frame = second;
		if (frame < 0)
			frame = 0;
		if (frame >= (int)_frames.size())
			frame = (int)_frames.size() - 1;
		_curFrame = frame;
	}
	if (element != nullptr)
		element->draw();
}

const AFrame *Animation::getFrame() const {
	if (!_flxFrames.empty()) {
		int idx = _flxEntry;
		if (idx < 0 || idx >= (int)_flxFrames.size())
			idx = 0;
		_flxFrame = _flxFrames[idx];
		if (idx < (int)_flxAnims.size() && _flxAnims[idx] != nullptr) {
			FlxAnimation *flx = _flxAnims[idx];
			const FlxFrameMeta &meta = flx->getFrameMeta();
			if (meta.width > 0 && meta.height > 0) {
				const int type = flx->getHeaderType();
				if (type == 3) {
					// Screen-aligned FLX: decoded buffer is drawn at the element
					// origin without the type 3 draw offset.
					_flxFrame.offset = Common::Point(0, 0);
					_flxFrame.srcRect = Common::Rect(meta.offsetX, meta.offsetY,
						meta.offsetX + meta.width, meta.offsetY + meta.height);
				} else if (type == 2) {
					// Local cropped frames live at the top-left of the decode
					// canvas but are blitted at the type 3 offset.
					_flxFrame.offset = Common::Point(meta.offsetX, meta.offsetY);
					_flxFrame.srcRect = Common::Rect(0, 0, meta.width, meta.height);
				} else {
					// Full-canvas delta frames: crop the current bounding box and
					// blit it at element position + type 3 offset.
					_flxFrame.offset = Common::Point(meta.offsetX, meta.offsetY);
					_flxFrame.srcRect = Common::Rect(meta.offsetX, meta.offsetY,
						meta.offsetX + meta.width, meta.offsetY + meta.height);
				}
			}
		}
		return &_flxFrame;
	}
	if (_frames.empty())
		return nullptr;
	int idx = _curFrame;
	if (idx < 0)
		idx = 0;
	if (idx >= (int)_frames.size())
		idx = (int)_frames.size() - 1;
	return &_frames[idx];
}

} // End of namespace Orlando
