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
	_delayMs(105), _postDelayMs(0), _frame(0), _frameTime(0), _holdingLastFrame(false), _holdEndTime(0),
	_displayWidth(0), _displayHeight(0), _hasFrameOffsets(false), _horizontalFlip(false), _playing(false), _mode(0) {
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

	const int rawDelay = parser.readInt();
	_hasFrameOffsets = (rawDelay < 0);
	const int absDelay = (rawDelay < 0) ? -rawDelay : rawDelay;
	// FUN_0040f3f0 stores abs(delay) in DAT_008a788c. The 5 ms multimedia
	// timer increments DAT_009d8418, and FUN_0045be60 waits until
	// elapsed_ticks > delay / 5, so each frame lasts (delay/5 + 1) * 5 ms.
	// Values below 5 make FUN_0045be60 return immediately.
	_delayMs = (absDelay / 5 > 0) ? (absDelay / 5 + 1) * 5 : 0;
	// After the loop the original calls FUN_0045bdd0(delay * 3), keeping
	// the final composite on screen for three more delay units before the
	// cleanup box is drawn.
	const int postTicks = (absDelay * 3) / 5;
	_postDelayMs = (postTicks > 0) ? (postTicks + 1) * 5 : 0;

	auto loadFrame = [&](const Common::String &id, bool readOffset) -> bool {
		Graphics::Surface *surface = scene->loadSurface(id, 8);
		if (!surface)
			return false;
		int offsetX = 0;
		int offsetY = 0;
		if (readOffset) {
			offsetX = parser.readInt();
			offsetY = parser.readInt();
		}
		_frames.push_back(surface);
		_frameOffsets.push_back(Common::Point(offsetX, offsetY));
		return true;
	};

	// Negative delay: the loader reads one base/background frame name before
	// the main loop. That frame has no per-frame offsets.
	if (_hasFrameOffsets) {
		Common::String id = parser.readString();
		if (id.empty() || id.firstChar() == '[')
			return false;
		if (!loadFrame(id, false))
			return false;
	}

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty() || id.firstChar() == '[') {
			parser.rewind();
			break;
		}
		if (id.equalsIgnoreCase("EFFECT")) {
			Effect effect;
			// Original stores the current frame count as the trigger value;
			// the loop counter local_8 starts at 1 on the first displayed
			// overlay frame (frame index 1).
			effect.frame = (int)_frames.size();
			effect.sound = parser.readString();
			effect.channel = parser.readInt();
			// FCM lines contain three numbers after the sound name. The
			// original parser reads the middle one and discards it; the
			// first is the channel and the last is the volume.
			parser.readInt();
			effect.volume = parser.readInt() & 0xff;
			_effects.push_back(effect);
		} else {
			if (!loadFrame(id, _hasFrameOffsets))
				return false;
		}
	}

	if (_frames.empty())
		return false;

	// The original selects the border mask from the first overlay frame
	// (uVar2, loaded from frame[start+1]), not from the base frame. This is
	// important for negative-delay sections where the base frame is larger.
	const Graphics::Surface *maskFrame = (_frames.size() > 1) ? _frames[1] : _frames[0];
	// The original caches uVar2/uVar3 from the first overlay frame and uses
	// those dimensions for the whole loop, even when a later PBM is wider
	// (SC070 JACK_KARTA/JACK_PATRZY have 272-wide overlays after 260-wide
	// frames and are cropped to 260 columns).
	_displayWidth = maskFrame->w;
	_displayHeight = maskFrame->h;
	const int width = _displayWidth;
	const char *maskName = nullptr;
	const char *cornerName = nullptr;
	switch (width) {
	case 220:
		cornerName = "CM220.BIN";
		break;
	case 240:
		maskName = "IM240.PBM";
		cornerName = "CM240.BIN";
		break;
	case 260:
		maskName = "IM260.PBM";
		cornerName = "CM260.BIN";
		break;
	case 280:
		maskName = "IM280.PBM";
		cornerName = "CM280.BIN";
		break;
	case 300:
		maskName = "IM300.PBM";
		cornerName = "CM300.BIN";
		break;
	case 310:
		maskName = "IM312.PBM";
		cornerName = "CM310.BIN";
		break;
	case 316:
		maskName = "IM312.PBM";
		cornerName = "CM316.BIN";
		break;
	default:
		break;
	}
	if (maskName != nullptr)
		_mask = scene->loadSurface(maskName, 8);

	if (_hasFrameOffsets && cornerName != nullptr) {
		if (Common::File *cornerFile = scene->loadFile(cornerName, true)) {
			const uint count = cornerFile->size() / 2;
			_cornerWidths.resize(count);
			for (uint i = 0; i < count; i++)
				_cornerWidths[i] = cornerFile->readUint16LE();
			delete cornerFile;
		}
	}
	return true;
}

void Film::playEffect(const Effect &effect) {
	if (_scene != nullptr)
		_scene->playSoundEffect(effect.sound, effect.channel, effect.volume);
}

void Film::playEffectsThrough(int frame) {
	while (_effectCursor < _effects.size() && _effects[_effectCursor].frame <= frame)
		playEffect(_effects[_effectCursor++]);
}

void Film::play(const Common::Point &pos, int mode, uint32 time) {
	// RUNFILMP passes the center of the film. Modes 2/3 use the pre-rendered
	// border mask; modes 1/3 pass direction -1 to FUN_0046df60/FUN_0046e150,
	// which mirrors the source horizontally (not vertically).
	_pos = pos;
	_mode = mode;
	_horizontalFlip = (mode == 1 || mode == 3);
	_effectCursor = 0;
	_frame = 1;
	_frameTime = time;
	_holdingLastFrame = false;
	_holdEndTime = 0;
	// Frame 0 is the opaque base layer rendered by FUN_0046df60 before the
	// loop. The loop displays composites of base + overlay frames 1..N-1.
	_playing = _frames.size() > 1;
	if (_playing)
		playEffectsThrough(_frame);
}

void Film::update(uint32 time) {
	if (!_playing)
		return;

	while (_playing) {
		if (_holdingLastFrame) {
			if (time >= _holdEndTime)
				_playing = false;
			break;
		}
		if (time < _frameTime + (uint32)_delayMs)
			break;

		_frameTime += _delayMs;
		if (_frame + 1 >= (int)_frames.size()) {
			// The loop waits once more after drawing the last overlay; then
			// FUN_0045bdd0(delay * 3) keeps it on screen before cleanup.
			_holdingLastFrame = true;
			_holdEndTime = _frameTime + (uint32)_postDelayMs;
			if (_postDelayMs == 0)
				_playing = false;
			break;
		}
		_frame++;
		// Original plays triggers before drawing the newly loaded frame.
		playEffectsThrough(_frame);
	}
}

static Common::Point centeredFilmPosition(const Common::Point &center, int width, int height) {
	// FUN_0040f3f0 clamps the frame top-left to 6..(630-width) and
	// 6..(470-height); with zero scroll this equals 640-width-10 and
	// 480-height-10.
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
	const Graphics::Surface *base = _frames[0];
	const int width = _displayWidth;
	const int height = _displayHeight;
	const Common::Point pos = centeredFilmPosition(_pos, width, height);
	const bool maskMode = (_mode == 2 || _mode == 3);

	if (maskMode) {
		if (_mask != nullptr) {
			// Original local_2e = (maskWidth - frameWidth) / 2 is used for
			// both the X and Y mask offset.
			const int maskOffset = (_mask->w - width) / 2;
			const Common::Point maskPos(pos.x - maskOffset, pos.y - maskOffset);
			graphics->drawFilmMask(*_mask, maskPos);
		}
	} else {
		// Non-mask modes 0/1 draw a beveled box behind the film:
		// FUN_00465950(frameWidth + 8, frameHeight + 8, 4, ...).
		const Common::Rect bevelBox(pos.x - 4, pos.y - 4, pos.x + width + 4, pos.y + height + 4);
		graphics->drawFilmBevel(bevelBox, 4);
	}

	// Compose the opaque base frame (frame 0) and the transparent overlay
	// frame into a work surface, matching FUN_0046d030/FUN_0046df60 followed
	// by the transparent draw of FUN_0046e150.
	Graphics::Surface composite;
	composite.create(width, height, GraphicsManager::kScreenFormat);
	const int outPitch = composite.pitch / 2;
	uint16 *out = (uint16 *)composite.getPixels();
	const int basePitch = base->pitch / 2;
	const uint16 *basePixels = (const uint16 *)base->getPixels();

	int offsetX = 0;
	int offsetY = 0;
	if (_hasFrameOffsets && _frame < (int)_frameOffsets.size()) {
		offsetX = _frameOffsets[_frame].x;
		offsetY = _frameOffsets[_frame].y;
	}

	for (int y = 0; y < height; y++) {
		uint16 *row = out + y * outPitch;
		const int sourceY = offsetY + y;
		if (sourceY < 0 || sourceY >= base->h) {
			for (int x = 0; x < width; x++)
				row[x] = 0;
			continue;
		}
		const uint16 *baseRow = basePixels + sourceY * basePitch;
		for (int x = 0; x < width; x++) {
			const int sourceX = offsetX + x;
			row[x] = (sourceX >= 0 && sourceX < base->w) ? baseRow[sourceX] : 0;
		}
	}

	// Negative-delay FCM sections with a mask clear rounded corners from the
	// work surface using the CM*.BIN row widths before drawing the overlay.
	if (_hasFrameOffsets && maskMode && !_cornerWidths.empty()) {
		const int halfHeight = height / 2;
		for (int rowIndex = 0; rowIndex < halfHeight && rowIndex < (int)_cornerWidths.size(); rowIndex++) {
			int corner = _cornerWidths[rowIndex];
			if (corner <= 0)
				continue;
			if (corner > width)
				corner = width;
			uint16 *top = out + rowIndex * outPitch;
			uint16 *bottom = out + (height - 1 - rowIndex) * outPitch;
			for (int x = 0; x < corner; x++) {
				top[x] = 0;
				top[width - 1 - x] = 0;
				bottom[x] = 0;
				bottom[width - 1 - x] = 0;
			}
		}
	}

	const int overlayPitch = frame->pitch / 2;
	const uint16 *overlayPixels = (const uint16 *)frame->getPixels();
	for (int y = 0; y < height; y++) {
		uint16 *row = out + y * outPitch;
		if (y >= frame->h)
			continue;
		const uint16 *overlayRow = overlayPixels + y * overlayPitch;
		for (int x = 0; x < width && x < frame->w; x++) {
			const uint16 pixel = overlayRow[x];
			if (pixel != 0)
				row[x] = pixel;
		}
	}

	// Modes 1/3 mirror the whole composite horizontally.
	graphics->drawTransparent(composite, pos, Common::Rect(), _horizontalFlip, 1.0f);
	composite.free();
}

} // End of namespace Orlando
