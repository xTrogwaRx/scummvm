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

#include <math.h>

#include "orlando/scene.h"
#include "orlando/orlando.h"
#include "orlando/util.h"
#include "orlando/resource.h"
#include "orlando/text_parser.h"
#include "orlando/graphics.h"
#include "orlando/element.h"
#include "orlando/dialog.h"
#include "orlando/face.h"
#include "orlando/person.h"
#include "orlando/area.h"
#include "orlando/animation.h"
#include "orlando/insertion.h"
#include "orlando/film.h"
#include "orlando/macro.h"
#include "orlando/sound.h"
#include "orlando/jack.h"
#include "orlando/window.h"
#include "orlando/mouse.h"

namespace Orlando {

/** Deletes all pointers in a container. */
template <typename K, typename V>
inline void deleteAll(Common::HashMap<K, V*> &container) {
	for (typename Common::HashMap<K, V*>::const_iterator i = container.begin(); i != container.end(); ++i) {
		delete i->_value;
	}
}

Scene::Scene(OrlandoEngine *vm, const Common::String &id) : _vm(vm), _id(id), _pak(nullptr), _pakEx(nullptr), _background(nullptr), _scrollX(0), _brightness(1.0f),
	_activeFilm(nullptr), _faceLeft(nullptr), _faceRight(nullptr), _activeDialog(nullptr), _talkDialog(nullptr), _talkEndTime(0), _dialogPressedOption(-1), _dialogSelectTime(0), _talkColor(0), _talkFaceFill(0), _talkWidth(0), _talkAlign(Graphics::kTextAlignLeft), _talkBottom(false), _talkVisible(false) {
	debug("Scene: Loading %s", id.c_str());
}

float Scene::getEffectiveBrightness() const {
	// FUN_00415090 computes the palette brightness from the scene light
	// sources. DAT_006df644 starts at 1000, the distance is measured from the
	// current view origin, vertical distance is scaled by 3, and the result is
	// brightness + (max - min) / max. If no light is closer than the maximum,
	// DAT_0050377c is left untouched (the scene stays at its script value).
	if (_lightSources.empty() || _brightness >= 0.999f)
		return _brightness;

	const int kMaxDistance = 1000;
	const float kLightYScale = 3.0f;
	int minDistance = kMaxDistance;

	for (Common::Array<Common::Point>::const_iterator i = _lightSources.begin(); i != _lightSources.end(); ++i) {
		const float dx = (float)(i->x - _scrollX);
		const float dy = (float)i->y * kLightYScale;
		const int distance = (int)sqrtf(dx * dx + dy * dy);
		if (distance < minDistance)
			minDistance = distance;
	}

	if (minDistance >= kMaxDistance)
		return _brightness;

	const float brightness = _brightness + (float)(kMaxDistance - minDistance) / kMaxDistance;
	return CLIP<float>(brightness, 0.0f, 1.0f);
}

Scene::~Scene() {
	if (_vm->getJack()) {
		_vm->getJack()->setInsertion(nullptr);
	}
	deleteAll(_insertions);
	deleteAll(_areas);
	deleteAll(_persons);
	deleteAll(_faces);
	deleteAll(_dialogs);
	deleteAll(_elements);

	if (_background != nullptr) {
		_background->free();
	}
	delete _background;

	delete _pakEx;
	delete _pak;
}

bool Scene::loadCcg() {
	Common::File *ccg = loadFile(_id + ".CCG");
	if (ccg == nullptr)
		return false;
	TextParser parser = TextParser(ccg);

	while (!parser.eof()) {
		Common::String section = parser.readString();
		if (section.firstChar() != '[')
			continue;
		deleteFirstLast(section);

		if (section == "GRAFIKI") {
			// graphics
			Common::String bg = parser.readString();

			if (bg.lastChar() == '+') {
				bg.deleteLastChar();
				_scrollX = parser.readInt();
			}

			Common::File *bgFile = loadFile(bg);
			if (bgFile == nullptr)
				return false;
			_background = _vm->getGraphicsManager()->loadRawBitmap(bgFile);

			while (!parser.eof()) {
				Common::String id = parser.readString();
				if (id.empty() || id.firstChar() == '[') {
					parser.rewind();
					break;
				}

				Element *element = new Element(id);
				element->setWindow(addWindow());
				if (!element->load(parser, this)) {
					delete element;
					return false;
				}
				_elements[id] = element;
			}
		} else if (section == "PERSPEKTYWA") {
			// perspective
			parser.readInt();
			_perspYMin = parser.readInt();
			_perspYMax = parser.readInt();
			_scalePersp = parser.readFloat();
			_vm->getJack()->setPerspective(_perspYMin, _perspYMax, _scalePersp);
		} else if (section == "OBSZAR_CHODU") {
			// walk areas
			int n = parser.readInt();
			for (int j = 0; j < n; j++) {
				Triangle area;
				for (int i = 0; i < area.kPoints; i++) {
					area.p[i].x = parser.readInt();
					area.p[i].y = parser.readInt();
				}
				_walkRegions.push_back(area);
			}
		} else if (section == "KOLOR_LITER") {
			// text color
			for (int i = 0; i < ARRAYSIZE(_textColors); i++) {
				_textColors[i].border = parser.readInt();
				_textColors[i].fill = parser.readInt();
			}
		} else if (section == "SWIATLO") {
			// light
			while (!parser.eof()) {
				Common::String id = parser.readString();
				if (id.empty() || id.firstChar() == '[') {
					parser.rewind();
					break;
				}

				Common::Point light(parser.readInt(), parser.readInt());
				_lightSources.push_back(light);
			}
		} else if (section == "ELEMENTY") {
			// items
			while (!parser.eof()) {
				Common::String id = parser.readString();
				if (id.empty() || id.firstChar() == '[') {
					parser.rewind();
					break;
				}

				Element *element = new Element(id);
				element->setWindow(addWindow());
				if (!element->load(parser, this)) {
					delete element;
					return false;
				}
				_elements[id] = element;
			}
		} else {
			break;
		}
	}

	return true;
}

bool Scene::loadGlobalCcg() {
	Common::File *ccg = loadFile("GLOBAL.CCG", true);
	if (ccg == nullptr)
		return true;

	TextParser parser = TextParser(ccg);
	while (!parser.eof()) {
		Common::String section = parser.readString();
		if (section.firstChar() != '[')
			continue;
		deleteFirstLast(section);

		if (section == "ELEMENTY") {
			while (!parser.eof()) {
				Common::String id = parser.readString();
				if (id.empty() || id.firstChar() == '[') {
					parser.rewind();
					break;
				}

				Element *element = new Element(id);
				element->setWindow(addWindow());
				if (!element->load(parser, this)) {
					delete element;
					return false;
				}
				// Scene-specific elements take precedence over the global
				// element table.
				if (_elements.getValOrDefault(id, nullptr) != nullptr)
					delete element;
				else
					_elements[id] = element;
			}
		} else {
			break;
		}
	}
	return true;
}

bool Scene::loadGlobalIcs() {
	Common::File *ics = loadFile("GLOBAL.ICS", true);
	if (ics == nullptr)
		return true;

	TextParser parser = TextParser(ics);
	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Insertion *insertion = new Insertion(id);
		if (!insertion->load(parser, this)) {
			delete insertion;
			return false;
		}
		_insertions[id] = insertion;
	}
	return true;
}

bool Scene::loadGlobalMcc() {
	Common::File *mcc = loadFile("GLOBAL.MCC", true);
	if (mcc == nullptr)
		return true;

	TextParser parser = TextParser(mcc);
	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Macro *macro = new Macro(id);
		macro->load(parser);
		_macros[id] = macro;
	}
	return true;
}

bool Scene::loadDcn() {
	Common::File *dcn = loadFile(_id + ".DCN", true);
	if (dcn == nullptr)
		return true;
	TextParser parser = TextParser(dcn);

	while (!parser.eof()) {
		Common::String type = parser.readString();
		if (type.empty())
			break;
		bool multiple;
		if (type == "Q" || type == "R") {
			multiple = true;
		} else {
			multiple = false;
			parser.rewind();
		}

		int id = parser.readInt();

		Dialog *dialog = new Dialog(id);
		dialog->load(parser, multiple);
		_dialogs[id] = dialog;
	}

	return true;
}

bool Scene::loadFcc() {
	// Original DAT_008fbab4. The first two entries are the no-face defaults;
	// the following entries are selected by the loaded face index.
	static const uint16 kFaceTextColors[] = {
		0xffff, 0xffff, 0xae1c, 0xfc88, 0x9f71, 0xfc88,
		0xae1c, 0x9f71, 0xfc88, 0xae1c, 0x9f71, 0xfc88,
		0xae1c, 0x9f71, 0xfc88, 0xae1c
	};

	Common::File *fcc = loadFile(_id + ".FCC", true);
	if (fcc != nullptr) {
		TextParser parser = TextParser(fcc);
		int faceIndex = 0;

		while (!parser.eof()) {
			Common::String id = parser.readString();
			if (id.empty())
				break;
			deleteFirstLast(id);
			Face *face = new Face(id);
			if (!face->loadFromFcc(parser, this)) {
				delete face;
				return false;
			}
			const int colorIndex = faceIndex + 2;
			if (colorIndex < ARRAYSIZE(kFaceTextColors))
				face->setTextColor(kFaceTextColors[colorIndex]);
			_faces[id] = face;
			faceIndex++;
		}
	}

	// JACK is not listed in scene FCC files; the original creates these two
	// portraits from RESOURCE.PAK (hard-coded face setup in the EXE).
	return loadGlobalFaces();
}

bool Scene::loadGlobalFaces() {
	static const char * const kJackEyes[] = { "OCJA1.PBM", "OCJA2.PBM", "OCJA3.PBM" };
	static const char * const kJackMouths[] = { "USJA1.PBM", "USJA2.PBM", "USJA3.PBM", "USJA4.PBM", "USJA5.PBM" };
	static const char * const kJackArmyEyes[] = { "OJAW1.PBM", "OJAW2.PBM", "OJAW3.PBM" };
	static const char * const kJackArmyMouths[] = { "UJAW1.PBM", "UJAW2.PBM", "UJAW3.PBM", "UJAW4.PBM", "UJAW5.PBM" };

	Face *jack = new Face("JACK");
	if (!jack->loadGlobal(this, "FACEJ.PBM", kJackEyes, kJackMouths,
			Common::Point(0x22, 0x30), Common::Point(0x23, 0x48))) {
		delete jack;
	} else {
		jack->setTextColor(0xffff);
		_faces["JACK"] = jack;
	}

	Face *jackArmy = new Face("JACKWOJ");
	if (!jackArmy->loadGlobal(this, "FACEJAW.PBM", kJackArmyEyes, kJackArmyMouths,
			Common::Point(0x25, 0x2d), Common::Point(0x23, 0x47))) {
		delete jackArmy;
	} else {
		jackArmy->setTextColor(0xffff);
		_faces["JACKWOJ"] = jackArmy;
	}

	return true;
}

bool Scene::loadPcs() {
	Common::File *pcs = loadFile(_id + ".PCS", true);
	if (pcs == nullptr)
		return true;
	TextParser parser = TextParser(pcs);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Person *person = new Person(id);
		person->setWindow(addWindow());
		if (!person->load(parser, this)) {
			delete person;
			return false;
		}
		_persons[id] = person;
	}

	return true;
}

bool Scene::loadAce() {
	Common::File *ace = loadFile(_id + ".ACE", true);
	if (ace == nullptr)
		return true;
	TextParser parser = TextParser(ace);

	int n = parser.readInt();
	for (int i = 0; i < n; i++) {
		Common::String id = parser.readString();
		deleteFirstLast(id);

		Area *area = new Area(id);
		area->load(parser);
		_areas[id] = area;
	}

	return true;
}

bool Scene::loadAci() {
	Common::File *aci = loadFile(_id + ".ACI", true);
	if (aci == nullptr)
		return true;
	TextParser parser = TextParser(aci);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Animation *anim = new Animation(id);
		if (!anim->load(parser, this)) {
			delete anim;
			return false;
		}
	}

	return true;
}

bool Scene::loadIcs() {
	Common::File *ics = loadFile(_id + ".ICS", true);
	if (ics == nullptr)
		return true;
	TextParser parser = TextParser(ics);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Insertion *insertion = new Insertion(id);
		if (!insertion->load(parser, this)) {
			delete insertion;
			return false;
		}
		_insertions[id] = insertion;
	}

	return true;
}

bool Scene::loadFcm() {
	Common::File *fcm = loadFile(_id + ".FCM", true);
	if (fcm == nullptr)
		return true;
	TextParser parser = TextParser(fcm);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Film *film = new Film(id);
		if (!film->load(parser, this)) {
			delete film;
			return false;
		}
		_films[id] = film;
	}

	return true;
}

bool Scene::loadMcc() {
	Common::File *mcc = loadFile(_id + ".MCC", false);
	if (mcc == nullptr)
		return false;
	TextParser parser = TextParser(mcc);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Macro *macro = new Macro(id);
		macro->load(parser);
		_macros[id] = macro;
	}

	return true;
}

Window *Scene::addWindow() {
	Window *window = new Window(Common::Rect(_background->w, _background->h), _windows.size());
	_windows.push_back(window);
	return window;
}

void Scene::activateMacro(const Common::String &id) {
	Common::HashMap<Common::String, Macro*>::const_iterator i = _macros.find(id);
	if (i != _macros.end()) {
		i->_value->setActive(true);
	}
}

GraphicsManager *Scene::getGraphicsManager() const {
	return _vm->getGraphicsManager();
}

Person *Scene::getPerson(const Common::String &id) {
	if (id == "JACK")
		return _vm->getJack();
	return _persons.getValOrDefault(id, nullptr);
}

void Scene::showFace(const Common::String &id, char side) {
	Face *face = getFace(id);
	if (face == nullptr) {
		warning("Scene: Face %s not found", id.c_str());
		return;
	}

	if (side == 'L')
		_faceLeft = face;
	else if (side == 'R')
		_faceRight = face;
	face->startTalking(0);
}

void Scene::hideFace(char side) {
	if (side == 'L')
		_faceLeft = nullptr;
	else if (side == 'R')
		_faceRight = nullptr;
}

bool Scene::playFilm(const Common::String &id, const Common::Point &pos, int mode) {
	Film *film = getFilm(id);
	if (film == nullptr) {
		warning("Scene: Film %s not found", id.c_str());
		return false;
	}
	if (_activeFilm != nullptr)
		_activeFilm->stop();
	_activeFilm = film;
	film->play(pos, mode, _vm->getTotalPlayTime());
	return true;
}

bool Scene::isFilmActive() const {
	return _activeFilm != nullptr && _activeFilm->isPlaying();
}

void Scene::showDialog(Dialog *dialog, const Common::String &speaker) {
	_activeDialog = dialog;
	_dialogSpeaker = speaker;
	_dialogPressedOption = -1;
	_dialogSelectTime = 0;
	if (dialog != nullptr)
		dialog->setAnswer(-1);
}

void Scene::showTalkPhrase(const Common::String &text, int width, const Common::String &speaker) {
	Common::Point pos;
	Graphics::TextAlign align = Graphics::kTextAlignCenter;
	bool bottom = false;
	char faceSide = 0;
	uint16 faceFill = 0;

	if (speaker == "LEFT") {
		pos = Common::Point(0, 140);
		faceSide = 'L';
		faceFill = getFaceTextColor('L');
	} else if (speaker == "RIGHT") {
		pos = Common::Point(640 - width, 140);
		faceSide = 'R';
		faceFill = getFaceTextColor('R');
	} else if (speaker == "POS") {
		pos = Common::Point((640 - width) / 2, 140);
	} else {
		Person *person = getPerson(speaker);
		if (person != nullptr) {
			const Common::Rect bounds = person->getDrawRect();
			if (bounds.width() > 0 && bounds.height() > 0) {
				pos = Common::Point((bounds.left + bounds.right) / 2, bounds.top - 10);
				bottom = true;
			} else {
				pos = Common::Point((int)person->getPosition().x, (int)person->getPosition().y - 100);
				bottom = true;
			}
		} else {
			pos = Common::Point((640 - width) / 2, 140);
		}
	}

	setTalkText(text, 2, width, pos, align, bottom, faceSide, faceFill);
	setTalkTimer(text.size());
}

uint16 Scene::getFaceTextColor(char side) const {
	const Face *face = (side == 'L') ? _faceLeft : _faceRight;
	return face != nullptr ? face->getTextColor() : 0;
}

void Scene::setTalkText(const Common::String &text, int color, int width, const Common::Point &pos, Graphics::TextAlign align, bool bottom, char faceSide, uint16 faceFill) {
	_talkText = text;
	_talkColor = CLIP<int>(color, 0, ARRAYSIZE(_textColors) - 1);
	_talkFaceFill = faceFill;
	const uint32 talkLength = text.size();
	// Only the speaking portrait moves its mouth. Reset the other portrait so
	// an earlier TALK cannot leave it animating in parallel.
	if (_faceLeft != nullptr)
		_faceLeft->startTalking(faceSide == 'L' ? talkLength : 0);
	if (_faceRight != nullptr)
		_faceRight->startTalking(faceSide == 'R' ? talkLength : 0);
	_talkWidth = width;
	_talkPos = pos;
	_talkAlign = align;
	_talkBottom = bottom;
	_talkVisible = true;
}

void Scene::setTalkTimer(uint32 textLength) {
	// TALK case 0x0B: DAT_008b07f8 = strlen(text) * 3 + 200.
	// The original decrements it once per update frame; use the original
	// 120 Hz update rate while keeping the timer in milliseconds.
	const uint32 frames = textLength * 3 + 200;
	_talkEndTime = _vm->getTotalPlayTime() + frames * 1000 / kGameTickRate;
}

bool Scene::isTalkTimerActive() const {
	return _talkEndTime != 0 && _vm->getTotalPlayTime() < _talkEndTime;
}

void Scene::drawUI() {
	const int kScreenWidth = 640;
	const int kScreenHeight = 480;
	const int kFaceSize = 132;
	const int kFaceY = 2;
	const uint32 time = _vm->getTotalPlayTime();
	GraphicsManager *graphics = _vm->getGraphicsManager();

	graphics->clearUI();
	graphics->beginUI();

	if (_faceLeft != nullptr) {
		graphics->drawBevelRect(Common::Rect(Common::Point(2, kFaceY), kFaceSize, kFaceSize), 0.5f, 2);
		_faceLeft->draw(graphics, Common::Point(2 + 2, kFaceY + 2), time);
	}
	if (_faceRight != nullptr) {
		const int faceX = kScreenWidth - kFaceSize - 2;
		graphics->drawBevelRect(Common::Rect(Common::Point(faceX, kFaceY), kFaceSize, kFaceSize), 0.5f, 2);
		_faceRight->draw(graphics, Common::Point(faceX + 2, kFaceY + 2), time);
	}

	if (_talkVisible && !_talkText.empty()) {
		const int width = (_talkWidth > 0) ? _talkWidth : 300;
		TextColor color = _textColors[_talkColor];
		if (_talkFaceFill != 0)
			color.fill = _talkFaceFill;

		if (_talkBottom)
			graphics->drawTextBottom(_talkText, _talkPos.x, _talkPos.y, width, color, _talkAlign);
		else
			graphics->drawTextWrapped(_talkText, _talkPos, width, color, _talkAlign);
	}

	if (_activeDialog != nullptr) {
		const Common::Array<int> order = getDialogOptionOrder();
		int y = kScreenHeight - 10 - (int)order.size() * 24;
		for (uint i = 0; i < order.size(); i++) {
			const DialogOption &option = _activeDialog->getOption(order[i]);
			TextColor color = _textColors[0];
			if (order[i] == _dialogPressedOption)
				color.fill = 0xffff;
			graphics->drawText(option.text, Common::Point(6, y), kScreenWidth - 12, color, Graphics::kTextAlignLeft);
			y += 24;
		}
	}

	graphics->endUI();
}

Common::Array<int> Scene::getDialogOptionOrder() const {
	Common::Array<int> order;
	Common::Array<int> widths;

	if (_activeDialog == nullptr)
		return order;

	Graphics::Font *font = _vm->getResourceManager()->getFont();
	for (int i = 0; i < _activeDialog->getOptionCount(); i++) {
		const DialogOption &option = _activeDialog->getOption(i);
		if (!option.enabled)
			continue;

		// The original sorts option windows by their text width (stable for
		// equal widths) before placing them on screen.
		const int width = font->getStringWidth(option.text);
		int pos = (int)order.size();
		order.push_back(i);
		widths.push_back(width);
		while (pos > 0 && widths[pos - 1] > widths[pos]) {
			SWAP(order[pos - 1], order[pos]);
			SWAP(widths[pos - 1], widths[pos]);
			pos--;
		}
	}

	return order;
}

Common::File *Scene::loadFile(const Common::String &filename, bool optional) {
	Common::File *file = nullptr;
	if (_pak->hasFile(Common::Path(filename))) {
		file = _vm->getResourceManager()->loadPakFile(*_pak, filename, optional);
	} else if (_pakEx != nullptr && _pakEx->hasFile(Common::Path(filename))) {
		file = _vm->getResourceManager()->loadPakFile(*_pakEx, filename, optional);
	} else {
		// Scene archives may reference global graphics/audio from RESOURCE.PAK
		// or GLOBAL.PAK (for example the JACK portrait).
		file = _vm->getResourceManager()->loadResourceFile(filename, true);
		if (file == nullptr)
			file = _vm->getResourceManager()->loadGlobalFile(filename, true);
		if (file == nullptr && !optional)
			warning("ResourceManager: File not found in PAK: %s", filename.c_str());
	}
	return file;
}

void Scene::playEffect(const Common::String &sound, int left, int right) {
	const int total = CLIP<int>(left + right, 0, 128);
	const int volume = CLIP<int>(total * Audio::Mixer::kMaxChannelVolume / 128, 0, Audio::Mixer::kMaxChannelVolume);
	const int balance = (total > 0) ? CLIP<int>((right - left) * 127 / total, -127, 127) : 0;

	Common::File *file = loadFile(_vm->getSoundManager()->getSfx(sound));
	if (file != nullptr)
		_vm->getSoundManager()->playFile(file, Audio::Mixer::kSFXSoundType, false, volume, balance);
}

void Scene::stopEffectChannel(int channel) {
	if (channel <= 0 || channel >= kEffectChannelCount)
		return;

	EffectChannel &effect = _effectChannels[channel];
	if (!effect.sound.empty()) {
		Common::HashMap<Common::String, int>::iterator i = _effectChannelsBySound.find(effect.sound);
		if (i != _effectChannelsBySound.end() && i->_value == channel)
			_effectChannelsBySound.erase(effect.sound);
	}

	if (_vm->_mixer->isSoundHandleActive(effect.handle))
		_vm->_mixer->stopHandle(effect.handle);

	effect.sound.clear();
	effect.volume = 0;
}

void Scene::startEffect(const Common::String &sound, int channel, int volume) {
	channel = CLIP<int>(channel, 1, kEffectChannelCount - 1);
	stopEffectChannel(channel);

	if (volume <= 0)
		return;

	Common::File *file = loadFile(_vm->getSoundManager()->getSfx(sound));
	if (file == nullptr)
		return;

	const int channelVolume = CLIP<int>(volume, 0, 64) * Audio::Mixer::kMaxChannelVolume / 64;
	EffectChannel &effect = _effectChannels[channel];
	effect.handle = _vm->getSoundManager()->playFile(file, Audio::Mixer::kSFXSoundType, false, channelVolume);
	if (!_vm->_mixer->isSoundHandleActive(effect.handle))
		return;

	effect.sound = sound;
	effect.volume = volume;
	_effectChannelsBySound[sound] = channel;
}

void Scene::playSoundEffect(const Common::String &sound, int channel, int volume) {
	if (channel == 0) {
		startEffect(sound, 1, volume);
		startEffect(sound, 2, volume);
	} else {
		// Keep 11..20 as separate logical slots. The original normalizes them
		// into 1..10 but reserves those slots in its four-channel mixer pool;
		// without that reservation, normalizing would make volume changes on
		// one sound affect another.
		startEffect(sound, channel, volume);
	}
}

void Scene::setEffectVolume(const Common::String &sound, int volume) {
	Common::HashMap<Common::String, int>::const_iterator i = _effectChannelsBySound.find(sound);
	if (i == _effectChannelsBySound.end())
		return;

	const int channel = i->_value;
	if (channel <= 0 || channel >= kEffectChannelCount)
		return;

	EffectChannel &effect = _effectChannels[channel];
	if (!_vm->_mixer->isSoundHandleActive(effect.handle))
		return;

	if (volume <= 0) {
		stopEffectChannel(channel);
		return;
	}

	effect.volume = CLIP<int>(volume, 0, 64);
	const int channelVolume = effect.volume * Audio::Mixer::kMaxChannelVolume / 64;
	_vm->_mixer->setChannelVolume(effect.handle, channelVolume);
}

void Scene::stopEffect(const Common::String &sound) {
	Common::HashMap<Common::String, int>::const_iterator i = _effectChannelsBySound.find(sound);
	if (i != _effectChannelsBySound.end())
		stopEffectChannel(i->_value);
}

bool Scene::isEffectPlaying(const Common::String &sound) {
	Common::HashMap<Common::String, int>::const_iterator i = _effectChannelsBySound.find(sound);
	if (i == _effectChannelsBySound.end())
		return false;

	const int channel = i->_value;
	if (channel <= 0 || channel >= kEffectChannelCount)
		return false;

	const EffectChannel &effect = _effectChannels[channel];
	return effect.sound == sound && _vm->_mixer->isSoundHandleActive(effect.handle);
}

Graphics::Surface *Scene::loadSurface(const Common::String &filename, int bpp) {
	Common::File *file = loadFile(filename);
	if (file == nullptr || file->size() <= 1)
		return nullptr;

	if (bpp == 16) {
		return _vm->getGraphicsManager()->loadRawBitmap(file);
	} else if (bpp == 8) {
		return _vm->getGraphicsManager()->loadPaletteBitmap(file);
	} else {
		warning("GraphicsManager: Unknown bpp '%d'", bpp);
		return nullptr;
	}
}

void Scene::moveWindowOver(Window *w1, Window *w2) {
	uint32 order1 = w1->getOrder();
	uint32 order2 = w2->getOrder();
	if (order1 >= order2)
		return;

	// Shift all windows back one (between w1 and w2)
	for (uint32 i = order1; i < order2; i++) {
		_windows[i] = _windows[i + 1];
		_windows[i]->setOrder(i);
	}
	// Place w1 at w2 position
	_windows[order2] = w1;
	w1->setOrder(order2);
}

void Scene::moveWindowUnder(Window *w1, Window *w2) {
	uint32 order1 = w1->getOrder();
	uint32 order2 = w2->getOrder();
	if (order1 < order2)
		return;

	// Shift all windows forward one (between w1 and w2)
	for (uint32 i = order1; i > order2; i--) {
		_windows[i] = _windows[i - 1];
		_windows[i]->setOrder(i);
	}
	// Place w1 at w2 position
	_windows[order2] = w1;
	w1->setOrder(order2);
}

void Scene::zSort(Person *person) {
	for (Common::HashMap<Common::String, Person *>::const_iterator i = _persons.begin(); i != _persons.end(); ++i) {
		Person *p = i->_value;
		if (p == person)
			continue;
		if (p->isUnder(person->getPosition()) && p->getWindow()->isOver(person->getWindow())) {
			moveWindowUnder(p->getWindow(), person->getWindow());
		} else if (p->isOver(person->getPosition()) && p->getWindow()->isUnder(person->getWindow())) {
			moveWindowOver(p->getWindow(), person->getWindow());
		}
	}
	for (Common::HashMap<Common::String, Element *>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
		Element *element = i->_value;
		if (element->isUnder(person->getPosition()) && element->getWindow()->isOver(person->getWindow())) {
			moveWindowUnder(element->getWindow(), person->getWindow());
		} else if (element->isOver(person->getPosition()) && element->getWindow()->isUnder(person->getWindow())) {
			moveWindowOver(element->getWindow(), person->getWindow());
		}
	}
}

bool Scene::initialize() {
	Common::String actionExt = ".PHK";
	Common::String dataExt = ".PH2";
	if (_vm->isVersionSP()) {
		actionExt = ".PAK";
		dataExt = ".PA2";
	}
	_pak = _vm->getResourceManager()->loadPakArchive(_id + actionExt);
	if (Common::File::exists(Common::Path(_id + dataExt)))
		_pakEx = _vm->getResourceManager()->loadPakArchive(_id + dataExt);

	if (_pak == nullptr)
		return false;

	if (!loadCcg() ||
		!loadGlobalCcg() ||
		!loadDcn() ||
		!loadFcc() ||
		!loadPcs() ||
		!loadAce() ||
		!loadAci() ||
		!loadGlobalIcs() ||
		!loadIcs() ||
		!loadFcm() ||
		!loadGlobalMcc() ||
		!loadMcc())
		return false;

	_vm->getJack()->setWindow(addWindow());

	uint32 time = _vm->getTotalPlayTime();
	Macro *preMacro = _macros["PRE"];
	preMacro->setActive(true);
	while (preMacro->isActive())
		preMacro->execute(_vm->getScriptInterpreter(), time);
	_macros["INIT"]->setActive(true);

	return true;
}

bool Scene::run() {
	uint32 time = _vm->getTotalPlayTime();

	// Run commands
	bool locked = false;
	for (Common::HashMap<Common::String, Macro*>::const_iterator i = _macros.begin(); i != _macros.end(); ++i) {
		Macro *macro = i->_value;
		macro->execute(_vm->getScriptInterpreter(), time);
		if (!locked && macro->isActive() && macro->isLocked())
			locked = true;
	}
	_vm->getMouse()->setVisible(_activeDialog != nullptr || !locked);

	// Handle player input
	if (_vm->getJack()) {
		_vm->getJack()->update(time, this);

		if (_activeFilm != nullptr && _vm->getMouse()->getLeftButton() == kButtonReleased) {
			_activeFilm->stop();
			_activeFilm = nullptr;
		} else if (_activeDialog == nullptr && _talkVisible && _talkDialog != nullptr &&
				_vm->getMouse()->getLeftButton() == kButtonReleased) {
			// The original lets a click cut off the current subtitle/voice,
			// including TALK commands with the '+' (non-waiting) flag.
			_talkDialog->skip(_vm);
			clearTalkText();
		} else if (_activeDialog != nullptr) {
			const Common::Point mousePos = _vm->getMouse()->getPosition();
			const ButtonState button = _vm->getMouse()->getLeftButton();
			const Common::Array<int> order = getDialogOptionOrder();

			int hoveredOption = -1;
			int y = 480 - 10 - (int)order.size() * 24;
			for (uint i = 0; i < order.size(); i++) {
				if (mousePos.y >= y && mousePos.y < y + 24)
					hoveredOption = order[i];
				y += 24;
			}

			if (button == kButtonPressed && hoveredOption >= 0) {
				// In the original the selected option turns white while the
				// left button is held down (FUN_0040c4f0 / FUN_0040bdc0).
				_dialogPressedOption = hoveredOption;
				_dialogSelectTime = 0;
			} else if (button == kButtonReleased) {
				if (hoveredOption >= 0) {
					_dialogPressedOption = hoveredOption;
					if (_dialogSelectTime == 0)
						_dialogSelectTime = time;
				} else {
					_dialogPressedOption = -1;
					_dialogSelectTime = 0;
				}
			}

			// The original waits 200 ms after the mouse release before it
			// removes the option windows and accepts the answer.
			if (_dialogPressedOption >= 0 && _dialogSelectTime != 0 &&
					time - _dialogSelectTime >= 200) {
				const int option = _dialogPressedOption;
				Dialog *dialog = _activeDialog;
				const DialogOption &selected = dialog->getOption(option);
				const int width = selected.width > 0 ? selected.width : 300;

				// The selected answer is spoken by the DIALOG speaker and must
				// still be displayed as a TALK phrase while its voice plays.
				showTalkPhrase(selected.text, width, _dialogSpeaker);
				setTalkDialog(dialog);

				dialog->setAnswer(option);
				dialog->talkOption(_vm, option);
				_activeDialog = nullptr;
				_dialogPressedOption = -1;
				_dialogSelectTime = 0;
			}
		} else if (!locked) {
			if (_vm->getMouse()->getLeftButton() == kButtonReleased) {
				bool clicked = false;
				Common::Point mousePos = _vm->getMouse()->getPosition();

				// Check if mouse is over an element
				for (Common::HashMap<Common::String, Element *>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
					if (i->_value->contains(mousePos)) {
						clicked = true;
						activateMacro(_vm->getMouse()->getCursorMacroName(i->_value->getId()));
						break;
					}
				}

				// Check if the mouse is over an area
				for (Common::HashMap<Common::String, Area *>::const_iterator i = _areas.begin(); i != _areas.end(); ++i) {
					if (i->_value->contains(mousePos)) {
						clicked = true;
						activateMacro(_vm->getMouse()->getCursorMacroName(i->_value->getId()));
						break;
					}
				}

				// Check if mouse is over a walk region
				if (!clicked && _vm->getMouse()->getCursor() == kCursorPointer) {
					for (Common::Array<Triangle>::const_iterator i = _walkRegions.begin(); i != _walkRegions.end(); ++i) {
						if (i->contains(mousePos)) {
							_vm->getJack()->walkTo(_vm->getMouse()->getPosition(), time);
							break;
						}
					}
				}
			}
		}
	}

	// Update scene elements
	for (Common::HashMap<Common::String, Element*>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
		i->_value->update(time);
	}
	for (Common::HashMap<Common::String, Person*>::const_iterator i = _persons.begin(); i != _persons.end(); ++i) {
		i->_value->update(time, this);
	}

	if (_activeFilm != nullptr) {
		_activeFilm->update(time);
		if (!_activeFilm->isPlaying())
			_activeFilm = nullptr;
	}

	// TALK text uses the original per-character lifetime timer, independently
	// of whether the macro waits. When it expires, stop the voice as well.
	if (_talkVisible) {
		if (_talkEndTime != 0 && time >= _talkEndTime) {
			if (_talkDialog != nullptr)
				_talkDialog->skip(_vm);
			clearTalkText();
		} else if (_talkEndTime == 0 && _talkDialog != nullptr && !_talkDialog->isTalking(_vm)) {
			clearTalkText();
		}
	}

	// Draw scene windows. Everything above this point belongs to the scene
	// and is dimmed by BRIGHTNESS; overlays drawn below are not.
	GraphicsManager *graphics = _vm->getGraphicsManager();
	graphics->draw(*_background);
	for (Common::Array<Window*>::const_iterator i = _windows.begin(); i != _windows.end(); ++i) {
		(*i)->drawTo(graphics);
	}
	graphics->applyBrightness(getEffectiveBrightness());

	// Overlays (films, faces, subtitles) must stay unaffected by BRIGHTNESS.
	if (_activeFilm != nullptr)
		_activeFilm->draw(graphics);

	drawUI();

	return true;
}

} // End of namespace Orlando
