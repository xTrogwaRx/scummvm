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
#include "common/translation.h"
#include "common/util.h"
#include "graphics/framelimiter.h"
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

		_sound->update();

		if (!_scene->run())
			return Common::kUnknownError;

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

} // End of namespace Orlando
