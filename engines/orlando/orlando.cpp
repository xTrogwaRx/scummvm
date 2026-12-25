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

#include "common/archive.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/file.h"
#include "common/error.h"
#include "common/events.h"
#include "common/system.h"
#include "common/stream.h"
#include "common/translation.h"
#include "common/util.h"
#include "graphics/framelimiter.h"
#include "graphics/surface.h"
#include "gui/message.h"

#include "orlando/orlando.h"
#include "orlando/debugger.h"
#include "orlando/graphics.h"
#include "orlando/resource.h"
#include "orlando/sound.h"
#include "orlando/interp.h"
#include "orlando/mouse.h"
#include "orlando/inventory.h"
#include "orlando/main_menu.h"
#include "orlando/scene.h"
#include "orlando/text_parser.h"
#include "orlando/jack.h"

namespace Orlando {

namespace {

// Our savestate format (ScummVM appends its own extended metadata header).
static const uint32 kSaveMagic = 0x534C524F; // "ORLS" in little-endian order
static const uint32 kSaveVersion = 1;
static const int kQuickSaveSlot = 0;

bool writeSaveString(Common::WriteStream *out, const Common::String &value) {
	if (value.size() > 0xFFFF)
		return false;
	out->writeUint16LE((uint16)value.size());
	if (!value.empty())
		out->write(value.c_str(), value.size());
	return !out->err();
}

bool readSaveString(Common::SeekableReadStream *in, Common::String &value, uint16 maxLength = 4096) {
	const uint16 length = in->readUint16LE();
	if (in->err() || length > maxLength)
		return false;
	value.clear();
	if (length == 0)
		return true;
	char *buffer = new char[length];
	if (in->read(buffer, length) != length) {
		delete[] buffer;
		return false;
	}
	value = Common::String(buffer, length);
	delete[] buffer;
	return true;
}

bool writeSaveSurface(Common::WriteStream *out, const Graphics::Surface *surface) {
	out->writeByte(surface != nullptr ? 1 : 0);
	if (surface == nullptr)
		return !out->err();
	if (surface->w <= 0 || surface->h <= 0 || surface->w > 1024 || surface->h > 1024)
		return false;
	out->writeUint16LE((uint16)surface->w);
	out->writeUint16LE((uint16)surface->h);
	const uint32 rowBytes = (uint32)surface->w * 2;
	for (int y = 0; y < surface->h; y++) {
		if (out->write(surface->getBasePtr(0, y), rowBytes) != rowBytes)
			return false;
	}
	return !out->err();
}

bool readSaveSurface(Common::SeekableReadStream *in, Graphics::Surface *&surface) {
	surface = nullptr;
	const byte present = in->readByte();
	if (in->err())
		return false;
	if (!present)
		return true;
	const uint16 width = in->readUint16LE();
	const uint16 height = in->readUint16LE();
	if (in->err() || width == 0 || height == 0 || width > 1024 || height > 1024)
		return false;
	Graphics::Surface *result = new Graphics::Surface();
	result->create(width, height, GraphicsManager::kScreenFormat);
	const uint32 rowBytes = (uint32)width * 2;
	for (int y = 0; y < height; y++) {
		if (in->read(result->getBasePtr(0, y), rowBytes) != rowBytes) {
			result->free();
			delete result;
			return false;
		}
	}
	surface = result;
	return true;
}

} // End of anonymous namespace

OrlandoEngine::OrlandoEngine(OSystem *syst, const ADGameDescription *gameDesc) : Engine(syst),
	_graphics(new GraphicsManager(this)), _resources(new ResourceManager(this)), _sound(new SoundManager(this)), _interp(new ScriptInterpreter(this)),
	_mouse(new Mouse(this)), _inventory(new Inventory(this)), _scene(nullptr), _newScene(nullptr), _jack(nullptr), _blinkFrameCounter(0), _randState(syst->getMillis()),
	_actionPressed(0), _actionHeld(0), _gameDescription(gameDesc) {

	// Search in subfolders
	const Common::FSNode gameDataDir(Common::Path(ConfMan.get("path")));
	SearchMan.addSubDirectoryMatching(gameDataDir, "ACTION");
	SearchMan.addSubDirectoryMatching(gameDataDir, "DATA");
	SearchMan.addSubDirectoryMatching(gameDataDir, "MUSIC");
	SearchMan.addSubDirectoryMatching(gameDataDir, "MOVIES");
	SearchMan.addSubDirectoryMatching(gameDataDir, "RESOURCE");
}

uint32 OrlandoEngine::getRandom15() {
	_randState = _randState * 0x343fdU + 0x269ec3U;
	return (_randState >> 16) & 0x7fffU;
}

int OrlandoEngine::getWalkSpeed() const {
	int walkSpeed = ConfMan.hasKey("orlando_walk_speed") ? ConfMan.getInt("orlando_walk_speed") : 1;
	return CLIP(walkSpeed, 0, 6);
}

bool OrlandoEngine::consumeAction(OrlandoAction action) {
	const uint32 bit = actionBit(action);
	if ((_actionPressed & bit) == 0)
		return false;
	_actionPressed &= ~bit;
	return true;
}

void OrlandoEngine::handleActionStart(OrlandoAction action) {
	_actionPressed |= actionBit(action);
	_actionHeld |= actionBit(action);

	if (action == OrlandoAction::Skip)
		_mouse->setEscapePressed();
}

void OrlandoEngine::handleActionEnd(OrlandoAction action) {
	_actionHeld &= ~actionBit(action);
}

OrlandoEngine::~OrlandoEngine() {
	delete _jack;
	delete _newScene;
	delete _scene;
	delete _inventory;
	delete _mouse;
	delete _interp;
	delete _sound;
	delete _resources;
	delete _graphics;
}

void OrlandoEngine::debugScenes() {
	// Debug load every scene
	Common::FSList files;
	Common::FSNode dir(Common::Path(ConfMan.get("path")));
	if (dir.getChild("action").getChildren(files, Common::FSNode::kListFilesOnly)) {
		for (Common::FSList::iterator i = files.begin(); i != files.end(); ++i) {
			Common::String id = i->getName();
			id.erase(id.size() - 4);
			Scene scene(this, id);
			scene.initialize();
		}
	}
}

Common::Error OrlandoEngine::run() {
	if (!_graphics->setupScreen())
		return Common::kUnsupportedColorMode;

	if (!_resources->loadCommonResources())
		return Common::kNoGameDataFoundError;
	
	if (!_mouse->initialize())
		return Common::kNoGameDataFoundError;

	setDebugger(new Debugger(this));
	const int startupSaveSlot = ConfMan.getInt("save_slot");
	Common::Error startupLoadError = Common::kNoError;
	if (startupSaveSlot >= 0)
		startupLoadError = loadGameState(startupSaveSlot);
	if (startupSaveSlot < 0 || startupLoadError.getCode() != Common::kNoError)
		gotoScene(new MainMenu(this));

	Graphics::FrameLimiter frameLimiter(_system, kMainLoopRate);
	Common::Event event;
	while (!shouldQuit()) {
		frameLimiter.startFrame();
		if (_newScene != nullptr) {
			delete _scene;
			_scene = _newScene;
			_newScene = nullptr;
			// The original resets the bullet menu on scene transitions and
			// selects POCISK/POCISK2 according to the GUN script variable.
			_mouse->resetBulletMenu(getVariable("GUN") != 0);
			_mouse->resetCursorAnimationState();
			if (!_scene->initialize())
				return Common::kNoGameDataFoundError;
		}
		_mouse->reset();
		while (_system->getEventManager()->pollEvent(event)) {
			_mouse->onEvent(event);
			switch (event.type) {
			case Common::EVENT_KEYDOWN:
				// CTRL+D - open debugger
				if (event.kbd.hasFlags(Common::KBD_CTRL) && event.kbd.keycode == Common::KEYCODE_d) {
					getDebugger()->attach();
				}
				break;
			case Common::EVENT_CUSTOM_ENGINE_ACTION_START:
				handleActionStart((OrlandoAction)event.customType);
				break;
			case Common::EVENT_CUSTOM_ENGINE_ACTION_END:
				handleActionEnd((OrlandoAction)event.customType);
				break;
			default:
				break;
			}
		}

		if (consumeAction(OrlandoAction::Quit)) {
			GUI::MessageDialog dialog(_("Are you sure you want to quit?"), _("Yes"), _("No"));
			if (dialog.runModal() == GUI::kMessageOK)
				quitGame();
		}
		if (shouldQuit())
			break;

		bool loadedScene = false;
		if (consumeAction(OrlandoAction::Save)) {
			if (!canSaveGameStateCurrently())
				_system->displayMessageOnOSD(_("Saving game is currently unavailable"));
			else
				saveGameDialog();
		}
		if (consumeAction(OrlandoAction::Load)) {
			if (loadGameDialog())
				loadedScene = true;
		}
		if (consumeAction(OrlandoAction::QuickSave)) {
			if (!canSaveGameStateCurrently()) {
				_system->displayMessageOnOSD(_("Saving game is currently unavailable"));
			} else {
				Common::Error err = saveGameState(kQuickSaveSlot, _("Quicksave"));
				if (err.getCode() != Common::kNoError) {
					GUI::MessageDialog dialog(err.getTranslatedDesc());
					dialog.runModal();
				} else {
					_system->displayMessageOnOSD(_("Game saved"));
				}
			}
		}
		if (consumeAction(OrlandoAction::QuickLoad)) {
			Common::Error err = loadGameState(kQuickSaveSlot);
			if (err.getCode() == Common::kNoError) {
				loadedScene = true;
			} else {
				GUI::MessageDialog dialog(err.getTranslatedDesc());
				dialog.runModal();
			}
		}
		if (consumeAction(OrlandoAction::PauseMenu)) {
			openMainMenuDialog();
			if (_newScene != nullptr)
				loadedScene = true;
		}
		if (loadedScene || _newScene != nullptr) {
			// A loaded scene is initialized at the top of the next loop
			// iteration; do not run another frame of the old scene.
		} else if (!_scene->run()) {
			return Common::kUnknownError;
		}

		_sound->update();

		getDebugger()->onFrame();
		frameLimiter.delayBeforeSwap();
		_graphics->updateScreen();
		_actionPressed = 0;
	}

	return Common::kNoError;
}

Common::String OrlandoEngine::getHeldItemName() const {
	if (_inventory == nullptr || !_inventory->isHolding())
		return Common::String();
	return _inventory->getHeldName();
}

bool OrlandoEngine::newGame() {
	_inventory->clear();
	_mouse->setItemCursorSurface(nullptr);
	TextParser varlist = TextParser(_resources->loadResourceFile("VARIABLE.ALL"), false);
	while (!varlist.eof()) {
		Common::String id = varlist.readString();
		if (id.empty())
			break;
		_vars[id] = varlist.readInt();
	}

	// VARIABLE.ALL ships with the easy-version flag set. The original
	// overrides it for normal new games, so dialogue availability differs
	// between the two modes.
	_vars["LIGHTVER"] = ConfMan.getBool("easy") ? 1 : 0;

	_jack = new Jack(this);
	if (!_jack->initialize())
		return false;

	return true;
}

void OrlandoEngine::gotoScene(Scene *scene) {
	delete _newScene;
	_newScene = scene;
}

bool OrlandoEngine::canSaveGameStateCurrently(Common::U32String *msg) {
	// The original keeps a rolling `SAVEGAME\tempjs` snapshot only while the
	// scene's SAVEABLE flag is set (and Jack was drawn this frame); when it is
	// clear FUN_0040b330 does not store the live state. Our loader reconstructs
	// the scene from variables + inventory on every load, so allow an actual
	// save in any gameplay scene instead of rejecting it with
	// "Saving game is currently unavailable".
	if (_scene == nullptr || !_scene->getId().hasPrefix("SC") || _jack == nullptr) {
		if (msg != nullptr)
			*msg = _("Saving game is currently unavailable");
		return false;
	}
	return true;
}

bool OrlandoEngine::canLoadGameStateCurrently(Common::U32String *msg) {
	if (_scene == nullptr) {
		if (msg != nullptr)
			*msg = _("Loading game is currently unavailable");
		return false;
	}
	return true;
}

Common::Error OrlandoEngine::saveGameStream(Common::WriteStream *stream, bool isAutosave) {
	if (!canSaveGameStateCurrently())
		return Common::Error(Common::kWritingFailed, _("Saving game is currently unavailable"));

	(void)isAutosave;
	stream->writeUint32LE(kSaveMagic);
	stream->writeUint32LE(kSaveVersion);
	// Original FUN_00408560 writes the "normal ver"/"light ver" header and
	// FUN_00409090 only accepts a save matching the configured mode.
	stream->writeByte(getVariableValue("LIGHTVER") != 0 ? 1 : 0);
	if (!writeSaveString(stream, _scene->getId()))
		return Common::Error(Common::kWritingFailed);

	// Variable name/value table (original saves the variable array at
	// DAT_008a79e8; the port stores named int values to stay independent of
	// the script variable order).
	stream->writeUint32LE((uint32)_vars.size());
	for (Common::HashMap<Common::String, int>::const_iterator i = _vars.begin(); i != _vars.end(); ++i) {
		if (!writeSaveString(stream, i->_key))
			return Common::Error(Common::kWritingFailed);
		stream->writeSint32LE((int32)i->_value);
	}

	// Inventory slots plus their item bitmaps (original save stores each
	// active slot index, 14-byte name and 0xdd4 bytes of bitmap data).
	uint16 activeSlots = 0;
	for (int slot = 0; slot < Inventory::kSlotCount; slot++) {
		Common::String name;
		if (_inventory->getSlotItem(slot, name))
			activeSlots++;
	}
	stream->writeUint16LE(activeSlots);
	for (int slot = 0; slot < Inventory::kSlotCount; slot++) {
		Common::String name;
		if (!_inventory->getSlotItem(slot, name))
			continue;
		stream->writeByte((byte)slot);
		if (!writeSaveString(stream, name) || !writeSaveSurface(stream, _inventory->getSlotSurface(slot)))
			return Common::Error(Common::kWritingFailed);
	}

	// The original format does not store the held cursor item; keep it as an
	// extension so saving while holding an item does not lose it.
	if (!writeSaveString(stream, _inventory->isHolding() ? _inventory->getHeldName() : Common::String()))
		return Common::Error(Common::kWritingFailed);
	if (_inventory->isHolding() && !writeSaveSurface(stream, _inventory->getHeldSurface()))
		return Common::Error(Common::kWritingFailed);

	// Current music track (original DAT_0087644c, 13 bytes).
	if (!writeSaveString(stream, _sound->getCurrentMusic()))
		return Common::Error(Common::kWritingFailed);
	stream->writeUint32LE(_randState);

	if (stream->err())
		return Common::Error(Common::kWritingFailed);
	return Common::kNoError;
}

Common::Error OrlandoEngine::loadGameStream(Common::SeekableReadStream *stream) {
	const uint32 magic = stream->readUint32LE();
	const uint32 version = stream->readUint32LE();
	const byte savedLight = stream->readByte();
	if (stream->err() || magic != kSaveMagic || version != kSaveVersion)
		return Common::Error(Common::kReadingFailed, _("Unsupported save file format"));
	const bool currentLight = ConfMan.getBool("easy");
	if (savedLight != (currentLight ? 1 : 0))
		return Common::Error(Common::kReadingFailed, _("This save was made in a different Easy version mode"));

	Common::String sceneId;
	if (!readSaveString(stream, sceneId, 64) || sceneId.empty() || !sceneId.hasPrefix("SC"))
		return Common::Error(Common::kReadingFailed, _("Invalid scene in save file"));

	// Read everything into temporary containers first; only apply after the
	// whole file has passed validation.
	const uint32 varCount = stream->readUint32LE();
	if (stream->err() || varCount > 4096)
		return Common::Error(Common::kReadingFailed, _("Corrupt save file"));
	Common::HashMap<Common::String, int> newVars;
	for (uint32 i = 0; i < varCount; i++) {
		Common::String name;
		if (!readSaveString(stream, name, 128) || name.empty())
			return Common::Error(Common::kReadingFailed, _("Corrupt save file"));
		const int32 value = stream->readSint32LE();
		if (stream->err())
			return Common::Error(Common::kReadingFailed, _("Corrupt save file"));
		newVars[name] = value;
	}

	struct SavedItem {
		int slot;
		Common::String name;
		Graphics::Surface *surface;
	};
	Common::Array<SavedItem> items;
	bool loadOk = true;
	const uint16 slotCount = stream->readUint16LE();
	if (stream->err() || slotCount > Inventory::kSlotCount) {
		loadOk = false;
	}
	for (uint16 i = 0; loadOk && i < slotCount; i++) {
		const byte slot = stream->readByte();
		Common::String name;
		Graphics::Surface *surface = nullptr;
		if (stream->err() || slot >= Inventory::kSlotCount ||
				!readSaveString(stream, name, 64) || name.empty() ||
				!readSaveSurface(stream, surface)) {
			if (surface != nullptr) {
				surface->free();
				delete surface;
			}
			loadOk = false;
			break;
		}
		for (uint j = 0; j < items.size(); j++) {
			if (items[j].slot == slot) {
				loadOk = false;
				break;
			}
		}
		if (!loadOk) {
			if (surface != nullptr) {
				surface->free();
				delete surface;
			}
			break;
		}
		SavedItem item = { slot, name, surface };
		items.push_back(item);
	}

	Common::String heldName;
	Graphics::Surface *heldSurface = nullptr;
	if (loadOk) {
		if (!readSaveString(stream, heldName, 64)) {
			loadOk = false;
		} else if (!heldName.empty()) {
			if (!readSaveSurface(stream, heldSurface)) {
				heldSurface = nullptr;
				loadOk = false;
			}
		}
	}
	Common::String music;
	if (loadOk && !readSaveString(stream, music, 256))
		loadOk = false;
	uint32 randState = 0;
	if (loadOk) {
		randState = stream->readUint32LE();
		if (stream->err())
			loadOk = false;
	}

	if (!loadOk) {
		for (uint i = 0; i < items.size(); i++) {
			if (items[i].surface != nullptr) {
				items[i].surface->free();
				delete items[i].surface;
			}
		}
		if (heldSurface != nullptr) {
			heldSurface->free();
			delete heldSurface;
		}
		return Common::Error(Common::kReadingFailed, _("Corrupt save file"));
	}

	// Apply state. The new scene will run its PRE/INIT macros on the next
	// engine loop iteration, just like a GOTOscene reload in the original.
	if (_inventory->isOpen()) {
		if (_scene != nullptr)
			_inventory->close(_scene);
		else
			_inventory->clear();
	}
	_inventory->clear();
	if (_mouse != nullptr) {
		_mouse->setItemCursorSurface(nullptr);
		_mouse->setCursor(kCursorPointer);
	}
	for (uint i = 0; i < items.size(); i++) {
		if (!_inventory->restoreItemAt(items[i].name, items[i].surface, items[i].slot)) {
			warning("OrlandoEngine: Failed to restore inventory slot %d (%s)", items[i].slot, items[i].name.c_str());
		}
	}
	if (!heldName.empty())
		_inventory->restoreHeldItem(heldName, heldSurface);
	else if (heldSurface != nullptr) {
		heldSurface->free();
		delete heldSurface;
	}

	_vars = newVars;
	_randState = randState;

	// Restore music before scene initialization so PRE/INIT MUSIC commands can
	// override it when needed; playMusic is a no-op when the track matches.
	if (music.empty())
		_sound->stopMusic();
	else
		_sound->playMusic(music);

	// Start from a fresh Jack; scene scripts reconstruct his appearance and
	// position from the restored variables.
	Jack *freshJack = new Jack(this);
	if (!freshJack->initialize()) {
		delete freshJack;
		return Common::Error(Common::kReadingFailed, _("Failed to initialize game state"));
	}
	Jack *oldJack = _jack;
	_jack = freshJack;
	delete oldJack;

	gotoScene(new Scene(this, sceneId));
	return Common::kNoError;
}

} // End of namespace Orlando
