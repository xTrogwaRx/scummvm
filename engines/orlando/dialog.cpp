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

#include "orlando/dialog.h"
#include "orlando/text_parser.h"
#include "orlando/util.h"
#include "orlando/orlando.h"
#include "orlando/sound.h"
#include "orlando/scene.h"

namespace Orlando {

Dialog::Dialog(int id) : _id(id), _answer(0), _answerSet(false), _speechDuration(0.0f) {
}

void Dialog::load(TextParser &parser, bool multiple) {
	int num = 1;
	if (multiple) {
		num = parser.readInt();
	}
	for (int i = 0; i < num; i++) {
		DialogOption option;
		option.text = parser.readString(false);
		replaceChar(option.text, '_', ' ');
		option.width = parser.readInt();
		option.sound = parser.readString();
		option.enabled = true;
		_options.push_back(option);
	}
}

void Dialog::talk(OrlandoEngine *vm) {
	talkOption(vm, 0);
}

void Dialog::talkOption(OrlandoEngine *vm, int option) {
	_speechDuration = 0.0f;
	if (option < 0 || option >= (int)_options.size())
		return;

	if (vm->_mixer->isSoundHandleActive(_handle))
		vm->_mixer->stopHandle(_handle);
	_handle = Audio::SoundHandle();

	const DialogOption &dialog = _options[option];
	Common::File *file = vm->getScene()->loadFile(vm->getSoundManager()->getSpeech(dialog.sound));
	if (file == nullptr)
		return;

	// FUN_00407750 reads the sample count from the S22 header and sets
	// DAT_008b1bdc = samples / 44100.0. TALK/DIALOG use that duration to
	// schedule the portrait/text cursor.
	if (file->size() >= 12) {
		file->seek(0);
		const uint32 format = file->readUint32LE();
		file->readUint32LE(); // compressed data size
		const uint32 samples = file->readUint32LE();
		file->seek(0);

		if (format >= 50 && format <= 53 && samples > 0)
			_speechDuration = (float)samples / 44100.0f;
	}

	_handle = vm->getSoundManager()->playFile(file, Audio::Mixer::kSpeechSoundType);
	if (!vm->_mixer->isSoundHandleActive(_handle))
		_speechDuration = 0.0f;
}

void Dialog::skip(OrlandoEngine *vm) {
	vm->_mixer->stopHandle(_handle);
}

bool Dialog::isTalking(OrlandoEngine *vm) const {
	return vm->_mixer->isSoundHandleActive(_handle);
}

} // End of namespace Orlando
